#pragma once
#ifndef ORRA_ENGINE_MATERIALS_MATERIAL_GRAPH_COMPILER_HPP_INCLUDED
#define ORRA_ENGINE_MATERIALS_MATERIAL_GRAPH_COMPILER_HPP_INCLUDED

// ============================================================================
// OrraMetal Layered BSDF Material Graph Compiler -> Live Metal 3.1
//
// Features:
//  - Strict mirrored JSON configuration (`MaterialGraphCompilerConfig`,
//    Engine/Config/Materials/material_graph_compiler_config.json)
//  - Expressive typed node-based Material Graph IR with BOTH RFC 8259 JSON
//    authoring (`parseMaterialGraphJson`) AND C++20 fluent `MaterialGraphBuilder`
//  - Full layered physical BSDF slab algebra:
//      DiffuseLambert, DiffuseOrenNayar, MicrofacetGGX (iso & aniso),
//      ClearcoatSlab, ClothSheenCharlie, SubsurfaceProfile,
//      DielectricTransmission (IOR + Beer-Lambert), ThinFilmIridescence
//      (Airy spectral wave-optics), Emission, SlabOver (energy-conserving
//      vertical Fresnel transmission layering), SlabMix (area-weighted),
//      and PhysicalCouplingOutput (optical + thermal + acoustic + mechanical)
//  - Strict validation pipeline:
//      Identifier sanitization & injection guard, recursive nested OSL script
//      rejection (Blender + Maya), Kahn topological cycle detection, static
//      type checking, finite-parameter validation, and analytical + numerical
//      3-strategy MIS White-Furnace energy conservation audit (E <= 1 + tol)
//  - Deterministic standalone Metal 3.1 code generator (-std=metal3.1,
//    -fmetal-math-mode=safe, -Werror clean) emitting `evalMaterial_<name>`
//    returning canonical `MaterialEvalOutput` + `materialTileShade_<name>`
//    compute kernel + FIPS 180-4 ARMv8 SHA-256 content hash
//  - Lockless, zero-steady-state-allocation `MaterialPipelineRegistry` for
//    live Apple Silicon Metal 3.1 compilation & EngineFrameRenderer binding
//
// Compiles cleanly under:
//   - C++20:         -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -fobjc-arc -Wall -Wextra -Werror
//
// 100% Engine-generic: zero game-domain references or dependencies.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Materials/MaterialEvents.h"
#include "Engine/Materials/SubstrateMaterial.h"
#include "Engine/Persistence/Frontier/Sha256.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <limits>
#include <locale>
#include <memory>
#include <optional>
#include <simd/simd.h>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Availability.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"
#include "Engine/Streaming/TextureStreamPool.hpp"
#endif

namespace engine::materials::graph {

using Sha256Digest = engine::persistence::frontier::Sha256Digest;
using MaterialTextureSlotBinding = engine::materials::MaterialTextureSlotBinding;
using MaterialTextureSlotFlag = engine::materials::MaterialTextureSlotFlag;
using MaterialEvalStatus = engine::materials::MaterialEvalStatus;
using MaterialCpuTextureTable = engine::materials::MaterialCpuTextureTable;

// ============================================================================
// 0. Explicit GpuScene (cm) -> Material Evaluation (m) Unit Boundary
//    GpuScene.h / VisBufferVertexGpu use centimetres (100 cm = 1 m).
//    MaterialEvalInput & optical/thermal/acoustic physics use SI metres.
//    ALL cross-boundary conversions MUST pass through this single helper!
// ============================================================================

inline constexpr float kCmToMeters = engine::materials::kMaterialCmToMeters; // 0.01f
inline constexpr float kMetersToCm = engine::materials::kMaterialMetersToCm; // 100.0f

struct WorldPosCm {
	simd_float3 cm{ 0.0f, 0.0f, 0.0f };
};
struct WorldPosMeters {
	simd_float3 m{ 0.0f, 0.0f, 0.0f };
};
struct DistanceCm {
	float cm = 0.0f;
};
struct DistanceMeters {
	float m = 0.0f;
};
struct ThicknessCm {
	float cm = 0.0f;
};
struct ThicknessMeters {
	float m = 0.0f;
};

[[nodiscard]] inline WorldPosMeters sceneCmToMaterialMeters( WorldPosCm posCm ) noexcept {
	return WorldPosMeters{ simd_make_float3( posCm.cm.x * kCmToMeters, posCm.cm.y * kCmToMeters,
											 posCm.cm.z * kCmToMeters ) };
}
[[nodiscard]] constexpr DistanceMeters sceneCmToMaterialMeters( DistanceCm distCm ) noexcept {
	return DistanceMeters{ distCm.cm * kCmToMeters };
}
[[nodiscard]] constexpr ThicknessMeters sceneCmToMaterialMeters( ThicknessCm thickCm ) noexcept {
	return ThicknessMeters{ thickCm.cm * kCmToMeters };
}
[[nodiscard]] inline WorldPosCm materialMetersToSceneCm( WorldPosMeters posM ) noexcept {
	return WorldPosCm{ simd_make_float3( posM.m.x * kMetersToCm, posM.m.y * kMetersToCm, posM.m.z * kMetersToCm ) };
}

#if defined( __OBJC__ ) && defined( __APPLE__ )
// Bridges Foundry ORCK TextureResidencyEntry mip state directly into MaterialTextureSlotBinding.
[[nodiscard]] inline MaterialTextureSlotBinding
makeTextureBindingFromOrck( const engine::streaming::TextureResidencyEntry& orck, uint32_t arraySlice,
							bool isSrgb = false ) noexcept {
	MaterialTextureSlotBinding b{};
	b.gpuResourceIdOrOffset = orck.gpuResourceId;
	b.arraySlice = arraySlice;
	b.width = orck.width;
	b.height = orck.height;
	b.residentMip = orck.residentMip;
	b.totalMips = orck.totalMips;
	const bool resident = ( orck.gpuResourceId != 0ull ) && ( arraySlice != 0xFFFFFFFFu ) && ( orck.width > 0u ) &&
						  ( orck.height > 0u ) && ( orck.totalMips == 0u || orck.residentMip < orck.totalMips );
	b.flags = resident
				  ? ( engine::materials::kMatTexFlagBoundAndResident | engine::materials::kMatTexFlagOrckMipBound |
					  ( isSrgb ? engine::materials::kMatTexFlagSrgb : 0u ) )
				  : engine::materials::kMatTexFlagNone;
	return b;
}
#endif

// ============================================================================
// 1. Strict Mirrored Configuration (`Materials/MaterialGraphCompiler`)
// ============================================================================

struct MaterialGraphCompilerConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	bool rejectOslNodes = true;
	bool rejectMayaOslNodes = true;
	bool strictIdentifierSanitization = true;
	bool strictMetalWarningsAsErrors = true;
	bool useSafeMathMode = true;
	bool enforceWhiteFurnaceAudit = true;
	bool enableBinaryArchiveCache = true;
	bool strictUnboundTextureFailure = true;
	float whiteFurnaceAlbedoTolerance = 0.005f;
	uint32_t whiteFurnaceAngleSteps = 8u;
	uint32_t whiteFurnaceHemisphereSamples = 128u;
	float minRoughness = 0.01f;
	uint32_t maxSubgraphDepth = 32u;
	uint32_t maxGraphNodes = 0u; // 0 = unbounded
	uint32_t initialPipelineRegistryCapacity = 256u;
	uint32_t maxPipelineRegistryEntries = 0u; // 0 = unbounded
	uint32_t tileThreadgroupWidth = 8u;
	uint32_t tileThreadgroupHeight = 8u;
	uint32_t defaultNoiseOctaves = 4u;
	float defaultDielectricIor = 1.5f;

	[[nodiscard]] bool operator==( const MaterialGraphCompilerConfig& ) const = default;

	[[nodiscard]] static engine::core::ConfigResult<MaterialGraphCompilerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		MaterialGraphCompilerConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.rejectOslNodes = r.requireBool( "reject_osl_nodes" );
		cfg.rejectMayaOslNodes = r.requireBool( "reject_maya_osl_nodes" );
		cfg.strictIdentifierSanitization = r.requireBool( "strict_identifier_sanitization" );
		cfg.strictMetalWarningsAsErrors = r.requireBool( "strict_metal_warnings_as_errors" );
		cfg.useSafeMathMode = r.requireBool( "use_safe_math_mode" );
		cfg.enforceWhiteFurnaceAudit = r.requireBool( "enforce_white_furnace_audit" );
		cfg.enableBinaryArchiveCache = r.requireBool( "enable_binary_archive_cache" );
		cfg.strictUnboundTextureFailure = r.requireBool( "strict_unbound_texture_failure" );
		cfg.whiteFurnaceAlbedoTolerance = r.requireFloat( "white_furnace_albedo_tolerance", 0.0f, 0.05f );
		cfg.whiteFurnaceAngleSteps = r.requireUintAtLeast( "white_furnace_angle_steps", 2u );
		cfg.whiteFurnaceHemisphereSamples = r.requireUintAtLeast( "white_furnace_hemisphere_samples", 16u );
		cfg.minRoughness = r.requireFloat( "min_roughness", 0.001f, 0.25f );
		cfg.maxSubgraphDepth = r.requireUintAtLeast( "max_subgraph_depth", 1u );
		cfg.maxGraphNodes = r.requireUintAtLeast( "max_graph_nodes", 0u );
		cfg.initialPipelineRegistryCapacity = r.requireUintAtLeast( "initial_pipeline_registry_capacity", 16u );
		cfg.maxPipelineRegistryEntries = r.requireUintAtLeast( "max_pipeline_registry_entries", 0u );
		cfg.tileThreadgroupWidth = r.requireUint( "tile_threadgroup_width", 1u, 64u );
		cfg.tileThreadgroupHeight = r.requireUint( "tile_threadgroup_height", 1u, 64u );
		cfg.defaultNoiseOctaves = r.requireUint( "default_noise_octaves", 1u, 16u );
		cfg.defaultDielectricIor = r.requireFloat( "default_dielectric_ior", 1.01f, 3.5f );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<MaterialGraphCompilerConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<MaterialGraphCompilerConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const MaterialGraphCompilerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<MaterialGraphCompilerConfig>( "Materials/MaterialGraphCompiler" );
	}
};

// ============================================================================
// 2. Canonical Shared CPU <-> Metal 3.1 Evaluation ABI (16-Byte Cache-Aligned)
//    Directly compatible with EngineFrameRenderer VisibilityBuffer / Tile Shade
// ============================================================================

enum MaterialOutputFlags : uint32_t {
	kMatOutFlagNone = 0u,
	kMatOutFlagConductor = 1u << 0u,
	kMatOutFlagClearcoat = 1u << 1u,
	kMatOutFlagSheen = 1u << 2u,
	kMatOutFlagSubsurface = 1u << 3u,
	kMatOutFlagThinFilm = 1u << 4u,
	kMatOutFlagTransmission = 1u << 5u,
	kMatOutFlagAnisotropic = 1u << 6u,
	kMatOutFlagEmissive = 1u << 7u,
	kMatOutFlagTextureError = 1u << 8u, // Explicit unbound/non-resident texture failure flag
};

enum MaterialTileFlags : uint32_t {
	kMatTileFlagNone = 0u,
	kMatTileFlagOverrideTime = 1u << 0u,
	kMatTileFlagHasTextureArray = 1u << 1u,
	kMatTileFlagSceneUnitsCm = 1u << 2u,    // Incoming worldPos & lightDist are GpuScene cm -> convert via kCmToMeters
	kMatTileFlagHasEvalStatusBuf = 1u << 3u, // Caller supplied per-sample uint32_t[sampleCount] status buffer
	kMatTileFlagHasInstanceTable = 1u << 4u, // Caller supplied live instancesBuf + meshletInstanceIdsBuf
};

// 176-Byte Input Surface Point (SI Metres + Analytic Screen-Space UV & World-Position Derivatives)
struct alignas( 16 ) MaterialEvalInput {
	simd_float4 worldPosAndTime{ 0.0f, 0.0f, 0.0f, 0.0f };        // xyz = world position (m), w = timeSec
	simd_float4 worldNormalAndSign{ 0.0f, 0.0f, 1.0f, 1.0f };     // xyz = unit world normal, w = tangent sign (+/-1)
	simd_float4 worldTangentAndRough{ 1.0f, 0.0f, 0.0f, 0.0f };   // xyz = unit world tangent, w = curvature (1/m)
	simd_float4 viewDirAndNdotV{ 0.0f, 0.0f, 1.0f, 0.0f };        // xyz = unit view dir (surf->cam), w = reserved
	simd_float4 lightDirAndDist{ 0.0f, 0.0f, 1.0f, 10.0f };       // xyz = unit light dir (surf->light), w = dist (m)
	simd_float4 uv0AndUv1{ 0.0f, 0.0f, 0.0f, 0.0f };              // xy = uv0, zw = uv1
	simd_float4 uv0GradDxDy{ 0.0f, 0.0f, 0.0f, 0.0f };            // xy = d(uv0)/dx, zw = d(uv0)/dy (hardware gradient2d)
	simd_float4 worldPosDxAndPad{ 0.0f, 0.0f, 0.0f, 0.0f };       // xyz = d(worldPosM)/dx (SI m/px, triplanar gradient2d)
	simd_float4 worldPosDyAndPad{ 0.0f, 0.0f, 0.0f, 0.0f };       // xyz = d(worldPosM)/dy (SI m/px, triplanar gradient2d)
	simd_float4 vertexColor{ 1.0f, 1.0f, 1.0f, 1.0f };            // rgba linear vertex color
	simd_float4 instanceParams{ 0.0f, 0.0f, 0.0f, 0.0f };         // 4 per-instance floats
};
static_assert( sizeof( MaterialEvalInput ) == 176, "MaterialEvalInput ABI must be 176 bytes" );
static_assert( alignof( MaterialEvalInput ) == 16, "MaterialEvalInput must be 16-byte aligned" );

// Single typed factory converting GpuScene.h centimetre coordinates into SI-metre MaterialEvalInput.
[[nodiscard]] inline MaterialEvalInput makeMaterialEvalInputFromSceneCm(
	WorldPosCm worldPosCm, float timeSec, simd_float3 worldNormal, float tangentSign, simd_float3 worldTangent,
	float curvatureInvM, simd_float3 viewDir, simd_float3 lightDir, DistanceCm lightDistCm, simd_float2 uv0,
	simd_float2 uv1 = simd_make_float2( 0.0f, 0.0f ), simd_float2 dUv0Dx = simd_make_float2( 0.0f, 0.0f ),
	simd_float2 dUv0Dy = simd_make_float2( 0.0f, 0.0f ),
	simd_float4 vertexColor = simd_make_float4( 1.0f, 1.0f, 1.0f, 1.0f ),
	simd_float4 instanceParams = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f ),
	WorldPosCm dWorldPosCmDx = WorldPosCm{}, WorldPosCm dWorldPosCmDy = WorldPosCm{} ) noexcept {
	const WorldPosMeters posM = sceneCmToMaterialMeters( worldPosCm );
	const WorldPosMeters dPosDxM = sceneCmToMaterialMeters( dWorldPosCmDx );
	const WorldPosMeters dPosDyM = sceneCmToMaterialMeters( dWorldPosCmDy );
	const DistanceMeters distM = sceneCmToMaterialMeters( lightDistCm );
	MaterialEvalInput in{};
	in.worldPosAndTime = simd_make_float4( posM.m.x, posM.m.y, posM.m.z, timeSec );
	in.worldNormalAndSign = simd_make_float4( worldNormal.x, worldNormal.y, worldNormal.z, tangentSign );
	in.worldTangentAndRough = simd_make_float4( worldTangent.x, worldTangent.y, worldTangent.z, curvatureInvM );
	in.viewDirAndNdotV = simd_make_float4( viewDir.x, viewDir.y, viewDir.z, 0.0f );
	in.lightDirAndDist = simd_make_float4( lightDir.x, lightDir.y, lightDir.z, distM.m );
	in.uv0AndUv1 = simd_make_float4( uv0.x, uv0.y, uv1.x, uv1.y );
	in.uv0GradDxDy = simd_make_float4( dUv0Dx.x, dUv0Dx.y, dUv0Dy.x, dUv0Dy.y );
	in.worldPosDxAndPad = simd_make_float4( dPosDxM.m.x, dPosDxM.m.y, dPosDxM.m.z, 0.0f );
	in.worldPosDyAndPad = simd_make_float4( dPosDyM.m.x, dPosDyM.m.y, dPosDyM.m.z, 0.0f );
	in.vertexColor = vertexColor;
	in.instanceParams = instanceParams;
	return in;
}

// 128-Byte Canonical Material Shading + Multi-Physics Output (1 Apple Silicon cache line)
struct alignas( 16 ) MaterialEvalOutput {
	simd_float4 brdfRadianceAndAlpha{ 0.0f, 0.0f, 0.0f, 1.0f };      // xyz = f_bsdf(V,L)*NdotL, w = opacity
	simd_float4 emissionAndThroughput{ 0.0f, 0.0f, 0.0f, 0.0f };     // xyz = emitted radiance, w = max directional albedo E(V)
	simd_float4 shadingNormalAndRoughness{ 0.0f, 0.0f, 1.0f, 0.5f }; // xyz = world shading normal, w = eff roughness
	simd_float4 baseAlbedoAndMetallic{ 0.5f, 0.5f, 0.5f, 0.0f };     // xyz = base albedo, w = metallic
	simd_float4 specularF0AndIor{ 0.04f, 0.04f, 0.04f, 1.5f };       // xyz = specular F0, w = top interface IOR
	simd_float4 transmissionAndThickness{ 0.0f, 0.0f, 0.0f, 0.0f };  // xyz = Beer-Lambert RGB transmittance, w = trans weight
	simd_float4 thermalAcoustic{ 0.9f, 1.0f, 0.08f, 0.15f };         // x=emissivity, y=conductivity W/mK, z=abs, w=scatter
	simd_float4 mechanicalAndFlags{ 0.55f, 0.15f, 0.0f, 0.0f };      // x=friction, y=restitution, z=maxEnergySum, w=flags bits
};
static_assert( sizeof( MaterialEvalOutput ) == 128, "MaterialEvalOutput ABI must be 128 bytes" );
static_assert( alignof( MaterialEvalOutput ) == 16, "MaterialEvalOutput must be 16-byte aligned" );

// 64-Byte Batch Tile-Shade Dispatch Uniforms
struct alignas( 16 ) MaterialTileUniforms {
	uint32_t sampleCount = 0u;
	uint32_t tileWidth = 8u;
	uint32_t tileHeight = 8u;
	uint32_t materialId = 0u;
	float timeSec = 0.0f;
	float lightIntensity = 1.0f;
	uint32_t flags = kMatTileFlagNone;
	uint32_t texBindingCount = 0u;
	simd_float4 lightColorAndAmbient{ 1.0f, 1.0f, 1.0f, 0.0f };
	simd_float4 globalWeatherParams{ 0.0f, 293.15f, 0.5f, 1.0f };
};
static_assert( sizeof( MaterialTileUniforms ) == 64, "MaterialTileUniforms ABI must be 64 bytes" );
static_assert( alignof( MaterialTileUniforms ) == 16, "MaterialTileUniforms must be 16-byte aligned" );

// 64-Byte Visibility-Buffer Primary & Overflow Tile-Shade Uniforms
// Shared handoff ABI between MaterialPipelineRegistry and EngineFrameRenderer!
struct alignas( 16 ) MaterialVisShadeUniforms {
	uint32_t targetMaterialId = 0u;
	uint32_t texBindingCount = 0u;
	uint32_t flags = kMatTileFlagNone;
	float timeSec = 0.0f;
	simd_float4 lightDirAndIntensity{ 0.35f, 0.25f, 0.9027735f, 1.0f }; // xyz = unit dir to light, w = intensity
	simd_float4 lightColorAndAmbient{ 1.0f, 1.0f, 1.0f, 0.0f };         // rgb = light color, w = ambient
	simd_float4 globalWeatherParams{ 0.0f, 293.15f, 0.5f, 1.0f };       // x=wetness, y=tempK, z=humidity, w=exposure
};
static_assert( sizeof( MaterialVisShadeUniforms ) == 64, "MaterialVisShadeUniforms ABI must be 64 bytes" );
static_assert( alignof( MaterialVisShadeUniforms ) == 16, "MaterialVisShadeUniforms must be 16-byte aligned" );

struct alignas( 16 ) MaterialFrameGBufferUniforms {
	simd_float4x4 invViewProj = matrix_identity_float4x4;
	simd_float4 cameraPosCmAndTime{ 0.0f, 0.0f, 0.0f, 0.0f };
	simd_float4 sunDirAndIntensity{ 0.4f, 0.3f, 0.8660254f, 3.2f };
	uint32_t targetMaterialId = 0u;
	uint32_t texBindingCount = 0u;
	uint32_t flags = kMatTileFlagNone;
	uint32_t pad0 = 0u;
};
static_assert( sizeof( MaterialFrameGBufferUniforms ) == 112, "MaterialFrameGBufferUniforms ABI must be 112 bytes" );
static_assert( alignof( MaterialFrameGBufferUniforms ) == 16, "MaterialFrameGBufferUniforms must be 16-byte aligned" );

struct alignas( 16 ) MaterialVisGBufferUniforms {
	simd_float4 sunDirAndIntensity{ 0.4f, 0.3f, 0.8660254f, 3.2f };
	uint32_t targetMaterialId = 0u;
	uint32_t texBindingCount = 0u;
	uint32_t gpuMaterialCount = 0u;
	uint32_t flags = kMatTileFlagNone;
	float timeSec = 0.0f;
	uint32_t pad0 = 0u;
	uint32_t pad1 = 0u;
	uint32_t pad2 = 0u;
};
static_assert( sizeof( MaterialVisGBufferUniforms ) == 48, "MaterialVisGBufferUniforms ABI must be 48 bytes" );
static_assert( alignof( MaterialVisGBufferUniforms ) == 16, "MaterialVisGBufferUniforms must be 16-byte aligned" );

struct PhysicalCouplingProperties {
	float thermalEmissivity = 0.90f;
	float thermalConductivity = 1.0f;
	float acousticAbsorption = 0.08f;
	float acousticScattering = 0.15f;
	float friction = 0.55f;
	float restitution = 0.15f;
};

[[nodiscard]] inline uint32_t unpackMaterialOutputFlags( const MaterialEvalOutput& out ) noexcept {
	uint32_t bits = 0u;
	const float raw = out.mechanicalAndFlags.w;
	std::memcpy( &bits, &raw, sizeof( uint32_t ) );
	return bits;
}

// Bridges evaluated MaterialEvalOutput into OrraMetal's 64-byte bindless GpuMaterialRecord ABI.
[[nodiscard]] inline engine::materials::GpuMaterialRecord
toGpuMaterialRecord( const MaterialEvalOutput& out ) noexcept {
	engine::materials::EvaluatedSubstrate es{};
	const uint32_t outFlags = unpackMaterialOutputFlags( out );
	es.flags = engine::materials::kGpuMatFlagNone;
	if ( ( outFlags & kMatOutFlagConductor ) != 0u ) {
		es.flags |= engine::materials::kGpuMatFlagConductor;
	}
	if ( ( outFlags & kMatOutFlagThinFilm ) != 0u ) {
		es.flags |= engine::materials::kGpuMatFlagOilThinFilm;
	}
	if ( ( outFlags & kMatOutFlagSubsurface ) != 0u ) {
		es.flags |= engine::materials::kGpuMatFlagSubsurface;
	}
	if ( ( outFlags & kMatOutFlagTransmission ) != 0u ) {
		es.flags |= engine::materials::kGpuMatFlagGlass;
	}
	if ( ( outFlags & kMatOutFlagAnisotropic ) != 0u ) {
		es.flags |= engine::materials::kGpuMatFlagAnisotropic;
	}
	es.albedo = engine::materials::SubF3{ out.baseAlbedoAndMetallic.x, out.baseAlbedoAndMetallic.y,
										  out.baseAlbedoAndMetallic.z };
	es.roughness = std::clamp( out.shadingNormalAndRoughness.w, 0.0f, 1.0f );
	es.f0 = engine::materials::SubF3{ out.specularF0AndIor.x, out.specularF0AndIor.y, out.specularF0AndIor.z };
	es.metallic = std::clamp( out.baseAlbedoAndMetallic.w, 0.0f, 1.0f );
	es.clearcoatWeight = ( ( outFlags & kMatOutFlagClearcoat ) != 0u ) ? 1.0f : 0.0f;
	es.clearcoatRoughness = 0.06f;
	es.clearcoatF0 = engine::materials::sub_detail::dielectricF0FromIor( std::max( out.specularF0AndIor.w, 1.01f ) );
	es.sheenWeight = ( ( outFlags & kMatOutFlagSheen ) != 0u ) ? 1.0f : 0.0f;
	es.sssWeight = ( ( outFlags & kMatOutFlagSubsurface ) != 0u ) ? 0.5f : 0.0f;
	es.anisotropy = ( ( outFlags & kMatOutFlagAnisotropic ) != 0u ) ? 0.5f : 0.0f;
	es.thinFilmThicknessNm = ( ( outFlags & kMatOutFlagThinFilm ) != 0u ) ? 380.0f : 0.0f;
	es.thinFilmIor = std::clamp( out.specularF0AndIor.w, 1.0f, 3.0f );
	es.dynamicFriction = std::clamp( out.mechanicalAndFlags.x, 0.02f, 2.0f );
	es.restitution = std::clamp( out.mechanicalAndFlags.y, 0.0f, 1.0f );
	es.fractureToughnessJm2 = 50.0f;
	es.porosity = 0.05f;
	es.electricalConductivitySm = ( es.metallic > 0.5f ) ? 1.0e6f : 1.0e-10f;
	es.thermalConductivityWmK = std::clamp( out.thermalAcoustic.y, 0.01f, 500.0f );
	es.acousticImpedanceRayl = 2.0e6f;
	const float abs01 = std::clamp( out.thermalAcoustic.z, 0.0f, 1.0f );
	for ( uint32_t b = 0u; b < engine::materials::kSubstrateAcousticBands; ++b ) {
		es.acousticAbsorption[b] = abs01;
	}
	es.surfaceTempK = 293.15f;
	return engine::materials::packGpuMaterialRecord( es );
}

// ============================================================================
// 3. Layered BSDF Material Graph IR & Structured Diagnostics
// ============================================================================

enum class PinType : uint8_t {
	Float = 0u,
	Vec2 = 1u,
	Vec3 = 2u,
	Vec4 = 3u,
	BsdfSlab = 4u,
	MaterialOutput = 5u,
};

[[nodiscard]] constexpr std::string_view pinTypeName( PinType t ) noexcept {
	switch ( t ) {
		case PinType::Float:
			return "Float";
		case PinType::Vec2:
			return "Vec2";
		case PinType::Vec3:
			return "Vec3";
		case PinType::Vec4:
			return "Vec4";
		case PinType::BsdfSlab:
			return "BsdfSlab";
		case PinType::MaterialOutput:
			return "MaterialOutput";
	}
	return "Unknown";
}

[[nodiscard]] constexpr bool isNumericPinType( PinType t ) noexcept {
	return t == PinType::Float || t == PinType::Vec2 || t == PinType::Vec3 || t == PinType::Vec4;
}

enum class NodeKind : uint16_t {
	// Inputs & Attributes
	WorldPos = 0u,
	WorldNormal,
	ViewDir,
	Uv0,
	Uv1,
	VertexColor,
	TimeSec,
	InstanceParams,
	Texture2D,
	ScalarParam,
	Vec2Param,
	Vec3Param,
	Vec4Param,
	Swizzle,
	CombineVec3,
	CombineVec4,

	// Procedural & Math
	Add,
	Sub,
	Mul,
	Div,
	Mix,
	Clamp,
	Saturate,
	Smoothstep,
	Pow,
	Sqrt,
	Dot,
	Cross,
	Normalize,
	FresnelSchlick,
	Remap,
	ValueNoise3D,
	FbmNoise3D,
	VoronoiCells,
	NormalMapPerturb,
	TriplanarBlend,

	// Physical Substrate BSDF Slabs
	DiffuseLambert,
	DiffuseOrenNayar,
	MicrofacetGGX,
	ClearcoatSlab,
	ClothSheenCharlie,
	SubsurfaceProfile,
	DielectricTransmission,
	ThinFilmIridescence,
	Emission,

	// Compositional Operators & Terminal Output
	SlabOver,
	SlabMix,
	PhysicalCouplingOutput,

	// Nested Subgraphs & Forbidden OSL Guard
	SubgraphGroup,
	SubgraphInput,
	SubgraphOutput,
	OslScript, // STRICTLY FORBIDDEN!
};

enum class GraphErrorCode : uint8_t {
	Ok = 0u,
	Disabled,
	ParseError,
	EmptyGraph,
	MissingOutputNode,
	MultipleOutputNodes,
	DuplicateNodeId,
	UnknownNodeReference,
	UnsafeIdentifierInjection,
	ForbiddenOslNode,
	MaxSubgraphDepthExceeded,
	MaxGraphNodesExceeded,
	CycleDetected,
	TypeMismatch,
	NonFiniteParameter,
	InvalidParameterRange,
	EnergyConservationViolation,
	UnboundTextureSlot,
	MetalCompileError,
	MetalWarningAsError,
	BinaryArchiveError,
	RegistryCapacityExceeded,
	DeviceUnavailable,
	StaleGeneration,
};

[[nodiscard]] constexpr std::string_view graphErrorCodeName( GraphErrorCode c ) noexcept {
	switch ( c ) {
		case GraphErrorCode::Ok:
			return "Ok";
		case GraphErrorCode::Disabled:
			return "Disabled";
		case GraphErrorCode::ParseError:
			return "ParseError";
		case GraphErrorCode::EmptyGraph:
			return "EmptyGraph";
		case GraphErrorCode::MissingOutputNode:
			return "MissingOutputNode";
		case GraphErrorCode::MultipleOutputNodes:
			return "MultipleOutputNodes";
		case GraphErrorCode::DuplicateNodeId:
			return "DuplicateNodeId";
		case GraphErrorCode::UnknownNodeReference:
			return "UnknownNodeReference";
		case GraphErrorCode::UnsafeIdentifierInjection:
			return "UnsafeIdentifierInjection";
		case GraphErrorCode::ForbiddenOslNode:
			return "ForbiddenOslNode";
		case GraphErrorCode::MaxSubgraphDepthExceeded:
			return "MaxSubgraphDepthExceeded";
		case GraphErrorCode::MaxGraphNodesExceeded:
			return "MaxGraphNodesExceeded";
		case GraphErrorCode::CycleDetected:
			return "CycleDetected";
		case GraphErrorCode::TypeMismatch:
			return "TypeMismatch";
		case GraphErrorCode::NonFiniteParameter:
			return "NonFiniteParameter";
		case GraphErrorCode::InvalidParameterRange:
			return "InvalidParameterRange";
		case GraphErrorCode::EnergyConservationViolation:
			return "EnergyConservationViolation";
		case GraphErrorCode::UnboundTextureSlot:
			return "UnboundTextureSlot";
		case GraphErrorCode::MetalCompileError:
			return "MetalCompileError";
		case GraphErrorCode::MetalWarningAsError:
			return "MetalWarningAsError";
		case GraphErrorCode::BinaryArchiveError:
			return "BinaryArchiveError";
		case GraphErrorCode::RegistryCapacityExceeded:
			return "RegistryCapacityExceeded";
		case GraphErrorCode::DeviceUnavailable:
			return "DeviceUnavailable";
		case GraphErrorCode::StaleGeneration:
			return "StaleGeneration";
	}
	return "Unknown";
}

struct GraphDiagnostic {
	GraphErrorCode code = GraphErrorCode::Ok;
	std::string nodePath{};
	std::string message{};

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << '[' << graphErrorCodeName( code ) << "] ";
		if ( !nodePath.empty() ) {
			oss << nodePath << ": ";
		}
		oss << message;
		return oss.str();
	}
};

template <class T> using GraphResult = engine::fx::Result<T, GraphDiagnostic>;

template <class T> [[nodiscard]] inline GraphResult<T> graphOk( T v ) {
	return GraphResult<T>::success( std::move( v ) );
}

template <class T> [[nodiscard]] inline GraphResult<T> graphErr( GraphErrorCode code, std::string nodePath,
																 std::string message ) {
	return GraphResult<T>::failure( GraphDiagnostic{ code, std::move( nodePath ), std::move( message ) } );
}

struct NodeInputBinding {
	std::string slot{};
	std::string sourceNode{};
};

struct MaterialGraph;

enum SwizzleMask : uint32_t {
	kSwizzleX = 0u,
	kSwizzleY = 1u,
	kSwizzleZ = 2u,
	kSwizzleW = 3u,
	kSwizzleXY = 4u,
	kSwizzleXYZ = 5u,
};

struct MaterialNode {
	std::string id{};
	NodeKind kind = NodeKind::ScalarParam;
	std::string externalTypeTag{};
	std::vector<NodeInputBinding> inputs{};

	std::array<float, 4> value{ 0.0f, 0.0f, 0.0f, 1.0f };
	std::array<float, 4> auxA{ 0.0f, 0.0f, 0.0f, 0.0f };
	std::array<float, 4> auxB{ 0.0f, 0.0f, 0.0f, 0.0f };
	PhysicalCouplingProperties coupling{};
	uint32_t textureSlot = 0u;
	uint32_t octaves = 4u;
	uint32_t swizzleMask = kSwizzleX;
	bool triplanar = false;
	bool clampOutput = false;
	bool decodeNormalUnorm01 = false;
	std::shared_ptr<MaterialGraph> subgraph{};
	std::string subgraphInputName{}; // For SubgraphInput nodes

	[[nodiscard]] const std::string* findInput( std::string_view slot ) const noexcept {
		for ( const auto& b : inputs ) {
			if ( b.slot == slot ) {
				return &b.sourceNode;
			}
		}
		return nullptr;
	}

	[[nodiscard]] const std::string* findInputAlias( std::string_view primary,
													 std::string_view alias ) const noexcept {
		if ( const auto* p = findInput( primary ) ) {
			return p;
		}
		return findInput( alias );
	}
};

struct MaterialGraph {
	std::string name{};
	std::vector<MaterialNode> nodes{};
};

struct WhiteFurnaceGraphAudit {
	bool passed = false;
	uint32_t evaluatedProbes = 0u;
	uint32_t evaluatedAngles = 0u;
	uint32_t hemisphereSamplesPerAngle = 0u;
	float maxAnalyticalAlbedo = 0.0f;
	float maxNumericalAlbedo = 0.0f;
	float maxEnergyBudgetSum = 0.0f; // max(dirAlbedo + transmittance) across probes
	float minObservedRadiance = 0.0f;
	std::string diagnostic{};
};

struct CompiledMaterialShader {
	std::string graphName{};
	std::string sanitizedName{};
	std::string evalFunctionName{};
	std::string kernelFunctionName{};
	std::string visPrimaryKernelName{};
	std::string visOverflowKernelName{};
	std::string frameGBufferKernelName{};
	std::string visGBufferKernelName{};
	std::string metalSource{};
	Sha256Digest contentSha256{};
	std::string contentSha256Hex{};
	uint64_t contentHash64 = 0ull;
	uint32_t totalNodeCount = 0u;
	uint32_t liveNodeCount = 0u;
	uint32_t textureSlotCount = 0u;
	std::vector<uint32_t> requiredTextureSlots{};
	bool usesTextures = false;
	WhiteFurnaceGraphAudit whiteFurnace{};
};

// ============================================================================
// 4. Internal Detail Helpers (Sanitization, OSL Guards, SHA-256, Formatting)
// ============================================================================

namespace detail {

[[nodiscard]] inline std::string toLowerAscii( std::string_view sv ) {
	std::string out;
	out.reserve( sv.size() );
	for ( const char ch : sv ) {
		out.push_back( static_cast<char>( std::tolower( static_cast<unsigned char>( ch ) ) ) );
	}
	return out;
}

[[nodiscard]] inline bool isReservedShaderKeyword( std::string_view ident ) noexcept {
	static constexpr std::array<std::string_view, 52> kReserved = {
		"alignas",   "auto",      "bool",      "break",     "case",      "char",      "class",     "const",
		"constant",  "constexpr", "continue",  "default",   "device",    "do",        "double",    "else",
		"enum",      "extern",    "false",     "float",     "float2",    "float3",    "float4",    "for",
		"fragment",  "goto",      "half",      "if",        "inline",    "int",       "kernel",    "long",
		"metal",     "namespace", "nullptr",   "private",   "public",    "return",    "sampler",   "short",
		"signed",    "sizeof",    "static",    "struct",    "switch",    "texture2d", "thread",    "threadgroup",
		"true",      "uint",      "unsigned",  "vertex",
	};
	for ( const std::string_view kw : kReserved ) {
		if ( ident == kw ) {
			return true;
		}
	}
	if ( ident == "void" || ident == "while" || ident == "main" ) {
		return true;
	}
	return false;
}

// Strict identifier validation rejecting any host/Metal code injection payloads
// (whitespace, punctuation, quotes, braces, semicolons, preprocessor #, comments,
// non-ASCII bytes, leading digits, empty strings, and reserved Metal keywords).
[[nodiscard]] inline bool isSafeShaderIdentifier( std::string_view ident ) noexcept {
	if ( ident.empty() || ident.size() > 128u ) {
		return false;
	}
	const unsigned char first = static_cast<unsigned char>( ident[0] );
	if ( !( ( first >= 'a' && first <= 'z' ) || ( first >= 'A' && first <= 'Z' ) || first == '_' ) ) {
		return false;
	}
	for ( const char ch : ident ) {
		const unsigned char u = static_cast<unsigned char>( ch );
		const bool ok = ( u >= 'a' && u <= 'z' ) || ( u >= 'A' && u <= 'Z' ) ||
						( u >= '0' && u <= '9' ) || u == '_';
		if ( !ok ) {
			return false;
		}
	}
	if ( ident.find( "__" ) != std::string_view::npos ) {
		return false;
	}
	if ( isReservedShaderKeyword( ident ) ) {
		return false;
	}
	return true;
}

[[nodiscard]] inline std::string sanitizeFallbackIdentifier( std::string_view raw ) {
	std::string out;
	out.reserve( raw.size() + 4u );
	for ( const char ch : raw ) {
		const unsigned char u = static_cast<unsigned char>( ch );
		const bool ok = ( u >= 'a' && u <= 'z' ) || ( u >= 'A' && u <= 'Z' ) ||
						( u >= '0' && u <= '9' ) || u == '_';
		out.push_back( ok ? ch : '_' );
	}
	if ( out.empty() || ( out[0] >= '0' && out[0] <= '9' ) ) {
		out.insert( out.begin(), 'M' );
	}
	if ( isReservedShaderKeyword( out ) ) {
		out.insert( 0u, "mat_" );
	}
	return out;
}

[[nodiscard]] inline bool containsOslFileExt( std::string_view lower ) noexcept {
	auto hasExt = [&]( std::string_view ext ) noexcept -> bool {
		size_t pos = 0u;
		while ( ( pos = lower.find( ext, pos ) ) != std::string_view::npos ) {
			const size_t end = pos + ext.size();
			if ( end == lower.size() || !std::isalnum( static_cast<unsigned char>( lower[end] ) ) ) {
				return true;
			}
			pos = end;
		}
		return false;
	};
	return hasExt( ".osl" ) || hasExt( ".oso" );
}

[[nodiscard]] inline bool isForbiddenOslTag( std::string_view tag, bool checkBlender, bool checkMaya ) {
	if ( tag.empty() ) {
		return false;
	}
	const std::string low = toLowerAscii( tag );
	if ( containsOslFileExt( low ) || low.find( "osl_bytecode" ) != std::string::npos ||
		 low.find( "info:osl:" ) != std::string::npos ) {
		return true;
	}
	if ( checkBlender ) {
		if ( low == "shadernodescript" || low == "oslscript" || low == "script" ||
			 low.find( "shadernodescript" ) != std::string::npos ) {
			return true;
		}
	}
	if ( checkMaya ) {
		if ( low == "oslshader" || low == "aioslshader" || low == "mayaoslshader" || low == "pxrosl" ||
			 low == "vrayosl" || low == "genosl" || low == "nd_osl" || low == "osl" ||
			 low.find( "oslshader" ) != std::string::npos || low.find( "aioslshader" ) != std::string::npos ||
			 low.find( "mayaoslshader" ) != std::string::npos || low.find( "pxrosl" ) != std::string::npos ||
			 low.find( "vrayosl" ) != std::string::npos || low.find( "genosl" ) != std::string::npos ||
			 low.find( "nd_osl" ) != std::string::npos ) {
			return true;
		}
	}
	return false;
}

[[nodiscard]] inline std::string formatMetalFloat( float v ) {
	if ( !std::isfinite( v ) ) {
		return "0.0f";
	}
	if ( v == 0.0f ) {
		return "0.0f";
	}
	std::ostringstream oss;
	oss.imbue( std::locale::classic() );
	oss << std::setprecision( 8 ) << v;
	std::string s = oss.str();
	if ( s.find( '.' ) == std::string::npos && s.find( 'e' ) == std::string::npos &&
		 s.find( 'E' ) == std::string::npos ) {
		s += ".0";
	}
	s.push_back( 'f' );
	return s;
}

[[nodiscard]] inline std::string sha256ToHex( const Sha256Digest& digest ) {
	static constexpr char kHex[] = "0123456789abcdef";
	std::string hex( 64u, '0' );
	for ( size_t i = 0u; i < 32u; ++i ) {
		hex[i * 2u] = kHex[( digest[i] >> 4u ) & 0x0Fu];
		hex[i * 2u + 1u] = kHex[digest[i] & 0x0Fu];
	}
	return hex;
}

[[nodiscard]] inline uint64_t digestToHash64( const Sha256Digest& digest ) noexcept {
	uint64_t h = 0ull;
	for ( size_t i = 0u; i < 8u; ++i ) {
		h = ( h << 8u ) | static_cast<uint64_t>( digest[i] );
	}
	return h;
}

[[nodiscard]] inline bool parseNodeKindName( std::string_view raw, NodeKind& outKind, bool& outIsOsl ) {
	outIsOsl = false;
	if ( isForbiddenOslTag( raw, true, true ) ) {
		outKind = NodeKind::OslScript;
		outIsOsl = true;
		return true;
	}
	if ( raw == "WorldPos" ) {
		outKind = NodeKind::WorldPos;
		return true;
	}
	if ( raw == "WorldNormal" ) {
		outKind = NodeKind::WorldNormal;
		return true;
	}
	if ( raw == "ViewDir" ) {
		outKind = NodeKind::ViewDir;
		return true;
	}
	if ( raw == "Uv0" || raw == "UV0" ) {
		outKind = NodeKind::Uv0;
		return true;
	}
	if ( raw == "Uv1" || raw == "UV1" ) {
		outKind = NodeKind::Uv1;
		return true;
	}
	if ( raw == "VertexColor" ) {
		outKind = NodeKind::VertexColor;
		return true;
	}
	if ( raw == "TimeSec" ) {
		outKind = NodeKind::TimeSec;
		return true;
	}
	if ( raw == "InstanceParams" ) {
		outKind = NodeKind::InstanceParams;
		return true;
	}
	if ( raw == "Texture2D" ) {
		outKind = NodeKind::Texture2D;
		return true;
	}
	if ( raw == "ScalarParam" || raw == "Scalar" ) {
		outKind = NodeKind::ScalarParam;
		return true;
	}
	if ( raw == "Vec2Param" || raw == "Vec2" ) {
		outKind = NodeKind::Vec2Param;
		return true;
	}
	if ( raw == "Vec3Param" || raw == "Vec3" ) {
		outKind = NodeKind::Vec3Param;
		return true;
	}
	if ( raw == "Vec4Param" || raw == "Vec4" ) {
		outKind = NodeKind::Vec4Param;
		return true;
	}
	if ( raw == "Swizzle" ) {
		outKind = NodeKind::Swizzle;
		return true;
	}
	if ( raw == "CombineVec3" ) {
		outKind = NodeKind::CombineVec3;
		return true;
	}
	if ( raw == "CombineVec4" ) {
		outKind = NodeKind::CombineVec4;
		return true;
	}
	if ( raw == "Add" ) {
		outKind = NodeKind::Add;
		return true;
	}
	if ( raw == "Sub" ) {
		outKind = NodeKind::Sub;
		return true;
	}
	if ( raw == "Mul" ) {
		outKind = NodeKind::Mul;
		return true;
	}
	if ( raw == "Div" ) {
		outKind = NodeKind::Div;
		return true;
	}
	if ( raw == "Mix" || raw == "Lerp" ) {
		outKind = NodeKind::Mix;
		return true;
	}
	if ( raw == "Clamp" ) {
		outKind = NodeKind::Clamp;
		return true;
	}
	if ( raw == "Saturate" ) {
		outKind = NodeKind::Saturate;
		return true;
	}
	if ( raw == "Smoothstep" ) {
		outKind = NodeKind::Smoothstep;
		return true;
	}
	if ( raw == "Pow" ) {
		outKind = NodeKind::Pow;
		return true;
	}
	if ( raw == "Sqrt" ) {
		outKind = NodeKind::Sqrt;
		return true;
	}
	if ( raw == "Dot" ) {
		outKind = NodeKind::Dot;
		return true;
	}
	if ( raw == "Cross" ) {
		outKind = NodeKind::Cross;
		return true;
	}
	if ( raw == "Normalize" ) {
		outKind = NodeKind::Normalize;
		return true;
	}
	if ( raw == "FresnelSchlick" ) {
		outKind = NodeKind::FresnelSchlick;
		return true;
	}
	if ( raw == "Remap" ) {
		outKind = NodeKind::Remap;
		return true;
	}
	if ( raw == "ValueNoise3D" ) {
		outKind = NodeKind::ValueNoise3D;
		return true;
	}
	if ( raw == "FbmNoise3D" ) {
		outKind = NodeKind::FbmNoise3D;
		return true;
	}
	if ( raw == "VoronoiCells" ) {
		outKind = NodeKind::VoronoiCells;
		return true;
	}
	if ( raw == "NormalMapPerturb" ) {
		outKind = NodeKind::NormalMapPerturb;
		return true;
	}
	if ( raw == "TriplanarBlend" ) {
		outKind = NodeKind::TriplanarBlend;
		return true;
	}
	if ( raw == "DiffuseLambert" ) {
		outKind = NodeKind::DiffuseLambert;
		return true;
	}
	if ( raw == "DiffuseOrenNayar" ) {
		outKind = NodeKind::DiffuseOrenNayar;
		return true;
	}
	if ( raw == "MicrofacetGGX" ) {
		outKind = NodeKind::MicrofacetGGX;
		return true;
	}
	if ( raw == "ClearcoatSlab" ) {
		outKind = NodeKind::ClearcoatSlab;
		return true;
	}
	if ( raw == "ClothSheenCharlie" ) {
		outKind = NodeKind::ClothSheenCharlie;
		return true;
	}
	if ( raw == "SubsurfaceProfile" ) {
		outKind = NodeKind::SubsurfaceProfile;
		return true;
	}
	if ( raw == "DielectricTransmission" ) {
		outKind = NodeKind::DielectricTransmission;
		return true;
	}
	if ( raw == "ThinFilmIridescence" ) {
		outKind = NodeKind::ThinFilmIridescence;
		return true;
	}
	if ( raw == "Emission" ) {
		outKind = NodeKind::Emission;
		return true;
	}
	if ( raw == "SlabOver" ) {
		outKind = NodeKind::SlabOver;
		return true;
	}
	if ( raw == "SlabMix" ) {
		outKind = NodeKind::SlabMix;
		return true;
	}
	if ( raw == "PhysicalCouplingOutput" ) {
		outKind = NodeKind::PhysicalCouplingOutput;
		return true;
	}
	if ( raw == "SubgraphGroup" ) {
		outKind = NodeKind::SubgraphGroup;
		return true;
	}
	if ( raw == "SubgraphInput" ) {
		outKind = NodeKind::SubgraphInput;
		return true;
	}
	if ( raw == "SubgraphOutput" ) {
		outKind = NodeKind::SubgraphOutput;
		return true;
	}
	if ( raw == "OslScript" ) {
		outKind = NodeKind::OslScript;
		outIsOsl = true;
		return true;
	}
	return false;
}

[[nodiscard]] inline bool readOptFloat( const engine::core::ConfigObject& obj, std::string_view key, float& out ) {
	const auto* v = obj.find( key );
	if ( !v ) {
		return true;
	}
	if ( !v->isNumber() ) {
		return false;
	}
	out = static_cast<float>( v->asNumber() );
	return true;
}

[[nodiscard]] inline bool readOptVec( const engine::core::ConfigObject& obj, std::string_view key,
									  float* outArr, size_t expectedLen ) {
	const auto* v = obj.find( key );
	if ( !v ) {
		return true;
	}
	if ( !v->isArray() || v->asArray().size() != expectedLen ) {
		return false;
	}
	for ( size_t i = 0u; i < expectedLen; ++i ) {
		const auto& elem = v->asArray()[i];
		if ( !elem.isNumber() ) {
			return false;
		}
		outArr[i] = static_cast<float>( elem.asNumber() );
	}
	return true;
}

[[nodiscard]] inline GraphResult<MaterialGraph> parseGraphObject( const engine::core::ConfigObject& root,
																  std::string_view pathPrefix, uint32_t depth ) {
	if ( depth > 64u ) {
		return graphErr<MaterialGraph>( GraphErrorCode::MaxSubgraphDepthExceeded, std::string( pathPrefix ),
										"JSON subgraph nesting exceeded parser limit (64)" );
	}
	if ( const auto* ver = root.find( "schema_version" ) ) {
		if ( !ver->isInt() || ver->asInt() != 1 ) {
			return graphErr<MaterialGraph>( GraphErrorCode::ParseError, std::string( pathPrefix ),
											"material graph schema_version must be integer 1" );
		}
	}
	const auto* nameVal = root.find( "name" );
	if ( !nameVal || !nameVal->isString() ) {
		return graphErr<MaterialGraph>( GraphErrorCode::ParseError, std::string( pathPrefix ),
										"material graph requires string field 'name'" );
	}
	const auto* nodesVal = root.find( "nodes" );
	if ( !nodesVal || !nodesVal->isArray() ) {
		return graphErr<MaterialGraph>( GraphErrorCode::ParseError, nameVal->asString(),
										"material graph requires array field 'nodes'" );
	}

	MaterialGraph g{};
	g.name = nameVal->asString();
	const auto& arr = nodesVal->asArray();
	g.nodes.reserve( arr.size() );

	for ( size_t i = 0u; i < arr.size(); ++i ) {
		if ( !arr[i].isObject() ) {
			return graphErr<MaterialGraph>( GraphErrorCode::ParseError, g.name,
											"node[" + std::to_string( i ) + "] must be a JSON object" );
		}
		const auto& nObj = arr[i].asObject();
		const auto* idVal = nObj.find( "id" );
		const auto* kindVal = nObj.find( "kind" );
		if ( !idVal || !idVal->isString() || !kindVal || !kindVal->isString() ) {
			return graphErr<MaterialGraph>( GraphErrorCode::ParseError, g.name,
											"node[" + std::to_string( i ) + "] requires string fields 'id' and 'kind'" );
		}

		MaterialNode node{};
		node.id = idVal->asString();
		const std::string nodePath = pathPrefix.empty() ? ( g.name + "/" + node.id )
														: ( std::string( pathPrefix ) + "/" + node.id );

		bool isOslKind = false;
		if ( !parseNodeKindName( kindVal->asString(), node.kind, isOslKind ) ) {
			return graphErr<MaterialGraph>( GraphErrorCode::ParseError, nodePath,
											"unknown material node kind '" + kindVal->asString() + "'" );
		}
		if ( isOslKind ) {
			node.externalTypeTag = kindVal->asString();
		}
		if ( const auto* extVal = nObj.find( "external_type" ) ) {
			if ( !extVal->isString() ) {
				return graphErr<MaterialGraph>( GraphErrorCode::ParseError, nodePath,
												"field 'external_type' must be a string" );
			}
			node.externalTypeTag = extVal->asString();
		}

		// Default inline values per node kind
		switch ( node.kind ) {
			case NodeKind::Texture2D:
				node.value = { 1.0f, 1.0f, 1.0f, 1.0f };
				node.auxA = { 1.0f, 1.0f, 0.0f, 0.0f }; // uv_scale=(1,1), uv_offset=(0,0)
				node.auxB = { 0.0f, 4.0f, 0.0f, 0.0f }; // uv_rotation=0, sharpness=4
				break;
			case NodeKind::Clamp:
				node.auxA = { 0.0f, 1.0f, 0.0f, 0.0f };
				break;
			case NodeKind::Smoothstep:
				node.auxA = { 0.0f, 1.0f, 0.0f, 0.0f };
				break;
			case NodeKind::Pow:
				node.auxA = { 2.0f, 0.0f, 0.0f, 0.0f };
				break;
			case NodeKind::Remap:
				node.auxA = { 0.0f, 1.0f, 0.0f, 1.0f };
				break;
			case NodeKind::ValueNoise3D:
				node.auxA = { 1.0f, 0.0f, 0.0f, 0.0f };
				break;
			case NodeKind::FbmNoise3D:
				node.auxA = { 1.0f, 2.0f, 0.5f, 0.0f };
				node.octaves = 4u;
				break;
			case NodeKind::VoronoiCells:
				node.auxA = { 1.0f, 0.85f, 0.0f, 0.0f };
				break;
			case NodeKind::NormalMapPerturb:
				node.auxA = { 1.0f, 0.0f, 0.0f, 0.0f };
				break;
			case NodeKind::TriplanarBlend:
				node.auxA = { 4.0f, 0.0f, 0.0f, 0.0f };
				break;
			case NodeKind::DiffuseLambert:
				node.value = { 0.5f, 0.5f, 0.5f, 1.0f };
				break;
			case NodeKind::DiffuseOrenNayar:
				node.value = { 0.5f, 0.5f, 0.5f, 1.0f };
				node.auxB = { 0.5f, 0.0f, 0.0f, 0.0f };
				break;
			case NodeKind::MicrofacetGGX:
				node.value = { 0.5f, 0.5f, 0.5f, 1.0f };
				node.auxB = { 0.35f, 0.0f, 0.0f, 1.5f }; // rough, metallic, aniso, ior
				break;
			case NodeKind::ClearcoatSlab:
				node.value = { 1.0f, 1.0f, 1.0f, 1.0f }; // tint
				node.auxB = { 1.5f, 0.06f, 1.0f, 0.0f }; // ior, rough, weight
				break;
			case NodeKind::ClothSheenCharlie:
				node.value = { 0.85f, 0.85f, 0.85f, 1.0f };
				node.auxB = { 0.45f, 1.0f, 0.0f, 0.0f }; // rough, weight
				break;
			case NodeKind::SubsurfaceProfile:
				node.value = { 0.6f, 0.35f, 0.25f, 1.0f };
				node.auxA = { 0.9f, 0.35f, 0.2f, 0.0f }; // scatter tint
				node.auxB = { 2.0f, 0.35f, 1.0f, 0.0f }; // radiusMm, anisoG, weight
				break;
			case NodeKind::DielectricTransmission:
				node.value = { 0.96f, 0.98f, 0.97f, 1.0f }; // tint
				node.auxA = { 0.5f, 0.2f, 0.2f, 0.0f };     // absorption sigma
				node.auxB = { 1.52f, 0.04f, 0.05f, 0.0f };  // ior, rough, thicknessM
				break;
			case NodeKind::ThinFilmIridescence:
				node.auxA = { 1.0f, 0.0f, 0.0f, 0.0f };       // weight
				node.auxB = { 380.0f, 1.48f, 1.52f, 0.15f };  // thicknessNm, filmIor, subIor, rough
				break;
			case NodeKind::Emission:
				node.value = { 1.0f, 1.0f, 1.0f, 1.0f };
				node.auxB = { 1.0f, 0.0f, 0.0f, 0.0f };
				break;
			case NodeKind::SlabOver:
				node.auxB = { 1.0f, 0.0f, 0.0f, 0.0f }; // coverage
				break;
			case NodeKind::SlabMix:
				node.auxB = { 0.5f, 0.0f, 0.0f, 0.0f }; // factor
				break;
			default:
				break;
		}

		// Parse "inputs" object: { "slot_name": "source_node_id" }
		if ( const auto* inVal = nObj.find( "inputs" ) ) {
			if ( !inVal->isObject() ) {
				return graphErr<MaterialGraph>( GraphErrorCode::ParseError, nodePath,
												"field 'inputs' must be a JSON object" );
			}
			const auto& inObj = inVal->asObject();
			for ( size_t m = 0u; m < inObj.size(); ++m ) {
				const auto& mem = inObj.memberAt( m );
				if ( !mem.value.isString() ) {
					return graphErr<MaterialGraph>( GraphErrorCode::ParseError, nodePath,
													"input '" + mem.key + "' must be a node id string" );
				}
				node.inputs.push_back( NodeInputBinding{ mem.key, mem.value.asString() } );
			}
		}

		// Parse top-level "value" for ScalarParam / Vec2Param / Vec3Param / Vec4Param
		if ( const auto* valField = nObj.find( "value" ) ) {
			if ( node.kind == NodeKind::ScalarParam ) {
				if ( !valField->isNumber() ) {
					return graphErr<MaterialGraph>( GraphErrorCode::ParseError, nodePath,
													"ScalarParam 'value' must be a number" );
				}
				node.value[0] = static_cast<float>( valField->asNumber() );
			} else if ( node.kind == NodeKind::Vec2Param || node.kind == NodeKind::Vec3Param ||
						node.kind == NodeKind::Vec4Param ) {
				const size_t n = ( node.kind == NodeKind::Vec2Param )
									 ? 2u
									 : ( ( node.kind == NodeKind::Vec3Param ) ? 3u : 4u );
				if ( !valField->isArray() || valField->asArray().size() != n ) {
					return graphErr<MaterialGraph>( GraphErrorCode::ParseError, nodePath,
													"VecNParam 'value' array length mismatch" );
				}
				for ( size_t c = 0u; c < n; ++c ) {
					if ( !valField->asArray()[c].isNumber() ) {
						return graphErr<MaterialGraph>( GraphErrorCode::ParseError, nodePath,
														"VecNParam 'value' elements must be numbers" );
					}
					node.value[c] = static_cast<float>( valField->asArray()[c].asNumber() );
				}
			}
		}

		// Parse "params" object for inline scalar/vector configuration
		if ( const auto* paramsVal = nObj.find( "params" ) ) {
			if ( !paramsVal->isObject() ) {
				return graphErr<MaterialGraph>( GraphErrorCode::ParseError, nodePath,
												"field 'params' must be a JSON object" );
			}
			const auto& p = paramsVal->asObject();
			bool ok = true;
			if ( node.kind == NodeKind::Swizzle ) {
				if ( const auto* ch = p.find( "mask" ) ) {
					if ( !ch->isString() ) {
						ok = false;
					} else {
						const std::string& ms = ch->asString();
						if ( ms == "x" || ms == "r" )
							node.swizzleMask = kSwizzleX;
						else if ( ms == "y" || ms == "g" )
							node.swizzleMask = kSwizzleY;
						else if ( ms == "z" || ms == "b" )
							node.swizzleMask = kSwizzleZ;
						else if ( ms == "w" || ms == "a" )
							node.swizzleMask = kSwizzleW;
						else if ( ms == "xy" || ms == "rg" )
							node.swizzleMask = kSwizzleXY;
						else if ( ms == "xyz" || ms == "rgb" )
							node.swizzleMask = kSwizzleXYZ;
						else
							ok = false;
					}
				}
			} else if ( node.kind == NodeKind::Texture2D ) {
				if ( const auto* sl = p.find( "slot" ) ) {
					if ( !sl->isInt() || sl->asInt() < 0 )
						ok = false;
					else
						node.textureSlot = static_cast<uint32_t>( sl->asInt() );
				}
				ok = ok && readOptVec( p, "uv_scale", &node.auxA[0], 2u );
				ok = ok && readOptVec( p, "uv_offset", &node.auxA[2], 2u );
				ok = ok && readOptFloat( p, "uv_rotation", node.auxB[0] );
				ok = ok && readOptFloat( p, "sharpness", node.auxB[1] );
				ok = ok && readOptVec( p, "fallback", &node.value[0], 4u );
				if ( const auto* tp = p.find( "triplanar" ) ) {
					if ( !tp->isBool() )
						ok = false;
					else
						node.triplanar = tp->asBool();
				}
			} else if ( node.kind == NodeKind::Mix ) {
				ok = ok && readOptFloat( p, "factor", node.auxA[0] );
				ok = ok && readOptFloat( p, "t", node.auxA[0] );
				if ( const auto* cl = p.find( "clamp" ) ) {
					if ( !cl->isBool() )
						ok = false;
					else
						node.clampOutput = cl->asBool();
				}
			} else if ( node.kind == NodeKind::Clamp ) {
				ok = ok && readOptFloat( p, "min", node.auxA[0] );
				ok = ok && readOptFloat( p, "max", node.auxA[1] );
			} else if ( node.kind == NodeKind::Smoothstep ) {
				ok = ok && readOptFloat( p, "edge0", node.auxA[0] );
				ok = ok && readOptFloat( p, "edge1", node.auxA[1] );
			} else if ( node.kind == NodeKind::Pow ) {
				ok = ok && readOptFloat( p, "exp", node.auxA[0] );
			} else if ( node.kind == NodeKind::Remap ) {
				ok = ok && readOptFloat( p, "in_min", node.auxA[0] );
				ok = ok && readOptFloat( p, "in_max", node.auxA[1] );
				ok = ok && readOptFloat( p, "out_min", node.auxA[2] );
				ok = ok && readOptFloat( p, "out_max", node.auxA[3] );
				if ( const auto* cl = p.find( "clamp" ) ) {
					if ( !cl->isBool() )
						ok = false;
					else
						node.clampOutput = cl->asBool();
				}
			} else if ( node.kind == NodeKind::ValueNoise3D ) {
				ok = ok && readOptFloat( p, "frequency", node.auxA[0] );
			} else if ( node.kind == NodeKind::FbmNoise3D ) {
				ok = ok && readOptFloat( p, "frequency", node.auxA[0] );
				ok = ok && readOptFloat( p, "lacunarity", node.auxA[1] );
				ok = ok && readOptFloat( p, "gain", node.auxA[2] );
				if ( const auto* oc = p.find( "octaves" ) ) {
					if ( !oc->isInt() || oc->asInt() < 1 || oc->asInt() > 16 )
						ok = false;
					else
						node.octaves = static_cast<uint32_t>( oc->asInt() );
				}
			} else if ( node.kind == NodeKind::VoronoiCells ) {
				ok = ok && readOptFloat( p, "frequency", node.auxA[0] );
				ok = ok && readOptFloat( p, "jitter", node.auxA[1] );
			} else if ( node.kind == NodeKind::NormalMapPerturb ) {
				ok = ok && readOptFloat( p, "strength", node.auxA[0] );
				if ( const auto* du = p.find( "decode_unorm01" ) ) {
					if ( !du->isBool() )
						ok = false;
					else
						node.decodeNormalUnorm01 = du->asBool();
				}
			} else if ( node.kind == NodeKind::TriplanarBlend ) {
				ok = ok && readOptFloat( p, "sharpness", node.auxA[0] );
			} else if ( node.kind == NodeKind::DiffuseLambert ) {
				ok = ok && readOptVec( p, "albedo", &node.value[0], 3u );
			} else if ( node.kind == NodeKind::DiffuseOrenNayar ) {
				ok = ok && readOptVec( p, "albedo", &node.value[0], 3u );
				ok = ok && readOptFloat( p, "roughness", node.auxB[0] );
			} else if ( node.kind == NodeKind::MicrofacetGGX ) {
				ok = ok && readOptVec( p, "base_color", &node.value[0], 3u );
				ok = ok && readOptVec( p, "albedo", &node.value[0], 3u );
				ok = ok && readOptFloat( p, "roughness", node.auxB[0] );
				ok = ok && readOptFloat( p, "metallic", node.auxB[1] );
				ok = ok && readOptFloat( p, "anisotropy", node.auxB[2] );
				ok = ok && readOptFloat( p, "ior", node.auxB[3] );
			} else if ( node.kind == NodeKind::ClearcoatSlab ) {
				ok = ok && readOptVec( p, "tint", &node.value[0], 3u );
				ok = ok && readOptFloat( p, "ior", node.auxB[0] );
				ok = ok && readOptFloat( p, "roughness", node.auxB[1] );
				ok = ok && readOptFloat( p, "weight", node.auxB[2] );
			} else if ( node.kind == NodeKind::ClothSheenCharlie ) {
				ok = ok && readOptVec( p, "sheen_color", &node.value[0], 3u );
				ok = ok && readOptVec( p, "color", &node.value[0], 3u );
				ok = ok && readOptFloat( p, "roughness", node.auxB[0] );
				ok = ok && readOptFloat( p, "weight", node.auxB[1] );
			} else if ( node.kind == NodeKind::SubsurfaceProfile ) {
				ok = ok && readOptVec( p, "albedo", &node.value[0], 3u );
				ok = ok && readOptVec( p, "scatter_tint", &node.auxA[0], 3u );
				ok = ok && readOptFloat( p, "scatter_radius_mm", node.auxB[0] );
				ok = ok && readOptFloat( p, "anisotropy_g", node.auxB[1] );
				ok = ok && readOptFloat( p, "weight", node.auxB[2] );
			} else if ( node.kind == NodeKind::DielectricTransmission ) {
				ok = ok && readOptVec( p, "tint", &node.value[0], 3u );
				ok = ok && readOptVec( p, "absorption_sigma", &node.auxA[0], 3u );
				ok = ok && readOptFloat( p, "ior", node.auxB[0] );
				ok = ok && readOptFloat( p, "roughness", node.auxB[1] );
				ok = ok && readOptFloat( p, "thickness_m", node.auxB[2] );
			} else if ( node.kind == NodeKind::ThinFilmIridescence ) {
				ok = ok && readOptFloat( p, "weight", node.auxA[0] );
				ok = ok && readOptFloat( p, "thickness_nm", node.auxB[0] );
				ok = ok && readOptFloat( p, "film_ior", node.auxB[1] );
				ok = ok && readOptFloat( p, "substrate_ior", node.auxB[2] );
				ok = ok && readOptFloat( p, "roughness", node.auxB[3] );
			} else if ( node.kind == NodeKind::Emission ) {
				ok = ok && readOptVec( p, "color", &node.value[0], 3u );
				ok = ok && readOptFloat( p, "intensity", node.auxB[0] );
			} else if ( node.kind == NodeKind::SlabOver ) {
				ok = ok && readOptFloat( p, "coverage", node.auxB[0] );
				ok = ok && readOptFloat( p, "weight", node.auxB[0] );
			} else if ( node.kind == NodeKind::SlabMix ) {
				ok = ok && readOptFloat( p, "factor", node.auxB[0] );
				ok = ok && readOptFloat( p, "t", node.auxB[0] );
			} else if ( node.kind == NodeKind::PhysicalCouplingOutput ) {
				ok = ok && readOptFloat( p, "thermal_emissivity", node.coupling.thermalEmissivity );
				ok = ok && readOptFloat( p, "thermal_conductivity", node.coupling.thermalConductivity );
				ok = ok && readOptFloat( p, "acoustic_absorption", node.coupling.acousticAbsorption );
				ok = ok && readOptFloat( p, "acoustic_scattering", node.coupling.acousticScattering );
				ok = ok && readOptFloat( p, "friction", node.coupling.friction );
				ok = ok && readOptFloat( p, "restitution", node.coupling.restitution );
			} else if ( node.kind == NodeKind::SubgraphInput ) {
				if ( const auto* nm = p.find( "name" ) ) {
					if ( !nm->isString() )
						ok = false;
					else
						node.subgraphInputName = nm->asString();
				}
			} else if ( node.kind == NodeKind::Add || node.kind == NodeKind::Sub || node.kind == NodeKind::Mul ||
						node.kind == NodeKind::Div ) {
				ok = ok && readOptFloat( p, "a", node.auxA[0] );
				ok = ok && readOptFloat( p, "b", node.auxA[1] );
			}
			if ( !ok ) {
				return graphErr<MaterialGraph>( GraphErrorCode::ParseError, nodePath,
												"invalid parameter type or array length in 'params'" );
			}
		}

		// Parse nested subgraph object if SubgraphGroup
		if ( node.kind == NodeKind::SubgraphGroup ) {
			const auto* sgVal = nObj.find( "subgraph" );
			if ( !sgVal || !sgVal->isObject() ) {
				return graphErr<MaterialGraph>( GraphErrorCode::ParseError, nodePath,
												"SubgraphGroup requires object field 'subgraph'" );
			}
			auto subRes = parseGraphObject( sgVal->asObject(), nodePath, depth + 1u );
			if ( !subRes ) {
				return subRes;
			}
			node.subgraph = std::make_shared<MaterialGraph>( std::move( subRes ).value() );
		}

		g.nodes.push_back( std::move( node ) );
	}

	return graphOk<MaterialGraph>( std::move( g ) );
}

} // namespace detail

// Parses a strict RFC 8259 JSON MaterialGraph document into MaterialGraph IR.
[[nodiscard]] inline GraphResult<MaterialGraph> parseMaterialGraphJson( std::string_view jsonText,
																		std::string_view sourceLabel = "<json>" ) {
	auto parsed = engine::core::parseConfigJson( jsonText, sourceLabel );
	if ( !parsed ) {
		return graphErr<MaterialGraph>( GraphErrorCode::ParseError, std::string( sourceLabel ),
										parsed.error().format() );
	}
	if ( !parsed.value().isObject() ) {
		return graphErr<MaterialGraph>( GraphErrorCode::ParseError, std::string( sourceLabel ),
										"MaterialGraph JSON root must be an object" );
	}
	return detail::parseGraphObject( parsed.value().asObject(), {}, 0u );
}

// ============================================================================
// 5. Fluent C++20 Authoring Builder (`MaterialGraphBuilder`)
// ============================================================================

struct NodeRef {
	std::string id{};
	[[nodiscard]] bool valid() const noexcept { return !id.empty(); }
};

class MaterialGraphBuilder {
	MaterialGraph graph_{};

	NodeRef pushNode( MaterialNode node ) {
		NodeRef ref{ node.id };
		graph_.nodes.push_back( std::move( node ) );
		return ref;
	}

	static void bindIfValid( MaterialNode& node, std::string slot, const NodeRef& src ) {
		if ( src.valid() ) {
			node.inputs.push_back( NodeInputBinding{ std::move( slot ), src.id } );
		}
	}

public:
	explicit MaterialGraphBuilder( std::string graphName ) { graph_.name = std::move( graphName ); }

	[[nodiscard]] MaterialGraph build() const { return graph_; }
	[[nodiscard]] MaterialGraph take() noexcept { return std::move( graph_ ); }
	[[nodiscard]] std::shared_ptr<MaterialGraph> buildShared() const {
		return std::make_shared<MaterialGraph>( graph_ );
	}

	// ---- Inputs & Attributes ----
	NodeRef worldPos( std::string id ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::WorldPos;
		return pushNode( std::move( n ) );
	}
	NodeRef worldNormal( std::string id ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::WorldNormal;
		return pushNode( std::move( n ) );
	}
	NodeRef viewDir( std::string id ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::ViewDir;
		return pushNode( std::move( n ) );
	}
	NodeRef uv0( std::string id ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Uv0;
		return pushNode( std::move( n ) );
	}
	NodeRef uv1( std::string id ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Uv1;
		return pushNode( std::move( n ) );
	}
	NodeRef vertexColor( std::string id ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::VertexColor;
		return pushNode( std::move( n ) );
	}
	NodeRef timeSec( std::string id ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::TimeSec;
		return pushNode( std::move( n ) );
	}
	NodeRef instanceParams( std::string id ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::InstanceParams;
		return pushNode( std::move( n ) );
	}
	NodeRef scalarParam( std::string id, float v ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::ScalarParam;
		n.value = { v, 0.0f, 0.0f, 0.0f };
		return pushNode( std::move( n ) );
	}
	NodeRef vec2Param( std::string id, float x, float y ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Vec2Param;
		n.value = { x, y, 0.0f, 0.0f };
		return pushNode( std::move( n ) );
	}
	NodeRef vec3Param( std::string id, float x, float y, float z ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Vec3Param;
		n.value = { x, y, z, 0.0f };
		return pushNode( std::move( n ) );
	}
	NodeRef vec4Param( std::string id, float x, float y, float z, float w ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Vec4Param;
		n.value = { x, y, z, w };
		return pushNode( std::move( n ) );
	}
	NodeRef texture2D( std::string id, uint32_t slot, NodeRef uv = {}, float scaleU = 1.0f, float scaleV = 1.0f,
					   float offsetU = 0.0f, float offsetV = 0.0f, float rotationRad = 0.0f,
					   bool triplanar = false, float triplanarSharpness = 4.0f, NodeRef pos = {},
					   NodeRef normal = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Texture2D;
		n.textureSlot = slot;
		n.triplanar = triplanar;
		n.value = { 1.0f, 1.0f, 1.0f, 1.0f };
		n.auxA = { scaleU, scaleV, offsetU, offsetV };
		n.auxB = { rotationRad, triplanarSharpness, 0.0f, 0.0f };
		bindIfValid( n, "uv", uv );
		bindIfValid( n, "pos", pos );
		bindIfValid( n, "normal", normal );
		return pushNode( std::move( n ) );
	}
	NodeRef swizzle( std::string id, NodeRef x, SwizzleMask mask ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Swizzle;
		n.swizzleMask = static_cast<uint32_t>( mask );
		bindIfValid( n, "x", x );
		return pushNode( std::move( n ) );
	}
	NodeRef combineVec3( std::string id, NodeRef x, NodeRef y, NodeRef z, float dx = 0.0f, float dy = 0.0f,
						 float dz = 0.0f ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::CombineVec3;
		n.value = { dx, dy, dz, 0.0f };
		bindIfValid( n, "x", x );
		bindIfValid( n, "y", y );
		bindIfValid( n, "z", z );
		return pushNode( std::move( n ) );
	}
	NodeRef combineVec4( std::string id, NodeRef x, NodeRef y, NodeRef z, NodeRef w, float dx = 0.0f,
						 float dy = 0.0f, float dz = 0.0f, float dw = 1.0f ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::CombineVec4;
		n.value = { dx, dy, dz, dw };
		bindIfValid( n, "x", x );
		bindIfValid( n, "y", y );
		bindIfValid( n, "z", z );
		bindIfValid( n, "w", w );
		return pushNode( std::move( n ) );
	}

	// ---- Procedural & Math ----
	NodeRef add( std::string id, NodeRef a, NodeRef b ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Add;
		bindIfValid( n, "a", a );
		bindIfValid( n, "b", b );
		return pushNode( std::move( n ) );
	}
	NodeRef sub( std::string id, NodeRef a, NodeRef b ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Sub;
		bindIfValid( n, "a", a );
		bindIfValid( n, "b", b );
		return pushNode( std::move( n ) );
	}
	NodeRef mul( std::string id, NodeRef a, NodeRef b ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Mul;
		bindIfValid( n, "a", a );
		bindIfValid( n, "b", b );
		return pushNode( std::move( n ) );
	}
	NodeRef div( std::string id, NodeRef a, NodeRef b ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Div;
		bindIfValid( n, "a", a );
		bindIfValid( n, "b", b );
		return pushNode( std::move( n ) );
	}
	NodeRef mix( std::string id, NodeRef a, NodeRef b, NodeRef factor, float defaultFactor = 0.5f,
				 bool clampFactor = true ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Mix;
		n.auxA[0] = defaultFactor;
		n.clampOutput = clampFactor;
		bindIfValid( n, "a", a );
		bindIfValid( n, "b", b );
		bindIfValid( n, "factor", factor );
		return pushNode( std::move( n ) );
	}
	NodeRef clamp( std::string id, NodeRef x, float lo, float hi, NodeRef loRef = {}, NodeRef hiRef = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Clamp;
		n.auxA = { lo, hi, 0.0f, 0.0f };
		bindIfValid( n, "x", x );
		bindIfValid( n, "min", loRef );
		bindIfValid( n, "max", hiRef );
		return pushNode( std::move( n ) );
	}
	NodeRef saturate( std::string id, NodeRef x ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Saturate;
		bindIfValid( n, "x", x );
		return pushNode( std::move( n ) );
	}
	NodeRef smoothstep( std::string id, NodeRef x, float edge0, float edge1, NodeRef e0Ref = {},
						NodeRef e1Ref = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Smoothstep;
		n.auxA = { edge0, edge1, 0.0f, 0.0f };
		bindIfValid( n, "x", x );
		bindIfValid( n, "edge0", e0Ref );
		bindIfValid( n, "edge1", e1Ref );
		return pushNode( std::move( n ) );
	}
	NodeRef pow( std::string id, NodeRef base, float expVal = 2.0f, NodeRef expRef = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Pow;
		n.auxA[0] = expVal;
		bindIfValid( n, "base", base );
		bindIfValid( n, "exp", expRef );
		return pushNode( std::move( n ) );
	}
	NodeRef sqrt( std::string id, NodeRef x ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Sqrt;
		bindIfValid( n, "x", x );
		return pushNode( std::move( n ) );
	}
	NodeRef dot( std::string id, NodeRef a, NodeRef b ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Dot;
		bindIfValid( n, "a", a );
		bindIfValid( n, "b", b );
		return pushNode( std::move( n ) );
	}
	NodeRef cross( std::string id, NodeRef a, NodeRef b ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Cross;
		bindIfValid( n, "a", a );
		bindIfValid( n, "b", b );
		return pushNode( std::move( n ) );
	}
	NodeRef normalize( std::string id, NodeRef x ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Normalize;
		bindIfValid( n, "x", x );
		return pushNode( std::move( n ) );
	}
	NodeRef fresnelSchlick( std::string id, NodeRef cosTheta, NodeRef f0 ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::FresnelSchlick;
		bindIfValid( n, "cos_theta", cosTheta );
		bindIfValid( n, "f0", f0 );
		return pushNode( std::move( n ) );
	}
	NodeRef remap( std::string id, NodeRef x, float inMin, float inMax, float outMin, float outMax,
				   bool clampOut = true ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Remap;
		n.auxA = { inMin, inMax, outMin, outMax };
		n.clampOutput = clampOut;
		bindIfValid( n, "x", x );
		return pushNode( std::move( n ) );
	}
	NodeRef valueNoise3D( std::string id, NodeRef pos = {}, float frequency = 1.0f, NodeRef freqRef = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::ValueNoise3D;
		n.auxA[0] = frequency;
		bindIfValid( n, "pos", pos );
		bindIfValid( n, "frequency", freqRef );
		return pushNode( std::move( n ) );
	}
	NodeRef fbmNoise3D( std::string id, NodeRef pos = {}, float frequency = 1.0f, uint32_t octaves = 4u,
						float lacunarity = 2.0f, float gain = 0.5f, NodeRef freqRef = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::FbmNoise3D;
		n.octaves = octaves;
		n.auxA = { frequency, lacunarity, gain, 0.0f };
		bindIfValid( n, "pos", pos );
		bindIfValid( n, "frequency", freqRef );
		return pushNode( std::move( n ) );
	}
	NodeRef voronoiCells( std::string id, NodeRef pos = {}, float frequency = 1.0f, float jitter = 0.85f,
						  NodeRef freqRef = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::VoronoiCells;
		n.auxA = { frequency, jitter, 0.0f, 0.0f };
		bindIfValid( n, "pos", pos );
		bindIfValid( n, "frequency", freqRef );
		return pushNode( std::move( n ) );
	}
	NodeRef normalMapPerturb( std::string id, NodeRef tangentNormal, float strength = 1.0f,
							  NodeRef strengthRef = {}, NodeRef baseNormal = {}, bool decodeUnorm01 = false ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::NormalMapPerturb;
		n.auxA[0] = strength;
		n.decodeNormalUnorm01 = decodeUnorm01;
		bindIfValid( n, "tangent_normal", tangentNormal );
		bindIfValid( n, "strength", strengthRef );
		bindIfValid( n, "base_normal", baseNormal );
		return pushNode( std::move( n ) );
	}
	NodeRef triplanarBlend( std::string id, NodeRef xSample, NodeRef ySample, NodeRef zSample,
							NodeRef normal = {}, float sharpness = 4.0f, NodeRef sharpRef = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::TriplanarBlend;
		n.auxA[0] = sharpness;
		bindIfValid( n, "x", xSample );
		bindIfValid( n, "y", ySample );
		bindIfValid( n, "z", zSample );
		bindIfValid( n, "normal", normal );
		bindIfValid( n, "sharpness", sharpRef );
		return pushNode( std::move( n ) );
	}

	// ---- Physical Substrate BSDF Slabs ----
	NodeRef diffuseLambert( std::string id, NodeRef albedoRef = {},
							std::array<float, 3> defaultAlbedo = { 0.5f, 0.5f, 0.5f }, NodeRef normal = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::DiffuseLambert;
		n.value = { defaultAlbedo[0], defaultAlbedo[1], defaultAlbedo[2], 1.0f };
		bindIfValid( n, "albedo", albedoRef );
		bindIfValid( n, "normal", normal );
		return pushNode( std::move( n ) );
	}
	NodeRef diffuseOrenNayar( std::string id, NodeRef albedoRef = {}, NodeRef roughRef = {},
							  std::array<float, 3> defaultAlbedo = { 0.5f, 0.5f, 0.5f }, float defaultRough = 0.5f,
							  NodeRef normal = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::DiffuseOrenNayar;
		n.value = { defaultAlbedo[0], defaultAlbedo[1], defaultAlbedo[2], 1.0f };
		n.auxB[0] = defaultRough;
		bindIfValid( n, "albedo", albedoRef );
		bindIfValid( n, "roughness", roughRef );
		bindIfValid( n, "normal", normal );
		return pushNode( std::move( n ) );
	}
	NodeRef microfacetGGX( std::string id, NodeRef baseColorRef = {}, NodeRef roughRef = {},
						   NodeRef metallicRef = {}, NodeRef anisoRef = {}, NodeRef iorRef = {},
						   std::array<float, 3> defaultColor = { 0.5f, 0.5f, 0.5f }, float defaultRough = 0.35f,
						   float defaultMetallic = 0.0f, float defaultAniso = 0.0f, float defaultIor = 1.5f,
						   NodeRef normal = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::MicrofacetGGX;
		n.value = { defaultColor[0], defaultColor[1], defaultColor[2], 1.0f };
		n.auxB = { defaultRough, defaultMetallic, defaultAniso, defaultIor };
		bindIfValid( n, "base_color", baseColorRef );
		bindIfValid( n, "roughness", roughRef );
		bindIfValid( n, "metallic", metallicRef );
		bindIfValid( n, "anisotropy", anisoRef );
		bindIfValid( n, "ior", iorRef );
		bindIfValid( n, "normal", normal );
		return pushNode( std::move( n ) );
	}
	NodeRef clearcoatSlab( std::string id, float ior = 1.5f, float roughness = 0.06f, float weight = 1.0f,
						   std::array<float, 3> tint = { 1.0f, 1.0f, 1.0f }, NodeRef iorRef = {},
						   NodeRef roughRef = {}, NodeRef weightRef = {}, NodeRef tintRef = {},
						   NodeRef normal = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::ClearcoatSlab;
		n.value = { tint[0], tint[1], tint[2], 1.0f };
		n.auxB = { ior, roughness, weight, 0.0f };
		bindIfValid( n, "ior", iorRef );
		bindIfValid( n, "roughness", roughRef );
		bindIfValid( n, "weight", weightRef );
		bindIfValid( n, "tint", tintRef );
		bindIfValid( n, "normal", normal );
		return pushNode( std::move( n ) );
	}
	NodeRef clothSheenCharlie( std::string id, std::array<float, 3> sheenColor = { 0.85f, 0.85f, 0.85f },
							   float roughness = 0.45f, float weight = 1.0f, NodeRef colorRef = {},
							   NodeRef roughRef = {}, NodeRef weightRef = {}, NodeRef normal = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::ClothSheenCharlie;
		n.value = { sheenColor[0], sheenColor[1], sheenColor[2], 1.0f };
		n.auxB = { roughness, weight, 0.0f, 0.0f };
		bindIfValid( n, "sheen_color", colorRef );
		bindIfValid( n, "roughness", roughRef );
		bindIfValid( n, "weight", weightRef );
		bindIfValid( n, "normal", normal );
		return pushNode( std::move( n ) );
	}
	NodeRef subsurfaceProfile( std::string id, std::array<float, 3> albedo = { 0.6f, 0.35f, 0.25f },
							   std::array<float, 3> scatterTint = { 0.9f, 0.35f, 0.2f },
							   float scatterRadiusMm = 2.0f, float anisotropyG = 0.35f, float weight = 1.0f,
							   NodeRef albedoRef = {}, NodeRef tintRef = {}, NodeRef radiusRef = {},
							   NodeRef normal = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::SubsurfaceProfile;
		n.value = { albedo[0], albedo[1], albedo[2], 1.0f };
		n.auxA = { scatterTint[0], scatterTint[1], scatterTint[2], 0.0f };
		n.auxB = { scatterRadiusMm, anisotropyG, weight, 0.0f };
		bindIfValid( n, "albedo", albedoRef );
		bindIfValid( n, "scatter_tint", tintRef );
		bindIfValid( n, "scatter_radius_mm", radiusRef );
		bindIfValid( n, "normal", normal );
		return pushNode( std::move( n ) );
	}
	NodeRef dielectricTransmission( std::string id, float ior = 1.52f, float roughness = 0.04f,
									std::array<float, 3> tint = { 0.95f, 0.98f, 0.96f },
									std::array<float, 3> absorptionSigma = { 1.0f, 0.3f, 0.5f },
									float thicknessM = 0.05f, NodeRef iorRef = {}, NodeRef roughRef = {},
									NodeRef tintRef = {}, NodeRef sigmaRef = {}, NodeRef thicknessRef = {},
									NodeRef normal = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::DielectricTransmission;
		n.value = { tint[0], tint[1], tint[2], 1.0f };
		n.auxA = { absorptionSigma[0], absorptionSigma[1], absorptionSigma[2], 0.0f };
		n.auxB = { ior, roughness, thicknessM, 0.0f };
		bindIfValid( n, "ior", iorRef );
		bindIfValid( n, "roughness", roughRef );
		bindIfValid( n, "tint", tintRef );
		bindIfValid( n, "absorption_sigma", sigmaRef );
		bindIfValid( n, "thickness_m", thicknessRef );
		bindIfValid( n, "normal", normal );
		return pushNode( std::move( n ) );
	}
	NodeRef thinFilmIridescence( std::string id, float thicknessNm = 380.0f, float filmIor = 1.48f,
								 float substrateIor = 1.52f, float roughness = 0.15f, float weight = 1.0f,
								 NodeRef thickRef = {}, NodeRef filmIorRef = {}, NodeRef subIorRef = {},
								 NodeRef roughRef = {}, NodeRef weightRef = {}, NodeRef normal = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::ThinFilmIridescence;
		n.auxA[0] = weight;
		n.auxB = { thicknessNm, filmIor, substrateIor, roughness };
		bindIfValid( n, "thickness_nm", thickRef );
		bindIfValid( n, "film_ior", filmIorRef );
		bindIfValid( n, "substrate_ior", subIorRef );
		bindIfValid( n, "roughness", roughRef );
		bindIfValid( n, "weight", weightRef );
		bindIfValid( n, "normal", normal );
		return pushNode( std::move( n ) );
	}
	NodeRef emission( std::string id, std::array<float, 3> color = { 1.0f, 1.0f, 1.0f }, float intensity = 1.0f,
					  NodeRef colorRef = {}, NodeRef intensityRef = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::Emission;
		n.value = { color[0], color[1], color[2], 1.0f };
		n.auxB[0] = intensity;
		bindIfValid( n, "color", colorRef );
		bindIfValid( n, "intensity", intensityRef );
		return pushNode( std::move( n ) );
	}

	// ---- Compositional Operators & Output ----
	NodeRef slabOver( std::string id, NodeRef top, NodeRef bottom, NodeRef coverageRef = {},
					  float defaultCoverage = 1.0f ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::SlabOver;
		n.auxB[0] = defaultCoverage;
		bindIfValid( n, "top", top );
		bindIfValid( n, "bottom", bottom );
		bindIfValid( n, "coverage", coverageRef );
		return pushNode( std::move( n ) );
	}
	NodeRef slabMix( std::string id, NodeRef slabA, NodeRef slabB, NodeRef factorRef = {},
					 float defaultFactor = 0.5f ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::SlabMix;
		n.auxB[0] = defaultFactor;
		bindIfValid( n, "a", slabA );
		bindIfValid( n, "b", slabB );
		bindIfValid( n, "factor", factorRef );
		return pushNode( std::move( n ) );
	}
	NodeRef physicalCouplingOutput( std::string id, NodeRef bsdf, PhysicalCouplingProperties coupling = {},
									NodeRef normalOverride = {}, NodeRef emissionOverride = {},
									NodeRef opacityOverride = {}, NodeRef frictionRef = {},
									NodeRef thermalEmissivityRef = {}, NodeRef thermalConductivityRef = {},
									NodeRef acousticAbsorptionRef = {}, NodeRef acousticScatteringRef = {},
									NodeRef restitutionRef = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::PhysicalCouplingOutput;
		n.coupling = coupling;
		bindIfValid( n, "bsdf", bsdf );
		bindIfValid( n, "normal", normalOverride );
		bindIfValid( n, "emission", emissionOverride );
		bindIfValid( n, "opacity", opacityOverride );
		bindIfValid( n, "friction", frictionRef );
		bindIfValid( n, "thermal_emissivity", thermalEmissivityRef );
		bindIfValid( n, "thermal_conductivity", thermalConductivityRef );
		bindIfValid( n, "acoustic_absorption", acousticAbsorptionRef );
		bindIfValid( n, "acoustic_scattering", acousticScatteringRef );
		bindIfValid( n, "restitution", restitutionRef );
		return pushNode( std::move( n ) );
	}

	// ---- Subgraphs & Negative-Control OSL Node ----
	NodeRef subgraphGroup( std::string id, std::shared_ptr<MaterialGraph> sub,
						   std::vector<NodeInputBinding> inputs = {} ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::SubgraphGroup;
		n.subgraph = std::move( sub );
		n.inputs = std::move( inputs );
		return pushNode( std::move( n ) );
	}
	NodeRef subgraphInput( std::string id, std::string inputName ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::SubgraphInput;
		n.subgraphInputName = std::move( inputName );
		return pushNode( std::move( n ) );
	}
	NodeRef subgraphOutput( std::string id, NodeRef src ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::SubgraphOutput;
		bindIfValid( n, "in", src );
		return pushNode( std::move( n ) );
	}
	NodeRef oslScript( std::string id, std::string externalTag = "ShaderNodeScript" ) {
		MaterialNode n{};
		n.id = std::move( id );
		n.kind = NodeKind::OslScript;
		n.externalTypeTag = std::move( externalTag );
		return pushNode( std::move( n ) );
	}
	NodeRef rawNode( MaterialNode node ) { return pushNode( std::move( node ) ); }
};

// ============================================================================
// 6. Validation, Subgraph Flattening, OSL Audit, Kahn Topo Sort & Type Checker
// ============================================================================

namespace detail {

struct FlattenedNode {
	MaterialNode node{};
	std::string diagnosticPath{};
	PinType outputType = PinType::Float;
	bool reachable = false;
	std::vector<std::pair<std::string, uint32_t>> resolvedInputs{}; // slot -> node index
};

struct ValidatedGraph {
	std::string graphName{};
	std::string sanitizedName{};
	std::vector<FlattenedNode> nodes{};
	std::vector<uint32_t> topoOrder{};
	uint32_t outputNodeIdx = UINT32_MAX;
	uint32_t liveNodeCount = 0u;
	uint32_t textureSlotCount = 0u;
	std::vector<uint32_t> requiredTextureSlots{};
	bool usesTextures = false;
	float minLobeRoughness = 1.0f;
	float maxBaseRoughness = 0.35f;
	float maxAbsAnisotropy = 0.0f;
	float dominantSignedAnisotropy = 0.0f;
};

[[nodiscard]] inline uint32_t findResolvedInput( const FlattenedNode& fn, std::string_view slot ) noexcept {
	for ( const auto& [s, idx] : fn.resolvedInputs ) {
		if ( s == slot ) {
			return idx;
		}
	}
	return UINT32_MAX;
}

[[nodiscard]] inline uint32_t findResolvedInputAlias( const FlattenedNode& fn, std::string_view a,
													  std::string_view b ) noexcept {
	const uint32_t r = findResolvedInput( fn, a );
	return r != UINT32_MAX ? r : findResolvedInput( fn, b );
}

[[nodiscard]] inline bool allFloatsFinite( const MaterialNode& n ) noexcept {
	for ( float v : n.value ) {
		if ( !std::isfinite( v ) )
			return false;
	}
	for ( float v : n.auxA ) {
		if ( !std::isfinite( v ) )
			return false;
	}
	for ( float v : n.auxB ) {
		if ( !std::isfinite( v ) )
			return false;
	}
	return std::isfinite( n.coupling.thermalEmissivity ) && std::isfinite( n.coupling.thermalConductivity ) &&
		   std::isfinite( n.coupling.acousticAbsorption ) && std::isfinite( n.coupling.acousticScattering ) &&
		   std::isfinite( n.coupling.friction ) && std::isfinite( n.coupling.restitution );
}

[[nodiscard]] inline GraphResult<std::string>
flattenGraphRecursive( const MaterialGraph& graph, const MaterialGraphCompilerConfig& cfg,
					   const std::string& idPrefix, const std::string& diagPrefix, uint32_t depth,
					   const std::vector<std::pair<std::string, std::string>>& parentBindings,
					   std::unordered_set<const MaterialGraph*>& activeStack, uint32_t& subgroupCounter,
					   std::vector<FlattenedNode>& outNodes ) {
	if ( depth > cfg.maxSubgraphDepth ) {
		return graphErr<std::string>( GraphErrorCode::MaxSubgraphDepthExceeded, diagPrefix,
									  "Subgraph nesting exceeded configured max_subgraph_depth (" +
										  std::to_string( cfg.maxSubgraphDepth ) + ")" );
	}
	if ( !activeStack.insert( &graph ).second ) {
		return graphErr<std::string>( GraphErrorCode::CycleDetected, diagPrefix,
									  "Recursive SubgraphGroup cycle detected" );
	}
	struct StackPop {
		std::unordered_set<const MaterialGraph*>& set;
		const MaterialGraph* ptr;
		~StackPop() { set.erase( ptr ); }
	} stackGuard{ activeStack, &graph };

	if ( cfg.strictIdentifierSanitization && !isSafeShaderIdentifier( graph.name ) ) {
		return graphErr<std::string>( GraphErrorCode::UnsafeIdentifierInjection,
									  diagPrefix.empty() ? graph.name : diagPrefix,
									  "Unsafe or forbidden shader graph identifier '" + graph.name + "'" );
	}

	// Pass 1A: Duplicate ID check, OSL rejection, identifier sanitization, finite check, SubgraphInput/Output & local node rewrites.
	std::unordered_set<std::string> localIds{};
	std::vector<std::pair<std::string, std::string>> localRewrite{}; // localId -> flattened target node ID
	std::string subgraphOutputSource{};

	for ( size_t i = 0u; i < graph.nodes.size(); ++i ) {
		const MaterialNode& n = graph.nodes[i];
		const std::string nodeDiag = diagPrefix.empty() ? n.id : ( diagPrefix + "/" + n.id );

		if ( cfg.strictIdentifierSanitization && !isSafeShaderIdentifier( n.id ) ) {
			return graphErr<std::string>( GraphErrorCode::UnsafeIdentifierInjection, nodeDiag,
										  "Unsafe or forbidden node identifier '" + n.id + "'" );
		}
		if ( !localIds.insert( n.id ).second ) {
			return graphErr<std::string>( GraphErrorCode::DuplicateNodeId, nodeDiag,
										  "Duplicate node id '" + n.id + "' in graph '" + graph.name + "'" );
		}
		if ( !allFloatsFinite( n ) ) {
			return graphErr<std::string>( GraphErrorCode::NonFiniteParameter, nodeDiag,
										  "Non-finite (NaN/Inf) parameter detected on node '" + n.id + "'" );
		}

		// STRICT RECURSIVE OSL SCRIPT-NODE REJECTION (Blender + Maya + .osl/.oso)
		const bool isOsl =
			( n.kind == NodeKind::OslScript ) ||
			isForbiddenOslTag( n.externalTypeTag, cfg.rejectOslNodes, cfg.rejectMayaOslNodes );
		if ( isOsl && ( cfg.rejectOslNodes || cfg.rejectMayaOslNodes ) ) {
			return graphErr<std::string>(
				GraphErrorCode::ForbiddenOslNode, nodeDiag,
				"Forbidden OSL script node rejected inside material graph (native Metal 3.1 nodes only)" );
		}

		if ( n.kind == NodeKind::SubgraphInput ) {
			const std::string key = n.subgraphInputName.empty() ? n.id : n.subgraphInputName;
			std::string boundParent{};
			for ( const auto& [slot, target] : parentBindings ) {
				if ( slot == key ) {
					boundParent = target;
					break;
				}
			}
			if ( boundParent.empty() ) {
				return graphErr<std::string>( GraphErrorCode::UnknownNodeReference, nodeDiag,
											  "Unbound SubgraphInput '" + key + "'" );
			}
			localRewrite.emplace_back( n.id, boundParent );
			continue;
		}

		if ( n.kind == NodeKind::SubgraphOutput ) {
			const std::string* src = n.findInputAlias( "in", "x" );
			if ( !src ) {
				return graphErr<std::string>( GraphErrorCode::UnknownNodeReference, nodeDiag,
											  "SubgraphOutput requires input 'in'" );
			}
			subgraphOutputSource = *src;
			continue;
		}

		if ( n.kind == NodeKind::SubgraphGroup || n.kind == NodeKind::OslScript ) {
			continue;
		}

		const std::string flatId = idPrefix.empty() ? n.id : ( idPrefix + n.id );
		localRewrite.emplace_back( n.id, flatId );
	}

	// Pass 1B: Expand SubgraphGroup nodes (now all local SubgraphInputs & nodes are already in localRewrite!).
	for ( size_t i = 0u; i < graph.nodes.size(); ++i ) {
		const MaterialNode& n = graph.nodes[i];
		if ( n.kind != NodeKind::SubgraphGroup ) {
			continue;
		}
		const std::string nodeDiag = diagPrefix.empty() ? n.id : ( diagPrefix + "/" + n.id );
		if ( !n.subgraph ) {
			return graphErr<std::string>( GraphErrorCode::EmptyGraph, nodeDiag,
										  "SubgraphGroup has null subgraph pointer" );
		}
		std::vector<std::pair<std::string, std::string>> childBindings{};
		childBindings.reserve( n.inputs.size() );
		for ( const auto& b : n.inputs ) {
			std::string mapped = idPrefix.empty() ? b.sourceNode : ( idPrefix + b.sourceNode );
			for ( const auto& [lid, target] : localRewrite ) {
				if ( lid == b.sourceNode ) {
					mapped = target;
					break;
				}
			}
			childBindings.emplace_back( b.slot, std::move( mapped ) );
		}
		const uint32_t sgIdx = ++subgroupCounter;
		const std::string subIdPrefix = idPrefix + "sg" + std::to_string( sgIdx ) + "_";
		auto subOutRes = flattenGraphRecursive( *n.subgraph, cfg, subIdPrefix, nodeDiag, depth + 1u,
												childBindings, activeStack, subgroupCounter, outNodes );
		if ( !subOutRes ) {
			return subOutRes;
		}
		if ( !subOutRes.value().empty() ) {
			localRewrite.emplace_back( n.id, subOutRes.value() );
		}
	}

	// Pass 2: Emit flattened nodes with fully rewritten source references.
	auto rewriteRef = [&]( const std::string& localRef ) -> std::string {
		for ( const auto& [lid, target] : localRewrite ) {
			if ( lid == localRef ) {
				return target;
			}
		}
		return idPrefix.empty() ? localRef : ( idPrefix + localRef );
	};

	for ( const MaterialNode& n : graph.nodes ) {
		if ( n.kind == NodeKind::SubgraphGroup || n.kind == NodeKind::SubgraphInput ||
			 n.kind == NodeKind::SubgraphOutput || n.kind == NodeKind::OslScript ) {
			continue;
		}
		if ( cfg.maxGraphNodes > 0u && outNodes.size() >= size_t( cfg.maxGraphNodes ) ) {
			return graphErr<std::string>( GraphErrorCode::MaxGraphNodesExceeded,
										  diagPrefix.empty() ? n.id : ( diagPrefix + "/" + n.id ),
										  "Material graph node count exceeded max_graph_nodes (" +
											  std::to_string( cfg.maxGraphNodes ) + ")" );
		}
		FlattenedNode fn{};
		fn.node = n;
		fn.node.id = idPrefix.empty() ? n.id : ( idPrefix + n.id );
		fn.diagnosticPath = diagPrefix.empty() ? n.id : ( diagPrefix + "/" + n.id );
		for ( auto& b : fn.node.inputs ) {
			b.sourceNode = rewriteRef( b.sourceNode );
		}
		outNodes.push_back( std::move( fn ) );
	}

	if ( !subgraphOutputSource.empty() ) {
		return graphOk<std::string>( rewriteRef( subgraphOutputSource ) );
	}
	return graphOk<std::string>( std::string{} );
}

[[nodiscard]] inline GraphResult<PinType> combineNumericTypes( PinType a, PinType b,
															   const std::string& diagPath,
															   std::string_view opName ) {
	if ( !isNumericPinType( a ) || !isNumericPinType( b ) ) {
		return graphErr<PinType>( GraphErrorCode::TypeMismatch, diagPath,
								  std::string( opName ) + " requires numeric inputs, got " +
									  std::string( pinTypeName( a ) ) + " and " +
									  std::string( pinTypeName( b ) ) );
	}
	if ( a == b ) {
		return graphOk<PinType>( a );
	}
	if ( a == PinType::Float ) {
		return graphOk<PinType>( b );
	}
	if ( b == PinType::Float ) {
		return graphOk<PinType>( a );
	}
	return graphErr<PinType>( GraphErrorCode::TypeMismatch, diagPath,
							  std::string( opName ) + " mismatched vector widths: " +
								  std::string( pinTypeName( a ) ) + " vs " + std::string( pinTypeName( b ) ) );
}

[[nodiscard]] inline GraphResult<ValidatedGraph> validateAndSortGraph( const MaterialGraph& graph,
																	   const MaterialGraphCompilerConfig& cfg ) {
	if ( !cfg.enabled ) {
		return graphErr<ValidatedGraph>( GraphErrorCode::Disabled, graph.name,
										 "MaterialGraphCompiler is disabled by configuration" );
	}
	if ( graph.name.empty() ) {
		return graphErr<ValidatedGraph>( GraphErrorCode::UnsafeIdentifierInjection, "<root>",
										 "MaterialGraph name must not be empty" );
	}
	if ( graph.nodes.empty() ) {
		return graphErr<ValidatedGraph>( GraphErrorCode::EmptyGraph, graph.name,
										 "MaterialGraph contains zero nodes" );
	}

	ValidatedGraph vg{};
	vg.graphName = graph.name;
	vg.sanitizedName = cfg.strictIdentifierSanitization ? graph.name : sanitizeFallbackIdentifier( graph.name );

	std::unordered_set<const MaterialGraph*> activeStack{};
	uint32_t subgroupCounter = 0u;
	auto flatRes = flattenGraphRecursive( graph, cfg, {}, {}, 0u, {}, activeStack, subgroupCounter, vg.nodes );
	if ( !flatRes ) {
		return GraphResult<ValidatedGraph>::failure( std::move( flatRes ).error() );
	}
	if ( vg.nodes.empty() ) {
		return graphErr<ValidatedGraph>( GraphErrorCode::EmptyGraph, graph.name,
										 "Flattened MaterialGraph contains zero executable nodes" );
	}

	// Map flattened node ID -> index
	engine::core::FlatHashMap<uint64_t, uint32_t> idBuckets{};
	std::vector<uint32_t> nextInBucket( vg.nodes.size(), UINT32_MAX );
	for ( uint32_t i = 0u; i < static_cast<uint32_t>( vg.nodes.size() ); ++i ) {
		const uint64_t h = engine::core::detail::hashConfigKey64( vg.nodes[i].node.id );
		if ( const uint32_t* head = idBuckets.findPtr( h ) ) {
			uint32_t cur = *head;
			while ( cur != UINT32_MAX ) {
				if ( vg.nodes[cur].node.id == vg.nodes[i].node.id ) {
					return graphErr<ValidatedGraph>( GraphErrorCode::DuplicateNodeId, vg.nodes[i].diagnosticPath,
													 "Duplicate flattened node id '" + vg.nodes[i].node.id + "'" );
				}
				cur = nextInBucket[cur];
			}
			nextInBucket[i] = *head;
		}
		idBuckets.insert_or_assign( h, i );
	}

	auto lookupNodeIdx = [&]( std::string_view id ) noexcept -> uint32_t {
		const uint64_t h = engine::core::detail::hashConfigKey64( id );
		const uint32_t* head = idBuckets.findPtr( h );
		if ( !head ) {
			return UINT32_MAX;
		}
		uint32_t cur = *head;
		while ( cur != UINT32_MAX ) {
			if ( vg.nodes[cur].node.id == id ) {
				return cur;
			}
			cur = nextInBucket[cur];
		}
		return UINT32_MAX;
	};

	// Resolve all input bindings, locate single PhysicalCouplingOutput, build Kahn DAG edges
	const uint32_t nCount = static_cast<uint32_t>( vg.nodes.size() );
	std::vector<std::vector<uint32_t>> dependents( nCount );
	std::vector<uint32_t> inDegree( nCount, 0u );

	for ( uint32_t i = 0u; i < nCount; ++i ) {
		FlattenedNode& fn = vg.nodes[i];
		if ( fn.node.kind == NodeKind::PhysicalCouplingOutput ) {
			if ( vg.outputNodeIdx != UINT32_MAX ) {
				return graphErr<ValidatedGraph>( GraphErrorCode::MultipleOutputNodes, fn.diagnosticPath,
												 "MaterialGraph must contain exactly one PhysicalCouplingOutput node" );
			}
			vg.outputNodeIdx = i;
		}
		fn.resolvedInputs.reserve( fn.node.inputs.size() );
		for ( const auto& b : fn.node.inputs ) {
			const uint32_t srcIdx = lookupNodeIdx( b.sourceNode );
			if ( srcIdx == UINT32_MAX ) {
				return graphErr<ValidatedGraph>( GraphErrorCode::UnknownNodeReference, fn.diagnosticPath,
												 "Input '" + b.slot + "' references unknown node '" + b.sourceNode + "'" );
			}
			fn.resolvedInputs.emplace_back( b.slot, srcIdx );
			dependents[srcIdx].push_back( i );
			++inDegree[i];
		}
	}

	if ( vg.outputNodeIdx == UINT32_MAX ) {
		return graphErr<ValidatedGraph>( GraphErrorCode::MissingOutputNode, graph.name,
										 "MaterialGraph requires a terminal PhysicalCouplingOutput node" );
	}

	// Deterministic Kahn Topological Sort (always picks smallest ready index -> 100% deterministic!)
	std::vector<uint32_t> readyHeap{};
	readyHeap.reserve( nCount );
	for ( uint32_t i = 0u; i < nCount; ++i ) {
		if ( inDegree[i] == 0u ) {
			readyHeap.push_back( i );
		}
	}
	std::make_heap( readyHeap.begin(), readyHeap.end(), std::greater<uint32_t>{} );

	vg.topoOrder.reserve( nCount );
	while ( !readyHeap.empty() ) {
		std::pop_heap( readyHeap.begin(), readyHeap.end(), std::greater<uint32_t>{} );
		const uint32_t u = readyHeap.back();
		readyHeap.pop_back();
		vg.topoOrder.push_back( u );

		for ( uint32_t v : dependents[u] ) {
			if ( --inDegree[v] == 0u ) {
				readyHeap.push_back( v );
				std::push_heap( readyHeap.begin(), readyHeap.end(), std::greater<uint32_t>{} );
			}
		}
	}

	if ( vg.topoOrder.size() < nCount ) {
		std::string cycleNodes;
		for ( uint32_t i = 0u; i < nCount; ++i ) {
			if ( inDegree[i] > 0u ) {
				if ( !cycleNodes.empty() ) {
					cycleNodes += ", ";
				}
				cycleNodes += vg.nodes[i].diagnosticPath;
			}
		}
		return graphErr<ValidatedGraph>( GraphErrorCode::CycleDetected, graph.name,
										 "Cyclic dependency detected in material graph involving: " + cycleNodes );
	}

	// Strict Static Type Checking across ALL nodes (including unreachable branches so errors never hide!)
	auto requirePin = [&]( const FlattenedNode& fn, std::string_view primary, std::string_view alias,
						   std::optional<PinType> expected, uint32_t& outIdx ) -> GraphResult<PinType> {
		const uint32_t idx = alias.empty() ? findResolvedInput( fn, primary )
										   : findResolvedInputAlias( fn, primary, alias );
		if ( idx == UINT32_MAX ) {
			return graphErr<PinType>( GraphErrorCode::TypeMismatch, fn.diagnosticPath,
									  "Missing required input pin '" + std::string( primary ) + "'" );
		}
		const PinType actual = vg.nodes[idx].outputType;
		if ( expected.has_value() && actual != *expected ) {
			return graphErr<PinType>( GraphErrorCode::TypeMismatch, fn.diagnosticPath,
									  "Input '" + std::string( primary ) + "' expected " +
										  std::string( pinTypeName( *expected ) ) + ", got " +
										  std::string( pinTypeName( actual ) ) );
		}
		outIdx = idx;
		return graphOk<PinType>( actual );
	};

	auto checkOptionalPin = [&]( const FlattenedNode& fn, std::string_view primary, std::string_view alias,
								 PinType expected ) -> GraphResult<engine::fx::Unit> {
		const uint32_t idx = alias.empty() ? findResolvedInput( fn, primary )
										   : findResolvedInputAlias( fn, primary, alias );
		if ( idx != UINT32_MAX && vg.nodes[idx].outputType != expected ) {
			return graphErr<engine::fx::Unit>( GraphErrorCode::TypeMismatch, fn.diagnosticPath,
											   "Input '" + std::string( primary ) + "' expected " +
												   std::string( pinTypeName( expected ) ) + ", got " +
												   std::string( pinTypeName( vg.nodes[idx].outputType ) ) );
		}
		return graphOk<engine::fx::Unit>( engine::fx::Unit{} );
	};

	for ( const uint32_t idx : vg.topoOrder ) {
		FlattenedNode& fn = vg.nodes[idx];
		const MaterialNode& n = fn.node;

		switch ( n.kind ) {
			case NodeKind::WorldPos:
			case NodeKind::WorldNormal:
			case NodeKind::ViewDir:
			case NodeKind::Vec3Param:
				fn.outputType = PinType::Vec3;
				break;
			case NodeKind::Uv0:
			case NodeKind::Uv1:
			case NodeKind::Vec2Param:
				fn.outputType = PinType::Vec2;
				break;
			case NodeKind::VertexColor:
			case NodeKind::InstanceParams:
			case NodeKind::Vec4Param:
				fn.outputType = PinType::Vec4;
				break;
			case NodeKind::TimeSec:
			case NodeKind::ScalarParam:
				fn.outputType = PinType::Float;
				break;
			case NodeKind::Texture2D: {
				if ( auto st = checkOptionalPin( fn, "uv", "", PinType::Vec2 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "pos", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "normal", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::Vec4;
				break;
			}
			case NodeKind::Swizzle: {
				uint32_t xIdx = UINT32_MAX;
				auto xType = requirePin( fn, "x", "in", std::nullopt, xIdx );
				if ( !xType )
					return GraphResult<ValidatedGraph>::failure( std::move( xType ).error() );
				const PinType t = xType.value();
				const uint32_t lanes = ( t == PinType::Vec2 ) ? 2u : ( t == PinType::Vec3 ? 3u : ( t == PinType::Vec4 ? 4u : 0u ) );
				if ( lanes == 0u ) {
					return graphErr<ValidatedGraph>( GraphErrorCode::TypeMismatch, fn.diagnosticPath,
													 "Swizzle requires Vec2/Vec3/Vec4 input, got " +
														 std::string( pinTypeName( t ) ) );
				}
				if ( n.swizzleMask == kSwizzleZ && lanes < 3u ) {
					return graphErr<ValidatedGraph>( GraphErrorCode::TypeMismatch, fn.diagnosticPath,
													 "Swizzle .z requires Vec3 or Vec4" );
				}
				if ( n.swizzleMask == kSwizzleW && lanes < 4u ) {
					return graphErr<ValidatedGraph>( GraphErrorCode::TypeMismatch, fn.diagnosticPath,
													 "Swizzle .w requires Vec4" );
				}
				if ( n.swizzleMask == kSwizzleXYZ && lanes < 3u ) {
					return graphErr<ValidatedGraph>( GraphErrorCode::TypeMismatch, fn.diagnosticPath,
													 "Swizzle .xyz requires Vec3 or Vec4" );
				}
				fn.outputType = ( n.swizzleMask == kSwizzleXY )
									? PinType::Vec2
									: ( ( n.swizzleMask == kSwizzleXYZ ) ? PinType::Vec3 : PinType::Float );
				break;
			}
			case NodeKind::CombineVec3: {
				if ( auto st = checkOptionalPin( fn, "x", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "y", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "z", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::Vec3;
				break;
			}
			case NodeKind::CombineVec4: {
				if ( auto st = checkOptionalPin( fn, "xyz", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "x", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "y", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "z", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "w", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::Vec4;
				break;
			}
			case NodeKind::Add:
			case NodeKind::Sub:
			case NodeKind::Mul:
			case NodeKind::Div: {
				uint32_t aIdx = UINT32_MAX;
				uint32_t bIdx = UINT32_MAX;
				auto aType = requirePin( fn, "a", "", std::nullopt, aIdx );
				if ( !aType )
					return GraphResult<ValidatedGraph>::failure( std::move( aType ).error() );
				auto bType = requirePin( fn, "b", "", std::nullopt, bIdx );
				if ( !bType )
					return GraphResult<ValidatedGraph>::failure( std::move( bType ).error() );
				auto comb = combineNumericTypes( aType.value(), bType.value(), fn.diagnosticPath, "BinaryMathOp" );
				if ( !comb )
					return GraphResult<ValidatedGraph>::failure( std::move( comb ).error() );
				fn.outputType = comb.value();
				break;
			}
			case NodeKind::Mix: {
				uint32_t aIdx = UINT32_MAX;
				uint32_t bIdx = UINT32_MAX;
				auto aType = requirePin( fn, "a", "", std::nullopt, aIdx );
				if ( !aType )
					return GraphResult<ValidatedGraph>::failure( std::move( aType ).error() );
				auto bType = requirePin( fn, "b", "", std::nullopt, bIdx );
				if ( !bType )
					return GraphResult<ValidatedGraph>::failure( std::move( bType ).error() );
				auto comb = combineNumericTypes( aType.value(), bType.value(), fn.diagnosticPath, "Mix" );
				if ( !comb )
					return GraphResult<ValidatedGraph>::failure( std::move( comb ).error() );
				if ( auto st = checkOptionalPin( fn, "factor", "t", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = comb.value();
				break;
			}
			case NodeKind::Clamp:
			case NodeKind::Smoothstep:
			case NodeKind::Remap: {
				uint32_t xIdx = UINT32_MAX;
				auto xType = requirePin( fn, "x", "in", std::nullopt, xIdx );
				if ( !xType )
					return GraphResult<ValidatedGraph>::failure( std::move( xType ).error() );
				if ( !isNumericPinType( xType.value() ) ) {
					return graphErr<ValidatedGraph>( GraphErrorCode::TypeMismatch, fn.diagnosticPath,
													 "Clamp/Smoothstep/Remap requires numeric input" );
				}
				if ( n.kind == NodeKind::Clamp ) {
					if ( auto st = checkOptionalPin( fn, "min", "", PinType::Float ); !st )
						return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
					if ( auto st = checkOptionalPin( fn, "max", "", PinType::Float ); !st )
						return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				} else if ( n.kind == NodeKind::Smoothstep ) {
					if ( auto st = checkOptionalPin( fn, "edge0", "", PinType::Float ); !st )
						return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
					if ( auto st = checkOptionalPin( fn, "edge1", "", PinType::Float ); !st )
						return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				}
				fn.outputType = xType.value();
				break;
			}
			case NodeKind::Saturate:
			case NodeKind::Sqrt: {
				uint32_t xIdx = UINT32_MAX;
				auto xType = requirePin( fn, "x", "in", std::nullopt, xIdx );
				if ( !xType )
					return GraphResult<ValidatedGraph>::failure( std::move( xType ).error() );
				if ( !isNumericPinType( xType.value() ) ) {
					return graphErr<ValidatedGraph>( GraphErrorCode::TypeMismatch, fn.diagnosticPath,
													 "Saturate/Sqrt requires numeric input" );
				}
				fn.outputType = xType.value();
				break;
			}
			case NodeKind::Pow: {
				uint32_t baseIdx = UINT32_MAX;
				auto baseType = requirePin( fn, "base", "a", std::nullopt, baseIdx );
				if ( !baseType )
					return GraphResult<ValidatedGraph>::failure( std::move( baseType ).error() );
				if ( !isNumericPinType( baseType.value() ) ) {
					return graphErr<ValidatedGraph>( GraphErrorCode::TypeMismatch, fn.diagnosticPath,
													 "Pow requires numeric base" );
				}
				const uint32_t expIdx = findResolvedInputAlias( fn, "exp", "b" );
				if ( expIdx != UINT32_MAX ) {
					auto comb = combineNumericTypes( baseType.value(), vg.nodes[expIdx].outputType, fn.diagnosticPath,
													 "Pow" );
					if ( !comb )
						return GraphResult<ValidatedGraph>::failure( std::move( comb ).error() );
					fn.outputType = comb.value();
				} else {
					fn.outputType = baseType.value();
				}
				break;
			}
			case NodeKind::Dot: {
				uint32_t aIdx = UINT32_MAX;
				uint32_t bIdx = UINT32_MAX;
				auto aType = requirePin( fn, "a", "", std::nullopt, aIdx );
				if ( !aType )
					return GraphResult<ValidatedGraph>::failure( std::move( aType ).error() );
				auto bType = requirePin( fn, "b", "", std::nullopt, bIdx );
				if ( !bType )
					return GraphResult<ValidatedGraph>::failure( std::move( bType ).error() );
				if ( aType.value() != bType.value() || aType.value() == PinType::Float ||
					 !isNumericPinType( aType.value() ) ) {
					return graphErr<ValidatedGraph>( GraphErrorCode::TypeMismatch, fn.diagnosticPath,
													 "Dot requires matching vector types (Vec2/Vec3/Vec4)" );
				}
				fn.outputType = PinType::Float;
				break;
			}
			case NodeKind::Cross: {
				uint32_t aIdx = UINT32_MAX;
				uint32_t bIdx = UINT32_MAX;
				auto aType = requirePin( fn, "a", "", PinType::Vec3, aIdx );
				if ( !aType )
					return GraphResult<ValidatedGraph>::failure( std::move( aType ).error() );
				auto bType = requirePin( fn, "b", "", PinType::Vec3, bIdx );
				if ( !bType )
					return GraphResult<ValidatedGraph>::failure( std::move( bType ).error() );
				fn.outputType = PinType::Vec3;
				break;
			}
			case NodeKind::Normalize: {
				uint32_t xIdx = UINT32_MAX;
				auto xType = requirePin( fn, "x", "in", std::nullopt, xIdx );
				if ( !xType )
					return GraphResult<ValidatedGraph>::failure( std::move( xType ).error() );
				if ( xType.value() != PinType::Vec2 && xType.value() != PinType::Vec3 &&
					 xType.value() != PinType::Vec4 ) {
					return graphErr<ValidatedGraph>( GraphErrorCode::TypeMismatch, fn.diagnosticPath,
													 "Normalize requires Vec2/Vec3/Vec4 input" );
				}
				fn.outputType = xType.value();
				break;
			}
			case NodeKind::FresnelSchlick: {
				uint32_t cIdx = UINT32_MAX;
				uint32_t fIdx = UINT32_MAX;
				auto cType = requirePin( fn, "cos_theta", "a", PinType::Float, cIdx );
				if ( !cType )
					return GraphResult<ValidatedGraph>::failure( std::move( cType ).error() );
				auto fType = requirePin( fn, "f0", "b", std::nullopt, fIdx );
				if ( !fType )
					return GraphResult<ValidatedGraph>::failure( std::move( fType ).error() );
				if ( fType.value() != PinType::Float && fType.value() != PinType::Vec3 ) {
					return graphErr<ValidatedGraph>( GraphErrorCode::TypeMismatch, fn.diagnosticPath,
													 "FresnelSchlick 'f0' must be Float or Vec3" );
				}
				fn.outputType = fType.value();
				break;
			}
			case NodeKind::ValueNoise3D:
			case NodeKind::FbmNoise3D: {
				if ( auto st = checkOptionalPin( fn, "pos", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "frequency", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::Float;
				break;
			}
			case NodeKind::VoronoiCells: {
				if ( auto st = checkOptionalPin( fn, "pos", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "frequency", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::Vec3;
				break;
			}
			case NodeKind::NormalMapPerturb: {
				uint32_t tnIdx = UINT32_MAX;
				auto tnType = requirePin( fn, "tangent_normal", "normal_map", PinType::Vec3, tnIdx );
				if ( !tnType )
					return GraphResult<ValidatedGraph>::failure( std::move( tnType ).error() );
				if ( auto st = checkOptionalPin( fn, "strength", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "base_normal", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::Vec3;
				break;
			}
			case NodeKind::TriplanarBlend: {
				uint32_t xIdx = UINT32_MAX;
				uint32_t yIdx = UINT32_MAX;
				uint32_t zIdx = UINT32_MAX;
				auto xt = requirePin( fn, "x", "sample_x", std::nullopt, xIdx );
				if ( !xt )
					return GraphResult<ValidatedGraph>::failure( std::move( xt ).error() );
				if ( xt.value() != PinType::Vec3 && xt.value() != PinType::Vec4 ) {
					return graphErr<ValidatedGraph>( GraphErrorCode::TypeMismatch, fn.diagnosticPath,
													 "TriplanarBlend inputs must be Vec3 or Vec4" );
				}
				auto yt = requirePin( fn, "y", "sample_y", xt.value(), yIdx );
				if ( !yt )
					return GraphResult<ValidatedGraph>::failure( std::move( yt ).error() );
				auto zt = requirePin( fn, "z", "sample_z", xt.value(), zIdx );
				if ( !zt )
					return GraphResult<ValidatedGraph>::failure( std::move( zt ).error() );
				if ( auto st = checkOptionalPin( fn, "normal", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "sharpness", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = xt.value();
				break;
			}
			case NodeKind::DiffuseLambert: {
				if ( auto st = checkOptionalPin( fn, "albedo", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "normal", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::BsdfSlab;
				break;
			}
			case NodeKind::DiffuseOrenNayar: {
				if ( auto st = checkOptionalPin( fn, "albedo", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "roughness", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "normal", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::BsdfSlab;
				break;
			}
			case NodeKind::MicrofacetGGX: {
				if ( auto st = checkOptionalPin( fn, "base_color", "albedo", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "roughness", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "metallic", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "anisotropy", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "ior", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "normal", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::BsdfSlab;
				break;
			}
			case NodeKind::ClearcoatSlab: {
				if ( auto st = checkOptionalPin( fn, "ior", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "roughness", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "weight", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "tint", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "normal", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::BsdfSlab;
				break;
			}
			case NodeKind::ClothSheenCharlie: {
				if ( auto st = checkOptionalPin( fn, "sheen_color", "color", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "roughness", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "weight", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "normal", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::BsdfSlab;
				break;
			}
			case NodeKind::SubsurfaceProfile: {
				if ( auto st = checkOptionalPin( fn, "albedo", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "scatter_tint", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "scatter_radius_mm", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "anisotropy_g", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "weight", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "normal", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::BsdfSlab;
				break;
			}
			case NodeKind::DielectricTransmission: {
				if ( auto st = checkOptionalPin( fn, "tint", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "absorption_sigma", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "ior", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "roughness", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "thickness_m", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "normal", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::BsdfSlab;
				break;
			}
			case NodeKind::ThinFilmIridescence: {
				if ( auto st = checkOptionalPin( fn, "thickness_nm", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "film_ior", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "substrate_ior", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "roughness", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "weight", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "normal", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::BsdfSlab;
				break;
			}
			case NodeKind::Emission: {
				if ( auto st = checkOptionalPin( fn, "color", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "intensity", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::BsdfSlab;
				break;
			}
			case NodeKind::SlabOver: {
				uint32_t topIdx = UINT32_MAX;
				uint32_t botIdx = UINT32_MAX;
				auto tRes = requirePin( fn, "top", "", PinType::BsdfSlab, topIdx );
				if ( !tRes )
					return GraphResult<ValidatedGraph>::failure( std::move( tRes ).error() );
				auto bRes = requirePin( fn, "bottom", "", PinType::BsdfSlab, botIdx );
				if ( !bRes )
					return GraphResult<ValidatedGraph>::failure( std::move( bRes ).error() );
				if ( auto st = checkOptionalPin( fn, "coverage", "weight", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::BsdfSlab;
				break;
			}
			case NodeKind::SlabMix: {
				uint32_t aIdx = UINT32_MAX;
				uint32_t bIdx = UINT32_MAX;
				auto aRes = requirePin( fn, "a", "slab_a", PinType::BsdfSlab, aIdx );
				if ( !aRes )
					return GraphResult<ValidatedGraph>::failure( std::move( aRes ).error() );
				auto bRes = requirePin( fn, "b", "slab_b", PinType::BsdfSlab, bIdx );
				if ( !bRes )
					return GraphResult<ValidatedGraph>::failure( std::move( bRes ).error() );
				if ( auto st = checkOptionalPin( fn, "factor", "t", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::BsdfSlab;
				break;
			}
			case NodeKind::PhysicalCouplingOutput: {
				uint32_t bsdfIdx = UINT32_MAX;
				auto bRes = requirePin( fn, "bsdf", "", PinType::BsdfSlab, bsdfIdx );
				if ( !bRes )
					return GraphResult<ValidatedGraph>::failure( std::move( bRes ).error() );
				if ( auto st = checkOptionalPin( fn, "normal", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "emission", "", PinType::Vec3 ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "opacity", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "thermal_emissivity", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "thermal_conductivity", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "acoustic_absorption", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "acoustic_scattering", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "friction", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				if ( auto st = checkOptionalPin( fn, "restitution", "", PinType::Float ); !st )
					return GraphResult<ValidatedGraph>::failure( std::move( st ).error() );
				fn.outputType = PinType::MaterialOutput;
				break;
			}
			case NodeKind::SubgraphGroup:
			case NodeKind::SubgraphInput:
			case NodeKind::SubgraphOutput:
			case NodeKind::OslScript:
				break;
		}
	}

	// Mark live nodes backwards from PhysicalCouplingOutput (guarantees zero unused SSA vars in Metal!)
	std::vector<uint32_t> stack{ vg.outputNodeIdx };
	vg.nodes[vg.outputNodeIdx].reachable = true;
	while ( !stack.empty() ) {
		const uint32_t cur = stack.back();
		stack.pop_back();
		for ( const auto& [slot, srcIdx] : vg.nodes[cur].resolvedInputs ) {
			(void)slot;
			if ( !vg.nodes[srcIdx].reachable ) {
				vg.nodes[srcIdx].reachable = true;
				stack.push_back( srcIdx );
			}
		}
	}

	uint32_t maxTexSlotPlusOne = 0u;
	for ( const uint32_t idx : vg.topoOrder ) {
		const FlattenedNode& fn = vg.nodes[idx];
		if ( !fn.reachable ) {
			continue;
		}
		++vg.liveNodeCount;
		if ( fn.node.kind == NodeKind::Texture2D ) {
			vg.usesTextures = true;
			maxTexSlotPlusOne = std::max( maxTexSlotPlusOne, fn.node.textureSlot + 1u );
			if ( std::find( vg.requiredTextureSlots.begin(), vg.requiredTextureSlots.end(),
							fn.node.textureSlot ) == vg.requiredTextureSlots.end() ) {
				vg.requiredTextureSlots.push_back( fn.node.textureSlot );
			}
		} else if ( fn.node.kind == NodeKind::MicrofacetGGX ) {
			vg.minLobeRoughness = std::min( vg.minLobeRoughness, std::max( fn.node.auxB[0], cfg.minRoughness ) );
			vg.maxBaseRoughness = std::max( vg.maxBaseRoughness, fn.node.auxB[0] );
			const float absAniso = std::fabs( fn.node.auxB[2] );
			if ( absAniso >= vg.maxAbsAnisotropy ) {
				vg.maxAbsAnisotropy = absAniso;
				vg.dominantSignedAnisotropy = fn.node.auxB[2];
			}
		} else if ( fn.node.kind == NodeKind::ClearcoatSlab ) {
			vg.minLobeRoughness = std::min( vg.minLobeRoughness, std::max( fn.node.auxB[1], cfg.minRoughness ) );
		} else if ( fn.node.kind == NodeKind::DielectricTransmission ) {
			vg.minLobeRoughness = std::min( vg.minLobeRoughness, std::max( fn.node.auxB[1], cfg.minRoughness ) );
		} else if ( fn.node.kind == NodeKind::ThinFilmIridescence ) {
			vg.minLobeRoughness = std::min( vg.minLobeRoughness, std::max( fn.node.auxB[3], cfg.minRoughness ) );
		}
	}
	vg.textureSlotCount = maxTexSlotPlusOne;

	return graphOk<ValidatedGraph>( std::move( vg ) );
}

// ============================================================================
// 7. CPU Reference BSDF + Procedural Evaluator & White-Furnace Energy Audit
//    (Exact mathematical parity with emitted Metal 3.1 preamble!)
// ============================================================================

inline constexpr float kMgPi = 3.14159265358979323846f;
inline constexpr float kMgTwoPi = 6.28318530717958647692f;
inline constexpr float kMgInvPi = 0.31830988618379067154f;

[[nodiscard]] inline float mgSat( float x ) noexcept {
	return std::clamp( x, 0.0f, 1.0f );
}
[[nodiscard]] inline float mgPow5( float x ) noexcept {
	const float x2 = x * x;
	return x2 * x2 * x;
}
[[nodiscard]] inline float mgFract( float x ) noexcept {
	return x - std::floor( x );
}
[[nodiscard]] inline float mgSafeDiv( float a, float b ) noexcept {
	const float mag = std::fabs( b );
	const float denom = mag < 1e-6f ? ( b < 0.0f ? -1e-6f : 1e-6f ) : b;
	return a / denom;
}
[[nodiscard]] inline float mgSafePow( float base, float expVal ) noexcept {
	return std::pow( std::max( base, 1e-7f ), expVal );
}
[[nodiscard]] inline float mgSmoothstep( float e0, float e1, float x ) noexcept {
	const float d = e1 - e0;
	if ( std::fabs( d ) < 1e-12f ) {
		return x >= e1 ? 1.0f : 0.0f;
	}
	const float t = mgSat( ( x - e0 ) / d );
	return t * t * ( 3.0f - 2.0f * t );
}
[[nodiscard]] inline simd_float3 mgF3( float x, float y, float z ) noexcept {
	return simd_make_float3( x, y, z );
}
[[nodiscard]] inline simd_float3 mgSafeNorm3( simd_float3 v ) noexcept {
	const float l2 = simd_dot( v, v );
	if ( l2 < 1e-12f ) {
		return simd_make_float3( 0.0f, 0.0f, 1.0f );
	}
	return v * ( 1.0f / std::sqrt( l2 ) );
}
[[nodiscard]] inline simd_float3 mgMax3( simd_float3 a, simd_float3 b ) noexcept {
	return simd_make_float3( std::max( a.x, b.x ), std::max( a.y, b.y ), std::max( a.z, b.z ) );
}
[[nodiscard]] inline simd_float3 mgMin3( simd_float3 a, simd_float3 b ) noexcept {
	return simd_make_float3( std::min( a.x, b.x ), std::min( a.y, b.y ), std::min( a.z, b.z ) );
}
[[nodiscard]] inline simd_float3 mgMix3( simd_float3 a, simd_float3 b, float t ) noexcept {
	return a + ( b - a ) * t;
}

// Full-resolution 33x17 / 33-pt LUT sampling directly from SubstrateMaterial.h (exact CPU <-> Metal 3.1 parity!)
[[nodiscard]] inline float mgGgxEss( float rough, float mu ) noexcept {
	return engine::materials::sub_detail::sampleLut2D( engine::materials::sub_detail::kGgxEssLut, rough, mu );
}
[[nodiscard]] inline float mgGgxFp5( float rough, float mu ) noexcept {
	return engine::materials::sub_detail::sampleLut2D( engine::materials::sub_detail::kGgxFp5Lut, rough, mu );
}
[[nodiscard]] inline float mgGgxEavg( float rough ) noexcept {
	return engine::materials::sub_detail::sampleLut1D33( engine::materials::sub_detail::kGgxEavgLut, rough );
}
[[nodiscard]] inline float mgGgxFp5Avg( float rough ) noexcept {
	return engine::materials::sub_detail::sampleLut1D33( engine::materials::sub_detail::kGgxFp5AvgLut, rough );
}
[[nodiscard]] inline float mgGgxEavgAniso( float ax, float ay ) noexcept {
	const float rX = mgSat( std::sqrt( ax ) );
	const float rY = mgSat( std::sqrt( ay ) );
	const float rDiag = mgSat( std::sqrt( std::sqrt( 0.5f * ( ax * ax + ay * ay ) ) ) );
	return 0.25f * ( mgGgxEavg( rX ) + mgGgxEavg( rY ) + 2.0f * mgGgxEavg( rDiag ) );
}
[[nodiscard]] inline float mgGgxFp5AvgAniso( float ax, float ay ) noexcept {
	const float rX = mgSat( std::sqrt( ax ) );
	const float rY = mgSat( std::sqrt( ay ) );
	const float rDiag = mgSat( std::sqrt( std::sqrt( 0.5f * ( ax * ax + ay * ay ) ) ) );
	return 0.25f * ( mgGgxFp5Avg( rX ) + mgGgxFp5Avg( rY ) + 2.0f * mgGgxFp5Avg( rDiag ) );
}
[[nodiscard]] inline simd_float2 mgTransformUv( simd_float2 uv, simd_float2 scale, simd_float2 offset,
												float rotRad ) noexcept {
	const float c = std::cos( rotRad );
	const float s = std::sin( rotRad );
	const simd_float2 r = simd_make_float2( uv.x * c - uv.y * s, uv.x * s + uv.y * c );
	return simd_make_float2( r.x * scale.x + offset.x, r.y * scale.y + offset.y );
}

[[nodiscard]] inline float mgHash31( simd_float3 p ) noexcept {
	simd_float3 q = simd_make_float3( mgFract( p.x * 0.1031f ), mgFract( p.y * 0.1031f ), mgFract( p.z * 0.1031f ) );
	const float d = q.x * ( q.y + 33.33f ) + q.y * ( q.z + 33.33f ) + q.z * ( q.x + 33.33f );
	q += simd_make_float3( d, d, d );
	return mgFract( ( q.x + q.y ) * q.z );
}

[[nodiscard]] inline simd_float3 mgHash33( simd_float3 p ) noexcept {
	simd_float3 q = simd_make_float3( mgFract( p.x * 0.1031f ), mgFract( p.y * 0.1030f ), mgFract( p.z * 0.0973f ) );
	const float d = q.x * ( q.y + 33.33f ) + q.y * ( q.x + 33.33f ) + q.z * ( q.z + 33.33f );
	q += simd_make_float3( d, d, d );
	return simd_make_float3( mgFract( ( q.x + q.y ) * q.z ), mgFract( ( q.x + q.z ) * q.y ),
							 mgFract( ( q.y + q.x ) * q.x ) );
}

[[nodiscard]] inline float mgValueNoise3D( simd_float3 pos, float freq ) noexcept {
	const simd_float3 p = pos * freq;
	const simd_float3 i = simd_make_float3( std::floor( p.x ), std::floor( p.y ), std::floor( p.z ) );
	const simd_float3 f = p - i;
	const simd_float3 u = f * f * f * ( f * ( f * 6.0f - mgF3( 15.0f, 15.0f, 15.0f ) ) + mgF3( 10.0f, 10.0f, 10.0f ) );

	const float n000 = mgHash31( i + mgF3( 0.0f, 0.0f, 0.0f ) );
	const float n100 = mgHash31( i + mgF3( 1.0f, 0.0f, 0.0f ) );
	const float n010 = mgHash31( i + mgF3( 0.0f, 1.0f, 0.0f ) );
	const float n110 = mgHash31( i + mgF3( 1.0f, 1.0f, 0.0f ) );
	const float n001 = mgHash31( i + mgF3( 0.0f, 0.0f, 1.0f ) );
	const float n101 = mgHash31( i + mgF3( 1.0f, 0.0f, 1.0f ) );
	const float n011 = mgHash31( i + mgF3( 0.0f, 1.0f, 1.0f ) );
	const float n111 = mgHash31( i + mgF3( 1.0f, 1.0f, 1.0f ) );

	const float nx00 = n000 + ( n100 - n000 ) * u.x;
	const float nx10 = n010 + ( n110 - n010 ) * u.x;
	const float nx01 = n001 + ( n101 - n001 ) * u.x;
	const float nx11 = n011 + ( n111 - n011 ) * u.x;
	const float nxy0 = nx00 + ( nx10 - nx00 ) * u.y;
	const float nxy1 = nx01 + ( nx11 - nx01 ) * u.y;
	return nxy0 + ( nxy1 - nxy0 ) * u.z;
}

[[nodiscard]] inline float mgFbmNoise3D( simd_float3 pos, float freq, uint32_t octaves, float lacunarity,
										 float gain ) noexcept {
	const uint32_t oct = std::clamp( octaves, 1u, 16u );
	float sum = 0.0f;
	float amp = 1.0f;
	float ampSum = 0.0f;
	float f = freq;
	for ( uint32_t o = 0u; o < oct; ++o ) {
		sum += amp * mgValueNoise3D( pos, f );
		ampSum += amp;
		f *= lacunarity;
		amp *= gain;
	}
	return sum / std::max( ampSum, 1e-6f );
}

[[nodiscard]] inline simd_float3 mgVoronoiCells3D( simd_float3 pos, float freq, float jitter ) noexcept {
	const simd_float3 p = pos * freq;
	const simd_float3 cell = simd_make_float3( std::floor( p.x ), std::floor( p.y ), std::floor( p.z ) );
	const simd_float3 local = p - cell;
	const float jit = mgSat( jitter );
	float f1 = 1e6f;
	float f2 = 1e6f;
	float cellId = 0.0f;
	for ( int dz = -1; dz <= 1; ++dz ) {
		for ( int dy = -1; dy <= 1; ++dy ) {
			for ( int dx = -1; dx <= 1; ++dx ) {
				const simd_float3 ofs = mgF3( float( dx ), float( dy ), float( dz ) );
				const simd_float3 rnd = mgHash33( cell + ofs );
				const simd_float3 feat = ofs + mgMix3( mgF3( 0.5f, 0.5f, 0.5f ), rnd, jit ) - local;
				const float d = std::sqrt( std::max( simd_dot( feat, feat ), 0.0f ) );
				if ( d < f1 ) {
					f2 = f1;
					f1 = d;
					cellId = mgHash31( cell + ofs );
				} else if ( d < f2 ) {
					f2 = d;
				}
			}
		}
	}
	return mgF3( f1, std::max( f2 - f1, 0.0f ), cellId );
}

inline void mgBuildTbn( simd_float3 N, simd_float3 rawT, float sign, simd_float3& outT, simd_float3& outB ) noexcept {
	simd_float3 t = rawT - N * simd_dot( rawT, N );
	if ( simd_dot( t, t ) < 1e-8f ) {
		const simd_float3 up = std::fabs( N.z ) < 0.99f ? mgF3( 0.0f, 0.0f, 1.0f ) : mgF3( 1.0f, 0.0f, 0.0f );
		t = simd_cross( up, N );
	}
	outT = mgSafeNorm3( t );
	outB = simd_cross( N, outT ) * ( sign < 0.0f ? -1.0f : 1.0f );
}

[[nodiscard]] inline simd_float3 mgNormalMapPerturb( simd_float3 baseN, simd_float3 rawT, float sign,
													 simd_float3 tnIn, float strength, bool decodeUnorm01 ) noexcept {
	simd_float3 T{}, B{};
	mgBuildTbn( baseN, rawT, sign, T, B );
	simd_float3 tn = decodeUnorm01 ? ( tnIn * 2.0f - mgF3( 1.0f, 1.0f, 1.0f ) ) : tnIn;
	tn = mgSafeNorm3( mgF3( tn.x * strength, tn.y * strength, std::max( tn.z, 1e-3f ) ) );
	return mgSafeNorm3( T * tn.x + B * tn.y + baseN * tn.z );
}

[[nodiscard]] inline float mgAiryConstructiveBound( float cosTheta0, float n1, float n2 ) noexcept {
	const float c0 = std::clamp( cosTheta0, 1e-4f, 1.0f );
	const float eta1 = std::max( n1, 1.001f );
	const float eta2 = std::max( n2, 1.001f );
	const float sin2_0 = std::max( 1.0f - c0 * c0, 0.0f );
	const float c1 = std::sqrt( std::max( 1.0f - sin2_0 / ( eta1 * eta1 ), 1e-4f ) );
	const float c2 = std::sqrt( std::max( 1.0f - sin2_0 / ( eta2 * eta2 ), 1e-4f ) );
	const float rs01 = std::fabs( ( c0 - eta1 * c1 ) / std::max( c0 + eta1 * c1, 1e-5f ) );
	const float rp01 = std::fabs( ( eta1 * c0 - c1 ) / std::max( eta1 * c0 + c1, 1e-5f ) );
	const float rs12 = std::fabs( ( eta1 * c1 - eta2 * c2 ) / std::max( eta1 * c1 + eta2 * c2, 1e-5f ) );
	const float rp12 = std::fabs( ( eta2 * c1 - eta1 * c2 ) / std::max( eta2 * c1 + eta1 * c2, 1e-5f ) );
	const float rsMax = ( rs01 + rs12 ) / ( 1.0f + rs01 * rs12 );
	const float rpMax = ( rp01 + rp12 ) / ( 1.0f + rp01 * rp12 );
	return mgSat( 0.5f * ( rsMax * rsMax + rpMax * rpMax ) );
}

[[nodiscard]] inline simd_float3 mgAiryReflectanceRgb( float cosTheta0, float dNm, float n1, float n2 ) noexcept {
	const float c0 = std::clamp( cosTheta0, 1e-4f, 1.0f );
	const float eta1 = std::max( n1, 1.001f );
	const float eta2 = std::max( n2, 1.001f );
	const float sin2_0 = std::max( 1.0f - c0 * c0, 0.0f );
	const float c1 = std::sqrt( std::max( 1.0f - sin2_0 / ( eta1 * eta1 ), 1e-4f ) );
	const float c2 = std::sqrt( std::max( 1.0f - sin2_0 / ( eta2 * eta2 ), 1e-4f ) );
	const float rs01 = ( c0 - eta1 * c1 ) / std::max( c0 + eta1 * c1, 1e-5f );
	const float rp01 = ( eta1 * c0 - c1 ) / std::max( eta1 * c0 + c1, 1e-5f );
	const float rs12 = ( eta1 * c1 - eta2 * c2 ) / std::max( eta1 * c1 + eta2 * c2, 1e-5f );
	const float rp12 = ( eta2 * c1 - eta1 * c2 ) / std::max( eta2 * c1 + eta1 * c2, 1e-5f );
	const float opd = 4.0f * kMgPi * eta1 * std::max( dNm, 0.0f ) * c1;
	auto evalLambda = [&]( float lam ) noexcept -> float {
		const float cosD = std::cos( opd / lam );
		const float rs = ( rs01 * rs01 + rs12 * rs12 + 2.0f * rs01 * rs12 * cosD ) /
						 std::max( 1.0f + rs01 * rs01 * rs12 * rs12 + 2.0f * rs01 * rs12 * cosD, 1e-6f );
		const float rp = ( rp01 * rp01 + rp12 * rp12 + 2.0f * rp01 * rp12 * cosD ) /
						 std::max( 1.0f + rp01 * rp01 * rp12 * rp12 + 2.0f * rp01 * rp12 * cosD, 1e-6f );
		return mgSat( 0.5f * ( rs + rp ) );
	};
	return mgF3( evalLambda( 630.0f ), evalLambda( 532.0f ), evalLambda( 465.0f ) );
}

[[nodiscard]] inline float mgCharlieL( float x, float r ) noexcept {
	const float t = ( 1.0f - r ) * ( 1.0f - r );
	const float a = 21.5473f + ( 25.3245f - 21.5473f ) * t;
	const float b = 3.82987f + ( 3.32435f - 3.82987f ) * t;
	const float c = 0.19823f + ( 0.16801f - 0.19823f ) * t;
	const float d = -1.97760f + ( -1.27393f - ( -1.97760f ) ) * t;
	const float e = -4.32054f + ( -4.85967f - ( -4.32054f ) ) * t;
	return a / ( 1.0f + b * mgSafePow( std::max( x, 1e-5f ), c ) ) + d * x + e;
}

[[nodiscard]] inline float mgCharlieLambda( float x, float r ) noexcept {
	const float cx = std::clamp( x, 1e-4f, 1.0f );
	const float lv = ( cx < 0.5f ) ? std::exp( std::clamp( mgCharlieL( cx, r ), -20.0f, 20.0f ) )
								   : std::exp( std::clamp( 2.0f * mgCharlieL( 0.5f, r ) - mgCharlieL( 1.0f - cx, r ),
														   -20.0f, 20.0f ) );
	const float omx = 1.0f - cx;
	const float omx2 = omx * omx;
	const float omx8 = omx2 * omx2 * omx2 * omx2;
	return mgSafePow( std::max( lv, 1e-6f ), 1.0f + 2.0f * omx8 );
}

[[nodiscard]] inline float mgCharlieDirAlbedo( float r, float mu ) noexcept {
	const float cx = std::clamp( mu, 0.02f, 1.0f );
	const float baseLut = engine::materials::sub_detail::sampleLut1D(
		engine::materials::sub_detail::kCharlieSheenLut, cx );
	// Conservative upper bound across full roughness range [0.05..1.0] (guarantees E <= 1.0 over white base).
	const float extraBroad = std::max( r - 0.45f, 0.0f ) * 0.45f * ( 1.0f - baseLut );
	return mgSat( baseLut + extraBroad );
}

struct CpuBsdfSlab {
	simd_float3 brdfRadiance{ 0.0f, 0.0f, 0.0f };
	simd_float3 emission{ 0.0f, 0.0f, 0.0f };
	simd_float3 dirAlbedo{ 0.0f, 0.0f, 0.0f };
	simd_float3 transmittance{ 0.0f, 0.0f, 0.0f };
	simd_float3 baseAlbedo{ 0.5f, 0.5f, 0.5f };
	simd_float3 f0{ 0.04f, 0.04f, 0.04f };
	simd_float3 shadingNormal{ 0.0f, 0.0f, 1.0f };
	float roughness = 0.5f;
	float metallic = 0.0f;
	float ior = 1.5f;
	float transmissionWeight = 0.0f;
	float opacity = 1.0f;
	float thermalEmissivity = 0.90f;
	float thermalConductivity = 1.0f;
	float acousticAbsorption = 0.08f;
	float acousticScattering = 0.15f;
	float friction = 0.55f;
	float restitution = 0.15f;
	uint32_t flags = kMatOutFlagNone;
};

struct CpuNodeVal {
	simd_float4 vec{ 0.0f, 0.0f, 0.0f, 0.0f };
	CpuBsdfSlab slab{};
};

struct CpuEvalDiagnostics {
	bool hadNegativeParam = false;
	bool hadNonFinite = false;
	bool hadUnboundTexture = false;
	uint32_t missingTextureSlot = 0xFFFFFFFFu;
	float maxRawAlbedoViolation = 0.0f;
	std::string offendingNode{};
};

[[nodiscard]] inline MaterialEvalOutput evaluateGraphCpu( const ValidatedGraph& vg,
														  const MaterialGraphCompilerConfig& cfg,
														  const MaterialEvalInput& in,
														  const MaterialCpuTextureTable* texTable = nullptr,
														  float whiteFurnaceTexProbe = -1.0f,
														  CpuEvalDiagnostics* diag = nullptr ) {
	const simd_float3 inPos = simd_make_float3( in.worldPosAndTime.x, in.worldPosAndTime.y, in.worldPosAndTime.z );
	const simd_float3 inN = mgSafeNorm3(
		simd_make_float3( in.worldNormalAndSign.x, in.worldNormalAndSign.y, in.worldNormalAndSign.z ) );
	const float tanSign = in.worldNormalAndSign.w < 0.0f ? -1.0f : 1.0f;
	const simd_float3 inT = simd_make_float3( in.worldTangentAndRough.x, in.worldTangentAndRough.y,
											  in.worldTangentAndRough.z );
	const simd_float3 inV = mgSafeNorm3(
		simd_make_float3( in.viewDirAndNdotV.x, in.viewDirAndNdotV.y, in.viewDirAndNdotV.z ) );
	const simd_float3 inL = mgSafeNorm3(
		simd_make_float3( in.lightDirAndDist.x, in.lightDirAndDist.y, in.lightDirAndDist.z ) );
	const simd_float2 inUv0 = simd_make_float2( in.uv0AndUv1.x, in.uv0AndUv1.y );
	const simd_float2 inUv1 = simd_make_float2( in.uv0AndUv1.z, in.uv0AndUv1.w );

	std::vector<CpuNodeVal> regs( vg.nodes.size() );

	auto getFloat = [&]( const FlattenedNode& fn, std::string_view slot, float defVal,
						 std::string_view alias = {} ) noexcept -> float {
		const uint32_t r = alias.empty() ? findResolvedInput( fn, slot ) : findResolvedInputAlias( fn, slot, alias );
		return ( r != UINT32_MAX ) ? regs[r].vec.x : defVal;
	};
	auto getVec3 = [&]( const FlattenedNode& fn, std::string_view slot, simd_float3 defVal,
						std::string_view alias = {} ) noexcept -> simd_float3 {
		const uint32_t r = alias.empty() ? findResolvedInput( fn, slot ) : findResolvedInputAlias( fn, slot, alias );
		if ( r == UINT32_MAX ) {
			return defVal;
		}
		return simd_make_float3( regs[r].vec.x, regs[r].vec.y, regs[r].vec.z );
	};
	auto getVec4 = [&]( uint32_t idx, PinType t ) noexcept -> simd_float4 {
		const simd_float4 v = regs[idx].vec;
		if ( t == PinType::Float ) {
			return simd_make_float4( v.x, v.x, v.x, v.x );
		}
		return v;
	};

	auto checkNonNeg = [&]( const FlattenedNode& fn, simd_float3 c ) {
		if ( diag != nullptr ) {
			if ( c.x < -1e-5f || c.y < -1e-5f || c.z < -1e-5f ) {
				diag->hadNegativeParam = true;
				if ( diag->offendingNode.empty() ) {
					diag->offendingNode = fn.diagnosticPath;
				}
			}
			const float m = std::max( { c.x, c.y, c.z } );
			if ( m > diag->maxRawAlbedoViolation ) {
				diag->maxRawAlbedoViolation = m;
				if ( m > 1.0f + cfg.whiteFurnaceAlbedoTolerance && diag->offendingNode.empty() ) {
					diag->offendingNode = fn.diagnosticPath;
				}
			}
		}
	};

	for ( const uint32_t idx : vg.topoOrder ) {
		const FlattenedNode& fn = vg.nodes[idx];
		if ( !fn.reachable ) {
			continue;
		}
		const MaterialNode& n = fn.node;
		CpuNodeVal out{};

		switch ( n.kind ) {
			case NodeKind::WorldPos:
				out.vec = simd_make_float4( inPos.x, inPos.y, inPos.z, 0.0f );
				break;
			case NodeKind::WorldNormal:
				out.vec = simd_make_float4( inN.x, inN.y, inN.z, 0.0f );
				break;
			case NodeKind::ViewDir:
				out.vec = simd_make_float4( inV.x, inV.y, inV.z, 0.0f );
				break;
			case NodeKind::Uv0:
				out.vec = simd_make_float4( inUv0.x, inUv0.y, 0.0f, 0.0f );
				break;
			case NodeKind::Uv1:
				out.vec = simd_make_float4( inUv1.x, inUv1.y, 0.0f, 0.0f );
				break;
			case NodeKind::VertexColor:
				out.vec = in.vertexColor;
				break;
			case NodeKind::TimeSec:
				out.vec = simd_make_float4( in.worldPosAndTime.w, 0.0f, 0.0f, 0.0f );
				break;
			case NodeKind::InstanceParams:
				out.vec = in.instanceParams;
				break;
			case NodeKind::ScalarParam:
				out.vec = simd_make_float4( n.value[0], 0.0f, 0.0f, 0.0f );
				break;
			case NodeKind::Vec2Param:
				out.vec = simd_make_float4( n.value[0], n.value[1], 0.0f, 0.0f );
				break;
			case NodeKind::Vec3Param:
				out.vec = simd_make_float4( n.value[0], n.value[1], n.value[2], 0.0f );
				break;
			case NodeKind::Vec4Param:
				out.vec = simd_make_float4( n.value[0], n.value[1], n.value[2], n.value[3] );
				break;
			case NodeKind::Texture2D: {
				if ( texTable != nullptr ) {
					const simd_float2 uvScale = simd_make_float2( n.auxA[0], n.auxA[1] );
					const simd_float2 uvOffset = simd_make_float2( n.auxA[2], n.auxA[3] );
					const float rotRad = n.auxB[0];
					const float sharp = std::clamp( n.auxB[1], 0.25f, 32.0f );
					if ( !n.triplanar ) {
						const uint32_t uvIdx = findResolvedInput( fn, "uv" );
						const simd_float2 rawUv = ( uvIdx != UINT32_MAX )
													  ? simd_make_float2( regs[uvIdx].vec.x, regs[uvIdx].vec.y )
													  : inUv0;
						const simd_float2 uvT = mgTransformUv( rawUv, uvScale, uvOffset, rotRad );
						engine::materials::SubF4 sampled{};
						const uint32_t st =
							engine::materials::sampleCpuTextureSlot( texTable, n.textureSlot, uvT.x, uvT.y, sampled );
						if ( st != engine::materials::kMatEvalOk ) {
							if ( diag != nullptr ) {
								diag->hadUnboundTexture = true;
								diag->missingTextureSlot = n.textureSlot;
								if ( diag->offendingNode.empty() )
									diag->offendingNode = fn.diagnosticPath;
							}
							out.vec = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
						} else {
							out.vec = sampled;
						}
					} else {
						const simd_float3 p = getVec3( fn, "pos", inPos );
						const simd_float3 nrm = mgSafeNorm3( getVec3( fn, "normal", inN ) );
						const float wx = mgSafePow( std::fabs( nrm.x ), sharp );
						const float wy = mgSafePow( std::fabs( nrm.y ), sharp );
						const float wz = mgSafePow( std::fabs( nrm.z ), sharp );
						const float invS = 1.0f / std::max( wx + wy + wz, 1e-6f );
						const simd_float2 uvx = mgTransformUv( simd_make_float2( p.y, p.z ), uvScale, uvOffset, rotRad );
						const simd_float2 uvy = mgTransformUv( simd_make_float2( p.x, p.z ), uvScale, uvOffset, rotRad );
						const simd_float2 uvz = mgTransformUv( simd_make_float2( p.x, p.y ), uvScale, uvOffset, rotRad );
						engine::materials::SubF4 sx{}, sy{}, sz{};
						const uint32_t s0 =
							engine::materials::sampleCpuTextureSlot( texTable, n.textureSlot, uvx.x, uvx.y, sx );
						const uint32_t s1 =
							engine::materials::sampleCpuTextureSlot( texTable, n.textureSlot, uvy.x, uvy.y, sy );
						const uint32_t s2 =
							engine::materials::sampleCpuTextureSlot( texTable, n.textureSlot, uvz.x, uvz.y, sz );
						if ( s0 != engine::materials::kMatEvalOk || s1 != engine::materials::kMatEvalOk ||
							 s2 != engine::materials::kMatEvalOk ) {
							if ( diag != nullptr ) {
								diag->hadUnboundTexture = true;
								diag->missingTextureSlot = n.textureSlot;
								if ( diag->offendingNode.empty() )
									diag->offendingNode = fn.diagnosticPath;
							}
							out.vec = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
						} else {
							out.vec = sx * ( wx * invS ) + sy * ( wy * invS ) + sz * ( wz * invS );
						}
					}
				} else if ( whiteFurnaceTexProbe >= 0.0f ) {
					// Compile-time White-Furnace constant-domain albedo probe (unit-interval audit ONLY)
					out.vec = simd_make_float4( whiteFurnaceTexProbe * n.value[0], whiteFurnaceTexProbe * n.value[1],
												whiteFurnaceTexProbe * n.value[2], n.value[3] );
				} else {
					// Runtime evaluation with NO bound texture table MUST fail explicitly (ZERO silent fallback!)
					if ( diag != nullptr ) {
						diag->hadUnboundTexture = true;
						diag->missingTextureSlot = n.textureSlot;
						if ( diag->offendingNode.empty() )
							diag->offendingNode = fn.diagnosticPath;
					}
					out.vec = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
				}
				break;
			}
			case NodeKind::Swizzle: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "in" );
				const simd_float4 v = regs[xIdx].vec;
				if ( n.swizzleMask == kSwizzleX )
					out.vec = simd_make_float4( v.x, 0.0f, 0.0f, 0.0f );
				else if ( n.swizzleMask == kSwizzleY )
					out.vec = simd_make_float4( v.y, 0.0f, 0.0f, 0.0f );
				else if ( n.swizzleMask == kSwizzleZ )
					out.vec = simd_make_float4( v.z, 0.0f, 0.0f, 0.0f );
				else if ( n.swizzleMask == kSwizzleW )
					out.vec = simd_make_float4( v.w, 0.0f, 0.0f, 0.0f );
				else if ( n.swizzleMask == kSwizzleXY )
					out.vec = simd_make_float4( v.x, v.y, 0.0f, 0.0f );
				else
					out.vec = simd_make_float4( v.x, v.y, v.z, 0.0f );
				break;
			}
			case NodeKind::CombineVec3:
				out.vec = simd_make_float4( getFloat( fn, "x", n.value[0] ), getFloat( fn, "y", n.value[1] ),
											getFloat( fn, "z", n.value[2] ), 0.0f );
				break;
			case NodeKind::CombineVec4: {
				const uint32_t xyzIdx = findResolvedInput( fn, "xyz" );
				if ( xyzIdx != UINT32_MAX ) {
					out.vec = simd_make_float4( regs[xyzIdx].vec.x, regs[xyzIdx].vec.y, regs[xyzIdx].vec.z,
												getFloat( fn, "w", n.value[3] ) );
				} else {
					out.vec = simd_make_float4( getFloat( fn, "x", n.value[0] ), getFloat( fn, "y", n.value[1] ),
												getFloat( fn, "z", n.value[2] ), getFloat( fn, "w", n.value[3] ) );
				}
				break;
			}
			case NodeKind::Add:
			case NodeKind::Sub:
			case NodeKind::Mul:
			case NodeKind::Div: {
				const uint32_t aIdx = findResolvedInput( fn, "a" );
				const uint32_t bIdx = findResolvedInput( fn, "b" );
				const simd_float4 a = getVec4( aIdx, vg.nodes[aIdx].outputType );
				const simd_float4 b = getVec4( bIdx, vg.nodes[bIdx].outputType );
				if ( n.kind == NodeKind::Add )
					out.vec = a + b;
				else if ( n.kind == NodeKind::Sub )
					out.vec = a - b;
				else if ( n.kind == NodeKind::Mul )
					out.vec = a * b;
				else
					out.vec = simd_make_float4( mgSafeDiv( a.x, b.x ), mgSafeDiv( a.y, b.y ), mgSafeDiv( a.z, b.z ),
												mgSafeDiv( a.w, b.w ) );
				break;
			}
			case NodeKind::Mix: {
				const uint32_t aIdx = findResolvedInput( fn, "a" );
				const uint32_t bIdx = findResolvedInput( fn, "b" );
				const simd_float4 a = getVec4( aIdx, vg.nodes[aIdx].outputType );
				const simd_float4 b = getVec4( bIdx, vg.nodes[bIdx].outputType );
				float t = getFloat( fn, "factor", n.auxA[0], "t" );
				if ( n.clampOutput ) {
					t = mgSat( t );
				}
				out.vec = a + ( b - a ) * t;
				break;
			}
			case NodeKind::Clamp: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "in" );
				const simd_float4 x = regs[xIdx].vec;
				const float lo = getFloat( fn, "min", n.auxA[0] );
				const float hi = getFloat( fn, "max", n.auxA[1] );
				out.vec = simd_make_float4( std::clamp( x.x, lo, hi ), std::clamp( x.y, lo, hi ),
											std::clamp( x.z, lo, hi ), std::clamp( x.w, lo, hi ) );
				break;
			}
			case NodeKind::Saturate: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "in" );
				const simd_float4 x = regs[xIdx].vec;
				out.vec = simd_make_float4( mgSat( x.x ), mgSat( x.y ), mgSat( x.z ), mgSat( x.w ) );
				break;
			}
			case NodeKind::Smoothstep: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "in" );
				const simd_float4 x = regs[xIdx].vec;
				const float e0 = getFloat( fn, "edge0", n.auxA[0] );
				const float e1 = getFloat( fn, "edge1", n.auxA[1] );
				out.vec = simd_make_float4( mgSmoothstep( e0, e1, x.x ), mgSmoothstep( e0, e1, x.y ),
											mgSmoothstep( e0, e1, x.z ), mgSmoothstep( e0, e1, x.w ) );
				break;
			}
			case NodeKind::Pow: {
				const uint32_t bIdx = findResolvedInputAlias( fn, "base", "a" );
				const simd_float4 base = getVec4( bIdx, vg.nodes[bIdx].outputType );
				const uint32_t eIdx = findResolvedInputAlias( fn, "exp", "b" );
				const simd_float4 e = ( eIdx != UINT32_MAX )
										  ? getVec4( eIdx, vg.nodes[eIdx].outputType )
										  : simd_make_float4( n.auxA[0], n.auxA[0], n.auxA[0], n.auxA[0] );
				out.vec = simd_make_float4( mgSafePow( base.x, e.x ), mgSafePow( base.y, e.y ),
											mgSafePow( base.z, e.z ), mgSafePow( base.w, e.w ) );
				break;
			}
			case NodeKind::Sqrt: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "in" );
				const simd_float4 x = regs[xIdx].vec;
				out.vec = simd_make_float4( std::sqrt( std::max( x.x, 0.0f ) ), std::sqrt( std::max( x.y, 0.0f ) ),
											std::sqrt( std::max( x.z, 0.0f ) ), std::sqrt( std::max( x.w, 0.0f ) ) );
				break;
			}
			case NodeKind::Dot: {
				const uint32_t aIdx = findResolvedInput( fn, "a" );
				const uint32_t bIdx = findResolvedInput( fn, "b" );
				const simd_float4 a = regs[aIdx].vec;
				const simd_float4 b = regs[bIdx].vec;
				const PinType t = vg.nodes[aIdx].outputType;
				float d = a.x * b.x + a.y * b.y;
				if ( t == PinType::Vec3 || t == PinType::Vec4 )
					d += a.z * b.z;
				if ( t == PinType::Vec4 )
					d += a.w * b.w;
				out.vec = simd_make_float4( d, 0.0f, 0.0f, 0.0f );
				break;
			}
			case NodeKind::Cross: {
				const uint32_t aIdx = findResolvedInput( fn, "a" );
				const uint32_t bIdx = findResolvedInput( fn, "b" );
				const simd_float3 a = simd_make_float3( regs[aIdx].vec.x, regs[aIdx].vec.y, regs[aIdx].vec.z );
				const simd_float3 b = simd_make_float3( regs[bIdx].vec.x, regs[bIdx].vec.y, regs[bIdx].vec.z );
				const simd_float3 c = simd_cross( a, b );
				out.vec = simd_make_float4( c.x, c.y, c.z, 0.0f );
				break;
			}
			case NodeKind::Normalize: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "in" );
				const simd_float4 x = regs[xIdx].vec;
				const PinType t = vg.nodes[xIdx].outputType;
				if ( t == PinType::Vec2 ) {
					const float l = std::sqrt( x.x * x.x + x.y * x.y );
					out.vec = l > 1e-6f ? simd_make_float4( x.x / l, x.y / l, 0.0f, 0.0f )
										: simd_make_float4( 1.0f, 0.0f, 0.0f, 0.0f );
				} else if ( t == PinType::Vec3 ) {
					const simd_float3 nv = mgSafeNorm3( simd_make_float3( x.x, x.y, x.z ) );
					out.vec = simd_make_float4( nv.x, nv.y, nv.z, 0.0f );
				} else {
					const float l = std::sqrt( simd_dot( x, x ) );
					out.vec = l > 1e-6f ? ( x * ( 1.0f / l ) ) : simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f );
				}
				break;
			}
			case NodeKind::FresnelSchlick: {
				const float c = mgSat( getFloat( fn, "cos_theta", 1.0f, "a" ) );
				const float fp = mgPow5( 1.0f - c );
				const uint32_t fIdx = findResolvedInputAlias( fn, "f0", "b" );
				const simd_float4 f0 = regs[fIdx].vec;
				out.vec = simd_make_float4( f0.x + ( 1.0f - f0.x ) * fp, f0.y + ( 1.0f - f0.y ) * fp,
											f0.z + ( 1.0f - f0.z ) * fp, 0.0f );
				break;
			}
			case NodeKind::Remap: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "in" );
				const simd_float4 x = regs[xIdx].vec;
				const float inMin = n.auxA[0];
				const float inMax = n.auxA[1];
				const float outMin = n.auxA[2];
				const float outMax = n.auxA[3];
				auto remap1 = [&]( float v ) noexcept -> float {
					float t = mgSafeDiv( v - inMin, inMax - inMin );
					if ( n.clampOutput )
						t = mgSat( t );
					return outMin + ( outMax - outMin ) * t;
				};
				out.vec = simd_make_float4( remap1( x.x ), remap1( x.y ), remap1( x.z ), remap1( x.w ) );
				break;
			}
			case NodeKind::ValueNoise3D: {
				const simd_float3 p = getVec3( fn, "pos", inPos );
				const float freq = getFloat( fn, "frequency", n.auxA[0] );
				out.vec = simd_make_float4( mgValueNoise3D( p, freq ), 0.0f, 0.0f, 0.0f );
				break;
			}
			case NodeKind::FbmNoise3D: {
				const simd_float3 p = getVec3( fn, "pos", inPos );
				const float freq = getFloat( fn, "frequency", n.auxA[0] );
				const uint32_t oct = n.octaves > 0u ? n.octaves : cfg.defaultNoiseOctaves;
				out.vec = simd_make_float4( mgFbmNoise3D( p, freq, oct, n.auxA[1], n.auxA[2] ), 0.0f, 0.0f, 0.0f );
				break;
			}
			case NodeKind::VoronoiCells: {
				const simd_float3 p = getVec3( fn, "pos", inPos );
				const float freq = getFloat( fn, "frequency", n.auxA[0] );
				const simd_float3 v = mgVoronoiCells3D( p, freq, n.auxA[1] );
				out.vec = simd_make_float4( v.x, v.y, v.z, 0.0f );
				break;
			}
			case NodeKind::NormalMapPerturb: {
				const simd_float3 tn = getVec3( fn, "tangent_normal", mgF3( 0.0f, 0.0f, 1.0f ), "normal_map" );
				const float str = getFloat( fn, "strength", n.auxA[0] );
				const simd_float3 bn = mgSafeNorm3( getVec3( fn, "base_normal", inN ) );
				const simd_float3 pn = mgNormalMapPerturb( bn, inT, tanSign, tn, str, n.decodeNormalUnorm01 );
				out.vec = simd_make_float4( pn.x, pn.y, pn.z, 0.0f );
				break;
			}
			case NodeKind::TriplanarBlend: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "sample_x" );
				const uint32_t yIdx = findResolvedInputAlias( fn, "y", "sample_y" );
				const uint32_t zIdx = findResolvedInputAlias( fn, "z", "sample_z" );
				const simd_float3 nrm = mgSafeNorm3( getVec3( fn, "normal", inN ) );
				const float sh = std::clamp( getFloat( fn, "sharpness", n.auxA[0] ), 0.25f, 32.0f );
				const float wx = mgSafePow( std::fabs( nrm.x ), sh );
				const float wy = mgSafePow( std::fabs( nrm.y ), sh );
				const float wz = mgSafePow( std::fabs( nrm.z ), sh );
				const float invS = 1.0f / std::max( wx + wy + wz, 1e-6f );
				out.vec = regs[xIdx].vec * ( wx * invS ) + regs[yIdx].vec * ( wy * invS ) +
						  regs[zIdx].vec * ( wz * invS );
				break;
			}

			// ---- Physical Substrate BSDF Slabs ----
			case NodeKind::DiffuseLambert: {
				const simd_float3 alb = getVec3( fn, "albedo", mgF3( n.value[0], n.value[1], n.value[2] ) );
				checkNonNeg( fn, alb );
				const simd_float3 N = mgSafeNorm3( getVec3( fn, "normal", inN ) );
				const float ndotl = std::max( simd_dot( N, inL ), 0.0f );
				const simd_float3 aPos = mgMax3( alb, mgF3( 0.0f, 0.0f, 0.0f ) );
				out.slab.brdfRadiance = ndotl > 1e-5f ? ( aPos * ( kMgInvPi * ndotl ) ) : mgF3( 0.0f, 0.0f, 0.0f );
				out.slab.dirAlbedo = aPos;
				out.slab.baseAlbedo = aPos;
				out.slab.f0 = mgF3( 0.04f, 0.04f, 0.04f );
				out.slab.shadingNormal = N;
				out.slab.roughness = 1.0f;
				out.slab.ior = cfg.defaultDielectricIor;
				break;
			}
			case NodeKind::DiffuseOrenNayar: {
				const simd_float3 alb = getVec3( fn, "albedo", mgF3( n.value[0], n.value[1], n.value[2] ) );
				checkNonNeg( fn, alb );
				const float r = mgSat( getFloat( fn, "roughness", n.auxB[0] ) );
				const simd_float3 N = mgSafeNorm3( getVec3( fn, "normal", inN ) );
				const float ndotv = std::max( simd_dot( N, inV ), 1e-4f );
				const float ndotl = std::max( simd_dot( N, inL ), 0.0f );
				const simd_float3 aPos = mgMax3( alb, mgF3( 0.0f, 0.0f, 0.0f ) );
				const float A = 1.0f / ( kMgPi + ( kMgPi * 0.5f - ( 2.0f / 3.0f ) ) * r );
				const float B = r * A;
				const float s = simd_dot( inL, inV ) - ndotl * ndotv;
				const float t = ( s > 0.0f ) ? std::max( ndotl, ndotv ) : 1.0f;
				const float fOn = std::max( A + B * ( s / std::max( t, 1e-4f ) ), 0.0f );
				out.slab.brdfRadiance = ndotl > 1e-5f ? ( aPos * ( fOn * ndotl ) ) : mgF3( 0.0f, 0.0f, 0.0f );
				out.slab.dirAlbedo = aPos;
				out.slab.baseAlbedo = aPos;
				out.slab.f0 = mgF3( 0.04f, 0.04f, 0.04f );
				out.slab.shadingNormal = N;
				out.slab.roughness = r;
				out.slab.ior = cfg.defaultDielectricIor;
				break;
			}
			case NodeKind::MicrofacetGGX: {
				const simd_float3 col =
					getVec3( fn, "base_color", mgF3( n.value[0], n.value[1], n.value[2] ), "albedo" );
				checkNonNeg( fn, col );
				const float r = std::clamp( getFloat( fn, "roughness", n.auxB[0] ), cfg.minRoughness, 1.0f );
				const float met = mgSat( getFloat( fn, "metallic", n.auxB[1] ) );
				const float aniso = std::clamp( getFloat( fn, "anisotropy", n.auxB[2] ), -0.95f, 0.95f );
				const float ior = std::max( getFloat( fn, "ior", n.auxB[3] ), 1.001f );
				const simd_float3 N = mgSafeNorm3( getVec3( fn, "normal", inN ) );

				simd_float3 T{}, B{};
				mgBuildTbn( N, inT, tanSign, T, B );
				const float ndotv = std::max( simd_dot( N, inV ), 1e-4f );
				const float ndotl = std::max( simd_dot( N, inL ), 0.0f );
				const simd_float3 cPos = mgMax3( col, mgF3( 0.0f, 0.0f, 0.0f ) );
				const float f0d = ( ( ior - 1.0f ) / ( ior + 1.0f ) ) * ( ( ior - 1.0f ) / ( ior + 1.0f ) );
				const simd_float3 f0 = mgMix3( mgF3( f0d, f0d, f0d ), cPos, met );

				float ax = 0.01f;
				float ay = 0.01f;
				{
					const float a = std::max( r * r, 0.0025f );
					const float aspect = std::sqrt( std::max( 1.0f - 0.9f * std::fabs( aniso ), 0.1f ) );
					if ( aniso >= 0.0f ) {
						ax = std::clamp( a / aspect, 0.0025f, 1.0f );
						ay = std::clamp( a * aspect, 0.0025f, 1.0f );
					} else {
						ax = std::clamp( a * aspect, 0.0025f, 1.0f );
						ay = std::clamp( a / aspect, 0.0025f, 1.0f );
					}
				}

				const simd_float3 vLoc = mgF3( simd_dot( inV, T ), simd_dot( inV, B ), ndotv );
				const float nlEval = std::max( ndotl, 1e-5f );
				const simd_float3 lLoc = mgF3( simd_dot( inL, T ), simd_dot( inL, B ), nlEval );
				const simd_float3 hLoc = mgSafeNorm3( vLoc + lLoc );
				const float vdoth = mgSat( simd_dot( vLoc, hLoc ) );

				const float hx = hLoc.x / ax;
				const float hy = hLoc.y / ay;
				const float dDen = hx * hx + hy * hy + hLoc.z * hLoc.z;
				const float D = 1.0f / std::max( kMgPi * ax * ay * dDen * dDen, 1e-8f );
				const float lamV =
					0.5f *
					( std::sqrt( 1.0f + ( ( ax * vLoc.x ) * ( ax * vLoc.x ) + ( ay * vLoc.y ) * ( ay * vLoc.y ) ) /
											( vLoc.z * vLoc.z ) ) -
					  1.0f );
				const float lamL =
					0.5f *
					( std::sqrt( 1.0f + ( ( ax * lLoc.x ) * ( ax * lLoc.x ) + ( ay * lLoc.y ) * ( ay * lLoc.y ) ) /
											( lLoc.z * lLoc.z ) ) -
					  1.0f );
				const float Vis = 1.0f / std::max( ( 1.0f + lamV + lamL ) * 4.0f * vLoc.z * lLoc.z, 1e-7f );
				const simd_float3 F = f0 + ( mgF3( 1.0f, 1.0f, 1.0f ) - f0 ) * mgPow5( 1.0f - vdoth );

				// Exact U-curve-safe anisotropic energy bound (strictly E <= 1.0 for all aniso in [-1, +1],
				// including grazing mu=0.05 where Ess(r, mu) is non-monotonic in r, while exact when aniso==0!):
				const float rX = mgSat( std::sqrt( ax ) );
				const float rY = mgSat( std::sqrt( ay ) );
				const float rGeom = mgSat( std::sqrt( std::sqrt( ax * ay ) ) );
				const float essV = std::max( { mgGgxEss( rX, ndotv ), mgGgxEss( rY, ndotv ), mgGgxEss( rGeom, ndotv ) } );
				const float essL = std::max( { mgGgxEss( rX, nlEval ), mgGgxEss( rY, nlEval ), mgGgxEss( rGeom, nlEval ) } );
				const float fp5V = std::max( { mgGgxFp5( rX, ndotv ), mgGgxFp5( rY, ndotv ), mgGgxFp5( rGeom, ndotv ) } );
				const float fp5L = std::max( { mgGgxFp5( rX, nlEval ), mgGgxFp5( rY, nlEval ), mgGgxFp5( rGeom, nlEval ) } );
				const float eAvgMin = std::min( mgGgxEavg( rX ), mgGgxEavg( rY ) );
				const float eAvg = mgGgxEavgAniso( ax, ay );
				const float fp5Avg = mgGgxFp5AvgAniso( ax, ay );
				const float kMs = 0.80f + ( 0.985f - 0.80f ) * mgSmoothstep( 0.04f, 0.24f, rGeom );
				const simd_float3 f0Safe = mgMin3( f0, mgF3( 1.0f, 1.0f, 1.0f ) );
				const simd_float3 fAvg = f0Safe + ( mgF3( 1.0f, 1.0f, 1.0f ) - f0Safe ) * ( 1.0f / 21.0f );
				const simd_float3 fMs = ( fAvg * fAvg * ( kMs * eAvgMin ) ) /
										mgMax3( mgF3( 1.0f, 1.0f, 1.0f ) - fAvg * ( 1.0f - eAvgMin ),
												mgF3( 1e-4f, 1e-4f, 1e-4f ) );
				const float msGeom =
					( ( 1.0f - essV ) * ( 1.0f - essL ) ) * ( kMgInvPi / std::max( 1.0f - eAvgMin, 1e-3f ) );
				const simd_float3 spec = F * ( D * Vis ) + fMs * msGeom;

				const simd_float3 eSpecV =
					mgMax3( f0 * essV + ( mgF3( 1.0f, 1.0f, 1.0f ) - f0 ) * fp5V + fMs * ( 1.0f - essV ),
							mgF3( 0.0f, 0.0f, 0.0f ) );
				const simd_float3 eSpecL =
					mgMax3( f0 * essL + ( mgF3( 1.0f, 1.0f, 1.0f ) - f0 ) * fp5L + fMs * ( 1.0f - essL ),
							mgF3( 0.0f, 0.0f, 0.0f ) );
				const simd_float3 eSpecAvg =
					mgMax3( f0 * eAvg + ( mgF3( 1.0f, 1.0f, 1.0f ) - f0 ) * fp5Avg + fMs * ( 1.0f - eAvg ),
							mgF3( 0.0f, 0.0f, 0.0f ) );
				const simd_float3 eSpecVc = mgMin3( eSpecV, mgF3( 1.0f, 1.0f, 1.0f ) );
				const simd_float3 eSpecLc = mgMin3( eSpecL, mgF3( 1.0f, 1.0f, 1.0f ) );
				const simd_float3 eSpecAvgc = mgMin3( eSpecAvg, mgF3( 0.999f, 0.999f, 0.999f ) );

				const float diffW = ( 1.0f - met ) * 0.980f;
				const simd_float3 diff =
					cPos * ( diffW * kMgInvPi ) * ( mgF3( 1.0f, 1.0f, 1.0f ) - eSpecVc ) *
					( mgF3( 1.0f, 1.0f, 1.0f ) - eSpecLc ) /
					mgMax3( mgF3( 1.0f, 1.0f, 1.0f ) - eSpecAvgc, mgF3( 1e-3f, 1e-3f, 1e-3f ) );

				out.slab.brdfRadiance = ndotl > 1e-5f
											? mgMax3( ( spec + diff ) * ndotl, mgF3( 0.0f, 0.0f, 0.0f ) )
											: mgF3( 0.0f, 0.0f, 0.0f );
				out.slab.dirAlbedo = eSpecV + cPos * diffW * ( mgF3( 1.0f, 1.0f, 1.0f ) - eSpecVc );
				out.slab.baseAlbedo = cPos;
				out.slab.f0 = f0;
				out.slab.shadingNormal = N;
				out.slab.roughness = r;
				out.slab.metallic = met;
				out.slab.ior = ior;
				if ( met > 0.5f )
					out.slab.flags |= kMatOutFlagConductor;
				if ( std::fabs( aniso ) > 0.05f )
					out.slab.flags |= kMatOutFlagAnisotropic;
				break;
			}
			case NodeKind::ClearcoatSlab: {
				const float ior = std::max( getFloat( fn, "ior", n.auxB[0] ), 1.001f );
				const float r = std::clamp( getFloat( fn, "roughness", n.auxB[1] ), cfg.minRoughness, 1.0f );
				const float w = std::max( getFloat( fn, "weight", n.auxB[2] ), 0.0f );
				const simd_float3 tint = getVec3( fn, "tint", mgF3( n.value[0], n.value[1], n.value[2] ) );
				checkNonNeg( fn, tint );
				if ( diag != nullptr && w > 1.0f + cfg.whiteFurnaceAlbedoTolerance ) {
					diag->maxRawAlbedoViolation = std::max( diag->maxRawAlbedoViolation, w );
					if ( diag->offendingNode.empty() )
						diag->offendingNode = fn.diagnosticPath;
				}
				const simd_float3 N = mgSafeNorm3( getVec3( fn, "normal", inN ) );
				const float ndotv = std::max( simd_dot( N, inV ), 1e-4f );
				const float ndotl = std::max( simd_dot( N, inL ), 0.0f );
				const simd_float3 H = mgSafeNorm3( inV + inL );
				const float ndoth = mgSat( simd_dot( N, H ) );
				const float vdoth = mgSat( simd_dot( inV, H ) );
				const float f0c = ( ( ior - 1.0f ) / ( ior + 1.0f ) ) * ( ( ior - 1.0f ) / ( ior + 1.0f ) );
				const float a = std::max( r * r, 0.0025f );
				const float rEff = std::sqrt( a );
				const float a2 = a * a;
				const float denom = ndoth * ndoth * ( a2 - 1.0f ) + 1.0f;
				const float D = a2 / std::max( kMgPi * denom * denom, 1e-8f );
				const float nlSafe = std::max( ndotl, 1e-5f );
				const float gv = nlSafe * std::sqrt( ndotv * ndotv * ( 1.0f - a2 ) + a2 );
				const float gl = ndotv * std::sqrt( nlSafe * nlSafe * ( 1.0f - a2 ) + a2 );
				const float Vis = 0.5f / std::max( gv + gl, 1e-7f );
				const float Fc = f0c + ( 1.0f - f0c ) * mgPow5( 1.0f - vdoth );
				const float essV = mgGgxEss( rEff, ndotv );
				const float fp5V = mgGgxFp5( rEff, ndotv );
				const float essL = mgGgxEss( rEff, nlSafe );
				const float fp5L = mgGgxFp5( rEff, nlSafe );
				const float eCoatV = w * ( f0c * essV + ( 1.0f - f0c ) * fp5V );
				const float eCoatL = w * ( f0c * essL + ( 1.0f - f0c ) * fp5L );
				const float coatSpec = w * Fc * D * Vis;
				out.slab.brdfRadiance = ndotl > 1e-5f ? mgF3( coatSpec * ndotl, coatSpec * ndotl, coatSpec * ndotl )
													  : mgF3( 0.0f, 0.0f, 0.0f );
				out.slab.dirAlbedo = mgF3( eCoatV, eCoatV, eCoatV );
				out.slab.transmittance = mgMax3( tint, mgF3( 0.0f, 0.0f, 0.0f ) ) * mgSat( 1.0f - std::max( eCoatV, eCoatL ) );
				out.slab.baseAlbedo = mgMax3( tint, mgF3( 0.0f, 0.0f, 0.0f ) );
				out.slab.f0 = mgF3( f0c, f0c, f0c );
				out.slab.shadingNormal = N;
				out.slab.roughness = r;
				out.slab.ior = ior;
				out.slab.flags = kMatOutFlagClearcoat;
				break;
			}
			case NodeKind::ClothSheenCharlie: {
				const simd_float3 col =
					getVec3( fn, "sheen_color", mgF3( n.value[0], n.value[1], n.value[2] ), "color" );
				checkNonNeg( fn, col );
				const float r = std::clamp( getFloat( fn, "roughness", n.auxB[0] ), 0.05f, 1.0f );
				const float w = std::max( getFloat( fn, "weight", n.auxB[1] ), 0.0f );
				if ( diag != nullptr && w > 1.0f + cfg.whiteFurnaceAlbedoTolerance ) {
					diag->maxRawAlbedoViolation = std::max( diag->maxRawAlbedoViolation, w );
					if ( diag->offendingNode.empty() )
						diag->offendingNode = fn.diagnosticPath;
				}
				const simd_float3 N = mgSafeNorm3( getVec3( fn, "normal", inN ) );
				const float ndotv = std::max( simd_dot( N, inV ), 1e-4f );
				const float ndotl = std::max( simd_dot( N, inL ), 0.0f );
				const float nlSafe = std::max( ndotl, 1e-5f );
				const simd_float3 H = mgSafeNorm3( inV + inL );
				const float ndoth = mgSat( simd_dot( N, H ) );
				const float alpha = std::clamp( r * r, 0.04f, 1.0f );
				const float invA = 1.0f / alpha;
				const float sin2h = std::max( 1.0f - ndoth * ndoth, 1e-6f );
				const float D = ( 2.0f + invA ) * mgSafePow( sin2h, 0.5f * invA ) / kMgTwoPi;
				const float lamV = mgCharlieLambda( ndotv, r );
				const float lamL = mgCharlieLambda( nlSafe, r );
				const float Vis = 1.0f / std::max( 4.0f * ndotv * nlSafe * ( 1.0f + lamV + lamL ), 1e-4f );
				const float eShV = mgCharlieDirAlbedo( r, ndotv );
				const float eShL = mgCharlieDirAlbedo( r, nlSafe );
				const simd_float3 cPos = mgMax3( col, mgF3( 0.0f, 0.0f, 0.0f ) );
				const float lobe = w * D * Vis;
				out.slab.brdfRadiance = ndotl > 1e-5f ? ( cPos * ( lobe * ndotl ) ) : mgF3( 0.0f, 0.0f, 0.0f );
				out.slab.dirAlbedo = cPos * ( w * eShV );
				const float atten = mgSat( 1.0f - w * std::max( eShV, eShL ) );
				out.slab.transmittance = mgF3( atten, atten, atten );
				out.slab.baseAlbedo = cPos;
				out.slab.f0 = mgF3( 0.04f, 0.04f, 0.04f );
				out.slab.shadingNormal = N;
				out.slab.roughness = r;
				out.slab.ior = cfg.defaultDielectricIor;
				out.slab.flags = kMatOutFlagSheen;
				break;
			}
			case NodeKind::SubsurfaceProfile: {
				const simd_float3 alb = getVec3( fn, "albedo", mgF3( n.value[0], n.value[1], n.value[2] ) );
				checkNonNeg( fn, alb );
				const simd_float3 st = getVec3( fn, "scatter_tint", mgF3( n.auxA[0], n.auxA[1], n.auxA[2] ) );
				const float radMm = std::max( getFloat( fn, "scatter_radius_mm", n.auxB[0] ), 0.0f );
				const float w = mgSat( getFloat( fn, "weight", n.auxB[2] ) );
				const simd_float3 N = mgSafeNorm3( getVec3( fn, "normal", inN ) );
				const float rawNdotL = simd_dot( N, inL );
				const float ndotl = std::max( rawNdotL, 0.0f );
				const float wrap = std::clamp( radMm / ( radMm + 12.0f ), 0.0f, 0.45f );
				const float wrapTerm = std::max( 0.0f, ( rawNdotL + wrap ) / ( ( 1.0f + wrap ) * ( 1.0f + wrap ) ) );
				const simd_float3 aPos = mgMax3( alb, mgF3( 0.0f, 0.0f, 0.0f ) );
				const simd_float3 tClamped = mgMin3( mgMax3( st, mgF3( 0.0f, 0.0f, 0.0f ) ), mgF3( 1.0f, 1.0f, 1.0f ) );
				const simd_float3 sssTint = mgMix3( mgF3( 1.0f, 1.0f, 1.0f ), tClamped, w * mgSat( 1.0f - ndotl ) * 0.5f );
				const float effNdotL = ndotl + ( wrapTerm - ndotl ) * w;
				out.slab.brdfRadiance = aPos * sssTint * ( kMgInvPi * effNdotL );
				out.slab.dirAlbedo = aPos;
				out.slab.baseAlbedo = aPos;
				out.slab.f0 = mgF3( 0.028f, 0.028f, 0.028f );
				out.slab.shadingNormal = N;
				out.slab.roughness = 0.55f;
				out.slab.ior = 1.40f;
				out.slab.flags = kMatOutFlagSubsurface;
				break;
			}
			case NodeKind::DielectricTransmission: {
				const simd_float3 tint = getVec3( fn, "tint", mgF3( n.value[0], n.value[1], n.value[2] ) );
				checkNonNeg( fn, tint );
				const simd_float3 sigma = getVec3( fn, "absorption_sigma", mgF3( n.auxA[0], n.auxA[1], n.auxA[2] ) );
				if ( diag != nullptr && ( sigma.x < -1e-5f || sigma.y < -1e-5f || sigma.z < -1e-5f ) ) {
					diag->hadNegativeParam = true;
					if ( diag->offendingNode.empty() )
						diag->offendingNode = fn.diagnosticPath;
				}
				const float ior = std::max( getFloat( fn, "ior", n.auxB[0] ), 1.001f );
				const float r = std::clamp( getFloat( fn, "roughness", n.auxB[1] ), cfg.minRoughness, 1.0f );
				const float thickM = std::max( getFloat( fn, "thickness_m", n.auxB[2] ), 0.0f );
				const simd_float3 N = mgSafeNorm3( getVec3( fn, "normal", inN ) );
				const float ndotv = std::max( simd_dot( N, inV ), 1e-4f );
				const float ndotl = std::max( simd_dot( N, inL ), 0.0f );
				const simd_float3 H = mgSafeNorm3( inV + inL );
				const float ndoth = mgSat( simd_dot( N, H ) );
				const float vdoth = mgSat( simd_dot( inV, H ) );
				const float f0 = ( ( ior - 1.0f ) / ( ior + 1.0f ) ) * ( ( ior - 1.0f ) / ( ior + 1.0f ) );
				const float a = std::max( r * r, 0.0025f );
				const float rEff = std::sqrt( a );
				const float a2 = a * a;
				const float denom = ndoth * ndoth * ( a2 - 1.0f ) + 1.0f;
				const float D = a2 / std::max( kMgPi * denom * denom, 1e-8f );
				const float nlSafe = std::max( ndotl, 1e-5f );
				const float gv = nlSafe * std::sqrt( ndotv * ndotv * ( 1.0f - a2 ) + a2 );
				const float gl = ndotv * std::sqrt( nlSafe * nlSafe * ( 1.0f - a2 ) + a2 );
				const float Vis = 0.5f / std::max( gv + gl, 1e-7f );
				const float F = f0 + ( 1.0f - f0 ) * mgPow5( 1.0f - vdoth );
				const float eReflV = f0 * mgGgxEss( rEff, ndotv ) + ( 1.0f - f0 ) * mgGgxFp5( rEff, ndotv );
				const float sin2T = std::max( 1.0f - ndotv * ndotv, 0.0f ) / ( ior * ior );
				const float cosT = std::sqrt( std::max( 1.0f - sin2T, 0.04f ) );
				const float pathM = thickM / cosT;
				const simd_float3 sPos = mgMax3( sigma, mgF3( 0.0f, 0.0f, 0.0f ) );
				const simd_float3 beer = simd_make_float3( std::exp( -std::clamp( sPos.x * pathM, 0.0f, 60.0f ) ),
														   std::exp( -std::clamp( sPos.y * pathM, 0.0f, 60.0f ) ),
														   std::exp( -std::clamp( sPos.z * pathM, 0.0f, 60.0f ) ) );
				const simd_float3 tPos = mgMax3( tint, mgF3( 0.0f, 0.0f, 0.0f ) );
				const float specVal = F * D * Vis;
				out.slab.brdfRadiance = ndotl > 1e-5f ? mgF3( specVal * ndotl, specVal * ndotl, specVal * ndotl )
													  : mgF3( 0.0f, 0.0f, 0.0f );
				out.slab.dirAlbedo = mgF3( eReflV, eReflV, eReflV );
				out.slab.transmittance = tPos * beer * ( 1.0f - mgSat( eReflV ) );
				out.slab.transmissionWeight = 1.0f - mgSat( eReflV );
				out.slab.baseAlbedo = tPos;
				out.slab.f0 = mgF3( f0, f0, f0 );
				out.slab.shadingNormal = N;
				out.slab.roughness = r;
				out.slab.ior = ior;
				out.slab.flags = kMatOutFlagTransmission;
				break;
			}
			case NodeKind::ThinFilmIridescence: {
				const float dNm = std::max( getFloat( fn, "thickness_nm", n.auxB[0] ), 0.0f );
				const float filmIor = std::max( getFloat( fn, "film_ior", n.auxB[1] ), 1.001f );
				const float subIor = std::max( getFloat( fn, "substrate_ior", n.auxB[2] ), 1.001f );
				const float r = std::clamp( getFloat( fn, "roughness", n.auxB[3] ), cfg.minRoughness, 1.0f );
				const float w = std::max( getFloat( fn, "weight", n.auxA[0] ), 0.0f );
				if ( diag != nullptr && w > 1.0f + cfg.whiteFurnaceAlbedoTolerance ) {
					diag->maxRawAlbedoViolation = std::max( diag->maxRawAlbedoViolation, w );
					if ( diag->offendingNode.empty() )
						diag->offendingNode = fn.diagnosticPath;
				}
				const simd_float3 N = mgSafeNorm3( getVec3( fn, "normal", inN ) );
				const float ndotv = std::max( simd_dot( N, inV ), 1e-4f );
				const float ndotl = std::max( simd_dot( N, inL ), 0.0f );
				const float nlSafe = std::max( ndotl, 1e-5f );
				const simd_float3 H = mgSafeNorm3( inV + inL );
				const float ndoth = mgSat( simd_dot( N, H ) );
				const float vdoth = mgSat( simd_dot( inV, H ) );
				const float a = std::max( r * r, 0.0025f );
				const float rEff = std::sqrt( a );
				const float a2 = a * a;
				const float denom = ndoth * ndoth * ( a2 - 1.0f ) + 1.0f;
				const float D = a2 / std::max( kMgPi * denom * denom, 1e-8f );
				const float gv = nlSafe * std::sqrt( ndotv * ndotv * ( 1.0f - a2 ) + a2 );
				const float gl = ndotv * std::sqrt( nlSafe * nlSafe * ( 1.0f - a2 ) + a2 );
				const float Vis = 0.5f / std::max( gv + gl, 1e-7f );
				const simd_float3 fAiryH = mgAiryReflectanceRgb( vdoth, dNm, filmIor, subIor );
				const simd_float3 fAiryV = mgAiryReflectanceRgb( ndotv, dNm, filmIor, subIor );
				const simd_float3 fAiryL = mgAiryReflectanceRgb( nlSafe, dNm, filmIor, subIor );
				const float bndV = mgAiryConstructiveBound( ndotv, filmIor, subIor );
				const float bndL = mgAiryConstructiveBound( nlSafe, filmIor, subIor );
				const float rBlend = mgSat( rEff * 3.0f );
				const float essV = mgGgxEss( rEff, ndotv );
				const float essL = mgGgxEss( rEff, nlSafe );
				const simd_float3 eV = mgMix3( fAiryV, mgF3( bndV, bndV, bndV ), rBlend ) * ( w * essV );
				const simd_float3 eL = mgMix3( fAiryL, mgF3( bndL, bndL, bndL ), rBlend ) * ( w * essL );
				out.slab.brdfRadiance = ndotl > 1e-5f ? ( fAiryH * ( w * D * Vis * ndotl ) ) : mgF3( 0.0f, 0.0f, 0.0f );
				out.slab.dirAlbedo = eV;
				out.slab.transmittance = mgMax3( mgF3( 1.0f, 1.0f, 1.0f ) - mgMax3( eV, eL ), mgF3( 0.0f, 0.0f, 0.0f ) );
				out.slab.baseAlbedo = fAiryV;
				out.slab.f0 = fAiryV;
				out.slab.shadingNormal = N;
				out.slab.roughness = r;
				out.slab.ior = filmIor;
				out.slab.flags = kMatOutFlagThinFilm;
				break;
			}
			case NodeKind::Emission: {
				const simd_float3 col = getVec3( fn, "color", mgF3( n.value[0], n.value[1], n.value[2] ) );
				const float inten = std::max( getFloat( fn, "intensity", n.auxB[0] ), 0.0f );
				out.slab.brdfRadiance = mgF3( 0.0f, 0.0f, 0.0f );
				out.slab.emission = mgMax3( col, mgF3( 0.0f, 0.0f, 0.0f ) ) * inten;
				out.slab.dirAlbedo = mgF3( 0.0f, 0.0f, 0.0f );
				out.slab.transmittance = mgF3( 1.0f, 1.0f, 1.0f ); // Transparent additive emitter
				out.slab.shadingNormal = inN;
				out.slab.flags = kMatOutFlagEmissive;
				break;
			}
			case NodeKind::SlabOver: {
				const uint32_t topIdx = findResolvedInput( fn, "top" );
				const uint32_t botIdx = findResolvedInput( fn, "bottom" );
				const float cov = mgSat( getFloat( fn, "coverage", n.auxB[0], "weight" ) );
				const CpuBsdfSlab& top = regs[topIdx].slab;
				const CpuBsdfSlab& bot = regs[botIdx].slab;

				const simd_float3 eTop = top.dirAlbedo;
				const simd_float3 tEff =
					mgMin3( mgMax3( top.transmittance, mgF3( 0.0f, 0.0f, 0.0f ) ),
							mgMax3( mgF3( 1.0f, 1.0f, 1.0f ) - eTop, mgF3( 0.0f, 0.0f, 0.0f ) ) );
				const float topReflMax = mgSat( std::max( { eTop.x, eTop.y, eTop.z } ) );

				CpuBsdfSlab over{};
				over.brdfRadiance = top.brdfRadiance + tEff * bot.brdfRadiance;
				over.emission = top.emission + tEff * bot.emission;
				over.dirAlbedo = eTop + tEff * bot.dirAlbedo;
				over.transmittance = tEff * bot.transmittance;
				over.baseAlbedo = mgMix3( bot.baseAlbedo, top.baseAlbedo, topReflMax );
				over.f0 = mgMix3( bot.f0, top.f0, topReflMax );
				over.shadingNormal = mgSafeNorm3( mgMix3( bot.shadingNormal, top.shadingNormal, topReflMax ) );
				over.roughness = bot.roughness + ( top.roughness - bot.roughness ) * std::max( topReflMax, 0.25f );
				over.metallic = bot.metallic * ( 1.0f - topReflMax );
				over.ior = top.ior > 1.001f ? top.ior : bot.ior;
				over.transmissionWeight = std::max( top.transmissionWeight, bot.transmissionWeight );
				over.opacity = std::max( top.opacity, bot.opacity );
				over.thermalEmissivity = bot.thermalEmissivity + ( top.thermalEmissivity - bot.thermalEmissivity ) * 0.5f;
				over.thermalConductivity = bot.thermalConductivity;
				over.acousticAbsorption = bot.acousticAbsorption;
				over.acousticScattering = bot.acousticScattering;
				over.friction = bot.friction;
				over.restitution = bot.restitution;
				over.flags = top.flags | bot.flags;

				out.slab.brdfRadiance = mgMix3( bot.brdfRadiance, over.brdfRadiance, cov );
				out.slab.emission = mgMix3( bot.emission, over.emission, cov );
				out.slab.dirAlbedo = mgMix3( bot.dirAlbedo, over.dirAlbedo, cov );
				out.slab.transmittance = mgMix3( bot.transmittance, over.transmittance, cov );
				out.slab.baseAlbedo = mgMix3( bot.baseAlbedo, over.baseAlbedo, cov );
				out.slab.f0 = mgMix3( bot.f0, over.f0, cov );
				out.slab.shadingNormal = mgSafeNorm3( mgMix3( bot.shadingNormal, over.shadingNormal, cov ) );
				out.slab.roughness = bot.roughness + ( over.roughness - bot.roughness ) * cov;
				out.slab.metallic = bot.metallic + ( over.metallic - bot.metallic ) * cov;
				out.slab.ior = bot.ior + ( over.ior - bot.ior ) * cov;
				out.slab.transmissionWeight = bot.transmissionWeight + ( over.transmissionWeight - bot.transmissionWeight ) * cov;
				out.slab.opacity = bot.opacity + ( over.opacity - bot.opacity ) * cov;
				out.slab.thermalEmissivity = bot.thermalEmissivity + ( over.thermalEmissivity - bot.thermalEmissivity ) * cov;
				out.slab.thermalConductivity = bot.thermalConductivity;
				out.slab.acousticAbsorption = bot.acousticAbsorption;
				out.slab.acousticScattering = bot.acousticScattering;
				out.slab.friction = bot.friction;
				out.slab.restitution = bot.restitution;
				out.slab.flags = over.flags;
				break;
			}
			case NodeKind::SlabMix: {
				const uint32_t aIdx = findResolvedInputAlias( fn, "a", "slab_a" );
				const uint32_t bIdx = findResolvedInputAlias( fn, "b", "slab_b" );
				const float t = mgSat( getFloat( fn, "factor", n.auxB[0], "t" ) );
				const CpuBsdfSlab& a = regs[aIdx].slab;
				const CpuBsdfSlab& b = regs[bIdx].slab;
				out.slab.brdfRadiance = mgMix3( a.brdfRadiance, b.brdfRadiance, t );
				out.slab.emission = mgMix3( a.emission, b.emission, t );
				out.slab.dirAlbedo = mgMix3( a.dirAlbedo, b.dirAlbedo, t );
				out.slab.transmittance = mgMix3( a.transmittance, b.transmittance, t );
				out.slab.baseAlbedo = mgMix3( a.baseAlbedo, b.baseAlbedo, t );
				out.slab.f0 = mgMix3( a.f0, b.f0, t );
				out.slab.shadingNormal = mgSafeNorm3( mgMix3( a.shadingNormal, b.shadingNormal, t ) );
				out.slab.roughness = a.roughness + ( b.roughness - a.roughness ) * t;
				out.slab.metallic = a.metallic + ( b.metallic - a.metallic ) * t;
				out.slab.ior = a.ior + ( b.ior - a.ior ) * t;
				out.slab.transmissionWeight = a.transmissionWeight + ( b.transmissionWeight - a.transmissionWeight ) * t;
				out.slab.opacity = a.opacity + ( b.opacity - a.opacity ) * t;
				out.slab.thermalEmissivity = a.thermalEmissivity + ( b.thermalEmissivity - a.thermalEmissivity ) * t;
				out.slab.thermalConductivity = a.thermalConductivity + ( b.thermalConductivity - a.thermalConductivity ) * t;
				out.slab.acousticAbsorption = a.acousticAbsorption + ( b.acousticAbsorption - a.acousticAbsorption ) * t;
				out.slab.acousticScattering = a.acousticScattering + ( b.acousticScattering - a.acousticScattering ) * t;
				out.slab.friction = a.friction + ( b.friction - a.friction ) * t;
				out.slab.restitution = a.restitution + ( b.restitution - a.restitution ) * t;
				out.slab.flags = a.flags | b.flags;
				break;
			}
			case NodeKind::PhysicalCouplingOutput: {
				const uint32_t bIdx = findResolvedInput( fn, "bsdf" );
				CpuBsdfSlab s = regs[bIdx].slab;
				if ( findResolvedInput( fn, "normal" ) != UINT32_MAX ) {
					s.shadingNormal = mgSafeNorm3( getVec3( fn, "normal", s.shadingNormal ) );
				}
				if ( findResolvedInput( fn, "emission" ) != UINT32_MAX ) {
					s.emission = s.emission + mgMax3( getVec3( fn, "emission", mgF3( 0.0f, 0.0f, 0.0f ) ),
													  mgF3( 0.0f, 0.0f, 0.0f ) );
					s.flags |= kMatOutFlagEmissive;
				}
				s.opacity = mgSat( getFloat( fn, "opacity", s.opacity ) );
				s.thermalEmissivity = mgSat( getFloat( fn, "thermal_emissivity", n.coupling.thermalEmissivity ) );
				s.thermalConductivity = std::max( getFloat( fn, "thermal_conductivity", n.coupling.thermalConductivity ), 0.0f );
				s.acousticAbsorption = mgSat( getFloat( fn, "acoustic_absorption", n.coupling.acousticAbsorption ) );
				s.acousticScattering = mgSat( getFloat( fn, "acoustic_scattering", n.coupling.acousticScattering ) );
				s.friction = std::clamp( getFloat( fn, "friction", n.coupling.friction ), 0.0f, 2.0f );
				s.restitution = mgSat( getFloat( fn, "restitution", n.coupling.restitution ) );
				out.slab = s;
				break;
			}
			case NodeKind::SubgraphGroup:
			case NodeKind::SubgraphInput:
			case NodeKind::SubgraphOutput:
			case NodeKind::OslScript:
				break;
		}
		regs[idx] = out;
	}

	const CpuBsdfSlab& s = regs[vg.outputNodeIdx].slab;
	MaterialEvalOutput res{};
	const float maxDirAlb = std::max( { s.dirAlbedo.x, s.dirAlbedo.y, s.dirAlbedo.z } );
	const float maxEnergySum = std::max( { s.dirAlbedo.x + s.transmittance.x, s.dirAlbedo.y + s.transmittance.y,
										   s.dirAlbedo.z + s.transmittance.z } );
	float flagBitsFloat = 0.0f;
	std::memcpy( &flagBitsFloat, &s.flags, sizeof( uint32_t ) );

	res.brdfRadianceAndAlpha = simd_make_float4( s.brdfRadiance.x, s.brdfRadiance.y, s.brdfRadiance.z, s.opacity );
	res.emissionAndThroughput = simd_make_float4( s.emission.x, s.emission.y, s.emission.z, maxDirAlb );
	res.shadingNormalAndRoughness =
		simd_make_float4( s.shadingNormal.x, s.shadingNormal.y, s.shadingNormal.z, s.roughness );
	res.baseAlbedoAndMetallic = simd_make_float4( s.baseAlbedo.x, s.baseAlbedo.y, s.baseAlbedo.z, s.metallic );
	res.specularF0AndIor = simd_make_float4( s.f0.x, s.f0.y, s.f0.z, s.ior );
	res.transmissionAndThickness =
		simd_make_float4( s.transmittance.x, s.transmittance.y, s.transmittance.z, s.transmissionWeight );
	res.thermalAcoustic =
		simd_make_float4( s.thermalEmissivity, s.thermalConductivity, s.acousticAbsorption, s.acousticScattering );
	res.mechanicalAndFlags = simd_make_float4( s.friction, s.restitution, maxEnergySum, flagBitsFloat );

	if ( diag != nullptr ) {
		const float checkVals[] = {
			res.brdfRadianceAndAlpha.x, res.brdfRadianceAndAlpha.y, res.brdfRadianceAndAlpha.z,
			res.emissionAndThroughput.x, res.emissionAndThroughput.y, res.emissionAndThroughput.z,
			res.emissionAndThroughput.w, res.transmissionAndThickness.x, res.transmissionAndThickness.y,
			res.transmissionAndThickness.z,
		};
		for ( float v : checkVals ) {
			if ( !std::isfinite( v ) ) {
				diag->hadNonFinite = true;
			}
		}
	}
	return res;
}

// Analytical + 3-Strategy Balance-Heuristic MIS Numerical White-Furnace Energy Conservation Audit
[[nodiscard]] inline GraphResult<WhiteFurnaceGraphAudit>
runWhiteFurnaceGraphAudit( const ValidatedGraph& vg, const MaterialGraphCompilerConfig& cfg ) {
	WhiteFurnaceGraphAudit audit{};
	const uint32_t angleSteps = std::max<uint32_t>( cfg.whiteFurnaceAngleSteps, 2u );
	const uint32_t nSamplesReq = std::max<uint32_t>( cfg.whiteFurnaceHemisphereSamples, 16u );
	const float maxAllowed = 1.0f + cfg.whiteFurnaceAlbedoTolerance;

	struct SpatialProbe {
		simd_float3 pos;
		simd_float2 uv;
		float texProbe;
	};
	const std::array<SpatialProbe, 3> probes = { {
		{ mgF3( 1.3f, 2.7f, 0.4f ), simd_make_float2( 0.25f, 0.75f ), 0.50f },
		{ mgF3( 7.1f, -3.4f, 1.8f ), simd_make_float2( 0.80f, 0.20f ), 0.90f },
		{ mgF3( -4.5f, 5.2f, 0.1f ), simd_make_float2( 0.50f, 0.50f ), 0.15f },
	} };

	audit.evaluatedProbes = static_cast<uint32_t>( probes.size() );
	audit.evaluatedAngles = angleSteps;
	audit.minObservedRadiance = 1e9f;

	// Representative sharpest lobe roughness from active BSDF slabs for 2nd MIS strategy
	const float sharpA = std::max( vg.minLobeRoughness * vg.minLobeRoughness, 0.0025f );
	const float baseAEst = std::max( vg.maxBaseRoughness * vg.maxBaseRoughness, 0.0025f );
	const bool useSharpStrategy = ( sharpA < baseAEst * 0.85f );

	// Low-discrepancy Hammersley (1D stratified + Van der Corput base-2) QMC eliminates Cartesian
	// grid aliasing (N unique radial u1 projections instead of sqrt(N)) at identical sample cost,
	// while cosine-weighted hemisphere sampling gives zero variance on Lambertian diffuse lobes.
	auto radicalInverseVdC = []( uint32_t bits ) noexcept -> float {
		bits = ( bits << 16u ) | ( bits >> 16u );
		bits = ( ( bits & 0x55555555u ) << 1u ) | ( ( bits & 0xAAAAAAAAu ) >> 1u );
		bits = ( ( bits & 0x33333333u ) << 2u ) | ( ( bits & 0xCCCCCCCCu ) >> 2u );
		bits = ( ( bits & 0x0F0F0F0Fu ) << 4u ) | ( ( bits & 0xF0F0F0F0u ) >> 4u );
		bits = ( ( bits & 0x00FF00FFu ) << 8u ) | ( ( bits & 0xFF00FF00u ) >> 8u );
		return float( bits ) * 2.3283064365386963e-10f;
	};

	const uint32_t nBase = std::max<uint32_t>( static_cast<uint32_t>( float( nSamplesReq ) * 0.50f ), 32u );
	const uint32_t nSharp =
		useSharpStrategy ? std::max<uint32_t>( static_cast<uint32_t>( float( nSamplesReq ) * 0.20f ), 16u ) : 0u;
	const uint32_t nHemi = std::max<uint32_t>(
		static_cast<uint32_t>( float( nSamplesReq ) * ( useSharpStrategy ? 0.30f : 0.50f ) ), 32u );
	const uint32_t nTotal = nBase + nSharp + nHemi;
	audit.hemisphereSamplesPerAngle = nTotal;

	for ( uint32_t pi = 0u; pi < probes.size(); ++pi ) {
		const SpatialProbe& pr = probes[pi];

		// First evaluate shading normal at probe so hemisphere integration uses the material's local shading frame!
		MaterialEvalInput frameIn{};
		frameIn.worldPosAndTime = simd_make_float4( pr.pos.x, pr.pos.y, pr.pos.z, 0.5f );
		frameIn.worldNormalAndSign = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
		frameIn.worldTangentAndRough = simd_make_float4( 1.0f, 0.0f, 0.0f, 0.0f );
		frameIn.viewDirAndNdotV = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f );
		frameIn.lightDirAndDist = simd_make_float4( 0.0f, 0.0f, 1.0f, 10.0f );
		frameIn.uv0AndUv1 = simd_make_float4( pr.uv.x, pr.uv.y, pr.uv.x, pr.uv.y );
		frameIn.vertexColor = simd_make_float4( 1.0f, 1.0f, 1.0f, 1.0f );
		frameIn.instanceParams = simd_make_float4( 0.5f, 0.5f, 0.5f, 0.5f );

		CpuEvalDiagnostics probeDiag{};
		const MaterialEvalOutput refOut = evaluateGraphCpu( vg, cfg, frameIn, nullptr, pr.texProbe, &probeDiag );
		if ( probeDiag.hadNonFinite ) {
			return graphErr<WhiteFurnaceGraphAudit>( GraphErrorCode::EnergyConservationViolation, vg.graphName,
													 "White-Furnace audit detected non-finite BSDF output" );
		}
		if ( probeDiag.hadNegativeParam ) {
			return graphErr<WhiteFurnaceGraphAudit>( GraphErrorCode::EnergyConservationViolation,
													 probeDiag.offendingNode.empty() ? vg.graphName : probeDiag.offendingNode,
													 "White-Furnace audit rejected negative physical albedo/absorption" );
		}
		if ( probeDiag.maxRawAlbedoViolation > maxAllowed ) {
			std::ostringstream oss;
			oss << "Analytical White-Furnace violation: slab albedo/reflectance " << probeDiag.maxRawAlbedoViolation
				<< " exceeds 1.0 + tolerance (" << maxAllowed << ")";
			return graphErr<WhiteFurnaceGraphAudit>(
				GraphErrorCode::EnergyConservationViolation,
				probeDiag.offendingNode.empty() ? vg.graphName : probeDiag.offendingNode, oss.str() );
		}

		const simd_float3 sN = mgSafeNorm3( simd_make_float3( refOut.shadingNormalAndRoughness.x,
															  refOut.shadingNormalAndRoughness.y,
															  refOut.shadingNormalAndRoughness.z ) );
		const simd_float3 gN = mgF3( 0.0f, 0.0f, 1.0f );
		const bool multiNormal = ( simd_dot( sN, gN ) < 0.9995f );
		simd_float3 sT{}, sB{};
		mgBuildTbn( sN, mgF3( 1.0f, 0.0f, 0.0f ), 1.0f, sT, sB );
		simd_float3 gT{}, gB{};
		mgBuildTbn( gN, mgF3( 1.0f, 0.0f, 0.0f ), 1.0f, gT, gB );

		// Refine MIS base roughness from live evaluated probe roughness (handles wired procedural roughnesses)
		const float evalRough = std::clamp( refOut.shadingNormalAndRoughness.w, cfg.minRoughness, 1.0f );
		const float evalA = std::max( evalRough * evalRough, 0.0025f );
		const float signedAniso = std::clamp( vg.dominantSignedAnisotropy, -0.95f, 0.95f );
		const float evalAsp = std::sqrt( std::max( 1.0f - 0.9f * std::fabs( signedAniso ), 0.1f ) );
		const float probeAx = ( signedAniso >= 0.0f ) ? std::clamp( evalA / evalAsp, 0.0025f, 1.0f )
													  : std::clamp( evalA * evalAsp, 0.0025f, 1.0f );
		const float probeAy = ( signedAniso >= 0.0f ) ? std::clamp( evalA * evalAsp, 0.0025f, 1.0f )
													  : std::clamp( evalA / evalAsp, 0.0025f, 1.0f );

		for ( uint32_t ai = 0u; ai < angleSteps; ++ai ) {
			const float frac = float( ai ) / float( angleSteps - 1u );
			const float mu = 0.05f + frac * 0.95f;
			const float sinV = std::sqrt( std::max( 1.0f - mu * mu, 0.0f ) );
			const engine::materials::SubF3 vLoc{ sinV, 0.0f, mu };
			const simd_float3 vWorld = mgSafeNorm3( sT * sinV + sN * mu );
			const engine::materials::SubF3 vGeomLoc{
				simd_dot( vWorld, gT ), simd_dot( vWorld, gB ), std::max( simd_dot( vWorld, gN ), 1e-4f )
			};

			// Pass A: Analytical check at this viewing angle
			MaterialEvalInput aIn = frameIn;
			aIn.viewDirAndNdotV = simd_make_float4( vWorld.x, vWorld.y, vWorld.z, 0.0f );
			aIn.lightDirAndDist = simd_make_float4( vWorld.x, vWorld.y, vWorld.z, 10.0f );
			CpuEvalDiagnostics angDiag{};
			const MaterialEvalOutput aOut = evaluateGraphCpu( vg, cfg, aIn, nullptr, pr.texProbe, &angDiag );
			if ( angDiag.hadNonFinite ) {
				return graphErr<WhiteFurnaceGraphAudit>( GraphErrorCode::EnergyConservationViolation, vg.graphName,
														 "White-Furnace analytical pass detected non-finite output" );
			}
			const float anaAlb = aOut.emissionAndThroughput.w;
			const float energySum = aOut.mechanicalAndFlags.z;
			audit.maxAnalyticalAlbedo = std::max( audit.maxAnalyticalAlbedo, anaAlb );
			audit.maxEnergyBudgetSum = std::max( audit.maxEnergyBudgetSum, energySum );
			if ( anaAlb > maxAllowed || energySum > maxAllowed ) {
				std::ostringstream oss;
				oss << "Analytical White-Furnace energy gain detected: dirAlbedo=" << anaAlb
					<< ", energyBudget=" << energySum << " > " << maxAllowed << " at cosTheta=" << mu;
				return graphErr<WhiteFurnaceGraphAudit>( GraphErrorCode::EnergyConservationViolation, vg.graphName,
														 oss.str() );
			}

			// Pass B: Numerical Multi-Strategy Hammersley QMC + Cosine-Weighted MIS Quadrature
			// Adaptive variance refinement: runs at configured nSamplesReq first; if a borderline angle
			// falls inside the low-sample Monte Carlo variance band (maxAllowed, maxAllowed + 0.05],
			// re-integrates that angle at max(nSamplesReq * 4, 512) QMC samples so genuine violations
			// always fail while strictly conserving BSDFs never suffer low-sample false rejections.
			if ( pi == 2u && ai > 0u && ai + 1u < angleSteps ) {
				continue;
			}
			auto integrateAngleQmc = [&]( uint32_t budget ) -> GraphResult<float> {
				const uint32_t bBase = std::max<uint32_t>( static_cast<uint32_t>( float( budget ) * 0.50f ), 32u );
				const uint32_t bSharp =
					useSharpStrategy ? std::max<uint32_t>( static_cast<uint32_t>( float( budget ) * 0.20f ), 16u ) : 0u;
				const uint32_t bHemi = std::max<uint32_t>(
					static_cast<uint32_t>( float( budget ) * ( useSharpStrategy ? 0.30f : 0.50f ) ), 32u );
				const uint32_t bGeomSharp = ( multiNormal && useSharpStrategy ) ? bSharp : 0u;
				const uint32_t bGeomHemi = multiNormal ? bHemi : 0u;
				const uint32_t bTotal = bBase + bSharp + bGeomSharp + bHemi + bGeomHemi;
				const float wB = float( bBase ) / float( bTotal );
				const float wS = float( bSharp ) / float( bTotal );
				const float wGS = float( bGeomSharp ) / float( bTotal );
				const float wH = float( bHemi ) / float( bTotal );
				const float wGH = float( bGeomHemi ) / float( bTotal );

				simd_float3 accum = mgF3( 0.0f, 0.0f, 0.0f );
				for ( uint32_t sIdx = 0u; sIdx < bTotal; ++sIdx ) {
					simd_float3 lWorld{};
					if ( sIdx < bBase ) {
						const float u1 = ( float( sIdx ) + 0.5f ) / float( bBase );
						const float u2 = radicalInverseVdC( sIdx + 17u );
						const auto h = engine::materials::brdf_detail::sampleGgxVndf( vLoc, probeAx, probeAy, u1, u2 );
						const float vdh = vLoc.x * h.x + vLoc.y * h.y + vLoc.z * h.z;
						const engine::materials::SubF3 lLoc{ 2.0f * vdh * h.x - vLoc.x, 2.0f * vdh * h.y - vLoc.y,
															 2.0f * vdh * h.z - vLoc.z };
						lWorld = mgSafeNorm3( sT * lLoc.x + sB * lLoc.y + sN * lLoc.z );
					} else if ( sIdx < bBase + bSharp ) {
						const uint32_t loc = sIdx - bBase;
						const float u1 = ( float( loc ) + 0.5f ) / float( bSharp );
						const float u2 = radicalInverseVdC( loc + 131u );
						const auto h = engine::materials::brdf_detail::sampleGgxVndf( vLoc, sharpA, sharpA, u1, u2 );
						const float vdh = vLoc.x * h.x + vLoc.y * h.y + vLoc.z * h.z;
						const engine::materials::SubF3 lLoc{ 2.0f * vdh * h.x - vLoc.x, 2.0f * vdh * h.y - vLoc.y,
															 2.0f * vdh * h.z - vLoc.z };
						lWorld = mgSafeNorm3( sT * lLoc.x + sB * lLoc.y + sN * lLoc.z );
					} else if ( sIdx < bBase + bSharp + bGeomSharp ) {
						const uint32_t loc = sIdx - bBase - bSharp;
						const float u1 = ( float( loc ) + 0.5f ) / float( bGeomSharp );
						const float u2 = radicalInverseVdC( loc + 263u );
						const auto h =
							engine::materials::brdf_detail::sampleGgxVndf( vGeomLoc, sharpA, sharpA, u1, u2 );
						const float vdh = vGeomLoc.x * h.x + vGeomLoc.y * h.y + vGeomLoc.z * h.z;
						const engine::materials::SubF3 lG{ 2.0f * vdh * h.x - vGeomLoc.x,
														   2.0f * vdh * h.y - vGeomLoc.y,
														   2.0f * vdh * h.z - vGeomLoc.z };
						lWorld = mgSafeNorm3( gT * lG.x + gB * lG.y + gN * lG.z );
					} else if ( sIdx < bBase + bSharp + bGeomSharp + bHemi ) {
						const uint32_t loc = sIdx - bBase - bSharp - bGeomSharp;
						const float u1 = ( float( loc ) + 0.5f ) / float( bHemi );
						const float u2 = radicalInverseVdC( loc + 389u );
						const float rDisk = std::sqrt( mgSat( u1 ) );
						const float cosT = std::sqrt( std::max( 1.0f - u1, 0.0f ) );
						const float phi = kMgTwoPi * u2;
						lWorld = mgSafeNorm3( sT * ( rDisk * std::cos( phi ) ) + sB * ( rDisk * std::sin( phi ) ) +
											  sN * cosT );
					} else {
						const uint32_t loc = sIdx - bBase - bSharp - bGeomSharp - bHemi;
						const float u1 = ( float( loc ) + 0.5f ) / float( bGeomHemi );
						const float u2 = radicalInverseVdC( loc + 521u );
						const float rDisk = std::sqrt( mgSat( u1 ) );
						const float cosT = std::sqrt( std::max( 1.0f - u1, 0.0f ) );
						const float phi = kMgTwoPi * u2;
						lWorld = mgSafeNorm3( gT * ( rDisk * std::cos( phi ) ) + gB * ( rDisk * std::sin( phi ) ) +
											  gN * cosT );
					}

					const engine::materials::SubF3 lLoc{ simd_dot( lWorld, sT ), simd_dot( lWorld, sB ),
														 simd_dot( lWorld, sN ) };
					const engine::materials::SubF3 lGeomLoc{ simd_dot( lWorld, gT ), simd_dot( lWorld, gB ),
															 simd_dot( lWorld, gN ) };
					if ( lLoc.z <= 1e-5f && lGeomLoc.z <= 1e-5f ) {
						continue;
					}

					const float pBase =
						lLoc.z > 1e-5f ? engine::materials::brdf_detail::pdfGgxVndf( vLoc, lLoc, probeAx, probeAy )
									   : 0.0f;
					const float pSharp =
						( useSharpStrategy && lLoc.z > 1e-5f )
							? engine::materials::brdf_detail::pdfGgxVndf( vLoc, lLoc, sharpA, sharpA )
							: 0.0f;
					const float pGeomSharp =
						( multiNormal && useSharpStrategy && lGeomLoc.z > 1e-5f )
							? engine::materials::brdf_detail::pdfGgxVndf( vGeomLoc, lGeomLoc, sharpA, sharpA )
							: 0.0f;
					const float pHemi = lLoc.z > 1e-5f ? ( lLoc.z * kMgInvPi ) : 0.0f;
					const float pGeomHemi = ( multiNormal && lGeomLoc.z > 1e-5f ) ? ( lGeomLoc.z * kMgInvPi ) : 0.0f;
					const float pMix = wH * pHemi + wGH * pGeomHemi + wB * pBase + wS * pSharp + wGS * pGeomSharp;
					if ( pMix <= 1e-8f ) {
						continue;
					}

					aIn.lightDirAndDist = simd_make_float4( lWorld.x, lWorld.y, lWorld.z, 10.0f );
					const MaterialEvalOutput sOut = evaluateGraphCpu( vg, cfg, aIn, nullptr, pr.texProbe );
					const simd_float3 fNdotL = simd_make_float3(
						sOut.brdfRadianceAndAlpha.x, sOut.brdfRadianceAndAlpha.y, sOut.brdfRadianceAndAlpha.z );
					if ( !std::isfinite( fNdotL.x ) || !std::isfinite( fNdotL.y ) || !std::isfinite( fNdotL.z ) ) {
						return graphErr<float>( GraphErrorCode::EnergyConservationViolation, vg.graphName,
												"Non-finite BSDF sample in numerical White-Furnace quadrature" );
					}
					const float minCh = std::min( { fNdotL.x, fNdotL.y, fNdotL.z } );
					audit.minObservedRadiance = std::min( audit.minObservedRadiance, minCh );
					if ( minCh < -1e-5f ) {
						return graphErr<float>( GraphErrorCode::EnergyConservationViolation, vg.graphName,
												"Negative BSDF radiance detected in White-Furnace audit" );
					}
					accum += fNdotL * ( 1.0f / pMix );
				}
				const simd_float3 eNum = accum * ( 1.0f / float( bTotal ) );
				return graphOk<float>( std::max( { eNum.x, eNum.y, eNum.z } ) );
			};

			auto qmcRes = integrateAngleQmc( nSamplesReq );
			if ( !qmcRes ) {
				return graphErr<WhiteFurnaceGraphAudit>( qmcRes.error().code, qmcRes.error().nodePath,
														 qmcRes.error().message );
			}
			float maxNum = qmcRes.value();
			if ( maxNum > maxAllowed && maxNum <= maxAllowed + 0.05f && nSamplesReq < 512u ) {
				auto refinedRes = integrateAngleQmc( std::max<uint32_t>( nSamplesReq * 4u, 512u ) );
				if ( !refinedRes ) {
					return graphErr<WhiteFurnaceGraphAudit>( refinedRes.error().code, refinedRes.error().nodePath,
															 refinedRes.error().message );
				}
				maxNum = refinedRes.value();
			}
			audit.maxNumericalAlbedo = std::max( audit.maxNumericalAlbedo, maxNum );
			if ( maxNum > maxAllowed ) {
				std::ostringstream oss;
				oss << "Numerical White-Furnace violation: integrated directional albedo E=" << maxNum
					<< " exceeds 1.0 + tolerance (" << maxAllowed << ") at cosTheta=" << mu;
				return graphErr<WhiteFurnaceGraphAudit>( GraphErrorCode::EnergyConservationViolation, vg.graphName,
														 oss.str() );
			}
		}
	}

	if ( audit.minObservedRadiance > 1e8f ) {
		audit.minObservedRadiance = 0.0f;
	}
	audit.passed = true;
	audit.diagnostic = "PASS";
	return graphOk<WhiteFurnaceGraphAudit>( std::move( audit ) );
}

} // namespace detail

// ============================================================================
// 8. Deterministic Standalone Metal 3.1 Code Generator + FIPS 180-4 SHA-256
// ============================================================================

namespace detail {

[[nodiscard]] inline std::string metalTypeName( PinType t ) {
	switch ( t ) {
		case PinType::Float:
			return "float";
		case PinType::Vec2:
			return "float2";
		case PinType::Vec3:
			return "float3";
		case PinType::Vec4:
			return "float4";
		case PinType::BsdfSlab:
			return "EvalBsdfSlab";
		case PinType::MaterialOutput:
			return "MaterialEvalOutput";
	}
	return "float";
}

[[nodiscard]] inline std::string castExprToType( const std::string& expr, PinType from, PinType to ) {
	if ( from == to ) {
		return expr;
	}
	if ( from == PinType::Float ) {
		return metalTypeName( to ) + "( " + expr + " )";
	}
	return expr;
}

inline void emitLut33x17( std::ostringstream& os, const char* name, const float* full33x17 ) {
	os << "constant float " << name << "[561] = {\n";
	for ( uint32_t r = 0u; r < 33u; ++r ) {
		os << "\t";
		for ( uint32_t m = 0u; m < 17u; ++m ) {
			os << formatMetalFloat( full33x17[r * 17u + m] );
			if ( r < 32u || m < 16u ) {
				os << ", ";
			}
		}
		os << "\n";
	}
	os << "};\n\n";
}

inline void emitLut33( std::ostringstream& os, const char* name, const float* full33 ) {
	os << "constant float " << name << "[33] = {\n\t";
	for ( uint32_t r = 0u; r < 33u; ++r ) {
		os << formatMetalFloat( full33[r] );
		if ( r < 32u ) {
			os << ", ";
			if ( ( r & 7u ) == 7u ) {
				os << "\n\t";
			}
		}
	}
	os << "\n};\n";
}

inline void emitCharlieLut17( std::ostringstream& os ) {
	os << "constant float kMgCharlieLut[17] = { ";
	for ( uint32_t i = 0u; i < 17u; ++i ) {
		os << formatMetalFloat( engine::materials::sub_detail::kCharlieSheenLut[i] );
		if ( i < 16u ) {
			os << ", ";
		}
	}
	os << " };\n\n";
}

inline void emitMetal31Preamble( std::ostringstream& os, bool usesTextures ) {
	os << "// Auto-generated standalone Metal 3.1 Layered BSDF Material Shader\n";
	os << "// Compiles cleanly under: -std=metal3.1 -fmetal-math-mode=safe -Werror\n";
	os << "// Emits evalMaterial_<name>, materialTileShade_<name>,\n";
	os << "//       materialVisTileShadePrimary_<name>, materialVisTileShadeOverflow_<name>\n";
	os << "#include <metal_stdlib>\n";
	os << "using namespace metal;\n\n";

	// Canonical ABI constants & explicit GpuScene (cm) -> Material (m) unit boundary
	os << "__attribute__((unused)) constant constexpr float kCmToMeters = 0.01f;\n"
	   << "__attribute__((unused)) constant constexpr float kMetersToCm = 100.0f;\n"
	   << "__attribute__((unused)) constant constexpr float kMgPi = 3.14159265358979323846f;\n"
	   << "__attribute__((unused)) constant constexpr float kMgTwoPi = 6.28318530717958647692f;\n"
	   << "__attribute__((unused)) constant constexpr float kMgInvPi = 0.31830988618379067154f;\n"
	   << "enum : uint {\n"
	   << "\tkMgFlagConductor = 1u << 0u,\n"
	   << "\tkMgFlagClearcoat = 1u << 1u,\n"
	   << "\tkMgFlagSheen = 1u << 2u,\n"
	   << "\tkMgFlagSubsurface = 1u << 3u,\n"
	   << "\tkMgFlagThinFilm = 1u << 4u,\n"
	   << "\tkMgFlagTransmission = 1u << 5u,\n"
	   << "\tkMgFlagAnisotropic = 1u << 6u,\n"
	   << "\tkMgFlagEmissive = 1u << 7u,\n"
	   << "\tkMgFlagTextureError = 1u << 8u,\n"
	   << "\tkMgTileFlagOverrideTime = 1u << 0u,\n"
	   << "\tkMgTileFlagHasTextureArray = 1u << 1u,\n"
	   << "\tkMgTileFlagSceneUnitsCm = 1u << 2u,\n"
	   << "\tkMgTileFlagHasEvalStatusBuf = 1u << 3u,\n"
	   << "\tkMgTileFlagHasInstanceTable = 1u << 4u,\n"
	   << "\tkMatTexFlagBound = 1u << 0u,\n"
	   << "\tkMatTexFlagResident = 1u << 1u,\n"
	   << "\tkMatTexFlagOrckMipBound = 1u << 2u,\n"
	   << "\tkMatTexFlagSrgb = 1u << 3u,\n"
	   << "\tkMatTexFlagBoundAndResident = kMatTexFlagBound | kMatTexFlagResident,\n"
	   << "\tkMatEvalOk = 0u,\n"
	   << "\tkMatEvalErrUnboundTexture = 1u,\n"
	   << "\tkMatEvalErrInvalidSlice = 2u,\n"
	   << "\tkMatEvalErrNonResidentMip = 3u,\n"
	   << "\tkVisTriIdBits = 12u,\n"
	   << "\tkVisTriIdMask = 0x00000FFFu,\n"
	   << "\tkVisClusterIdMask = 0x000FFFFFu,\n"
	   << "\tkVisFlagHasInstanceTable = 1u << 8u,\n"
	   << "\tkVisInstFlagNoCastShadow = 1u << 1u,\n"
	   << "};\n\n"
	   << "inline float3 mg_sceneCmToMaterialMeters( float3 posCm ) { return posCm * kCmToMeters; }\n"
	   << "inline float mg_sceneDistCmToMaterialMeters( float distCm ) { return distCm * kCmToMeters; }\n\n";

	// Canonical ABI structs (bit-identical to C++20 MaterialGraphCompiler.hpp & BindlessResidencyAndVisBuffer.h)
	os << "struct MaterialEvalInput {\n"
	   << "\tfloat4 worldPosAndTime;\n"
	   << "\tfloat4 worldNormalAndSign;\n"
	   << "\tfloat4 worldTangentAndRough;\n"
	   << "\tfloat4 viewDirAndNdotV;\n"
	   << "\tfloat4 lightDirAndDist;\n"
	   << "\tfloat4 uv0AndUv1;\n"
	   << "\tfloat4 uv0GradDxDy;\n"
	   << "\tfloat4 worldPosDxAndPad;\n"
	   << "\tfloat4 worldPosDyAndPad;\n"
	   << "\tfloat4 vertexColor;\n"
	   << "\tfloat4 instanceParams;\n"
	   << "};\n"
	   << "static_assert( sizeof( MaterialEvalInput ) == 176, \"MaterialEvalInput ABI\" );\n\n";

	os << "struct MaterialEvalOutput {\n"
	   << "\tfloat4 brdfRadianceAndAlpha;\n"
	   << "\tfloat4 emissionAndThroughput;\n"
	   << "\tfloat4 shadingNormalAndRoughness;\n"
	   << "\tfloat4 baseAlbedoAndMetallic;\n"
	   << "\tfloat4 specularF0AndIor;\n"
	   << "\tfloat4 transmissionAndThickness;\n"
	   << "\tfloat4 thermalAcoustic;\n"
	   << "\tfloat4 mechanicalAndFlags;\n"
	   << "};\n"
	   << "static_assert( sizeof( MaterialEvalOutput ) == 128, \"MaterialEvalOutput ABI\" );\n\n";

	os << "struct MaterialTileUniforms {\n"
	   << "\tuint sampleCount;\n"
	   << "\tuint tileWidth;\n"
	   << "\tuint tileHeight;\n"
	   << "\tuint materialId;\n"
	   << "\tfloat timeSec;\n"
	   << "\tfloat lightIntensity;\n"
	   << "\tuint flags;\n"
	   << "\tuint texBindingCount;\n"
	   << "\tfloat4 lightColorAndAmbient;\n"
	   << "\tfloat4 globalWeatherParams;\n"
	   << "};\n"
	   << "static_assert( sizeof( MaterialTileUniforms ) == 64, \"MaterialTileUniforms ABI\" );\n\n";

	os << "struct MaterialVisShadeUniforms {\n"
	   << "\tuint targetMaterialId;\n"
	   << "\tuint texBindingCount;\n"
	   << "\tuint flags;\n"
	   << "\tfloat timeSec;\n"
	   << "\tfloat4 lightDirAndIntensity;\n"
	   << "\tfloat4 lightColorAndAmbient;\n"
	   << "\tfloat4 globalWeatherParams;\n"
	   << "};\n"
	   << "static_assert( sizeof( MaterialVisShadeUniforms ) == 64, \"MaterialVisShadeUniforms ABI\" );\n\n";

	os << "struct alignas( 16 ) MaterialTextureSlotBinding {\n"
	   << "\tuint64_t gpuResourceIdOrOffset;\n"
	   << "\tuint arraySlice;\n"
	   << "\tuint width;\n"
	   << "\tuint height;\n"
	   << "\tuint residentMip;\n"
	   << "\tuint totalMips;\n"
	   << "\tuint flags;\n"
	   << "};\n"
	   << "static_assert( sizeof( MaterialTextureSlotBinding ) == 32, \"MaterialTextureSlotBinding ABI\" );\n\n";

	// Standalone VisBuffer ABI structs (bit-identical to Engine/Render/Frontier/BindlessResidencyAndVisBuffer.h)
	os << "struct alignas( 16 ) VisBufferMeshletGpu {\n"
	   << "\tfloat4 boundSphere;\n"
	   << "\tfloat4 normalCone;\n"
	   << "\tuint vertexOffset;\n"
	   << "\tuint primOffset;\n"
	   << "\tuint vertexCount;\n"
	   << "\tuint triCount;\n"
	   << "\tuint materialId;\n"
	   << "\tuint clusterId;\n"
	   << "\tfloat lodErrorPx;\n"
	   << "\tuint flags;\n"
	   << "};\n"
	   << "static_assert( sizeof( VisBufferMeshletGpu ) == 64, \"VisBufferMeshletGpu ABI\" );\n\n";

	os << "struct MaterialTileBinGpu {\n"
	   << "\tuint tileX;\n"
	   << "\tuint tileY;\n"
	   << "\tuint materialId;\n"
	   << "\tuint pixelMaskOrCount;\n"
	   << "};\n"
	   << "static_assert( sizeof( MaterialTileBinGpu ) == 16, \"MaterialTileBinGpu ABI\" );\n\n";

	os << "struct alignas( 16 ) VisBufferUniforms {\n"
	   << "\tfloat4x4 viewProj;\n"
	   << "\tfloat4x4 prevViewProj;\n"
	   << "\tfloat4x4 invViewProj;\n"
	   << "\tfloat4 frustumPlanes[6];\n"
	   << "\tfloat4 cameraPos;\n"
	   << "\tuint2 viewportDims;\n"
	   << "\tuint2 hiZDims;\n"
	   << "\tfloat swRasterMaxTriAreaPx2;\n"
	   << "\tfloat subpixelCullThresholdPx;\n"
	   << "\tfloat hiZDepthBias;\n"
	   << "\tuint clusterCount;\n"
	   << "\tuint hizMipCount;\n"
	   << "\tuint passIndex;\n"
	   << "\tuint tileSizePx;\n"
	   << "\tuint flags;\n"
	   << "\tuint maxSwMeshlets;\n"
	   << "\tuint maxHwMeshlets;\n"
	   << "\tuint maxTileBins;\n"
	   << "\tuint maxMaterialSlots;\n"
	   << "\tuint tilesX;\n"
	   << "\tuint tilesY;\n"
	   << "\tuint frameIndex;\n"
	   << "\tuint pad0;\n"
	   << "};\n"
	   << "static_assert( sizeof( VisBufferUniforms ) == 384, \"VisBufferUniforms ABI\" );\n\n";

	os << "struct alignas( 16 ) VisBufferVertexGpu {\n"
	   << "\tfloat4 posU;\n"
	   << "\tfloat4 normalV;\n"
	   << "};\n"
	   << "static_assert( sizeof( VisBufferVertexGpu ) == 32, \"VisBufferVertexGpu ABI\" );\n\n";

	os << "struct alignas( 16 ) VisBufferInstanceGpu {\n"
	   << "\tfloat4x4 worldFromLocal;\n"
	   << "\tfloat4x4 prevWorldFromLocal;\n"
	   << "\tuint materialSlotOverride;\n"
	   << "\tuint flags;\n"
	   << "\tuint entityId;\n"
	   << "\tuint pad0;\n"
	   << "};\n"
	   << "static_assert( sizeof( VisBufferInstanceGpu ) == 144, \"VisBufferInstanceGpu ABI\" );\n\n";

	os << "struct alignas( 16 ) MgSceneMaterialIdAbi {\n"
	   << "\tfloat4 baseColorFactor;\n"
	   << "\tfloat4 emissiveRoughness;\n"
	   << "\tuint materialId;\n"
	   << "\tuint surfaceDomain;\n"
	   << "\tuint flags;\n"
	   << "\tuint textureBindlessBase;\n"
	   << "\tfloat metallic;\n"
	   << "\tfloat alphaCutoff;\n"
	   << "\tfloat displacementScaleCm;\n"
	   << "\tuint pad0;\n"
	   << "};\n"
	   << "static_assert( sizeof( MgSceneMaterialIdAbi ) == 64, \"MgSceneMaterialIdAbi ABI\" );\n\n";

	os << "struct alignas( 16 ) MaterialFrameGBufferUniforms {\n"
	   << "\tfloat4x4 invViewProj;\n"
	   << "\tfloat4 cameraPosCmAndTime;\n"
	   << "\tfloat4 sunDirAndIntensity;\n"
	   << "\tuint targetMaterialId;\n"
	   << "\tuint texBindingCount;\n"
	   << "\tuint flags;\n"
	   << "\tuint pad0;\n"
	   << "};\n"
	   << "static_assert( sizeof( MaterialFrameGBufferUniforms ) == 112, \"MaterialFrameGBufferUniforms ABI\" );\n\n";

	os << "struct alignas( 16 ) MaterialVisGBufferUniforms {\n"
	   << "\tfloat4 sunDirAndIntensity;\n"
	   << "\tuint targetMaterialId;\n"
	   << "\tuint texBindingCount;\n"
	   << "\tuint gpuMaterialCount;\n"
	   << "\tuint flags;\n"
	   << "\tfloat timeSec;\n"
	   << "\tuint pad0;\n"
	   << "\tuint pad1;\n"
	   << "\tuint pad2;\n"
	   << "};\n"
	   << "static_assert( sizeof( MaterialVisGBufferUniforms ) == 48, \"MaterialVisGBufferUniforms ABI\" );\n\n";

	emitLut33x17( os, "kMgGgxEssLut", engine::materials::sub_detail::kGgxEssLut );
	emitLut33x17( os, "kMgGgxFp5Lut", engine::materials::sub_detail::kGgxFp5Lut );
	emitLut33( os, "kMgGgxEavgLut", engine::materials::sub_detail::kGgxEavgLut );
	emitLut33( os, "kMgGgxFp5AvgLut", engine::materials::sub_detail::kGgxFp5AvgLut );
	emitCharlieLut17( os );

	// Safe math helpers (100% -fmetal-math-mode=safe and -Werror clean)
	os << "inline float mg_pow5( float x ) {\n"
	   << "\tconst float x2 = x * x;\n"
	   << "\treturn x2 * x2 * x;\n"
	   << "}\n\n"
	   << "inline float mg_safeDiv( float a, float b ) {\n"
	   << "\tconst float denom = abs( b ) < 1e-6f ? ( b < 0.0f ? -1e-6f : 1e-6f ) : b;\n"
	   << "\treturn a / denom;\n"
	   << "}\n"
	   << "inline float2 mg_safeDiv( float2 a, float2 b ) {\n"
	   << "\treturn float2( mg_safeDiv( a.x, b.x ), mg_safeDiv( a.y, b.y ) );\n"
	   << "}\n"
	   << "inline float3 mg_safeDiv( float3 a, float3 b ) {\n"
	   << "\treturn float3( mg_safeDiv( a.x, b.x ), mg_safeDiv( a.y, b.y ), mg_safeDiv( a.z, b.z ) );\n"
	   << "}\n"
	   << "inline float4 mg_safeDiv( float4 a, float4 b ) {\n"
	   << "\treturn float4( mg_safeDiv( a.x, b.x ), mg_safeDiv( a.y, b.y ), mg_safeDiv( a.z, b.z ), mg_safeDiv( a.w, b.w ) );\n"
	   << "}\n\n"
	   << "inline float mg_safePow( float a, float b ) { return powr( max( a, 1e-7f ), b ); }\n"
	   << "inline float2 mg_safePow( float2 a, float2 b ) { return powr( max( a, float2( 1e-7f ) ), b ); }\n"
	   << "inline float3 mg_safePow( float3 a, float3 b ) { return powr( max( a, float3( 1e-7f ) ), b ); }\n"
	   << "inline float4 mg_safePow( float4 a, float4 b ) { return powr( max( a, float4( 1e-7f ) ), b ); }\n\n"
	   << "inline float mg_smoothstep( float e0, float e1, float x ) {\n"
	   << "\tconst float d = e1 - e0;\n"
	   << "\tif ( abs( d ) < 1e-12f ) { return x >= e1 ? 1.0f : 0.0f; }\n"
	   << "\tconst float t = clamp( ( x - e0 ) / d, 0.0f, 1.0f );\n"
	   << "\treturn t * t * ( 3.0f - 2.0f * t );\n"
	   << "}\n"
	   << "inline float2 mg_smoothstep( float e0, float e1, float2 x ) {\n"
	   << "\treturn float2( mg_smoothstep( e0, e1, x.x ), mg_smoothstep( e0, e1, x.y ) );\n"
	   << "}\n"
	   << "inline float3 mg_smoothstep( float e0, float e1, float3 x ) {\n"
	   << "\treturn float3( mg_smoothstep( e0, e1, x.x ), mg_smoothstep( e0, e1, x.y ), mg_smoothstep( e0, e1, x.z ) );\n"
	   << "}\n"
	   << "inline float4 mg_smoothstep( float e0, float e1, float4 x ) {\n"
	   << "\treturn float4( mg_smoothstep( e0, e1, x.x ), mg_smoothstep( e0, e1, x.y ), mg_smoothstep( e0, e1, x.z ), mg_smoothstep( e0, e1, x.w ) );\n"
	   << "}\n\n"
	   << "inline float2 mg_safeNorm( float2 v ) {\n"
	   << "\tconst float l2 = dot( v, v );\n"
	   << "\treturn l2 < 1e-12f ? float2( 1.0f, 0.0f ) : ( v * rsqrt( l2 ) );\n"
	   << "}\n"
	   << "inline float3 mg_safeNorm( float3 v ) {\n"
	   << "\tconst float l2 = dot( v, v );\n"
	   << "\treturn l2 < 1e-12f ? float3( 0.0f, 0.0f, 1.0f ) : ( v * rsqrt( l2 ) );\n"
	   << "}\n"
	   << "inline float4 mg_safeNorm( float4 v ) {\n"
	   << "\tconst float l2 = dot( v, v );\n"
	   << "\treturn l2 < 1e-12f ? float4( 0.0f, 0.0f, 1.0f, 0.0f ) : ( v * rsqrt( l2 ) );\n"
	   << "}\n\n"
	   << "inline float mg_fresnelSchlick( float c, float f0 ) {\n"
	   << "\treturn f0 + ( 1.0f - f0 ) * mg_pow5( 1.0f - clamp( c, 0.0f, 1.0f ) );\n"
	   << "}\n"
	   << "inline float3 mg_fresnelSchlick( float c, float3 f0 ) {\n"
	   << "\treturn f0 + ( float3( 1.0f ) - f0 ) * mg_pow5( 1.0f - clamp( c, 0.0f, 1.0f ) );\n"
	   << "}\n\n";

	// Analytical Perspective-Correct Barycentrics & Exact Screen-Space ddx / ddy
	// (Olano & Greer 1997 2D homogeneous rasterization, exact BindlessResidencyAndVisBuffer.h parity)
	os << "struct VisBarycentrics {\n"
	   << "\tfloat3 lambda;\n"
	   << "\tfloat3 ddx;\n"
	   << "\tfloat3 ddy;\n"
	   << "\tfloat depth;\n"
	   << "\tuint valid;\n"
	   << "};\n\n"
	   << "inline bool mg_visKeyIsValid( uint64_t key ) { return ( key >> 32u ) != 0ull; }\n"
	   << "inline uint mg_visUnpackClusterId( uint64_t key ) { return ( uint( key ) >> kVisTriIdBits ) & kVisClusterIdMask; }\n"
	   << "inline uint mg_visUnpackTriId( uint64_t key ) { return uint( key ) & kVisTriIdMask; }\n\n"
	   << "inline VisBarycentrics mg_visComputePerspectiveBarycentrics( float4 c0, float4 c1, float4 c2, float2 pixelCenterPx, float2 viewportSizePx ) {\n"
	   << "\tVisBarycentrics out;\n"
	   << "\tout.lambda = float3( 1.0f, 0.0f, 0.0f );\n"
	   << "\tout.ddx = float3( 0.0f );\n"
	   << "\tout.ddy = float3( 0.0f );\n"
	   << "\tout.depth = 0.0f;\n"
	   << "\tout.valid = 0u;\n"
	   << "\tif ( viewportSizePx.x <= 0.0f || viewportSizePx.y <= 0.0f ) { return out; }\n"
	   << "\tconst float m0 = max( max( abs( c0.x ), abs( c0.y ) ), abs( c0.w ) );\n"
	   << "\tconst float m1 = max( max( abs( c1.x ), abs( c1.y ) ), abs( c1.w ) );\n"
	   << "\tconst float m2 = max( max( abs( c2.x ), abs( c2.y ) ), abs( c2.w ) );\n"
	   << "\tconst float maxCoord = max( max( m0, m1 ), m2 );\n"
	   << "\tif ( maxCoord < 1e-12f ) { return out; }\n"
	   << "\tconst float invScale = 1.0f / maxCoord;\n"
	   << "\tconst float x0 = c0.x * invScale; const float y0 = c0.y * invScale; const float z0 = c0.z * invScale; const float w0 = c0.w * invScale;\n"
	   << "\tconst float x1 = c1.x * invScale; const float y1 = c1.y * invScale; const float z1 = c1.z * invScale; const float w1 = c1.w * invScale;\n"
	   << "\tconst float x2 = c2.x * invScale; const float y2 = c2.y * invScale; const float z2 = c2.z * invScale; const float w2 = c2.w * invScale;\n"
	   << "\tconst float a0 = y1 * w2 - w1 * y2; const float b0 = w1 * x2 - x1 * w2; const float k0 = x1 * y2 - y1 * x2;\n"
	   << "\tconst float a1 = y2 * w0 - w2 * y0; const float b1 = w2 * x0 - x2 * w0; const float k1 = x2 * y0 - y2 * x0;\n"
	   << "\tconst float a2 = y0 * w1 - w0 * y1; const float b2 = w0 * x1 - x0 * w1; const float k2 = x0 * y1 - y0 * x1;\n"
	   << "\tconst float detM = x0 * a0 + y0 * b0 + w0 * k0;\n"
	   << "\tif ( abs( detM ) < 1e-12f ) { return out; }\n"
	   << "\tconst float invVpX = 1.0f / viewportSizePx.x;\n"
	   << "\tconst float invVpY = 1.0f / viewportSizePx.y;\n"
	   << "\tconst float px = ( 2.0f * pixelCenterPx.x * invVpX ) - 1.0f;\n"
	   << "\tconst float py = 1.0f - ( 2.0f * pixelCenterPx.y * invVpY );\n"
	   << "\tconst float e0 = a0 * px + b0 * py + k0;\n"
	   << "\tconst float e1 = a1 * px + b1 * py + k1;\n"
	   << "\tconst float e2 = a2 * px + b2 * py + k2;\n"
	   << "\tconst float sumE = e0 + e1 + e2;\n"
	   << "\tif ( abs( sumE ) < 1e-12f ) { return out; }\n"
	   << "\tconst float invSumE = 1.0f / sumE;\n"
	   << "\tconst float l0 = e0 * invSumE; const float l1 = e1 * invSumE; const float l2 = e2 * invSumE;\n"
	   << "\tconst float wc = l0 * w0 + l1 * w1 + l2 * w2;\n"
	   << "\tif ( wc <= 1e-7f ) { return out; }\n"
	   << "\tconst float zc = l0 * z0 + l1 * z1 + l2 * z2;\n"
	   << "\tconst float dNdcX_dPx = 2.0f * invVpX;\n"
	   << "\tconst float dNdcY_dPy = -2.0f * invVpY;\n"
	   << "\tconst float de0_dx = a0 * dNdcX_dPx; const float de1_dx = a1 * dNdcX_dPx; const float de2_dx = a2 * dNdcX_dPx;\n"
	   << "\tconst float dSum_dx = de0_dx + de1_dx + de2_dx;\n"
	   << "\tconst float de0_dy = b0 * dNdcY_dPy; const float de1_dy = b1 * dNdcY_dPy; const float de2_dy = b2 * dNdcY_dPy;\n"
	   << "\tconst float dSum_dy = de0_dy + de1_dy + de2_dy;\n"
	   << "\tout.lambda = float3( l0, l1, l2 );\n"
	   << "\tout.ddx = float3( ( de0_dx - l0 * dSum_dx ) * invSumE, ( de1_dx - l1 * dSum_dx ) * invSumE, ( de2_dx - l2 * dSum_dx ) * invSumE );\n"
	   << "\tout.ddy = float3( ( de0_dy - l0 * dSum_dy ) * invSumE, ( de1_dy - l1 * dSum_dy ) * invSumE, ( de2_dy - l2 * dSum_dy ) * invSumE );\n"
	   << "\tout.depth = zc / wc;\n"
	   << "\tout.valid = 1u;\n"
	   << "\treturn out;\n"
	   << "}\n\n";

	// Procedural noise & Voronoi helpers
	os << "inline float mg_hash31( float3 p ) {\n"
	   << "\tfloat3 q = fract( p * 0.1031f );\n"
	   << "\tq += float3( dot( q, q.yzx + float3( 33.33f ) ) );\n"
	   << "\treturn fract( ( q.x + q.y ) * q.z );\n"
	   << "}\n\n"
	   << "inline float3 mg_hash33( float3 p ) {\n"
	   << "\tfloat3 q = fract( p * float3( 0.1031f, 0.1030f, 0.0973f ) );\n"
	   << "\tq += float3( dot( q, q.yxz + float3( 33.33f ) ) );\n"
	   << "\treturn fract( float3( ( q.x + q.y ) * q.z, ( q.x + q.z ) * q.y, ( q.y + q.x ) * q.x ) );\n"
	   << "}\n\n"
	   << "inline float mg_valueNoise3D( float3 pos, float freq ) {\n"
	   << "\tconst float3 p = pos * freq;\n"
	   << "\tconst float3 i = floor( p );\n"
	   << "\tconst float3 f = p - i;\n"
	   << "\tconst float3 u = f * f * f * ( f * ( f * 6.0f - float3( 15.0f ) ) + float3( 10.0f ) );\n"
	   << "\tconst float n000 = mg_hash31( i + float3( 0.0f, 0.0f, 0.0f ) );\n"
	   << "\tconst float n100 = mg_hash31( i + float3( 1.0f, 0.0f, 0.0f ) );\n"
	   << "\tconst float n010 = mg_hash31( i + float3( 0.0f, 1.0f, 0.0f ) );\n"
	   << "\tconst float n110 = mg_hash31( i + float3( 1.0f, 1.0f, 0.0f ) );\n"
	   << "\tconst float n001 = mg_hash31( i + float3( 0.0f, 0.0f, 1.0f ) );\n"
	   << "\tconst float n101 = mg_hash31( i + float3( 1.0f, 0.0f, 1.0f ) );\n"
	   << "\tconst float n011 = mg_hash31( i + float3( 0.0f, 1.0f, 1.0f ) );\n"
	   << "\tconst float n111 = mg_hash31( i + float3( 1.0f, 1.0f, 1.0f ) );\n"
	   << "\tconst float nx00 = mix( n000, n100, u.x );\n"
	   << "\tconst float nx10 = mix( n010, n110, u.x );\n"
	   << "\tconst float nx01 = mix( n001, n101, u.x );\n"
	   << "\tconst float nx11 = mix( n011, n111, u.x );\n"
	   << "\treturn mix( mix( nx00, nx10, u.y ), mix( nx01, nx11, u.y ), u.z );\n"
	   << "}\n\n"
	   << "inline float mg_fbmNoise3D( float3 pos, float freq, uint octaves, float lacunarity, float gain ) {\n"
	   << "\tconst uint oct = clamp( octaves, 1u, 16u );\n"
	   << "\tfloat sum = 0.0f;\n"
	   << "\tfloat amp = 1.0f;\n"
	   << "\tfloat ampSum = 0.0f;\n"
	   << "\tfloat f = freq;\n"
	   << "\tfor ( uint o = 0u; o < oct; ++o ) {\n"
	   << "\t\tsum += amp * mg_valueNoise3D( pos, f );\n"
	   << "\t\tampSum += amp;\n"
	   << "\t\tf *= lacunarity;\n"
	   << "\t\tamp *= gain;\n"
	   << "\t}\n"
	   << "\treturn sum / max( ampSum, 1e-6f );\n"
	   << "}\n\n"
	   << "inline float3 mg_voronoiCells3D( float3 pos, float freq, float jitter ) {\n"
	   << "\tconst float3 p = pos * freq;\n"
	   << "\tconst float3 cell = floor( p );\n"
	   << "\tconst float3 local = p - cell;\n"
	   << "\tconst float jit = clamp( jitter, 0.0f, 1.0f );\n"
	   << "\tfloat f1 = 1e6f;\n"
	   << "\tfloat f2 = 1e6f;\n"
	   << "\tfloat cellId = 0.0f;\n"
	   << "\tfor ( int dz = -1; dz <= 1; ++dz ) {\n"
	   << "\t\tfor ( int dy = -1; dy <= 1; ++dy ) {\n"
	   << "\t\t\tfor ( int dx = -1; dx <= 1; ++dx ) {\n"
	   << "\t\t\t\tconst float3 ofs = float3( float( dx ), float( dy ), float( dz ) );\n"
	   << "\t\t\t\tconst float3 rnd = mg_hash33( cell + ofs );\n"
	   << "\t\t\t\tconst float3 feat = ofs + mix( float3( 0.5f ), rnd, float3( jit ) ) - local;\n"
	   << "\t\t\t\tconst float d = sqrt( max( dot( feat, feat ), 0.0f ) );\n"
	   << "\t\t\t\tif ( d < f1 ) {\n"
	   << "\t\t\t\t\tf2 = f1;\n"
	   << "\t\t\t\t\tf1 = d;\n"
	   << "\t\t\t\t\tcellId = mg_hash31( cell + ofs );\n"
	   << "\t\t\t\t} else if ( d < f2 ) {\n"
	   << "\t\t\t\t\tf2 = d;\n"
	   << "\t\t\t\t}\n"
	   << "\t\t\t}\n"
	   << "\t\t}\n"
	   << "\t}\n"
	   << "\treturn float3( f1, max( f2 - f1, 0.0f ), cellId );\n"
	   << "}\n\n";

	// TBN, NormalMapPerturb, TriplanarBlend, Real Bound Texture2D (with ORCK mip clamp + hardware gradient2d!)
	os << "inline void mg_buildTbn( float3 N, float3 rawT, float sign, thread float3& outT, thread float3& outB ) {\n"
	   << "\tfloat3 t = rawT - N * dot( rawT, N );\n"
	   << "\tif ( dot( t, t ) < 1e-8f ) {\n"
	   << "\t\tconst float3 up = abs( N.z ) < 0.99f ? float3( 0.0f, 0.0f, 1.0f ) : float3( 1.0f, 0.0f, 0.0f );\n"
	   << "\t\tt = cross( up, N );\n"
	   << "\t}\n"
	   << "\toutT = mg_safeNorm( t );\n"
	   << "\toutB = cross( N, outT ) * ( sign < 0.0f ? -1.0f : 1.0f );\n"
	   << "}\n\n"
	   << "inline float3 mg_normalMapPerturb( float3 baseN, float3 rawT, float sign, float3 tnIn, float strength, bool decodeUnorm01 ) {\n"
	   << "\tfloat3 T;\n"
	   << "\tfloat3 B;\n"
	   << "\tmg_buildTbn( baseN, rawT, sign, T, B );\n"
	   << "\tfloat3 tn = decodeUnorm01 ? ( tnIn * 2.0f - float3( 1.0f ) ) : tnIn;\n"
	   << "\ttn = mg_safeNorm( float3( tn.x * strength, tn.y * strength, max( tn.z, 1e-3f ) ) );\n"
	   << "\treturn mg_safeNorm( T * tn.x + B * tn.y + baseN * tn.z );\n"
	   << "}\n\n"
	   << "inline float3 mg_triplanarWeights( float3 nrm, float sharpness ) {\n"
	   << "\tconst float sh = clamp( sharpness, 0.25f, 32.0f );\n"
	   << "\tconst float3 w = mg_safePow( abs( nrm ), float3( sh ) );\n"
	   << "\treturn w / max( w.x + w.y + w.z, 1e-6f );\n"
	   << "}\n\n"
	   << "inline float2 mg_transformUv( float2 uv, float2 scale, float2 offset, float rotRad ) {\n"
	   << "\tconst float c = cos( rotRad );\n"
	   << "\tconst float s = sin( rotRad );\n"
	   << "\tconst float2 r = float2( uv.x * c - uv.y * s, uv.x * s + uv.y * c );\n"
	   << "\treturn r * scale + offset;\n"
	   << "}\n\n"
	   << "inline float2 mg_transformUvDeriv( float2 dUv, float2 scale, float rotRad ) {\n"
	   << "\tconst float c = cos( rotRad );\n"
	   << "\tconst float s = sin( rotRad );\n"
	   << "\tconst float2 r = float2( dUv.x * c - dUv.y * s, dUv.x * s + dUv.y * c );\n"
	   << "\treturn r * scale;\n"
	   << "}\n\n";

	if ( usesTextures ) {
		os << "inline float3 mg_srgbToLinear( float3 srgb ) {\n"
		   << "\tconst float3 c = clamp( srgb, float3( 0.0f ), float3( 1.0f ) );\n"
		   << "\tconst float3 lo = c / 12.92f;\n"
		   << "\tconst float3 hi = mg_safePow( ( c + float3( 0.055f ) ) / 1.055f, float3( 2.4f ) );\n"
		   << "\treturn select( hi, lo, c <= float3( 0.04045f ) );\n"
		   << "}\n\n"
		   << "// Hardware anisotropic gradient2d lookup with Foundry ORCK resident-mip floor enforcement.\n"
		   << "// Primary sources: Olano & Greer (1997) analytic screen derivatives; Heckbert (1989) /\n"
		   << "// McCormack et al. (1999) elliptical anisotropic footprint; Metal Shading Language §6.12.\n"
		   << "inline float4 mg_samplePlaneGrad( texture2d_array<float, access::sample> tex,\n"
		   << "\tMaterialTextureSlotBinding b, float2 uvT, float2 dX, float2 dY ) {\n"
		   << "\tconstexpr sampler kMatSamp( coord::normalized, address::repeat, filter::linear, mip_filter::linear, max_anisotropy( 16 ) );\n"
		   << "\tconst float minLod = float( b.residentMip );\n"
		   << "\tconst float maxLod = float( max( b.totalMips, 1u ) - 1u );\n"
		   << "\tconst bool hasGrad = ( dot( dX, dX ) + dot( dY, dY ) ) > 1e-12f;\n"
		   << "\tif ( !hasGrad ) {\n"
		   << "\t\treturn tex.sample( kMatSamp, uvT, b.arraySlice, level( clamp( minLod, 0.0f, maxLod ) ) );\n"
		   << "\t}\n"
		   << "\tif ( b.residentMip == 0u ) {\n"
		   << "\t\treturn tex.sample( kMatSamp, uvT, b.arraySlice, gradient2d( dX, dY ) );\n"
		   << "\t}\n"
		   << "\tconst float2 texSz = float2( float( b.width ), float( b.height ) );\n"
		   << "\tconst float2 txDx = dX * texSz;\n"
		   << "\tconst float2 txDy = dY * texSz;\n"
		   << "\tconst float lDx2 = dot( txDx, txDx );\n"
		   << "\tconst float lDy2 = dot( txDy, txDy );\n"
		   << "\tconst float majorRho = sqrt( max( lDx2, lDy2 ) );\n"
		   << "\tconst float minorRho = sqrt( min( lDx2, lDy2 ) );\n"
		   << "\tconst float effRho = max( minorRho, majorRho * ( 1.0f / 16.0f ) );\n"
		   << "\tconst float minRho = exp2( minLod );\n"
		   << "\tif ( effRho >= minRho ) {\n"
		   << "\t\treturn tex.sample( kMatSamp, uvT, b.arraySlice, gradient2d( dX, dY ) );\n"
		   << "\t}\n"
		   << "\t// Scale gradient ellipse uniformly to residentMip floor while preserving anisotropic ratio & axis!\n"
		   << "\tconst float sUp = minRho / max( effRho, 1e-6f );\n"
		   << "\treturn tex.sample( kMatSamp, uvT, b.arraySlice, gradient2d( dX * sUp, dY * sUp ) );\n"
		   << "}\n\n"
		   << "inline float4 mg_sampleTex2D( texture2d_array<float, access::sample> tex,\n"
		   << "\tdevice const MaterialTextureSlotBinding* texBindings, uint texBindingCount, uint slot,\n"
		   << "\tfloat2 uv, float2 dUvDx, float2 dUvDy, float3 pos, float3 dPosDx, float3 dPosDy, float3 nrm,\n"
		   << "\tfloat2 scale, float2 offset, float rotRad, bool triplanar, float sharpness,\n"
		   << "\tthread uint& outStatus ) {\n"
		   << "\tif ( texBindings == nullptr || slot >= texBindingCount ) {\n"
		   << "\t\tif ( outStatus == kMatEvalOk ) { outStatus = kMatEvalErrUnboundTexture | ( slot << 8u ); }\n"
		   << "\t\treturn float4( 0.0f );\n"
		   << "\t}\n"
		   << "\tconst MaterialTextureSlotBinding b = texBindings[slot];\n"
		   << "\tif ( ( b.flags & kMatTexFlagBoundAndResident ) != kMatTexFlagBoundAndResident ) {\n"
		   << "\t\tif ( outStatus == kMatEvalOk ) { outStatus = kMatEvalErrUnboundTexture | ( slot << 8u ); }\n"
		   << "\t\treturn float4( 0.0f );\n"
		   << "\t}\n"
		   << "\tif ( b.arraySlice == 0xFFFFFFFFu || b.arraySlice >= tex.get_array_size() || b.width == 0u || b.height == 0u ) {\n"
		   << "\t\tif ( outStatus == kMatEvalOk ) { outStatus = kMatEvalErrInvalidSlice | ( slot << 8u ); }\n"
		   << "\t\treturn float4( 0.0f );\n"
		   << "\t}\n"
		   << "\tif ( b.totalMips > 0u && b.residentMip >= b.totalMips ) {\n"
		   << "\t\tif ( outStatus == kMatEvalOk ) { outStatus = kMatEvalErrNonResidentMip | ( slot << 8u ); }\n"
		   << "\t\treturn float4( 0.0f );\n"
		   << "\t}\n"
		   << "\tfloat4 rgba;\n"
		   << "\tif ( !triplanar ) {\n"
		   << "\t\tconst float2 uvT = mg_transformUv( uv, scale, offset, rotRad );\n"
		   << "\t\tconst float2 dX = mg_transformUvDeriv( dUvDx, scale, rotRad );\n"
		   << "\t\tconst float2 dY = mg_transformUvDeriv( dUvDy, scale, rotRad );\n"
		   << "\t\trgba = mg_samplePlaneGrad( tex, b, uvT, dX, dY );\n"
		   << "\t} else {\n"
		   << "\t\tconst float3 w = mg_triplanarWeights( nrm, sharpness );\n"
		   << "\t\tconst float4 sx = mg_samplePlaneGrad( tex, b, mg_transformUv( pos.yz, scale, offset, rotRad ),\n"
		   << "\t\t\tmg_transformUvDeriv( dPosDx.yz, scale, rotRad ), mg_transformUvDeriv( dPosDy.yz, scale, rotRad ) );\n"
		   << "\t\tconst float4 sy = mg_samplePlaneGrad( tex, b, mg_transformUv( pos.xz, scale, offset, rotRad ),\n"
		   << "\t\t\tmg_transformUvDeriv( dPosDx.xz, scale, rotRad ), mg_transformUvDeriv( dPosDy.xz, scale, rotRad ) );\n"
		   << "\t\tconst float4 sz = mg_samplePlaneGrad( tex, b, mg_transformUv( pos.xy, scale, offset, rotRad ),\n"
		   << "\t\t\tmg_transformUvDeriv( dPosDx.xy, scale, rotRad ), mg_transformUvDeriv( dPosDy.xy, scale, rotRad ) );\n"
		   << "\t\trgba = sx * w.x + sy * w.y + sz * w.z;\n"
		   << "\t}\n"
		   << "\tif ( ( b.flags & kMatTexFlagSrgb ) != 0u ) {\n"
		   << "\t\trgba.xyz = mg_srgbToLinear( rgba.xyz );\n"
		   << "\t}\n"
		   << "\treturn rgba;\n"
		   << "}\n\n";
	}

	// Full-resolution 33x17 & 33-pt LUT sampling + exact anisotropic quadrature (CPU <-> Metal 3.1 parity!)
	os << "inline float mg_sampleLut33x17( constant float* tbl, float rough, float mu ) {\n"
	   << "\tconst float fr = clamp( rough, 0.0f, 1.0f ) * 32.0f;\n"
	   << "\tconst float fm = sqrt( clamp( mu, 0.0f, 1.0f ) ) * 16.0f;\n"
	   << "\tconst uint r0 = min( uint( fr ), 32u );\n"
	   << "\tconst uint m0 = min( uint( fm ), 16u );\n"
	   << "\tconst uint r1 = min( r0 + 1u, 32u );\n"
	   << "\tconst uint m1 = min( m0 + 1u, 16u );\n"
	   << "\tconst float tr = fr - float( r0 );\n"
	   << "\tconst float tm = fm - float( m0 );\n"
	   << "\tconst float v00 = tbl[r0 * 17u + m0];\n"
	   << "\tconst float v01 = tbl[r0 * 17u + m1];\n"
	   << "\tconst float v10 = tbl[r1 * 17u + m0];\n"
	   << "\tconst float v11 = tbl[r1 * 17u + m1];\n"
	   << "\treturn mix( mix( v00, v01, tm ), mix( v10, v11, tm ), tr );\n"
	   << "}\n\n"
	   << "inline float mg_sampleLut33( constant float* tbl, float rough ) {\n"
	   << "\tconst float fr = clamp( rough, 0.0f, 1.0f ) * 32.0f;\n"
	   << "\tconst uint i0 = min( uint( fr ), 32u );\n"
	   << "\tconst uint i1 = min( i0 + 1u, 32u );\n"
	   << "\treturn mix( tbl[i0], tbl[i1], fr - float( i0 ) );\n"
	   << "}\n\n"
	   << "inline float mg_ggxEavgAniso( float ax, float ay ) {\n"
	   << "\tconst float rX = clamp( sqrt( ax ), 0.0f, 1.0f );\n"
	   << "\tconst float rY = clamp( sqrt( ay ), 0.0f, 1.0f );\n"
	   << "\tconst float rDiag = clamp( sqrt( sqrt( 0.5f * ( ax * ax + ay * ay ) ) ), 0.0f, 1.0f );\n"
	   << "\treturn 0.25f * ( mg_sampleLut33( kMgGgxEavgLut, rX ) + mg_sampleLut33( kMgGgxEavgLut, rY ) + 2.0f * mg_sampleLut33( kMgGgxEavgLut, rDiag ) );\n"
	   << "}\n\n"
	   << "inline float mg_ggxFp5AvgAniso( float ax, float ay ) {\n"
	   << "\tconst float rX = clamp( sqrt( ax ), 0.0f, 1.0f );\n"
	   << "\tconst float rY = clamp( sqrt( ay ), 0.0f, 1.0f );\n"
	   << "\tconst float rDiag = clamp( sqrt( sqrt( 0.5f * ( ax * ax + ay * ay ) ) ), 0.0f, 1.0f );\n"
	   << "\treturn 0.25f * ( mg_sampleLut33( kMgGgxFp5AvgLut, rX ) + mg_sampleLut33( kMgGgxFp5AvgLut, rY ) + 2.0f * mg_sampleLut33( kMgGgxFp5AvgLut, rDiag ) );\n"
	   << "}\n\n"
	   << "inline float mg_sampleLut17( constant float* tbl, float x ) {\n"
	   << "\tconst float fx = clamp( x, 0.0f, 1.0f ) * 16.0f;\n"
	   << "\tconst uint i0 = min( uint( fx ), 16u );\n"
	   << "\tconst uint i1 = min( i0 + 1u, 16u );\n"
	   << "\treturn mix( tbl[i0], tbl[i1], fx - float( i0 ) );\n"
	   << "}\n\n"
	   << "inline float mg_airyConstructiveBound( float cosTheta0, float n1, float n2 ) {\n"
	   << "\tconst float c0 = clamp( cosTheta0, 1e-4f, 1.0f );\n"
	   << "\tconst float eta1 = max( n1, 1.001f );\n"
	   << "\tconst float eta2 = max( n2, 1.001f );\n"
	   << "\tconst float sin2_0 = max( 1.0f - c0 * c0, 0.0f );\n"
	   << "\tconst float c1 = sqrt( max( 1.0f - sin2_0 / ( eta1 * eta1 ), 1e-4f ) );\n"
	   << "\tconst float c2 = sqrt( max( 1.0f - sin2_0 / ( eta2 * eta2 ), 1e-4f ) );\n"
	   << "\tconst float rs01 = abs( ( c0 - eta1 * c1 ) / max( c0 + eta1 * c1, 1e-5f ) );\n"
	   << "\tconst float rp01 = abs( ( eta1 * c0 - c1 ) / max( eta1 * c0 + c1, 1e-5f ) );\n"
	   << "\tconst float rs12 = abs( ( eta1 * c1 - eta2 * c2 ) / max( eta1 * c1 + eta2 * c2, 1e-5f ) );\n"
	   << "\tconst float rp12 = abs( ( eta2 * c1 - eta1 * c2 ) / max( eta2 * c1 + eta1 * c2, 1e-5f ) );\n"
	   << "\tconst float rsMax = ( rs01 + rs12 ) / ( 1.0f + rs01 * rs12 );\n"
	   << "\tconst float rpMax = ( rp01 + rp12 ) / ( 1.0f + rp01 * rp12 );\n"
	   << "\treturn clamp( 0.5f * ( rsMax * rsMax + rpMax * rpMax ), 0.0f, 1.0f );\n"
	   << "}\n\n"
	   << "inline float3 mg_airyReflectanceRgb( float cosTheta0, float dNm, float n1, float n2 ) {\n"
	   << "\tconst float c0 = clamp( cosTheta0, 1e-4f, 1.0f );\n"
	   << "\tconst float eta1 = max( n1, 1.001f );\n"
	   << "\tconst float eta2 = max( n2, 1.001f );\n"
	   << "\tconst float sin2_0 = max( 1.0f - c0 * c0, 0.0f );\n"
	   << "\tconst float c1 = sqrt( max( 1.0f - sin2_0 / ( eta1 * eta1 ), 1e-4f ) );\n"
	   << "\tconst float c2 = sqrt( max( 1.0f - sin2_0 / ( eta2 * eta2 ), 1e-4f ) );\n"
	   << "\tconst float rs01 = ( c0 - eta1 * c1 ) / max( c0 + eta1 * c1, 1e-5f );\n"
	   << "\tconst float rp01 = ( eta1 * c0 - c1 ) / max( eta1 * c0 + c1, 1e-5f );\n"
	   << "\tconst float rs12 = ( eta1 * c1 - eta2 * c2 ) / max( eta1 * c1 + eta2 * c2, 1e-5f );\n"
	   << "\tconst float rp12 = ( eta2 * c1 - eta1 * c2 ) / max( eta2 * c1 + eta1 * c2, 1e-5f );\n"
	   << "\tconst float opd = 4.0f * kMgPi * eta1 * max( dNm, 0.0f ) * c1;\n"
	   << "\tconst float3 lams = float3( 630.0f, 532.0f, 465.0f );\n"
	   << "\tconst float3 cosD = cos( float3( opd ) / lams );\n"
	   << "\tconst float3 rs = ( float3( rs01 * rs01 + rs12 * rs12 ) + float3( 2.0f * rs01 * rs12 ) * cosD ) /\n"
	   << "\t\tmax( float3( 1.0f + rs01 * rs01 * rs12 * rs12 ) + float3( 2.0f * rs01 * rs12 ) * cosD, float3( 1e-6f ) );\n"
	   << "\tconst float3 rp = ( float3( rp01 * rp01 + rp12 * rp12 ) + float3( 2.0f * rp01 * rp12 ) * cosD ) /\n"
	   << "\t\tmax( float3( 1.0f + rp01 * rp01 * rp12 * rp12 ) + float3( 2.0f * rp01 * rp12 ) * cosD, float3( 1e-6f ) );\n"
	   << "\treturn clamp( 0.5f * ( rs + rp ), float3( 0.0f ), float3( 1.0f ) );\n"
	   << "}\n\n"
	   << "inline float mg_charlieL( float x, float r ) {\n"
	   << "\tconst float t = ( 1.0f - r ) * ( 1.0f - r );\n"
	   << "\tconst float a = mix( 21.5473f, 25.3245f, t );\n"
	   << "\tconst float b = mix( 3.82987f, 3.32435f, t );\n"
	   << "\tconst float c = mix( 0.19823f, 0.16801f, t );\n"
	   << "\tconst float d = mix( -1.97760f, -1.27393f, t );\n"
	   << "\tconst float e = mix( -4.32054f, -4.85967f, t );\n"
	   << "\treturn a / ( 1.0f + b * mg_safePow( max( x, 1e-5f ), c ) ) + d * x + e;\n"
	   << "}\n\n"
	   << "inline float mg_charlieLambda( float x, float r ) {\n"
	   << "\tconst float cx = clamp( x, 1e-4f, 1.0f );\n"
	   << "\tconst float lv = ( cx < 0.5f ) ? exp( clamp( mg_charlieL( cx, r ), -20.0f, 20.0f ) )\n"
	   << "\t\t: exp( clamp( 2.0f * mg_charlieL( 0.5f, r ) - mg_charlieL( 1.0f - cx, r ), -20.0f, 20.0f ) );\n"
	   << "\tconst float omx = 1.0f - cx;\n"
	   << "\tconst float omx2 = omx * omx;\n"
	   << "\tconst float omx8 = omx2 * omx2 * omx2 * omx2;\n"
	   << "\treturn mg_safePow( max( lv, 1e-6f ), 1.0f + 2.0f * omx8 );\n"
	   << "}\n\n"
	   << "inline float mg_charlieDirAlbedo( float r, float mu ) {\n"
	   << "\tconst float baseLut = mg_sampleLut17( kMgCharlieLut, clamp( mu, 0.02f, 1.0f ) );\n"
	   << "\tconst float extraBroad = max( r - 0.45f, 0.0f ) * 0.45f * ( 1.0f - baseLut );\n"
	   << "\treturn clamp( baseLut + extraBroad, 0.0f, 1.0f );\n"
	   << "}\n\n";

	// EvalBsdfSlab & Physical BSDF Slab Functions (zero probability-floor blow-up across roughness & aniso!)
	os << "struct EvalBsdfSlab {\n"
	   << "\tfloat3 brdfRadiance;\n"
	   << "\tfloat3 emission;\n"
	   << "\tfloat3 dirAlbedo;\n"
	   << "\tfloat3 transmittance;\n"
	   << "\tfloat3 baseAlbedo;\n"
	   << "\tfloat3 f0;\n"
	   << "\tfloat3 shadingNormal;\n"
	   << "\tfloat roughness;\n"
	   << "\tfloat metallic;\n"
	   << "\tfloat ior;\n"
	   << "\tfloat transmissionWeight;\n"
	   << "\tfloat opacity;\n"
	   << "\tfloat thermalEmissivity;\n"
	   << "\tfloat thermalConductivity;\n"
	   << "\tfloat acousticAbsorption;\n"
	   << "\tfloat acousticScattering;\n"
	   << "\tfloat friction;\n"
	   << "\tfloat restitution;\n"
	   << "\tuint flags;\n"
	   << "};\n\n"
	   << "inline EvalBsdfSlab mg_defaultSlab( float3 N ) {\n"
	   << "\tEvalBsdfSlab s;\n"
	   << "\ts.brdfRadiance = float3( 0.0f );\n"
	   << "\ts.emission = float3( 0.0f );\n"
	   << "\ts.dirAlbedo = float3( 0.0f );\n"
	   << "\ts.transmittance = float3( 0.0f );\n"
	   << "\ts.baseAlbedo = float3( 0.5f );\n"
	   << "\ts.f0 = float3( 0.04f );\n"
	   << "\ts.shadingNormal = N;\n"
	   << "\ts.roughness = 0.5f;\n"
	   << "\ts.metallic = 0.0f;\n"
	   << "\ts.ior = 1.5f;\n"
	   << "\ts.transmissionWeight = 0.0f;\n"
	   << "\ts.opacity = 1.0f;\n"
	   << "\ts.thermalEmissivity = 0.90f;\n"
	   << "\ts.thermalConductivity = 1.0f;\n"
	   << "\ts.acousticAbsorption = 0.08f;\n"
	   << "\ts.acousticScattering = 0.15f;\n"
	   << "\ts.friction = 0.55f;\n"
	   << "\ts.restitution = 0.15f;\n"
	   << "\ts.flags = 0u;\n"
	   << "\treturn s;\n"
	   << "}\n\n"
	   << "inline EvalBsdfSlab mg_slabDiffuseLambert( float3 alb, float3 N, float3 L, float defIor ) {\n"
	   << "\tEvalBsdfSlab s = mg_defaultSlab( N );\n"
	   << "\tconst float ndotl = max( dot( N, L ), 0.0f );\n"
	   << "\tconst float3 aPos = max( alb, float3( 0.0f ) );\n"
	   << "\ts.brdfRadiance = ndotl > 1e-5f ? ( aPos * ( kMgInvPi * ndotl ) ) : float3( 0.0f );\n"
	   << "\ts.dirAlbedo = aPos;\n"
	   << "\ts.baseAlbedo = aPos;\n"
	   << "\ts.roughness = 1.0f;\n"
	   << "\ts.ior = defIor;\n"
	   << "\treturn s;\n"
	   << "}\n\n"
	   << "inline EvalBsdfSlab mg_slabDiffuseOrenNayar( float3 alb, float rough, float3 N, float3 V, float3 L, float defIor ) {\n"
	   << "\tEvalBsdfSlab s = mg_defaultSlab( N );\n"
	   << "\tconst float r = clamp( rough, 0.0f, 1.0f );\n"
	   << "\tconst float ndotv = max( dot( N, V ), 1e-4f );\n"
	   << "\tconst float ndotl = max( dot( N, L ), 0.0f );\n"
	   << "\tconst float3 aPos = max( alb, float3( 0.0f ) );\n"
	   << "\tconst float A = 1.0f / ( kMgPi + ( kMgPi * 0.5f - ( 2.0f / 3.0f ) ) * r );\n"
	   << "\tconst float B = r * A;\n"
	   << "\tconst float sv = dot( L, V ) - ndotl * ndotv;\n"
	   << "\tconst float tv = ( sv > 0.0f ) ? max( ndotl, ndotv ) : 1.0f;\n"
	   << "\tconst float fOn = max( A + B * ( sv / max( tv, 1e-4f ) ), 0.0f );\n"
	   << "\ts.brdfRadiance = ndotl > 1e-5f ? ( aPos * ( fOn * ndotl ) ) : float3( 0.0f );\n"
	   << "\ts.dirAlbedo = aPos;\n"
	   << "\ts.baseAlbedo = aPos;\n"
	   << "\ts.roughness = r;\n"
	   << "\ts.ior = defIor;\n"
	   << "\treturn s;\n"
	   << "}\n\n"
	   << "inline EvalBsdfSlab mg_slabMicrofacetGGX( float3 col, float roughIn, float metIn, float anisoIn, float iorIn, "
	   << "float3 N, float3 rawT, float tanSign, float3 V, float3 L, float minRough ) {\n"
	   << "\tEvalBsdfSlab s = mg_defaultSlab( N );\n"
	   << "\tconst float r = clamp( roughIn, minRough, 1.0f );\n"
	   << "\tconst float met = clamp( metIn, 0.0f, 1.0f );\n"
	   << "\tconst float aniso = clamp( anisoIn, -0.95f, 0.95f );\n"
	   << "\tconst float ior = max( iorIn, 1.001f );\n"
	   << "\tfloat3 T;\n"
	   << "\tfloat3 B;\n"
	   << "\tmg_buildTbn( N, rawT, tanSign, T, B );\n"
	   << "\tconst float ndotv = max( dot( N, V ), 1e-4f );\n"
	   << "\tconst float ndotl = max( dot( N, L ), 0.0f );\n"
	   << "\tconst float nlEval = max( ndotl, 1e-5f );\n"
	   << "\tconst float3 cPos = max( col, float3( 0.0f ) );\n"
	   << "\tconst float f0d = ( ( ior - 1.0f ) / ( ior + 1.0f ) ) * ( ( ior - 1.0f ) / ( ior + 1.0f ) );\n"
	   << "\tconst float3 f0 = mix( float3( f0d ), cPos, float3( met ) );\n"
	   << "\tconst float a = max( r * r, 0.0025f );\n"
	   << "\tconst float aspect = sqrt( max( 1.0f - 0.9f * abs( aniso ), 0.1f ) );\n"
	   << "\tconst float ax = aniso >= 0.0f ? clamp( a / aspect, 0.0025f, 1.0f ) : clamp( a * aspect, 0.0025f, 1.0f );\n"
	   << "\tconst float ay = aniso >= 0.0f ? clamp( a * aspect, 0.0025f, 1.0f ) : clamp( a / aspect, 0.0025f, 1.0f );\n"
	   << "\tconst float3 vLoc = float3( dot( V, T ), dot( V, B ), ndotv );\n"
	   << "\tconst float3 lLoc = float3( dot( L, T ), dot( L, B ), nlEval );\n"
	   << "\tconst float3 hLoc = mg_safeNorm( vLoc + lLoc );\n"
	   << "\tconst float vdoth = clamp( dot( vLoc, hLoc ), 0.0f, 1.0f );\n"
	   << "\tconst float hx = hLoc.x / ax;\n"
	   << "\tconst float hy = hLoc.y / ay;\n"
	   << "\tconst float dDen = hx * hx + hy * hy + hLoc.z * hLoc.z;\n"
	   << "\tconst float D = 1.0f / max( kMgPi * ax * ay * dDen * dDen, 1e-8f );\n"
	   << "\tconst float lamV = 0.5f * ( sqrt( 1.0f + ( ( ax * vLoc.x ) * ( ax * vLoc.x ) + ( ay * vLoc.y ) * ( ay * vLoc.y ) ) / ( vLoc.z * vLoc.z ) ) - 1.0f );\n"
	   << "\tconst float lamL = 0.5f * ( sqrt( 1.0f + ( ( ax * lLoc.x ) * ( ax * lLoc.x ) + ( ay * lLoc.y ) * ( ay * lLoc.y ) ) / ( lLoc.z * lLoc.z ) ) - 1.0f );\n"
	   << "\tconst float Vis = 1.0f / max( ( 1.0f + lamV + lamL ) * 4.0f * vLoc.z * lLoc.z, 1e-7f );\n"
	   << "\tconst float3 F = f0 + ( float3( 1.0f ) - f0 ) * mg_pow5( 1.0f - vdoth );\n"
	   << "\tconst float rX = clamp( sqrt( ax ), 0.0f, 1.0f );\n"
	   << "\tconst float rY = clamp( sqrt( ay ), 0.0f, 1.0f );\n"
	   << "\tconst float rGeom = clamp( sqrt( sqrt( ax * ay ) ), 0.0f, 1.0f );\n"
	   << "\tconst float essV = max( mg_sampleLut33x17( kMgGgxEssLut, rX, ndotv ), max( mg_sampleLut33x17( kMgGgxEssLut, rY, ndotv ), mg_sampleLut33x17( kMgGgxEssLut, rGeom, ndotv ) ) );\n"
	   << "\tconst float essL = max( mg_sampleLut33x17( kMgGgxEssLut, rX, nlEval ), max( mg_sampleLut33x17( kMgGgxEssLut, rY, nlEval ), mg_sampleLut33x17( kMgGgxEssLut, rGeom, nlEval ) ) );\n"
	   << "\tconst float fp5V = max( mg_sampleLut33x17( kMgGgxFp5Lut, rX, ndotv ), max( mg_sampleLut33x17( kMgGgxFp5Lut, rY, ndotv ), mg_sampleLut33x17( kMgGgxFp5Lut, rGeom, ndotv ) ) );\n"
	   << "\tconst float fp5L = max( mg_sampleLut33x17( kMgGgxFp5Lut, rX, nlEval ), max( mg_sampleLut33x17( kMgGgxFp5Lut, rY, nlEval ), mg_sampleLut33x17( kMgGgxFp5Lut, rGeom, nlEval ) ) );\n"
	   << "\tconst float eAvgMin = min( mg_sampleLut33( kMgGgxEavgLut, rX ), mg_sampleLut33( kMgGgxEavgLut, rY ) );\n"
	   << "\tconst float eAvg = mg_ggxEavgAniso( ax, ay );\n"
	   << "\tconst float fp5Avg = mg_ggxFp5AvgAniso( ax, ay );\n"
	   << "\tconst float kMs = mix( 0.80f, 0.985f, mg_smoothstep( 0.04f, 0.24f, rGeom ) );\n"
	   << "\tconst float3 f0Safe = min( f0, float3( 1.0f ) );\n"
	   << "\tconst float3 fAvg = f0Safe + ( float3( 1.0f ) - f0Safe ) * ( 1.0f / 21.0f );\n"
	   << "\tconst float3 fMs = ( fAvg * fAvg * ( kMs * eAvgMin ) ) / max( float3( 1.0f ) - fAvg * ( 1.0f - eAvgMin ), float3( 1e-4f ) );\n"
	   << "\tconst float msGeom = ( ( 1.0f - essV ) * ( 1.0f - essL ) ) * ( kMgInvPi / max( 1.0f - eAvgMin, 1e-3f ) );\n"
	   << "\tconst float3 spec = F * ( D * Vis ) + fMs * msGeom;\n"
	   << "\tconst float3 eSpecV = max( f0 * essV + ( float3( 1.0f ) - f0 ) * fp5V + fMs * ( 1.0f - essV ), float3( 0.0f ) );\n"
	   << "\tconst float3 eSpecL = max( f0 * essL + ( float3( 1.0f ) - f0 ) * fp5L + fMs * ( 1.0f - essL ), float3( 0.0f ) );\n"
	   << "\tconst float3 eSpecAvg = max( f0 * eAvg + ( float3( 1.0f ) - f0 ) * fp5Avg + fMs * ( 1.0f - eAvg ), float3( 0.0f ) );\n"
	   << "\tconst float3 eSpecVc = min( eSpecV, float3( 1.0f ) );\n"
	   << "\tconst float3 eSpecLc = min( eSpecL, float3( 1.0f ) );\n"
	   << "\tconst float3 eSpecAvgc = min( eSpecAvg, float3( 0.999f ) );\n"
	   << "\tconst float diffW = ( 1.0f - met ) * 0.980f;\n"
	   << "\tconst float3 diff = cPos * ( diffW * kMgInvPi ) * ( float3( 1.0f ) - eSpecVc ) * ( float3( 1.0f ) - eSpecLc ) / max( float3( 1.0f ) - eSpecAvgc, float3( 1e-3f ) );\n"
	   << "\ts.brdfRadiance = ndotl > 1e-5f ? max( ( spec + diff ) * ndotl, float3( 0.0f ) ) : float3( 0.0f );\n"
	   << "\ts.dirAlbedo = eSpecV + cPos * diffW * ( float3( 1.0f ) - eSpecVc );\n"
	   << "\ts.baseAlbedo = cPos;\n"
	   << "\ts.f0 = f0;\n"
	   << "\ts.roughness = r;\n"
	   << "\ts.metallic = met;\n"
	   << "\ts.ior = ior;\n"
	   << "\tif ( met > 0.5f ) { s.flags |= kMgFlagConductor; }\n"
	   << "\tif ( abs( aniso ) > 0.05f ) { s.flags |= kMgFlagAnisotropic; }\n"
	   << "\treturn s;\n"
	   << "}\n\n"
	   << "inline EvalBsdfSlab mg_slabClearcoat( float iorIn, float roughIn, float weightIn, float3 tint, float3 N, float3 V, float3 L, float minRough ) {\n"
	   << "\tEvalBsdfSlab s = mg_defaultSlab( N );\n"
	   << "\tconst float ior = max( iorIn, 1.001f );\n"
	   << "\tconst float r = clamp( roughIn, minRough, 1.0f );\n"
	   << "\tconst float w = max( weightIn, 0.0f );\n"
	   << "\tconst float ndotv = max( dot( N, V ), 1e-4f );\n"
	   << "\tconst float ndotl = max( dot( N, L ), 0.0f );\n"
	   << "\tconst float3 H = mg_safeNorm( V + L );\n"
	   << "\tconst float ndoth = clamp( dot( N, H ), 0.0f, 1.0f );\n"
	   << "\tconst float vdoth = clamp( dot( V, H ), 0.0f, 1.0f );\n"
	   << "\tconst float f0c = ( ( ior - 1.0f ) / ( ior + 1.0f ) ) * ( ( ior - 1.0f ) / ( ior + 1.0f ) );\n"
	   << "\tconst float a = max( r * r, 0.0025f );\n"
	   << "\tconst float rEff = sqrt( a );\n"
	   << "\tconst float a2 = a * a;\n"
	   << "\tconst float den = ndoth * ndoth * ( a2 - 1.0f ) + 1.0f;\n"
	   << "\tconst float D = a2 / max( kMgPi * den * den, 1e-8f );\n"
	   << "\tconst float nlSafe = max( ndotl, 1e-5f );\n"
	   << "\tconst float gv = nlSafe * sqrt( ndotv * ndotv * ( 1.0f - a2 ) + a2 );\n"
	   << "\tconst float gl = ndotv * sqrt( nlSafe * nlSafe * ( 1.0f - a2 ) + a2 );\n"
	   << "\tconst float Vis = 0.5f / max( gv + gl, 1e-7f );\n"
	   << "\tconst float Fc = f0c + ( 1.0f - f0c ) * mg_pow5( 1.0f - vdoth );\n"
	   << "\tconst float essV = mg_sampleLut33x17( kMgGgxEssLut, rEff, ndotv );\n"
	   << "\tconst float fp5V = mg_sampleLut33x17( kMgGgxFp5Lut, rEff, ndotv );\n"
	   << "\tconst float essL = mg_sampleLut33x17( kMgGgxEssLut, rEff, nlSafe );\n"
	   << "\tconst float fp5L = mg_sampleLut33x17( kMgGgxFp5Lut, rEff, nlSafe );\n"
	   << "\tconst float eCoatV = w * ( f0c * essV + ( 1.0f - f0c ) * fp5V );\n"
	   << "\tconst float eCoatL = w * ( f0c * essL + ( 1.0f - f0c ) * fp5L );\n"
	   << "\tconst float coatSpec = w * Fc * D * Vis;\n"
	   << "\ts.brdfRadiance = ndotl > 1e-5f ? float3( coatSpec * ndotl ) : float3( 0.0f );\n"
	   << "\ts.dirAlbedo = float3( eCoatV );\n"
	   << "\ts.transmittance = max( tint, float3( 0.0f ) ) * clamp( 1.0f - max( eCoatV, eCoatL ), 0.0f, 1.0f );\n"
	   << "\ts.baseAlbedo = max( tint, float3( 0.0f ) );\n"
	   << "\ts.f0 = float3( f0c );\n"
	   << "\ts.roughness = r;\n"
	   << "\ts.ior = ior;\n"
	   << "\ts.flags = kMgFlagClearcoat;\n"
	   << "\treturn s;\n"
	   << "}\n\n"
	   << "inline EvalBsdfSlab mg_slabClothSheenCharlie( float3 col, float roughIn, float weightIn, float3 N, float3 V, float3 L, float defIor ) {\n"
	   << "\tEvalBsdfSlab s = mg_defaultSlab( N );\n"
	   << "\tconst float r = clamp( roughIn, 0.05f, 1.0f );\n"
	   << "\tconst float w = max( weightIn, 0.0f );\n"
	   << "\tconst float ndotv = max( dot( N, V ), 1e-4f );\n"
	   << "\tconst float ndotl = max( dot( N, L ), 0.0f );\n"
	   << "\tconst float nlSafe = max( ndotl, 1e-5f );\n"
	   << "\tconst float3 H = mg_safeNorm( V + L );\n"
	   << "\tconst float ndoth = clamp( dot( N, H ), 0.0f, 1.0f );\n"
	   << "\tconst float alpha = clamp( r * r, 0.04f, 1.0f );\n"
	   << "\tconst float invA = 1.0f / alpha;\n"
	   << "\tconst float sin2h = max( 1.0f - ndoth * ndoth, 1e-6f );\n"
	   << "\tconst float D = ( 2.0f + invA ) * mg_safePow( sin2h, 0.5f * invA ) / kMgTwoPi;\n"
	   << "\tconst float lamV = mg_charlieLambda( ndotv, r );\n"
	   << "\tconst float lamL = mg_charlieLambda( nlSafe, r );\n"
	   << "\tconst float Vis = 1.0f / max( 4.0f * ndotv * nlSafe * ( 1.0f + lamV + lamL ), 1e-4f );\n"
	   << "\tconst float eShV = mg_charlieDirAlbedo( r, ndotv );\n"
	   << "\tconst float eShL = mg_charlieDirAlbedo( r, nlSafe );\n"
	   << "\tconst float3 cPos = max( col, float3( 0.0f ) );\n"
	   << "\ts.brdfRadiance = ndotl > 1e-5f ? ( cPos * ( w * D * Vis * ndotl ) ) : float3( 0.0f );\n"
	   << "\ts.dirAlbedo = cPos * ( w * eShV );\n"
	   << "\ts.transmittance = float3( clamp( 1.0f - w * max( eShV, eShL ), 0.0f, 1.0f ) );\n"
	   << "\ts.baseAlbedo = cPos;\n"
	   << "\ts.roughness = r;\n"
	   << "\ts.ior = defIor;\n"
	   << "\ts.flags = kMgFlagSheen;\n"
	   << "\treturn s;\n"
	   << "}\n\n"
	   << "inline EvalBsdfSlab mg_slabSubsurfaceProfile( float3 alb, float3 scatterTint, float radMmIn, float weightIn, float3 N, float3 L ) {\n"
	   << "\tEvalBsdfSlab s = mg_defaultSlab( N );\n"
	   << "\tconst float radMm = max( radMmIn, 0.0f );\n"
	   << "\tconst float w = clamp( weightIn, 0.0f, 1.0f );\n"
	   << "\tconst float rawNdotL = dot( N, L );\n"
	   << "\tconst float ndotl = max( rawNdotL, 0.0f );\n"
	   << "\tconst float wrap = clamp( radMm / ( radMm + 12.0f ), 0.0f, 0.45f );\n"
	   << "\tconst float wrapTerm = max( 0.0f, ( rawNdotL + wrap ) / ( ( 1.0f + wrap ) * ( 1.0f + wrap ) ) );\n"
	   << "\tconst float3 aPos = max( alb, float3( 0.0f ) );\n"
	   << "\tconst float3 tClamped = clamp( scatterTint, float3( 0.0f ), float3( 1.0f ) );\n"
	   << "\tconst float3 sssTint = mix( float3( 1.0f ), tClamped, float3( w * clamp( 1.0f - ndotl, 0.0f, 1.0f ) * 0.5f ) );\n"
	   << "\ts.brdfRadiance = aPos * sssTint * ( kMgInvPi * mix( ndotl, wrapTerm, w ) );\n"
	   << "\ts.dirAlbedo = aPos;\n"
	   << "\ts.baseAlbedo = aPos;\n"
	   << "\ts.f0 = float3( 0.028f );\n"
	   << "\ts.roughness = 0.55f;\n"
	   << "\ts.ior = 1.40f;\n"
	   << "\ts.flags = kMgFlagSubsurface;\n"
	   << "\treturn s;\n"
	   << "}\n\n"
	   << "inline EvalBsdfSlab mg_slabDielectricTransmission( float3 tint, float3 sigma, float iorIn, float roughIn, float thickMIn, float3 N, float3 V, float3 L, float minRough ) {\n"
	   << "\tEvalBsdfSlab s = mg_defaultSlab( N );\n"
	   << "\tconst float ior = max( iorIn, 1.001f );\n"
	   << "\tconst float r = clamp( roughIn, minRough, 1.0f );\n"
	   << "\tconst float thickM = max( thickMIn, 0.0f );\n"
	   << "\tconst float ndotv = max( dot( N, V ), 1e-4f );\n"
	   << "\tconst float ndotl = max( dot( N, L ), 0.0f );\n"
	   << "\tconst float nlSafe = max( ndotl, 1e-5f );\n"
	   << "\tconst float3 H = mg_safeNorm( V + L );\n"
	   << "\tconst float ndoth = clamp( dot( N, H ), 0.0f, 1.0f );\n"
	   << "\tconst float vdoth = clamp( dot( V, H ), 0.0f, 1.0f );\n"
	   << "\tconst float f0 = ( ( ior - 1.0f ) / ( ior + 1.0f ) ) * ( ( ior - 1.0f ) / ( ior + 1.0f ) );\n"
	   << "\tconst float a = max( r * r, 0.0025f );\n"
	   << "\tconst float rEff = sqrt( a );\n"
	   << "\tconst float a2 = a * a;\n"
	   << "\tconst float den = ndoth * ndoth * ( a2 - 1.0f ) + 1.0f;\n"
	   << "\tconst float D = a2 / max( kMgPi * den * den, 1e-8f );\n"
	   << "\tconst float gv = nlSafe * sqrt( ndotv * ndotv * ( 1.0f - a2 ) + a2 );\n"
	   << "\tconst float gl = ndotv * sqrt( nlSafe * nlSafe * ( 1.0f - a2 ) + a2 );\n"
	   << "\tconst float Vis = 0.5f / max( gv + gl, 1e-7f );\n"
	   << "\tconst float F = f0 + ( 1.0f - f0 ) * mg_pow5( 1.0f - vdoth );\n"
	   << "\tconst float eReflV = f0 * mg_sampleLut33x17( kMgGgxEssLut, rEff, ndotv ) + ( 1.0f - f0 ) * mg_sampleLut33x17( kMgGgxFp5Lut, rEff, ndotv );\n"
	   << "\tconst float sin2T = max( 1.0f - ndotv * ndotv, 0.0f ) / ( ior * ior );\n"
	   << "\tconst float cosT = sqrt( max( 1.0f - sin2T, 0.04f ) );\n"
	   << "\tconst float pathM = thickM / cosT;\n"
	   << "\tconst float3 beer = exp( -clamp( max( sigma, float3( 0.0f ) ) * pathM, float3( 0.0f ), float3( 60.0f ) ) );\n"
	   << "\tconst float3 tPos = max( tint, float3( 0.0f ) );\n"
	   << "\tconst float specVal = F * D * Vis;\n"
	   << "\ts.brdfRadiance = ndotl > 1e-5f ? float3( specVal * ndotl ) : float3( 0.0f );\n"
	   << "\ts.dirAlbedo = float3( eReflV );\n"
	   << "\ts.transmittance = tPos * beer * ( 1.0f - clamp( eReflV, 0.0f, 1.0f ) );\n"
	   << "\ts.transmissionWeight = 1.0f - clamp( eReflV, 0.0f, 1.0f );\n"
	   << "\ts.baseAlbedo = tPos;\n"
	   << "\ts.f0 = float3( f0 );\n"
	   << "\ts.roughness = r;\n"
	   << "\ts.ior = ior;\n"
	   << "\ts.flags = kMgFlagTransmission;\n"
	   << "\treturn s;\n"
	   << "}\n\n"
	   << "inline EvalBsdfSlab mg_slabThinFilmIridescence( float dNmIn, float filmIorIn, float subIorIn, float roughIn, float weightIn, float3 N, float3 V, float3 L, float minRough ) {\n"
	   << "\tEvalBsdfSlab s = mg_defaultSlab( N );\n"
	   << "\tconst float dNm = max( dNmIn, 0.0f );\n"
	   << "\tconst float filmIor = max( filmIorIn, 1.001f );\n"
	   << "\tconst float subIor = max( subIorIn, 1.001f );\n"
	   << "\tconst float r = clamp( roughIn, minRough, 1.0f );\n"
	   << "\tconst float w = max( weightIn, 0.0f );\n"
	   << "\tconst float ndotv = max( dot( N, V ), 1e-4f );\n"
	   << "\tconst float ndotl = max( dot( N, L ), 0.0f );\n"
	   << "\tconst float nlSafe = max( ndotl, 1e-5f );\n"
	   << "\tconst float3 H = mg_safeNorm( V + L );\n"
	   << "\tconst float ndoth = clamp( dot( N, H ), 0.0f, 1.0f );\n"
	   << "\tconst float vdoth = clamp( dot( V, H ), 0.0f, 1.0f );\n"
	   << "\tconst float a = max( r * r, 0.0025f );\n"
	   << "\tconst float rEff = sqrt( a );\n"
	   << "\tconst float a2 = a * a;\n"
	   << "\tconst float den = ndoth * ndoth * ( a2 - 1.0f ) + 1.0f;\n"
	   << "\tconst float D = a2 / max( kMgPi * den * den, 1e-8f );\n"
	   << "\tconst float gv = nlSafe * sqrt( ndotv * ndotv * ( 1.0f - a2 ) + a2 );\n"
	   << "\tconst float gl = ndotv * sqrt( nlSafe * nlSafe * ( 1.0f - a2 ) + a2 );\n"
	   << "\tconst float Vis = 0.5f / max( gv + gl, 1e-7f );\n"
	   << "\tconst float3 fAiryH = mg_airyReflectanceRgb( vdoth, dNm, filmIor, subIor );\n"
	   << "\tconst float3 fAiryV = mg_airyReflectanceRgb( ndotv, dNm, filmIor, subIor );\n"
	   << "\tconst float3 fAiryL = mg_airyReflectanceRgb( nlSafe, dNm, filmIor, subIor );\n"
	   << "\tconst float bndV = mg_airyConstructiveBound( ndotv, filmIor, subIor );\n"
	   << "\tconst float bndL = mg_airyConstructiveBound( nlSafe, filmIor, subIor );\n"
	   << "\tconst float rBlend = clamp( rEff * 3.0f, 0.0f, 1.0f );\n"
	   << "\tconst float essV = mg_sampleLut33x17( kMgGgxEssLut, rEff, ndotv );\n"
	   << "\tconst float essL = mg_sampleLut33x17( kMgGgxEssLut, rEff, nlSafe );\n"
	   << "\tconst float3 eV = mix( fAiryV, float3( bndV ), float3( rBlend ) ) * ( w * essV );\n"
	   << "\tconst float3 eL = mix( fAiryL, float3( bndL ), float3( rBlend ) ) * ( w * essL );\n"
	   << "\ts.brdfRadiance = ndotl > 1e-5f ? ( fAiryH * ( w * D * Vis * ndotl ) ) : float3( 0.0f );\n"
	   << "\ts.dirAlbedo = eV;\n"
	   << "\ts.transmittance = max( float3( 1.0f ) - max( eV, eL ), float3( 0.0f ) );\n"
	   << "\ts.baseAlbedo = fAiryV;\n"
	   << "\ts.f0 = fAiryV;\n"
	   << "\ts.roughness = r;\n"
	   << "\ts.ior = filmIor;\n"
	   << "\ts.flags = kMgFlagThinFilm;\n"
	   << "\treturn s;\n"
	   << "}\n\n"
	   << "inline EvalBsdfSlab mg_slabEmission( float3 col, float intenIn, float3 N ) {\n"
	   << "\tEvalBsdfSlab s = mg_defaultSlab( N );\n"
	   << "\ts.emission = max( col, float3( 0.0f ) ) * max( intenIn, 0.0f );\n"
	   << "\ts.transmittance = float3( 1.0f );\n"
	   << "\ts.flags = kMgFlagEmissive;\n"
	   << "\treturn s;\n"
	   << "}\n\n"
	   << "inline EvalBsdfSlab mg_slabOver( EvalBsdfSlab top, EvalBsdfSlab bot, float covIn ) {\n"
	   << "\tconst float cov = clamp( covIn, 0.0f, 1.0f );\n"
	   << "\tconst float3 eTop = top.dirAlbedo;\n"
	   << "\tconst float3 tEff = min( max( top.transmittance, float3( 0.0f ) ), max( float3( 1.0f ) - eTop, float3( 0.0f ) ) );\n"
	   << "\tconst float topReflMax = clamp( max( eTop.x, max( eTop.y, eTop.z ) ), 0.0f, 1.0f );\n"
	   << "\tEvalBsdfSlab over;\n"
	   << "\tover.brdfRadiance = top.brdfRadiance + tEff * bot.brdfRadiance;\n"
	   << "\tover.emission = top.emission + tEff * bot.emission;\n"
	   << "\tover.dirAlbedo = eTop + tEff * bot.dirAlbedo;\n"
	   << "\tover.transmittance = tEff * bot.transmittance;\n"
	   << "\tover.baseAlbedo = mix( bot.baseAlbedo, top.baseAlbedo, float3( topReflMax ) );\n"
	   << "\tover.f0 = mix( bot.f0, top.f0, float3( topReflMax ) );\n"
	   << "\tover.shadingNormal = mg_safeNorm( mix( bot.shadingNormal, top.shadingNormal, float3( topReflMax ) ) );\n"
	   << "\tover.roughness = mix( bot.roughness, top.roughness, max( topReflMax, 0.25f ) );\n"
	   << "\tover.metallic = bot.metallic * ( 1.0f - topReflMax );\n"
	   << "\tover.ior = top.ior > 1.001f ? top.ior : bot.ior;\n"
	   << "\tover.transmissionWeight = max( top.transmissionWeight, bot.transmissionWeight );\n"
	   << "\tover.opacity = max( top.opacity, bot.opacity );\n"
	   << "\tover.thermalEmissivity = mix( bot.thermalEmissivity, top.thermalEmissivity, 0.5f );\n"
	   << "\tover.thermalConductivity = bot.thermalConductivity;\n"
	   << "\tover.acousticAbsorption = bot.acousticAbsorption;\n"
	   << "\tover.acousticScattering = bot.acousticScattering;\n"
	   << "\tover.friction = bot.friction;\n"
	   << "\tover.restitution = bot.restitution;\n"
	   << "\tover.flags = top.flags | bot.flags;\n"
	   << "\tEvalBsdfSlab out;\n"
	   << "\tout.brdfRadiance = mix( bot.brdfRadiance, over.brdfRadiance, float3( cov ) );\n"
	   << "\tout.emission = mix( bot.emission, over.emission, float3( cov ) );\n"
	   << "\tout.dirAlbedo = mix( bot.dirAlbedo, over.dirAlbedo, float3( cov ) );\n"
	   << "\tout.transmittance = mix( bot.transmittance, over.transmittance, float3( cov ) );\n"
	   << "\tout.baseAlbedo = mix( bot.baseAlbedo, over.baseAlbedo, float3( cov ) );\n"
	   << "\tout.f0 = mix( bot.f0, over.f0, float3( cov ) );\n"
	   << "\tout.shadingNormal = mg_safeNorm( mix( bot.shadingNormal, over.shadingNormal, float3( cov ) ) );\n"
	   << "\tout.roughness = mix( bot.roughness, over.roughness, cov );\n"
	   << "\tout.metallic = mix( bot.metallic, over.metallic, cov );\n"
	   << "\tout.ior = mix( bot.ior, over.ior, cov );\n"
	   << "\tout.transmissionWeight = mix( bot.transmissionWeight, over.transmissionWeight, cov );\n"
	   << "\tout.opacity = mix( bot.opacity, over.opacity, cov );\n"
	   << "\tout.thermalEmissivity = mix( bot.thermalEmissivity, over.thermalEmissivity, cov );\n"
	   << "\tout.thermalConductivity = bot.thermalConductivity;\n"
	   << "\tout.acousticAbsorption = bot.acousticAbsorption;\n"
	   << "\tout.acousticScattering = bot.acousticScattering;\n"
	   << "\tout.friction = bot.friction;\n"
	   << "\tout.restitution = bot.restitution;\n"
	   << "\tout.flags = over.flags;\n"
	   << "\treturn out;\n"
	   << "}\n\n"
	   << "inline EvalBsdfSlab mg_slabMix( EvalBsdfSlab a, EvalBsdfSlab b, float factorIn ) {\n"
	   << "\tconst float t = clamp( factorIn, 0.0f, 1.0f );\n"
	   << "\tEvalBsdfSlab out;\n"
	   << "\tout.brdfRadiance = mix( a.brdfRadiance, b.brdfRadiance, float3( t ) );\n"
	   << "\tout.emission = mix( a.emission, b.emission, float3( t ) );\n"
	   << "\tout.dirAlbedo = mix( a.dirAlbedo, b.dirAlbedo, float3( t ) );\n"
	   << "\tout.transmittance = mix( a.transmittance, b.transmittance, float3( t ) );\n"
	   << "\tout.baseAlbedo = mix( a.baseAlbedo, b.baseAlbedo, float3( t ) );\n"
	   << "\tout.f0 = mix( a.f0, b.f0, float3( t ) );\n"
	   << "\tout.shadingNormal = mg_safeNorm( mix( a.shadingNormal, b.shadingNormal, float3( t ) ) );\n"
	   << "\tout.roughness = mix( a.roughness, b.roughness, t );\n"
	   << "\tout.metallic = mix( a.metallic, b.metallic, t );\n"
	   << "\tout.ior = mix( a.ior, b.ior, t );\n"
	   << "\tout.transmissionWeight = mix( a.transmissionWeight, b.transmissionWeight, t );\n"
	   << "\tout.opacity = mix( a.opacity, b.opacity, t );\n"
	   << "\tout.thermalEmissivity = mix( a.thermalEmissivity, b.thermalEmissivity, t );\n"
	   << "\tout.thermalConductivity = mix( a.thermalConductivity, b.thermalConductivity, t );\n"
	   << "\tout.acousticAbsorption = mix( a.acousticAbsorption, b.acousticAbsorption, t );\n"
	   << "\tout.acousticScattering = mix( a.acousticScattering, b.acousticScattering, t );\n"
	   << "\tout.friction = mix( a.friction, b.friction, t );\n"
	   << "\tout.restitution = mix( a.restitution, b.restitution, t );\n"
	   << "\tout.flags = a.flags | b.flags;\n"
	   << "\treturn out;\n"
	   << "}\n\n"
	   << "inline MaterialEvalOutput mg_finalizeOutput( EvalBsdfSlab s, uint evalStatus ) {\n"
	   << "\tif ( evalStatus != kMatEvalOk ) {\n"
	   << "\t\ts.brdfRadiance = float3( 0.0f );\n"
	   << "\t\ts.emission = float3( 0.0f );\n"
	   << "\t\ts.flags |= kMgFlagTextureError;\n"
	   << "\t}\n"
	   << "\tMaterialEvalOutput o;\n"
	   << "\tconst float maxDirAlb = max( s.dirAlbedo.x, max( s.dirAlbedo.y, s.dirAlbedo.z ) );\n"
	   << "\tconst float3 eSum = s.dirAlbedo + s.transmittance;\n"
	   << "\tconst float maxEnergy = max( eSum.x, max( eSum.y, eSum.z ) );\n"
	   << "\to.brdfRadianceAndAlpha = float4( s.brdfRadiance, clamp( s.opacity, 0.0f, 1.0f ) );\n"
	   << "\to.emissionAndThroughput = float4( s.emission, maxDirAlb );\n"
	   << "\to.shadingNormalAndRoughness = float4( mg_safeNorm( s.shadingNormal ), s.roughness );\n"
	   << "\to.baseAlbedoAndMetallic = float4( s.baseAlbedo, s.metallic );\n"
	   << "\to.specularF0AndIor = float4( s.f0, s.ior );\n"
	   << "\to.transmissionAndThickness = float4( s.transmittance, s.transmissionWeight );\n"
	   << "\to.thermalAcoustic = float4( s.thermalEmissivity, s.thermalConductivity, s.acousticAbsorption, s.acousticScattering );\n"
	   << "\to.mechanicalAndFlags = float4( s.friction, s.restitution, maxEnergy, as_type<float>( s.flags ) );\n"
	   << "\treturn o;\n"
	   << "}\n\n";
}

[[nodiscard]] inline std::string emitStandaloneMetal31Source( const ValidatedGraph& vg,
															  const MaterialGraphCompilerConfig& cfg ) {
	std::ostringstream os;
	emitMetal31Preamble( os, vg.usesTextures );

	const std::string evalFn = "evalMaterial_" + vg.sanitizedName;
	const std::string kernelFn = "materialTileShade_" + vg.sanitizedName;
	const std::string visHelperFn = "mg_shadeVisPixel_" + vg.sanitizedName;
	const std::string visPrimaryFn = "materialVisTileShadePrimary_" + vg.sanitizedName;
	const std::string visOverflowFn = "materialVisTileShadeOverflow_" + vg.sanitizedName;
	const std::string frameGBufFn = "materialFrameGBufferShade_" + vg.sanitizedName;
	const std::string visGBufFn = "materialVisGBufferShade_" + vg.sanitizedName;

	os << "inline MaterialEvalOutput " << evalFn << "( MaterialEvalInput in";
	if ( vg.usesTextures ) {
		os << ", texture2d_array<float, access::sample> materialTextures"
		   << ", device const MaterialTextureSlotBinding* texBindings"
		   << ", uint texBindingCount"
		   << ", thread uint& outEvalStatus";
	}
	os << " ) {\n";
	os << "\t(void)in;\n";
	if ( vg.usesTextures ) {
		os << "\t(void)materialTextures; (void)texBindings; (void)texBindingCount;\n"
		   << "\toutEvalStatus = kMatEvalOk;\n";
	} else {
		os << "\tconst uint outEvalStatus = kMatEvalOk;\n";
	}
	os << "\tconst float3 mg_inPos = in.worldPosAndTime.xyz;\n"
	   << "\tconst float3 mg_inN = mg_safeNorm( in.worldNormalAndSign.xyz );\n"
	   << "\tconst float mg_tanSign = in.worldNormalAndSign.w < 0.0f ? -1.0f : 1.0f;\n"
	   << "\tconst float3 mg_inT = in.worldTangentAndRough.xyz;\n"
	   << "\tconst float3 mg_inV = mg_safeNorm( in.viewDirAndNdotV.xyz );\n"
	   << "\tconst float3 mg_inL = mg_safeNorm( in.lightDirAndDist.xyz );\n"
	   << "\t(void)mg_inPos; (void)mg_inN; (void)mg_tanSign; (void)mg_inT; (void)mg_inV; (void)mg_inL;\n";

	auto varName = []( uint32_t idx ) -> std::string { return "v_" + std::to_string( idx ); };
	auto litF = []( float v ) -> std::string { return formatMetalFloat( v ); };
	auto litF2 = []( float x, float y ) -> std::string {
		return "float2( " + formatMetalFloat( x ) + ", " + formatMetalFloat( y ) + " )";
	};
	auto litF3 = []( float x, float y, float z ) -> std::string {
		return "float3( " + formatMetalFloat( x ) + ", " + formatMetalFloat( y ) + ", " + formatMetalFloat( z ) + " )";
	};
	auto litF4 = []( float x, float y, float z, float w ) -> std::string {
		return "float4( " + formatMetalFloat( x ) + ", " + formatMetalFloat( y ) + ", " + formatMetalFloat( z ) + ", " +
			   formatMetalFloat( w ) + " )";
	};

	auto optFloatExpr = [&]( const FlattenedNode& fn, std::string_view slot, float defVal,
							 std::string_view alias = {} ) -> std::string {
		const uint32_t r = alias.empty() ? findResolvedInput( fn, slot ) : findResolvedInputAlias( fn, slot, alias );
		return r != UINT32_MAX ? varName( r ) : litF( defVal );
	};
	auto optVec3Expr = [&]( const FlattenedNode& fn, std::string_view slot, std::string defExpr,
							std::string_view alias = {} ) -> std::string {
		const uint32_t r = alias.empty() ? findResolvedInput( fn, slot ) : findResolvedInputAlias( fn, slot, alias );
		return r != UINT32_MAX ? varName( r ) : defExpr;
	};

	const std::string minRStr = litF( cfg.minRoughness );
	const std::string defIorStr = litF( cfg.defaultDielectricIor );

	for ( const uint32_t idx : vg.topoOrder ) {
		const FlattenedNode& fn = vg.nodes[idx];
		if ( !fn.reachable ) {
			continue;
		}
		const MaterialNode& n = fn.node;
		const std::string v = varName( idx );
		const std::string ty = metalTypeName( fn.outputType );

		switch ( n.kind ) {
			case NodeKind::WorldPos:
				os << "\tconst float3 " << v << " = mg_inPos;\n";
				break;
			case NodeKind::WorldNormal:
				os << "\tconst float3 " << v << " = mg_inN;\n";
				break;
			case NodeKind::ViewDir:
				os << "\tconst float3 " << v << " = mg_inV;\n";
				break;
			case NodeKind::Uv0:
				os << "\tconst float2 " << v << " = in.uv0AndUv1.xy;\n";
				break;
			case NodeKind::Uv1:
				os << "\tconst float2 " << v << " = in.uv0AndUv1.zw;\n";
				break;
			case NodeKind::VertexColor:
				os << "\tconst float4 " << v << " = in.vertexColor;\n";
				break;
			case NodeKind::TimeSec:
				os << "\tconst float " << v << " = in.worldPosAndTime.w;\n";
				break;
			case NodeKind::InstanceParams:
				os << "\tconst float4 " << v << " = in.instanceParams;\n";
				break;
			case NodeKind::ScalarParam:
				os << "\tconst float " << v << " = " << litF( n.value[0] ) << ";\n";
				break;
			case NodeKind::Vec2Param:
				os << "\tconst float2 " << v << " = " << litF2( n.value[0], n.value[1] ) << ";\n";
				break;
			case NodeKind::Vec3Param:
				os << "\tconst float3 " << v << " = " << litF3( n.value[0], n.value[1], n.value[2] ) << ";\n";
				break;
			case NodeKind::Vec4Param:
				os << "\tconst float4 " << v << " = " << litF4( n.value[0], n.value[1], n.value[2], n.value[3] )
				   << ";\n";
				break;
			case NodeKind::Texture2D: {
				const uint32_t uvIdx = findResolvedInput( fn, "uv" );
				const std::string uvE = uvIdx != UINT32_MAX ? varName( uvIdx ) : "in.uv0AndUv1.xy";
				const std::string posE = optVec3Expr( fn, "pos", "mg_inPos" );
				const std::string nrmE = optVec3Expr( fn, "normal", "mg_inN" );
				os << "\tconst float4 " << v << " = mg_sampleTex2D( materialTextures, texBindings, texBindingCount, "
				   << n.textureSlot << "u, " << uvE << ", in.uv0GradDxDy.xy, in.uv0GradDxDy.zw, " << posE
				   << ", in.worldPosDxAndPad.xyz, in.worldPosDyAndPad.xyz, " << nrmE << ", "
				   << litF2( n.auxA[0], n.auxA[1] ) << ", " << litF2( n.auxA[2], n.auxA[3] ) << ", "
				   << litF( n.auxB[0] ) << ", " << ( n.triplanar ? "true" : "false" ) << ", " << litF( n.auxB[1] )
				   << ", outEvalStatus );\n";
				break;
			}
			case NodeKind::Swizzle: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "in" );
				const char* sw = ".x";
				if ( n.swizzleMask == kSwizzleY )
					sw = ".y";
				else if ( n.swizzleMask == kSwizzleZ )
					sw = ".z";
				else if ( n.swizzleMask == kSwizzleW )
					sw = ".w";
				else if ( n.swizzleMask == kSwizzleXY )
					sw = ".xy";
				else if ( n.swizzleMask == kSwizzleXYZ )
					sw = ".xyz";
				os << "\tconst " << ty << " " << v << " = " << varName( xIdx ) << sw << ";\n";
				break;
			}
			case NodeKind::CombineVec3:
				os << "\tconst float3 " << v << " = float3( " << optFloatExpr( fn, "x", n.value[0] ) << ", "
				   << optFloatExpr( fn, "y", n.value[1] ) << ", " << optFloatExpr( fn, "z", n.value[2] ) << " );\n";
				break;
			case NodeKind::CombineVec4: {
				const uint32_t xyzIdx = findResolvedInput( fn, "xyz" );
				if ( xyzIdx != UINT32_MAX ) {
					os << "\tconst float4 " << v << " = float4( " << varName( xyzIdx ) << ", "
					   << optFloatExpr( fn, "w", n.value[3] ) << " );\n";
				} else {
					os << "\tconst float4 " << v << " = float4( " << optFloatExpr( fn, "x", n.value[0] ) << ", "
					   << optFloatExpr( fn, "y", n.value[1] ) << ", " << optFloatExpr( fn, "z", n.value[2] ) << ", "
					   << optFloatExpr( fn, "w", n.value[3] ) << " );\n";
				}
				break;
			}
			case NodeKind::Add:
			case NodeKind::Sub:
			case NodeKind::Mul:
			case NodeKind::Div: {
				const uint32_t aIdx = findResolvedInput( fn, "a" );
				const uint32_t bIdx = findResolvedInput( fn, "b" );
				const std::string aE = castExprToType( varName( aIdx ), vg.nodes[aIdx].outputType, fn.outputType );
				const std::string bE = castExprToType( varName( bIdx ), vg.nodes[bIdx].outputType, fn.outputType );
				if ( n.kind == NodeKind::Add )
					os << "\tconst " << ty << " " << v << " = " << aE << " + " << bE << ";\n";
				else if ( n.kind == NodeKind::Sub )
					os << "\tconst " << ty << " " << v << " = " << aE << " - " << bE << ";\n";
				else if ( n.kind == NodeKind::Mul )
					os << "\tconst " << ty << " " << v << " = " << aE << " * " << bE << ";\n";
				else
					os << "\tconst " << ty << " " << v << " = mg_safeDiv( " << aE << ", " << bE << " );\n";
				break;
			}
			case NodeKind::Mix: {
				const uint32_t aIdx = findResolvedInput( fn, "a" );
				const uint32_t bIdx = findResolvedInput( fn, "b" );
				const std::string aE = castExprToType( varName( aIdx ), vg.nodes[aIdx].outputType, fn.outputType );
				const std::string bE = castExprToType( varName( bIdx ), vg.nodes[bIdx].outputType, fn.outputType );
				std::string tE = optFloatExpr( fn, "factor", n.auxA[0], "t" );
				if ( n.clampOutput ) {
					tE = "clamp( " + tE + ", 0.0f, 1.0f )";
				}
				const std::string tTyped = castExprToType( tE, PinType::Float, fn.outputType );
				os << "\tconst " << ty << " " << v << " = mix( " << aE << ", " << bE << ", " << tTyped << " );\n";
				break;
			}
			case NodeKind::Clamp: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "in" );
				const std::string loE = castExprToType( optFloatExpr( fn, "min", n.auxA[0] ), PinType::Float, fn.outputType );
				const std::string hiE = castExprToType( optFloatExpr( fn, "max", n.auxA[1] ), PinType::Float, fn.outputType );
				os << "\tconst " << ty << " " << v << " = clamp( " << varName( xIdx ) << ", " << loE << ", " << hiE
				   << " );\n";
				break;
			}
			case NodeKind::Saturate: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "in" );
				const std::string zE = castExprToType( "0.0f", PinType::Float, fn.outputType );
				const std::string oE = castExprToType( "1.0f", PinType::Float, fn.outputType );
				os << "\tconst " << ty << " " << v << " = clamp( " << varName( xIdx ) << ", " << zE << ", " << oE
				   << " );\n";
				break;
			}
			case NodeKind::Smoothstep: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "in" );
				const std::string e0 = optFloatExpr( fn, "edge0", n.auxA[0] );
				const std::string e1 = optFloatExpr( fn, "edge1", n.auxA[1] );
				os << "\tconst " << ty << " " << v << " = mg_smoothstep( " << e0 << ", " << e1 << ", "
				   << varName( xIdx ) << " );\n";
				break;
			}
			case NodeKind::Pow: {
				const uint32_t bIdx = findResolvedInputAlias( fn, "base", "a" );
				const uint32_t eIdx = findResolvedInputAlias( fn, "exp", "b" );
				const std::string bE = castExprToType( varName( bIdx ), vg.nodes[bIdx].outputType, fn.outputType );
				const std::string eE =
					( eIdx != UINT32_MAX )
						? castExprToType( varName( eIdx ), vg.nodes[eIdx].outputType, fn.outputType )
						: castExprToType( litF( n.auxA[0] ), PinType::Float, fn.outputType );
				os << "\tconst " << ty << " " << v << " = mg_safePow( " << bE << ", " << eE << " );\n";
				break;
			}
			case NodeKind::Sqrt: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "in" );
				const std::string zE = castExprToType( "0.0f", PinType::Float, fn.outputType );
				os << "\tconst " << ty << " " << v << " = sqrt( max( " << varName( xIdx ) << ", " << zE << " ) );\n";
				break;
			}
			case NodeKind::Dot: {
				const uint32_t aIdx = findResolvedInput( fn, "a" );
				const uint32_t bIdx = findResolvedInput( fn, "b" );
				os << "\tconst float " << v << " = dot( " << varName( aIdx ) << ", " << varName( bIdx ) << " );\n";
				break;
			}
			case NodeKind::Cross: {
				const uint32_t aIdx = findResolvedInput( fn, "a" );
				const uint32_t bIdx = findResolvedInput( fn, "b" );
				os << "\tconst float3 " << v << " = cross( " << varName( aIdx ) << ", " << varName( bIdx ) << " );\n";
				break;
			}
			case NodeKind::Normalize: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "in" );
				os << "\tconst " << ty << " " << v << " = mg_safeNorm( " << varName( xIdx ) << " );\n";
				break;
			}
			case NodeKind::FresnelSchlick: {
				const uint32_t cIdx = findResolvedInputAlias( fn, "cos_theta", "a" );
				const uint32_t fIdx = findResolvedInputAlias( fn, "f0", "b" );
				os << "\tconst " << ty << " " << v << " = mg_fresnelSchlick( " << varName( cIdx ) << ", "
				   << varName( fIdx ) << " );\n";
				break;
			}
			case NodeKind::Remap: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "in" );
				const std::string inMin = castExprToType( litF( n.auxA[0] ), PinType::Float, fn.outputType );
				const std::string inSpan = castExprToType( litF( n.auxA[1] - n.auxA[0] ), PinType::Float, fn.outputType );
				const std::string outMin = castExprToType( litF( n.auxA[2] ), PinType::Float, fn.outputType );
				const std::string outSpan = castExprToType( litF( n.auxA[3] - n.auxA[2] ), PinType::Float, fn.outputType );
				std::string tExpr = "mg_safeDiv( " + varName( xIdx ) + " - " + inMin + ", " + inSpan + " )";
				if ( n.clampOutput ) {
					tExpr = "clamp( " + tExpr + ", " + castExprToType( "0.0f", PinType::Float, fn.outputType ) + ", " +
							castExprToType( "1.0f", PinType::Float, fn.outputType ) + " )";
				}
				os << "\tconst " << ty << " " << v << " = " << outMin << " + " << outSpan << " * " << tExpr << ";\n";
				break;
			}
			case NodeKind::ValueNoise3D:
				os << "\tconst float " << v << " = mg_valueNoise3D( " << optVec3Expr( fn, "pos", "mg_inPos" ) << ", "
				   << optFloatExpr( fn, "frequency", n.auxA[0] ) << " );\n";
				break;
			case NodeKind::FbmNoise3D: {
				const uint32_t oct = n.octaves > 0u ? n.octaves : cfg.defaultNoiseOctaves;
				os << "\tconst float " << v << " = mg_fbmNoise3D( " << optVec3Expr( fn, "pos", "mg_inPos" ) << ", "
				   << optFloatExpr( fn, "frequency", n.auxA[0] ) << ", " << oct << "u, " << litF( n.auxA[1] ) << ", "
				   << litF( n.auxA[2] ) << " );\n";
				break;
			}
			case NodeKind::VoronoiCells:
				os << "\tconst float3 " << v << " = mg_voronoiCells3D( " << optVec3Expr( fn, "pos", "mg_inPos" )
				   << ", " << optFloatExpr( fn, "frequency", n.auxA[0] ) << ", " << litF( n.auxA[1] ) << " );\n";
				break;
			case NodeKind::NormalMapPerturb: {
				const uint32_t tnIdx = findResolvedInputAlias( fn, "tangent_normal", "normal_map" );
				os << "\tconst float3 " << v << " = mg_normalMapPerturb( mg_safeNorm( "
				   << optVec3Expr( fn, "base_normal", "mg_inN" ) << " ), mg_inT, mg_tanSign, " << varName( tnIdx )
				   << ", " << optFloatExpr( fn, "strength", n.auxA[0] ) << ", "
				   << ( n.decodeNormalUnorm01 ? "true" : "false" ) << " );\n";
				break;
			}
			case NodeKind::TriplanarBlend: {
				const uint32_t xIdx = findResolvedInputAlias( fn, "x", "sample_x" );
				const uint32_t yIdx = findResolvedInputAlias( fn, "y", "sample_y" );
				const uint32_t zIdx = findResolvedInputAlias( fn, "z", "sample_z" );
				os << "\tconst float3 w_" << idx << " = mg_triplanarWeights( mg_safeNorm( "
				   << optVec3Expr( fn, "normal", "mg_inN" ) << " ), " << optFloatExpr( fn, "sharpness", n.auxA[0] )
				   << " );\n";
				os << "\tconst " << ty << " " << v << " = " << varName( xIdx ) << " * w_" << idx << ".x + "
				   << varName( yIdx ) << " * w_" << idx << ".y + " << varName( zIdx ) << " * w_" << idx << ".z;\n";
				break;
			}
			case NodeKind::DiffuseLambert:
				os << "\tconst EvalBsdfSlab " << v << " = mg_slabDiffuseLambert( "
				   << optVec3Expr( fn, "albedo", litF3( n.value[0], n.value[1], n.value[2] ) ) << ", mg_safeNorm( "
				   << optVec3Expr( fn, "normal", "mg_inN" ) << " ), mg_inL, " << defIorStr << " );\n";
				break;
			case NodeKind::DiffuseOrenNayar:
				os << "\tconst EvalBsdfSlab " << v << " = mg_slabDiffuseOrenNayar( "
				   << optVec3Expr( fn, "albedo", litF3( n.value[0], n.value[1], n.value[2] ) ) << ", "
				   << optFloatExpr( fn, "roughness", n.auxB[0] ) << ", mg_safeNorm( "
				   << optVec3Expr( fn, "normal", "mg_inN" ) << " ), mg_inV, mg_inL, " << defIorStr << " );\n";
				break;
			case NodeKind::MicrofacetGGX:
				os << "\tconst EvalBsdfSlab " << v << " = mg_slabMicrofacetGGX( "
				   << optVec3Expr( fn, "base_color", litF3( n.value[0], n.value[1], n.value[2] ), "albedo" ) << ", "
				   << optFloatExpr( fn, "roughness", n.auxB[0] ) << ", " << optFloatExpr( fn, "metallic", n.auxB[1] )
				   << ", " << optFloatExpr( fn, "anisotropy", n.auxB[2] ) << ", "
				   << optFloatExpr( fn, "ior", n.auxB[3] ) << ", mg_safeNorm( " << optVec3Expr( fn, "normal", "mg_inN" )
				   << " ), mg_inT, mg_tanSign, mg_inV, mg_inL, " << minRStr << " );\n";
				break;
			case NodeKind::ClearcoatSlab:
				os << "\tconst EvalBsdfSlab " << v << " = mg_slabClearcoat( "
				   << optFloatExpr( fn, "ior", n.auxB[0] ) << ", " << optFloatExpr( fn, "roughness", n.auxB[1] )
				   << ", " << optFloatExpr( fn, "weight", n.auxB[2] ) << ", "
				   << optVec3Expr( fn, "tint", litF3( n.value[0], n.value[1], n.value[2] ) ) << ", mg_safeNorm( "
				   << optVec3Expr( fn, "normal", "mg_inN" ) << " ), mg_inV, mg_inL, " << minRStr << " );\n";
				break;
			case NodeKind::ClothSheenCharlie:
				os << "\tconst EvalBsdfSlab " << v << " = mg_slabClothSheenCharlie( "
				   << optVec3Expr( fn, "sheen_color", litF3( n.value[0], n.value[1], n.value[2] ), "color" ) << ", "
				   << optFloatExpr( fn, "roughness", n.auxB[0] ) << ", " << optFloatExpr( fn, "weight", n.auxB[1] )
				   << ", mg_safeNorm( " << optVec3Expr( fn, "normal", "mg_inN" ) << " ), mg_inV, mg_inL, " << defIorStr
				   << " );\n";
				break;
			case NodeKind::SubsurfaceProfile:
				os << "\tconst EvalBsdfSlab " << v << " = mg_slabSubsurfaceProfile( "
				   << optVec3Expr( fn, "albedo", litF3( n.value[0], n.value[1], n.value[2] ) ) << ", "
				   << optVec3Expr( fn, "scatter_tint", litF3( n.auxA[0], n.auxA[1], n.auxA[2] ) ) << ", "
				   << optFloatExpr( fn, "scatter_radius_mm", n.auxB[0] ) << ", "
				   << optFloatExpr( fn, "weight", n.auxB[2] ) << ", mg_safeNorm( "
				   << optVec3Expr( fn, "normal", "mg_inN" ) << " ), mg_inL );\n";
				break;
			case NodeKind::DielectricTransmission:
				os << "\tconst EvalBsdfSlab " << v << " = mg_slabDielectricTransmission( "
				   << optVec3Expr( fn, "tint", litF3( n.value[0], n.value[1], n.value[2] ) ) << ", "
				   << optVec3Expr( fn, "absorption_sigma", litF3( n.auxA[0], n.auxA[1], n.auxA[2] ) ) << ", "
				   << optFloatExpr( fn, "ior", n.auxB[0] ) << ", " << optFloatExpr( fn, "roughness", n.auxB[1] )
				   << ", " << optFloatExpr( fn, "thickness_m", n.auxB[2] ) << ", mg_safeNorm( "
				   << optVec3Expr( fn, "normal", "mg_inN" ) << " ), mg_inV, mg_inL, " << minRStr << " );\n";
				break;
			case NodeKind::ThinFilmIridescence:
				os << "\tconst EvalBsdfSlab " << v << " = mg_slabThinFilmIridescence( "
				   << optFloatExpr( fn, "thickness_nm", n.auxB[0] ) << ", "
				   << optFloatExpr( fn, "film_ior", n.auxB[1] ) << ", "
				   << optFloatExpr( fn, "substrate_ior", n.auxB[2] ) << ", "
				   << optFloatExpr( fn, "roughness", n.auxB[3] ) << ", " << optFloatExpr( fn, "weight", n.auxA[0] )
				   << ", mg_safeNorm( " << optVec3Expr( fn, "normal", "mg_inN" ) << " ), mg_inV, mg_inL, " << minRStr
				   << " );\n";
				break;
			case NodeKind::Emission:
				os << "\tconst EvalBsdfSlab " << v << " = mg_slabEmission( "
				   << optVec3Expr( fn, "color", litF3( n.value[0], n.value[1], n.value[2] ) ) << ", "
				   << optFloatExpr( fn, "intensity", n.auxB[0] ) << ", mg_inN );\n";
				break;
			case NodeKind::SlabOver: {
				const uint32_t topIdx = findResolvedInput( fn, "top" );
				const uint32_t botIdx = findResolvedInput( fn, "bottom" );
				os << "\tconst EvalBsdfSlab " << v << " = mg_slabOver( " << varName( topIdx ) << ", "
				   << varName( botIdx ) << ", " << optFloatExpr( fn, "coverage", n.auxB[0], "weight" ) << " );\n";
				break;
			}
			case NodeKind::SlabMix: {
				const uint32_t aIdx = findResolvedInputAlias( fn, "a", "slab_a" );
				const uint32_t bIdx = findResolvedInputAlias( fn, "b", "slab_b" );
				os << "\tconst EvalBsdfSlab " << v << " = mg_slabMix( " << varName( aIdx ) << ", " << varName( bIdx )
				   << ", " << optFloatExpr( fn, "factor", n.auxB[0], "t" ) << " );\n";
				break;
			}
			case NodeKind::PhysicalCouplingOutput: {
				const uint32_t bIdx = findResolvedInput( fn, "bsdf" );
				os << "\tEvalBsdfSlab finalSlab = " << varName( bIdx ) << ";\n";
				if ( const uint32_t nIdx = findResolvedInput( fn, "normal" ); nIdx != UINT32_MAX ) {
					os << "\tfinalSlab.shadingNormal = mg_safeNorm( " << varName( nIdx ) << " );\n";
				}
				if ( const uint32_t eIdx = findResolvedInput( fn, "emission" ); eIdx != UINT32_MAX ) {
					os << "\tfinalSlab.emission += max( " << varName( eIdx ) << ", float3( 0.0f ) );\n";
					os << "\tfinalSlab.flags |= kMgFlagEmissive;\n";
				}
				if ( const uint32_t oIdx = findResolvedInput( fn, "opacity" ); oIdx != UINT32_MAX ) {
					os << "\tfinalSlab.opacity = clamp( " << varName( oIdx ) << ", 0.0f, 1.0f );\n";
				}
				os << "\tfinalSlab.thermalEmissivity = clamp( "
				   << optFloatExpr( fn, "thermal_emissivity", n.coupling.thermalEmissivity ) << ", 0.0f, 1.0f );\n"
				   << "\tfinalSlab.thermalConductivity = max( "
				   << optFloatExpr( fn, "thermal_conductivity", n.coupling.thermalConductivity ) << ", 0.0f );\n"
				   << "\tfinalSlab.acousticAbsorption = clamp( "
				   << optFloatExpr( fn, "acoustic_absorption", n.coupling.acousticAbsorption ) << ", 0.0f, 1.0f );\n"
				   << "\tfinalSlab.acousticScattering = clamp( "
				   << optFloatExpr( fn, "acoustic_scattering", n.coupling.acousticScattering ) << ", 0.0f, 1.0f );\n"
				   << "\tfinalSlab.friction = clamp( " << optFloatExpr( fn, "friction", n.coupling.friction )
				   << ", 0.0f, 2.0f );\n"
				   << "\tfinalSlab.restitution = clamp( " << optFloatExpr( fn, "restitution", n.coupling.restitution )
				   << ", 0.0f, 1.0f );\n"
				   << "\treturn mg_finalizeOutput( finalSlab, outEvalStatus );\n";
				break;
			}
			case NodeKind::SubgraphGroup:
			case NodeKind::SubgraphInput:
			case NodeKind::SubgraphOutput:
			case NodeKind::OslScript:
				break;
		}
	}
	os << "}\n\n";

	// Kernel 1: Batch Tile-Shading Compute Entry Point (explicit cm->m conversion + bound texture status output)
	os << "kernel void " << kernelFn << "(\n"
	   << "\tconstant MaterialTileUniforms& u [[buffer( 0 )]],\n"
	   << "\tdevice const MaterialEvalInput* inputs [[buffer( 1 )]],\n"
	   << "\tdevice MaterialEvalOutput* outputs [[buffer( 2 )]]";
	if ( vg.usesTextures ) {
		os << ",\n\tdevice const MaterialTextureSlotBinding* texBindings [[buffer( 3 )]]"
		   << ",\n\tdevice uint* outEvalStatuses [[buffer( 4 )]]"
		   << ",\n\ttexture2d_array<float, access::sample> materialTextures [[texture( 0 )]]";
	}
	os << ",\n\tuint gid [[thread_position_in_grid]] ) {\n"
	   << "\tif ( gid >= u.sampleCount ) { return; }\n"
	   << "\tMaterialEvalInput sampleIn = inputs[gid];\n"
	   << "\tif ( ( u.flags & kMgTileFlagOverrideTime ) != 0u ) { sampleIn.worldPosAndTime.w = u.timeSec; }\n"
	   << "\tif ( ( u.flags & kMgTileFlagSceneUnitsCm ) != 0u ) {\n"
	   << "\t\tsampleIn.worldPosAndTime.xyz = mg_sceneCmToMaterialMeters( sampleIn.worldPosAndTime.xyz );\n"
	   << "\t\tsampleIn.worldPosDxAndPad.xyz = mg_sceneCmToMaterialMeters( sampleIn.worldPosDxAndPad.xyz );\n"
	   << "\t\tsampleIn.worldPosDyAndPad.xyz = mg_sceneCmToMaterialMeters( sampleIn.worldPosDyAndPad.xyz );\n"
	   << "\t\tsampleIn.lightDirAndDist.w = mg_sceneDistCmToMaterialMeters( sampleIn.lightDirAndDist.w );\n"
	   << "\t}\n";
	if ( vg.usesTextures ) {
		os << "\tuint evalStatus = kMatEvalOk;\n"
		   << "\tMaterialEvalOutput out = " << evalFn
		   << "( sampleIn, materialTextures, texBindings, u.texBindingCount, evalStatus );\n"
		   << "\tif ( ( u.flags & kMgTileFlagHasEvalStatusBuf ) != 0u ) {\n"
		   << "\t\toutEvalStatuses[gid] = evalStatus;\n"
		   << "\t} else if ( evalStatus != kMatEvalOk ) {\n"
		   << "\t\toutEvalStatuses[0] = evalStatus;\n"
		   << "\t}\n";
	} else {
		os << "\tMaterialEvalOutput out = " << evalFn << "( sampleIn );\n";
	}
	os << "\tout.brdfRadianceAndAlpha.xyz *= ( u.lightColorAndAmbient.xyz * u.lightIntensity );\n"
	   << "\toutputs[gid] = out;\n"
	   << "}\n\n";

	// Shared Visibility-Buffer Pixel Reconstruction + Layered BSDF Evaluation Helper
	// Used identically by BOTH Primary tile-bin AND Overflow full-screen VisBuffer kernels!
	os << "inline void " << visHelperFn << "(\n"
	   << "\tuint2 px,\n"
	   << "\tconstant VisBufferUniforms& visU,\n"
	   << "\tdevice const uint64_t* visBuffer,\n"
	   << "\tdevice const VisBufferMeshletGpu* meshlets,\n"
	   << "\tdevice const VisBufferVertexGpu* vertices,\n"
	   << "\tdevice const uchar* localIndices,\n"
	   << "\tdevice const VisBufferInstanceGpu* instances,\n"
	   << "\tdevice const uint* meshletInstanceIds,\n"
	   << "\tconstant MaterialVisShadeUniforms& matU,\n"
	   << "\tdevice atomic_uint* outErrorCount,\n"
	   << "\ttexture2d<float, access::write> outRadiance,\n"
	   << "\ttexture2d<float, access::write> outNormalRoughness,\n"
	   << "\ttexture2d<float, access::write> outThermalAcoustic,\n"
	   << "\ttexture2d<float, access::write> outMechanicalEmission";
	if ( vg.usesTextures ) {
		os << ",\n\tdevice const MaterialTextureSlotBinding* texBindings,\n"
		   << "\ttexture2d_array<float, access::sample> materialTextures";
	}
	os << " ) {\n"
	   << "\tif ( px.x >= visU.viewportDims.x || px.y >= visU.viewportDims.y ) { return; }\n"
	   << "\tconst uint64_t key = visBuffer[px.y * visU.viewportDims.x + px.x];\n"
	   << "\tif ( !mg_visKeyIsValid( key ) ) { return; }\n"
	   << "\tconst uint clusterId = mg_visUnpackClusterId( key );\n"
	   << "\tconst uint triId = mg_visUnpackTriId( key );\n"
	   << "\tif ( clusterId >= visU.clusterCount ) { return; }\n"
	   << "\tconst VisBufferMeshletGpu m = meshlets[clusterId];\n"
	   << "\tif ( triId >= m.triCount ) { return; }\n"
	   << "\tuint matId = m.materialId;\n"
	   << "\tfloat4x4 worldFromLocal = float4x4( float4( 1.0f, 0.0f, 0.0f, 0.0f ), float4( 0.0f, 1.0f, 0.0f, 0.0f ), float4( 0.0f, 0.0f, 1.0f, 0.0f ), float4( 0.0f, 0.0f, 0.0f, 1.0f ) );\n"
	   << "\tfloat4 instParams = float4( 0.0f );\n"
	   << "\tconst bool hasInst = ( ( visU.flags & kVisFlagHasInstanceTable ) != 0u ) && ( ( matU.flags & kMgTileFlagHasInstanceTable ) != 0u );\n"
	   << "\tif ( hasInst ) {\n"
	   << "\t\tconst uint instId = meshletInstanceIds[clusterId];\n"
	   << "\t\tconst VisBufferInstanceGpu inst = instances[instId];\n"
	   << "\t\tworldFromLocal = inst.worldFromLocal;\n"
	   << "\t\tif ( inst.materialSlotOverride != 0xFFFFFFFFu ) { matId = inst.materialSlotOverride; }\n"
	   << "\t\tinstParams = float4( float( inst.entityId ), float( instId ), float( clusterId ), float( triId ) );\n"
	   << "\t}\n"
	   << "\tif ( matId != matU.targetMaterialId ) { return; }\n"
	   << "\tconst uint idxBase = m.primOffset + triId * 3u;\n"
	   << "\tconst uint i0 = m.vertexOffset + uint( localIndices[idxBase + 0u] );\n"
	   << "\tconst uint i1 = m.vertexOffset + uint( localIndices[idxBase + 1u] );\n"
	   << "\tconst uint i2 = m.vertexOffset + uint( localIndices[idxBase + 2u] );\n"
	   << "\tconst VisBufferVertexGpu v0 = vertices[i0];\n"
	   << "\tconst VisBufferVertexGpu v1 = vertices[i1];\n"
	   << "\tconst VisBufferVertexGpu v2 = vertices[i2];\n"
	   << "\tconst float3 p0Cm = hasInst ? ( worldFromLocal * float4( v0.posU.xyz, 1.0f ) ).xyz : v0.posU.xyz;\n"
	   << "\tconst float3 p1Cm = hasInst ? ( worldFromLocal * float4( v1.posU.xyz, 1.0f ) ).xyz : v1.posU.xyz;\n"
	   << "\tconst float3 p2Cm = hasInst ? ( worldFromLocal * float4( v2.posU.xyz, 1.0f ) ).xyz : v2.posU.xyz;\n"
	   << "\tconst float3 n0W = hasInst ? mg_safeNorm( ( worldFromLocal * float4( v0.normalV.xyz, 0.0f ) ).xyz ) : mg_safeNorm( v0.normalV.xyz );\n"
	   << "\tconst float3 n1W = hasInst ? mg_safeNorm( ( worldFromLocal * float4( v1.normalV.xyz, 0.0f ) ).xyz ) : mg_safeNorm( v1.normalV.xyz );\n"
	   << "\tconst float3 n2W = hasInst ? mg_safeNorm( ( worldFromLocal * float4( v2.normalV.xyz, 0.0f ) ).xyz ) : mg_safeNorm( v2.normalV.xyz );\n"
	   << "\tconst float4 c0 = visU.viewProj * float4( p0Cm, 1.0f );\n"
	   << "\tconst float4 c1 = visU.viewProj * float4( p1Cm, 1.0f );\n"
	   << "\tconst float4 c2 = visU.viewProj * float4( p2Cm, 1.0f );\n"
	   << "\tconst VisBarycentrics bary = mg_visComputePerspectiveBarycentrics( c0, c1, c2, float2( float( px.x ) + 0.5f, float( px.y ) + 0.5f ), float2( visU.viewportDims ) );\n"
	   << "\tif ( bary.valid == 0u ) { return; }\n"
	   << "\tconst float3 worldPosCm = p0Cm * bary.lambda.x + p1Cm * bary.lambda.y + p2Cm * bary.lambda.z;\n"
	   << "\tconst float3 worldPosM = mg_sceneCmToMaterialMeters( worldPosCm );\n"
	   << "\tconst float3 dPosDxM = mg_sceneCmToMaterialMeters( p0Cm * bary.ddx.x + p1Cm * bary.ddx.y + p2Cm * bary.ddx.z );\n"
	   << "\tconst float3 dPosDyM = mg_sceneCmToMaterialMeters( p0Cm * bary.ddy.x + p1Cm * bary.ddy.y + p2Cm * bary.ddy.z );\n"
	   << "\tconst float3 camPosM = mg_sceneCmToMaterialMeters( visU.cameraPos.xyz );\n"
	   << "\tconst float3 worldN = mg_safeNorm( n0W * bary.lambda.x + n1W * bary.lambda.y + n2W * bary.lambda.z );\n"
	   << "\tconst float2 uv0V0 = float2( v0.posU.w, v0.normalV.w );\n"
	   << "\tconst float2 uv0V1 = float2( v1.posU.w, v1.normalV.w );\n"
	   << "\tconst float2 uv0V2 = float2( v2.posU.w, v2.normalV.w );\n"
	   << "\tconst float2 uv0 = uv0V0 * bary.lambda.x + uv0V1 * bary.lambda.y + uv0V2 * bary.lambda.z;\n"
	   << "\tconst float2 dUv0Dx = uv0V0 * bary.ddx.x + uv0V1 * bary.ddx.y + uv0V2 * bary.ddx.z;\n"
	   << "\tconst float2 dUv0Dy = uv0V0 * bary.ddy.x + uv0V1 * bary.ddy.y + uv0V2 * bary.ddy.z;\n"
	   << "\tconst float3 dp1 = mg_sceneCmToMaterialMeters( p1Cm - p0Cm );\n"
	   << "\tconst float3 dp2 = mg_sceneCmToMaterialMeters( p2Cm - p0Cm );\n"
	   << "\tconst float2 duv1 = uv0V1 - uv0V0;\n"
	   << "\tconst float2 duv2 = uv0V2 - uv0V0;\n"
	   << "\tconst float detUv = duv1.x * duv2.y - duv1.y * duv2.x;\n"
	   << "\tfloat3 worldT = abs( detUv ) > 1e-8f ? mg_safeNorm( ( dp1 * duv2.y - dp2 * duv1.y ) / detUv ) : mg_safeNorm( dp1 );\n"
	   << "\tconst float tanSign = detUv < 0.0f ? -1.0f : 1.0f;\n"
	   << "\tMaterialEvalInput in;\n"
	   << "\tin.worldPosAndTime = float4( worldPosM, matU.timeSec );\n"
	   << "\tin.worldNormalAndSign = float4( worldN, tanSign );\n"
	   << "\tin.worldTangentAndRough = float4( worldT, 0.0f );\n"
	   << "\tin.viewDirAndNdotV = float4( mg_safeNorm( camPosM - worldPosM ), 0.0f );\n"
	   << "\tin.lightDirAndDist = float4( mg_safeNorm( matU.lightDirAndIntensity.xyz ), 100.0f );\n"
	   << "\tin.uv0AndUv1 = float4( uv0, uv0 );\n"
	   << "\tin.uv0GradDxDy = float4( dUv0Dx, dUv0Dy );\n"
	   << "\tin.worldPosDxAndPad = float4( dPosDxM, 0.0f );\n"
	   << "\tin.worldPosDyAndPad = float4( dPosDyM, 0.0f );\n"
	   << "\tin.vertexColor = float4( 1.0f );\n"
	   << "\tin.instanceParams = instParams;\n";
	if ( vg.usesTextures ) {
		os << "\tuint evalStatus = kMatEvalOk;\n"
		   << "\tconst MaterialEvalOutput res = " << evalFn
		   << "( in, materialTextures, texBindings, matU.texBindingCount, evalStatus );\n"
		   << "\tif ( evalStatus != kMatEvalOk && outErrorCount != nullptr ) {\n"
		   << "\t\tatomic_fetch_add_explicit( outErrorCount, 1u, memory_order_relaxed );\n"
		   << "\t}\n";
	} else {
		os << "\t(void)outErrorCount;\n"
		   << "\tconst MaterialEvalOutput res = " << evalFn << "( in );\n";
	}
	os << "\tconst float3 litRgb = res.brdfRadianceAndAlpha.xyz * ( matU.lightColorAndAmbient.xyz * matU.lightDirAndIntensity.w ) +\n"
	   << "\t                      res.emissionAndThroughput.xyz + res.baseAlbedoAndMetallic.xyz * matU.lightColorAndAmbient.w;\n"
	   << "\toutRadiance.write( float4( litRgb, res.brdfRadianceAndAlpha.w ), px );\n"
	   << "\toutNormalRoughness.write( res.shadingNormalAndRoughness, px );\n"
	   << "\toutThermalAcoustic.write( res.thermalAcoustic, px );\n"
	   << "\toutMechanicalEmission.write( res.mechanicalAndFlags, px );\n"
	   << "}\n\n";

	// Kernel 2: Primary Visibility-Buffer Tile-Bin Shading Kernel (dispatched per classified MaterialTileBinGpu)
	os << "kernel void " << visPrimaryFn << "(\n"
	   << "\tconstant VisBufferUniforms& visU [[buffer( 0 )]],\n"
	   << "\tdevice const uint64_t* visBuffer [[buffer( 1 )]],\n"
	   << "\tdevice const VisBufferMeshletGpu* meshlets [[buffer( 2 )]],\n"
	   << "\tdevice const VisBufferVertexGpu* vertices [[buffer( 3 )]],\n"
	   << "\tdevice const uchar* localIndices [[buffer( 4 )]],\n"
	   << "\tdevice const MaterialTileBinGpu* tileBins [[buffer( 5 )]],\n"
	   << "\tdevice const uint* tileBinCount [[buffer( 6 )]],\n"
	   << "\tdevice const VisBufferInstanceGpu* instances [[buffer( 7 )]],\n"
	   << "\tdevice const uint* meshletInstanceIds [[buffer( 8 )]],\n"
	   << "\tconstant MaterialVisShadeUniforms& matU [[buffer( 9 )]],\n"
	   << "\tdevice atomic_uint* outErrorCount [[buffer( 10 )]]";
	if ( vg.usesTextures ) {
		os << ",\n\tdevice const MaterialTextureSlotBinding* texBindings [[buffer( 11 )]]";
	}
	os << ",\n\ttexture2d<float, access::write> outRadiance [[texture( 0 )]],\n"
	   << "\ttexture2d<float, access::write> outNormalRoughness [[texture( 1 )]],\n"
	   << "\ttexture2d<float, access::write> outThermalAcoustic [[texture( 2 )]],\n"
	   << "\ttexture2d<float, access::write> outMechanicalEmission [[texture( 3 )]]";
	if ( vg.usesTextures ) {
		os << ",\n\ttexture2d_array<float, access::sample> materialTextures [[texture( 4 )]]";
	}
	os << ",\n\tuint2 lid [[thread_position_in_threadgroup]],\n"
	   << "\tuint2 tgPos [[threadgroup_position_in_grid]] ) {\n"
	   << "\tconst uint tgIdx = tgPos.x;\n"
	   << "\tconst uint totalBins = min( *tileBinCount, visU.maxTileBins );\n"
	   << "\tif ( tgIdx >= totalBins ) { return; }\n"
	   << "\tconst MaterialTileBinGpu bin = tileBins[tgIdx];\n"
	   << "\tif ( bin.materialId != matU.targetMaterialId ) { return; }\n"
	   << "\tconst uint tileSz = max( visU.tileSizePx, 1u );\n"
	   << "\tif ( lid.x >= tileSz || lid.y >= tileSz ) { return; }\n"
	   << "\tconst uint2 px = uint2( bin.tileX * tileSz + lid.x, bin.tileY * tileSz + lid.y );\n"
	   << "\t" << visHelperFn
	   << "( px, visU, visBuffer, meshlets, vertices, localIndices, instances, meshletInstanceIds, matU, outErrorCount, "
	   << "outRadiance, outNormalRoughness, outThermalAcoustic, outMechanicalEmission";
	if ( vg.usesTextures ) {
		os << ", texBindings, materialTextures";
	}
	os << " );\n"
	   << "}\n\n";

	// Kernel 3: Overflow Visibility-Buffer Full-Screen Shading Kernel (pixel-exact parity with Primary tiles!)
	os << "kernel void " << visOverflowFn << "(\n"
	   << "\tconstant VisBufferUniforms& visU [[buffer( 0 )]],\n"
	   << "\tdevice const uint64_t* visBuffer [[buffer( 1 )]],\n"
	   << "\tdevice const VisBufferMeshletGpu* meshlets [[buffer( 2 )]],\n"
	   << "\tdevice const VisBufferVertexGpu* vertices [[buffer( 3 )]],\n"
	   << "\tdevice const uchar* localIndices [[buffer( 4 )]],\n"
	   << "\tdevice const VisBufferInstanceGpu* instances [[buffer( 5 )]],\n"
	   << "\tdevice const uint* meshletInstanceIds [[buffer( 6 )]],\n"
	   << "\tconstant MaterialVisShadeUniforms& matU [[buffer( 7 )]],\n"
	   << "\tdevice atomic_uint* outErrorCount [[buffer( 8 )]]";
	if ( vg.usesTextures ) {
		os << ",\n\tdevice const MaterialTextureSlotBinding* texBindings [[buffer( 9 )]]";
	}
	os << ",\n\ttexture2d<float, access::write> outRadiance [[texture( 0 )]],\n"
	   << "\ttexture2d<float, access::write> outNormalRoughness [[texture( 1 )]],\n"
	   << "\ttexture2d<float, access::write> outThermalAcoustic [[texture( 2 )]],\n"
	   << "\ttexture2d<float, access::write> outMechanicalEmission [[texture( 3 )]]";
	if ( vg.usesTextures ) {
		os << ",\n\ttexture2d_array<float, access::sample> materialTextures [[texture( 4 )]]";
	}
	os << ",\n\tuint2 gid [[thread_position_in_grid]] ) {\n"
	   << "\t" << visHelperFn
	   << "( gid, visU, visBuffer, meshlets, vertices, localIndices, instances, meshletInstanceIds, matU, outErrorCount, "
	   << "outRadiance, outNormalRoughness, outThermalAcoustic, outMechanicalEmission";
	if ( vg.usesTextures ) {
		os << ", texBindings, materialTextures";
	}
	os << " );\n"
	   << "}\n\n";

	// Kernel 4: Standard-Geometry Frame GBuffer Material Override Kernel (real bound textures + screen ddx/ddy!)
	os << "kernel void " << frameGBufFn << "(\n"
	   << "\tconstant MaterialFrameGBufferUniforms& fu [[buffer( 0 )]],\n"
	   << "\tdevice atomic_uint* outErrorCount [[buffer( 1 )]]";
	if ( vg.usesTextures ) {
		os << ",\n\tdevice const MaterialTextureSlotBinding* texBindings [[buffer( 2 )]]";
	}
	os << ",\n\ttexture2d<float, access::read> depthTex [[texture( 0 )]],\n"
	   << "\ttexture2d<uint, access::read> matAuxTex [[texture( 1 )]],\n"
	   << "\ttexture2d<float, access::write> outGBufA [[texture( 2 )]],\n"
	   << "\ttexture2d<float, access::read_write> gbufBTex [[texture( 3 )]]";
	if ( vg.usesTextures ) {
		os << ",\n\ttexture2d_array<float, access::sample> materialTextures [[texture( 4 )]]";
	}
	os << ",\n\tuint2 gid [[thread_position_in_grid]] ) {\n"
	   << "\tconst uint w = outGBufA.get_width();\n"
	   << "\tconst uint h = outGBufA.get_height();\n"
	   << "\tif ( gid.x >= w || gid.y >= h ) { return; }\n"
	   << "\tconst uint4 aux = matAuxTex.read( gid );\n"
	   << "\tif ( aux.z != fu.targetMaterialId ) { return; }\n"
	   << "\tconst float d = depthTex.read( gid ).x;\n"
	   << "\tif ( d <= 1e-6f ) { return; }\n"
	   << "\tconst float2 dims = float2( float( max( w, 1u ) ), float( max( h, 1u ) ) );\n"
	   << "\tconst float2 screenUv = ( float2( gid ) + 0.5f ) / dims;\n"
	   << "\tconst float2 ndc = float2( screenUv.x * 2.0f - 1.0f, 1.0f - screenUv.y * 2.0f );\n"
	   << "\tconst float4 wp4 = fu.invViewProj * float4( ndc.x, ndc.y, d, 1.0f );\n"
	   << "\tconst float3 worldPosCm = ( abs( wp4.w ) > 1e-7f ) ? ( wp4.xyz / wp4.w ) : float3( 0.0f );\n"
	   << "\tconst float3 worldPosM = mg_sceneCmToMaterialMeters( worldPosCm );\n"
	   << "\tconst float3 camPosM = mg_sceneCmToMaterialMeters( fu.cameraPosCmAndTime.xyz );\n"
	   << "\tconst float2 uv0 = float2( as_type<float>( aux.x ), as_type<float>( aux.y ) );\n"
	   << "\tfloat2 dUv0Dx = float2( 0.0f );\n"
	   << "\tfloat2 dUv0Dy = float2( 0.0f );\n"
	   << "\tfloat3 dPosDxM = float3( 0.0f );\n"
	   << "\tfloat3 dPosDyM = float3( 0.0f );\n"
	   << "\tif ( gid.x + 1u < w ) {\n"
	   << "\t\tconst uint2 nx = uint2( gid.x + 1u, gid.y );\n"
	   << "\t\tconst uint4 auxX = matAuxTex.read( nx );\n"
	   << "\t\tconst float dX = depthTex.read( nx ).x;\n"
	   << "\t\tif ( auxX.z == fu.targetMaterialId && dX > 1e-6f ) {\n"
	   << "\t\t\tdUv0Dx = float2( as_type<float>( auxX.x ), as_type<float>( auxX.y ) ) - uv0;\n"
	   << "\t\t\tconst float2 uvX = ( float2( nx ) + 0.5f ) / dims;\n"
	   << "\t\t\tconst float4 wX = fu.invViewProj * float4( uvX.x * 2.0f - 1.0f, 1.0f - uvX.y * 2.0f, dX, 1.0f );\n"
	   << "\t\t\tconst float3 pXM = mg_sceneCmToMaterialMeters( ( abs( wX.w ) > 1e-7f ) ? ( wX.xyz / wX.w ) : worldPosCm );\n"
	   << "\t\t\tdPosDxM = pXM - worldPosM;\n"
	   << "\t\t}\n"
	   << "\t}\n"
	   << "\tif ( gid.y + 1u < h ) {\n"
	   << "\t\tconst uint2 ny = uint2( gid.x, gid.y + 1u );\n"
	   << "\t\tconst uint4 auxY = matAuxTex.read( ny );\n"
	   << "\t\tconst float dY = depthTex.read( ny ).x;\n"
	   << "\t\tif ( auxY.z == fu.targetMaterialId && dY > 1e-6f ) {\n"
	   << "\t\t\tdUv0Dy = float2( as_type<float>( auxY.x ), as_type<float>( auxY.y ) ) - uv0;\n"
	   << "\t\t\tconst float2 uvY = ( float2( ny ) + 0.5f ) / dims;\n"
	   << "\t\t\tconst float4 wY = fu.invViewProj * float4( uvY.x * 2.0f - 1.0f, 1.0f - uvY.y * 2.0f, dY, 1.0f );\n"
	   << "\t\t\tconst float3 pYM = mg_sceneCmToMaterialMeters( ( abs( wY.w ) > 1e-7f ) ? ( wY.xyz / wY.w ) : worldPosCm );\n"
	   << "\t\t\tdPosDyM = pYM - worldPosM;\n"
	   << "\t\t}\n"
	   << "\t}\n"
	   << "\tconst float4 curGbB = gbufBTex.read( gid );\n"
	   << "\tconst float3 worldN = mg_safeNorm( curGbB.xyz );\n"
	   << "\tconst float3 upRef = abs( worldN.z ) < 0.99f ? float3( 0.0f, 0.0f, 1.0f ) : float3( 1.0f, 0.0f, 0.0f );\n"
	   << "\tconst float3 worldT = ( dot( dPosDxM, dPosDxM ) > 1e-10f ) ? mg_safeNorm( dPosDxM ) : mg_safeNorm( cross( upRef, worldN ) );\n"
	   << "\tMaterialEvalInput in;\n"
	   << "\tin.worldPosAndTime = float4( worldPosM, fu.cameraPosCmAndTime.w );\n"
	   << "\tin.worldNormalAndSign = float4( worldN, 1.0f );\n"
	   << "\tin.worldTangentAndRough = float4( worldT, 0.0f );\n"
	   << "\tin.viewDirAndNdotV = float4( mg_safeNorm( camPosM - worldPosM ), 0.0f );\n"
	   << "\tin.lightDirAndDist = float4( mg_safeNorm( fu.sunDirAndIntensity.xyz ), 100.0f );\n"
	   << "\tin.uv0AndUv1 = float4( uv0, uv0 );\n"
	   << "\tin.uv0GradDxDy = float4( dUv0Dx, dUv0Dy );\n"
	   << "\tin.worldPosDxAndPad = float4( dPosDxM, 0.0f );\n"
	   << "\tin.worldPosDyAndPad = float4( dPosDyM, 0.0f );\n"
	   << "\tin.vertexColor = float4( 1.0f );\n"
	   << "\tin.instanceParams = float4( float( aux.z ), 0.0f, 0.0f, 0.0f );\n";
	if ( vg.usesTextures ) {
		os << "\tuint evalStatus = kMatEvalOk;\n"
		   << "\tconst MaterialEvalOutput res = " << evalFn
		   << "( in, materialTextures, texBindings, fu.texBindingCount, evalStatus );\n"
		   << "\tif ( evalStatus != kMatEvalOk && outErrorCount != nullptr ) {\n"
		   << "\t\tatomic_fetch_add_explicit( outErrorCount, 1u, memory_order_relaxed );\n"
		   << "\t}\n";
	} else {
		os << "\t(void)outErrorCount;\n"
		   << "\tconst MaterialEvalOutput res = " << evalFn << "( in );\n";
	}
	os << "\tconst float3 outAlb = clamp( res.baseAlbedoAndMetallic.xyz, float3( 0.0f ), float3( 1.0f ) );\n"
	   << "\tconst float outMet = clamp( res.baseAlbedoAndMetallic.w, 0.0f, 1.0f );\n"
	   << "\tconst float3 outN = mg_safeNorm( res.shadingNormalAndRoughness.xyz );\n"
	   << "\tconst float outRough = clamp( res.shadingNormalAndRoughness.w, 0.04f, 1.0f );\n"
	   << "\toutGBufA.write( float4( outAlb, outMet ), gid );\n"
	   << "\tgbufBTex.write( float4( outN, ( aux.w != 0u ) ? outRough : -outRough ), gid );\n"
	   << "}\n\n";

	// Kernel 5: Visibility-Buffer GBuffer Material Override Kernel (analytic Olano-Greer ddx/ddy + real textures!)
	os << "kernel void " << visGBufFn << "(\n"
	   << "\tconstant VisBufferUniforms& visU [[buffer( 0 )]],\n"
	   << "\tdevice const uint64_t* visBuffer [[buffer( 1 )]],\n"
	   << "\tdevice const VisBufferMeshletGpu* meshlets [[buffer( 2 )]],\n"
	   << "\tdevice const VisBufferVertexGpu* vertices [[buffer( 3 )]],\n"
	   << "\tdevice const uchar* localIndices [[buffer( 4 )]],\n"
	   << "\tdevice const VisBufferInstanceGpu* instances [[buffer( 5 )]],\n"
	   << "\tdevice const uint* meshletInstanceIds [[buffer( 6 )]],\n"
	   << "\tdevice const MgSceneMaterialIdAbi* sceneMaterials [[buffer( 7 )]],\n"
	   << "\tconstant MaterialVisGBufferUniforms& matU [[buffer( 8 )]],\n"
	   << "\tdevice atomic_uint* outErrorCount [[buffer( 9 )]]";
	if ( vg.usesTextures ) {
		os << ",\n\tdevice const MaterialTextureSlotBinding* texBindings [[buffer( 10 )]]";
	}
	os << ",\n\ttexture2d<float, access::write> outGBufA [[texture( 0 )]],\n"
	   << "\ttexture2d<float, access::write> outGBufB [[texture( 1 )]]";
	if ( vg.usesTextures ) {
		os << ",\n\ttexture2d_array<float, access::sample> materialTextures [[texture( 2 )]]";
	}
	os << ",\n\tuint2 px [[thread_position_in_grid]] ) {\n"
	   << "\tif ( px.x >= visU.viewportDims.x || px.y >= visU.viewportDims.y ) { return; }\n"
	   << "\tconst uint64_t key = visBuffer[px.y * visU.viewportDims.x + px.x];\n"
	   << "\tif ( !mg_visKeyIsValid( key ) ) { return; }\n"
	   << "\tconst uint clusterId = mg_visUnpackClusterId( key );\n"
	   << "\tconst uint triId = mg_visUnpackTriId( key );\n"
	   << "\tif ( clusterId >= visU.clusterCount ) { return; }\n"
	   << "\tconst VisBufferMeshletGpu m = meshlets[clusterId];\n"
	   << "\tif ( triId >= m.triCount ) { return; }\n"
	   << "\tuint matSlot = m.materialId;\n"
	   << "\tbool castsShadow = true;\n"
	   << "\tfloat4x4 worldFromLocal = float4x4( float4( 1.0f, 0.0f, 0.0f, 0.0f ), float4( 0.0f, 1.0f, 0.0f, 0.0f ), float4( 0.0f, 0.0f, 1.0f, 0.0f ), float4( 0.0f, 0.0f, 0.0f, 1.0f ) );\n"
	   << "\tfloat4 instParams = float4( 0.0f );\n"
	   << "\tconst bool hasInst = ( ( visU.flags & kVisFlagHasInstanceTable ) != 0u ) && ( ( matU.flags & kMgTileFlagHasInstanceTable ) != 0u );\n"
	   << "\tif ( hasInst ) {\n"
	   << "\t\tconst uint instId = meshletInstanceIds[clusterId];\n"
	   << "\t\tif ( instId == 0xFFFFFFFFu ) { return; }\n"
	   << "\t\tconst VisBufferInstanceGpu inst = instances[instId];\n"
	   << "\t\tworldFromLocal = inst.worldFromLocal;\n"
	   << "\t\tif ( inst.materialSlotOverride != 0xFFFFFFFFu ) { matSlot = inst.materialSlotOverride; }\n"
	   << "\t\tcastsShadow = ( ( inst.flags & kVisInstFlagNoCastShadow ) == 0u );\n"
	   << "\t\tinstParams = float4( float( inst.entityId ), float( instId ), float( clusterId ), float( triId ) );\n"
	   << "\t}\n"
	   << "\tuint logicalMatId = matSlot;\n"
	   << "\tif ( matU.gpuMaterialCount > 0u && matSlot < matU.gpuMaterialCount ) {\n"
	   << "\t\tlogicalMatId = sceneMaterials[matSlot].materialId;\n"
	   << "\t}\n"
	   << "\tif ( logicalMatId != matU.targetMaterialId ) { return; }\n"
	   << "\tconst uint idxBase = m.primOffset + triId * 3u;\n"
	   << "\tconst uint i0 = m.vertexOffset + uint( localIndices[idxBase + 0u] );\n"
	   << "\tconst uint i1 = m.vertexOffset + uint( localIndices[idxBase + 1u] );\n"
	   << "\tconst uint i2 = m.vertexOffset + uint( localIndices[idxBase + 2u] );\n"
	   << "\tconst VisBufferVertexGpu v0 = vertices[i0];\n"
	   << "\tconst VisBufferVertexGpu v1 = vertices[i1];\n"
	   << "\tconst VisBufferVertexGpu v2 = vertices[i2];\n"
	   << "\tconst float3 p0Cm = hasInst ? ( worldFromLocal * float4( v0.posU.xyz, 1.0f ) ).xyz : v0.posU.xyz;\n"
	   << "\tconst float3 p1Cm = hasInst ? ( worldFromLocal * float4( v1.posU.xyz, 1.0f ) ).xyz : v1.posU.xyz;\n"
	   << "\tconst float3 p2Cm = hasInst ? ( worldFromLocal * float4( v2.posU.xyz, 1.0f ) ).xyz : v2.posU.xyz;\n"
	   << "\tconst float3 n0W = hasInst ? mg_safeNorm( ( worldFromLocal * float4( v0.normalV.xyz, 0.0f ) ).xyz ) : mg_safeNorm( v0.normalV.xyz );\n"
	   << "\tconst float3 n1W = hasInst ? mg_safeNorm( ( worldFromLocal * float4( v1.normalV.xyz, 0.0f ) ).xyz ) : mg_safeNorm( v1.normalV.xyz );\n"
	   << "\tconst float3 n2W = hasInst ? mg_safeNorm( ( worldFromLocal * float4( v2.normalV.xyz, 0.0f ) ).xyz ) : mg_safeNorm( v2.normalV.xyz );\n"
	   << "\tconst float4 c0 = visU.viewProj * float4( p0Cm, 1.0f );\n"
	   << "\tconst float4 c1 = visU.viewProj * float4( p1Cm, 1.0f );\n"
	   << "\tconst float4 c2 = visU.viewProj * float4( p2Cm, 1.0f );\n"
	   << "\tconst VisBarycentrics bary = mg_visComputePerspectiveBarycentrics( c0, c1, c2, float2( float( px.x ) + 0.5f, float( px.y ) + 0.5f ), float2( visU.viewportDims ) );\n"
	   << "\tif ( bary.valid == 0u ) { return; }\n"
	   << "\tconst float3 worldPosCm = p0Cm * bary.lambda.x + p1Cm * bary.lambda.y + p2Cm * bary.lambda.z;\n"
	   << "\tconst float3 worldPosM = mg_sceneCmToMaterialMeters( worldPosCm );\n"
	   << "\tconst float3 dPosDxM = mg_sceneCmToMaterialMeters( p0Cm * bary.ddx.x + p1Cm * bary.ddx.y + p2Cm * bary.ddx.z );\n"
	   << "\tconst float3 dPosDyM = mg_sceneCmToMaterialMeters( p0Cm * bary.ddy.x + p1Cm * bary.ddy.y + p2Cm * bary.ddy.z );\n"
	   << "\tconst float3 camPosM = mg_sceneCmToMaterialMeters( visU.cameraPos.xyz );\n"
	   << "\tconst float3 worldN = mg_safeNorm( n0W * bary.lambda.x + n1W * bary.lambda.y + n2W * bary.lambda.z );\n"
	   << "\tconst float2 uv0V0 = float2( v0.posU.w, v0.normalV.w );\n"
	   << "\tconst float2 uv0V1 = float2( v1.posU.w, v1.normalV.w );\n"
	   << "\tconst float2 uv0V2 = float2( v2.posU.w, v2.normalV.w );\n"
	   << "\tconst float2 uv0 = uv0V0 * bary.lambda.x + uv0V1 * bary.lambda.y + uv0V2 * bary.lambda.z;\n"
	   << "\tconst float2 dUv0Dx = uv0V0 * bary.ddx.x + uv0V1 * bary.ddx.y + uv0V2 * bary.ddx.z;\n"
	   << "\tconst float2 dUv0Dy = uv0V0 * bary.ddy.x + uv0V1 * bary.ddy.y + uv0V2 * bary.ddy.z;\n"
	   << "\tconst float3 dp1 = mg_sceneCmToMaterialMeters( p1Cm - p0Cm );\n"
	   << "\tconst float3 dp2 = mg_sceneCmToMaterialMeters( p2Cm - p0Cm );\n"
	   << "\tconst float2 duv1 = uv0V1 - uv0V0;\n"
	   << "\tconst float2 duv2 = uv0V2 - uv0V0;\n"
	   << "\tconst float detUv = duv1.x * duv2.y - duv1.y * duv2.x;\n"
	   << "\tconst float3 worldT = abs( detUv ) > 1e-8f ? mg_safeNorm( ( dp1 * duv2.y - dp2 * duv1.y ) / detUv ) : mg_safeNorm( dp1 );\n"
	   << "\tconst float tanSign = detUv < 0.0f ? -1.0f : 1.0f;\n"
	   << "\tMaterialEvalInput in;\n"
	   << "\tin.worldPosAndTime = float4( worldPosM, matU.timeSec );\n"
	   << "\tin.worldNormalAndSign = float4( worldN, tanSign );\n"
	   << "\tin.worldTangentAndRough = float4( worldT, 0.0f );\n"
	   << "\tin.viewDirAndNdotV = float4( mg_safeNorm( camPosM - worldPosM ), 0.0f );\n"
	   << "\tin.lightDirAndDist = float4( mg_safeNorm( matU.sunDirAndIntensity.xyz ), 100.0f );\n"
	   << "\tin.uv0AndUv1 = float4( uv0, uv0 );\n"
	   << "\tin.uv0GradDxDy = float4( dUv0Dx, dUv0Dy );\n"
	   << "\tin.worldPosDxAndPad = float4( dPosDxM, 0.0f );\n"
	   << "\tin.worldPosDyAndPad = float4( dPosDyM, 0.0f );\n"
	   << "\tin.vertexColor = float4( 1.0f );\n"
	   << "\tin.instanceParams = instParams;\n";
	if ( vg.usesTextures ) {
		os << "\tuint evalStatus = kMatEvalOk;\n"
		   << "\tconst MaterialEvalOutput res = " << evalFn
		   << "( in, materialTextures, texBindings, matU.texBindingCount, evalStatus );\n"
		   << "\tif ( evalStatus != kMatEvalOk && outErrorCount != nullptr ) {\n"
		   << "\t\tatomic_fetch_add_explicit( outErrorCount, 1u, memory_order_relaxed );\n"
		   << "\t}\n";
	} else {
		os << "\t(void)outErrorCount;\n"
		   << "\tconst MaterialEvalOutput res = " << evalFn << "( in );\n";
	}
	os << "\tconst float3 outAlb = clamp( res.baseAlbedoAndMetallic.xyz, float3( 0.0f ), float3( 1.0f ) );\n"
	   << "\tconst float outMet = clamp( res.baseAlbedoAndMetallic.w, 0.0f, 1.0f );\n"
	   << "\tconst float3 outN = mg_safeNorm( res.shadingNormalAndRoughness.xyz );\n"
	   << "\tconst float outRough = clamp( res.shadingNormalAndRoughness.w, 0.04f, 1.0f );\n"
	   << "\tif ( px.x < outGBufA.get_width() && px.y < outGBufA.get_height() ) {\n"
	   << "\t\toutGBufA.write( float4( outAlb, outMet ), px );\n"
	   << "\t}\n"
	   << "\tif ( px.x < outGBufB.get_width() && px.y < outGBufB.get_height() ) {\n"
	   << "\t\toutGBufB.write( float4( outN, castsShadow ? outRough : -outRough ), px );\n"
	   << "\t}\n"
	   << "}\n";

	return os.str();
}

} // namespace detail

// ============================================================================
// 9. Public Layered BSDF Material Graph Compiler (`MaterialGraphCompiler`)
// ============================================================================

class MaterialGraphCompiler {
public:
	static constexpr std::string_view kCompilerAbiTag = "OrraMetal.MaterialGraphCompiler.v2.Metal31";

	[[nodiscard]] static GraphResult<CompiledMaterialShader>
	compile( const MaterialGraph& graph, const MaterialGraphCompilerConfig& cfg = {} ) {
		auto vgRes = detail::validateAndSortGraph( graph, cfg );
		if ( !vgRes ) {
			return GraphResult<CompiledMaterialShader>::failure( std::move( vgRes ).error() );
		}
		const detail::ValidatedGraph& vg = vgRes.value();

		WhiteFurnaceGraphAudit wfAudit{};
		if ( cfg.enforceWhiteFurnaceAudit ) {
			auto wfRes = detail::runWhiteFurnaceGraphAudit( vg, cfg );
			if ( !wfRes ) {
				return GraphResult<CompiledMaterialShader>::failure( std::move( wfRes ).error() );
			}
			wfAudit = std::move( wfRes ).value();
		} else {
			wfAudit.passed = true;
			wfAudit.diagnostic = "SKIPPED_BY_CONFIG";
		}

		CompiledMaterialShader out{};
		out.graphName = vg.graphName;
		out.sanitizedName = vg.sanitizedName;
		out.evalFunctionName = "evalMaterial_" + vg.sanitizedName;
		out.kernelFunctionName = "materialTileShade_" + vg.sanitizedName;
		out.visPrimaryKernelName = "materialVisTileShadePrimary_" + vg.sanitizedName;
		out.visOverflowKernelName = "materialVisTileShadeOverflow_" + vg.sanitizedName;
		out.frameGBufferKernelName = "materialFrameGBufferShade_" + vg.sanitizedName;
		out.visGBufferKernelName = "materialVisGBufferShade_" + vg.sanitizedName;
		out.metalSource = detail::emitStandaloneMetal31Source( vg, cfg );
		out.totalNodeCount = static_cast<uint32_t>( vg.nodes.size() );
		out.liveNodeCount = vg.liveNodeCount;
		out.textureSlotCount = vg.textureSlotCount;
		out.requiredTextureSlots = vg.requiredTextureSlots;
		std::sort( out.requiredTextureSlots.begin(), out.requiredTextureSlots.end() );
		out.usesTextures = vg.usesTextures;
		out.whiteFurnace = std::move( wfAudit );

		// Deterministic FIPS 180-4 ARMv8 Hardware-Accelerated SHA-256 Content Hash
		engine::persistence::frontier::Sha256 sha{};
		sha.update( kCompilerAbiTag.data(), kCompilerAbiTag.size() );
		sha.update( out.metalSource.data(), out.metalSource.size() );
		out.contentSha256 = sha.finalize();
		out.contentSha256Hex = detail::sha256ToHex( out.contentSha256 );
		out.contentHash64 = detail::digestToHash64( out.contentSha256 );
		return graphOk<CompiledMaterialShader>( std::move( out ) );
	}

	[[nodiscard]] static GraphResult<CompiledMaterialShader>
	compileJson( std::string_view jsonText, const MaterialGraphCompilerConfig& cfg = {},
				 std::string_view sourceLabel = "<json>" ) {
		auto parsed = parseMaterialGraphJson( jsonText, sourceLabel );
		if ( !parsed ) {
			return GraphResult<CompiledMaterialShader>::failure( std::move( parsed ).error() );
		}
		return compile( parsed.value(), cfg );
	}

	// Strict runtime CPU evaluator: requires real bound textures in `texTable` for any
	// graph referencing Texture2D nodes — missing/unbound slots fail explicitly!
	[[nodiscard]] static GraphResult<MaterialEvalOutput>
	evaluateCpu( const MaterialGraph& graph, const MaterialEvalInput& in,
				 const MaterialGraphCompilerConfig& cfg = {},
				 const MaterialCpuTextureTable* texTable = nullptr ) {
		auto vgRes = detail::validateAndSortGraph( graph, cfg );
		if ( !vgRes ) {
			return GraphResult<MaterialEvalOutput>::failure( std::move( vgRes ).error() );
		}
		detail::CpuEvalDiagnostics diag{};
		const MaterialEvalOutput out =
			detail::evaluateGraphCpu( vgRes.value(), cfg, in, texTable, -1.0f, &diag );
		if ( diag.hadUnboundTexture ) {
			return graphErr<MaterialEvalOutput>(
				GraphErrorCode::UnboundTextureSlot,
				diag.offendingNode.empty() ? graph.name : diag.offendingNode,
				"Unbound or non-resident texture slot " + std::to_string( diag.missingTextureSlot ) +
					" during CPU material evaluation (silent fallback forbidden)" );
		}
		if ( diag.hadNonFinite ) {
			return graphErr<MaterialEvalOutput>(
				GraphErrorCode::NonFiniteParameter,
				diag.offendingNode.empty() ? graph.name : diag.offendingNode,
				"Non-finite value produced during CPU material evaluation" );
		}
		return graphOk<MaterialEvalOutput>( out );
	}

	[[nodiscard]] static GraphResult<WhiteFurnaceGraphAudit>
	auditWhiteFurnace( const MaterialGraph& graph, const MaterialGraphCompilerConfig& cfg = {} ) {
		auto vgRes = detail::validateAndSortGraph( graph, cfg );
		if ( !vgRes ) {
			return GraphResult<WhiteFurnaceGraphAudit>::failure( std::move( vgRes ).error() );
		}
		return detail::runWhiteFurnaceGraphAudit( vgRes.value(), cfg );
	}
};

// ============================================================================
// 10. Canonical EventBus Events for Material Graph Lifecycle (`MaterialEvents.h`)
//     ONE canonical C++ type in `namespace engine::materials` shared across
//     MaterialGraphCompiler, EngineFrameRenderer, and ApplicationShell so
//     EventBus assigns ONE channel slot and wakes the renderer reliably!
// ============================================================================

using engine::materials::kMatCompiledFlagCacheHit;
using engine::materials::kMatCompiledFlagInvalidatedPrev;
using engine::materials::kMatCompiledFlagNone;
using engine::materials::kMatCompiledFlagUsesAnalyticDerivs;
using engine::materials::kMatCompiledFlagUsesTextures;
using engine::materials::kMatEditFlagForceInvalidate;
using engine::materials::kMatEditFlagNone;
using engine::materials::kMatEditFlagRequireTexturesResidentNow;
using engine::materials::kMatEditFlagSaveBinaryArchive;
using engine::materials::kMatStageAtomicSwap;
using engine::materials::kMatStageBinaryArchivePso;
using engine::materials::kMatStageMetalCompile;
using engine::materials::kMatStageTextureRebind;
using engine::materials::kMatStageTextureResidency;
using engine::materials::kMatStageUnknown;
using engine::materials::kMatStageValidateAndAudit;
using engine::materials::MaterialCompiledFlags;
using engine::materials::MaterialGraphEditedEvent;
using engine::materials::MaterialGraphEditFlags;
using engine::materials::MaterialPipelineFailedEvent;
using engine::materials::MaterialPipelineReadyEvent;
using engine::materials::MaterialPipelineStageCode;
using engine::materials::MaterialTextureReboundEvent;

static_assert( std::is_same_v<MaterialPipelineReadyEvent, engine::materials::MaterialPipelineReadyEvent>,
			   "MaterialPipelineReadyEvent must alias the single canonical EventBus type" );
static_assert( std::is_same_v<MaterialPipelineFailedEvent, engine::materials::MaterialPipelineFailedEvent>,
			   "MaterialPipelineFailedEvent must alias the single canonical EventBus type" );
static_assert( std::is_same_v<MaterialGraphEditedEvent, engine::materials::MaterialGraphEditedEvent>,
			   "MaterialGraphEditedEvent must alias the single canonical EventBus type" );
static_assert( std::is_same_v<MaterialTextureReboundEvent, engine::materials::MaterialTextureReboundEvent>,
			   "MaterialTextureReboundEvent must alias the single canonical EventBus type" );

[[nodiscard]] constexpr uint32_t inferStageCodeFromError( GraphErrorCode code ) noexcept {
	switch ( code ) {
		case GraphErrorCode::MetalCompileError:
		case GraphErrorCode::MetalWarningAsError:
		case GraphErrorCode::DeviceUnavailable:
			return kMatStageMetalCompile;
		case GraphErrorCode::BinaryArchiveError:
		case GraphErrorCode::RegistryCapacityExceeded:
			return kMatStageBinaryArchivePso;
		case GraphErrorCode::UnboundTextureSlot:
			return kMatStageTextureResidency;
		case GraphErrorCode::StaleGeneration:
			return kMatStageAtomicSwap;
		case GraphErrorCode::Ok:
			return kMatStageUnknown;
		default:
			return kMatStageValidateAndAudit;
	}
}

using MaterialCompilerDomainContract = engine::tick::DomainContract<
	engine::tick::Emits<MaterialPipelineReadyEvent, MaterialPipelineFailedEvent>,
	engine::tick::Consumes<MaterialGraphEditedEvent, MaterialTextureReboundEvent>>;

// ============================================================================
// 11. Live Apple Silicon Metal 3.1 Compiler, ShaderPipelineStreamer +
//     MTLBinaryArchive-Backed MaterialPipelineRegistry, 5-Stage Composed
//     `engine::fx::Effect` Pipeline & Event-Driven `SystemScheduler` Bridge
//
//     - ZERO silent white fallback textures! Missing/unbound slots fail explicitly.
//     - Immediate PSO & texture-slot cache invalidation on graph edit or rebind.
//     - Resident Primary & Overflow Visibility-Buffer PSOs per persistent materialId.
//     - Lockless, zero-C++-allocation hot-path lookups and compute encoding.
// ============================================================================

#if defined( __OBJC__ ) && defined( __APPLE__ )

struct Sha256DigestHash {
	size_t operator()( const Sha256Digest& d ) const noexcept {
		uint64_t h = 0ull;
		std::memcpy( &h, d.data(), sizeof( uint64_t ) );
		return static_cast<size_t>( h );
	}
};

struct MaterialPipelineEntry {
	uint32_t materialId = 0u;
	uint32_t slotIndex = 0u;
	uint32_t editRevision = 0u;
	uint32_t invalidationEpoch = 0u;
	uint64_t generation = 0ull;
	uint64_t textureBindingRevision = 0ull;
	std::string graphName{};
	std::string evalFunctionName{};
	std::string kernelFunctionName{};
	std::string visPrimaryKernelName{};
	std::string visOverflowKernelName{};
	std::string frameGBufferKernelName{};
	std::string visGBufferKernelName{};
	Sha256Digest contentSha256{};
	std::string contentSha256Hex{};
	uint64_t contentHash64 = 0ull;
	uint32_t textureSlotCount = 0u;
	std::vector<uint32_t> requiredTextureSlots{};
	bool usesTextures = false;
	bool usesAnalyticDerivatives = true;
	WhiteFurnaceGraphAudit whiteFurnace{};
	double compileTimeUs = 0.0;
	bool compiledFromBinaryArchive = false;
	uint32_t threadExecutionWidth = 0u;
	uint32_t maxThreadsPerThreadgroup = 0u;
	size_t staticThreadgroupMemoryBytes = 0u;

	// Resident Metal 3.1 Library, Functions & Pipeline States (Batch + VisBuffer Primary & Overflow)
	id<MTLLibrary> library = nil;
	id<MTLFunction> kernelFunction = nil;
	id<MTLFunction> visPrimaryFunction = nil;
	id<MTLFunction> visOverflowFunction = nil;
	id<MTLFunction> frameGBufferFunction = nil;
	id<MTLFunction> visGBufferFunction = nil;
	id<MTLComputePipelineState> computePipelineState = nil;
	id<MTLComputePipelineState> visPrimaryPipelineState = nil;
	id<MTLComputePipelineState> visOverflowPipelineState = nil;
	id<MTLComputePipelineState> frameGBufferPipelineState = nil;
	id<MTLComputePipelineState> visGBufferPipelineState = nil;
	engine::streaming::PsoHandle batchPsoHandle{};
	engine::streaming::PsoHandle visPrimaryPsoHandle{};
	engine::streaming::PsoHandle visOverflowPsoHandle{};
	engine::streaming::PsoHandle frameGBufferPsoHandle{};
	engine::streaming::PsoHandle visGBufferPsoHandle{};

	// Per-material resident texture bindings (ZERO silent fallback!)
	id<MTLTexture> boundTextureArray = nil;
	id<MTLBuffer> boundTexBindingsBuf = nil;
	std::vector<MaterialTextureSlotBinding> boundTexBindings{};
	uint32_t boundTexBindingCount = 0u;
	bool texturesCompleteAndResident = true;
};

struct MaterialPipelineRegistration {
	uint32_t materialId = 0u;
	uint32_t slotIndex = 0u;
	uint32_t editRevision = 0u;
	uint64_t generation = 0ull;
	Sha256Digest contentSha256{};
	uint64_t contentHash64 = 0ull;
	bool cacheHit = false;
	bool archiveHit = false;
	bool texturesCompleteAndResident = true;
	const MaterialPipelineEntry* entry = nullptr;
};

// Explicit Visibility-Buffer Primary & Overflow Tile-Shade Renderer Handoff Contract
struct VisBufferShadeBindings {
	id<MTLBuffer> visUniformsBuf = nil;         // VisBufferUniforms (384 B)
	id<MTLBuffer> visBuffer = nil;              // uint64_t[W*H]
	id<MTLBuffer> meshletsBuf = nil;            // VisBufferMeshletGpu[]
	id<MTLBuffer> verticesBuf = nil;            // VisBufferVertexGpu[]
	id<MTLBuffer> localIndicesBuf = nil;        // uint8_t[]
	id<MTLBuffer> tileBinsBuf = nil;            // MaterialTileBinGpu[] (Primary only)
	id<MTLBuffer> tileBinCountBuf = nil;        // uint32_t (Primary only)
	id<MTLBuffer> instancesBuf = nil;           // Optional VisBufferInstanceGpu[]
	id<MTLBuffer> meshletInstanceIdsBuf = nil;  // Optional uint32_t[]
	id<MTLBuffer> errorCountBuf = nil;          // Optional atomic_uint (4 B); uses registry sink if nil
	id<MTLTexture> outRadiance = nil;           // write RGBA16F/RGBA32F
	id<MTLTexture> outNormalRoughness = nil;    // write RGBA16F/RGBA32F
	id<MTLTexture> outThermalAcoustic = nil;    // write RGBA16F/RGBA32F
	id<MTLTexture> outMechanicalEmission = nil; // write RGBA16F/RGBA32F
	id<MTLTexture> textureArrayOverride = nil;  // Optional explicit texture2d_array override
	id<MTLBuffer> texBindingsBufOverride = nil; // Optional explicit MaterialTextureSlotBinding[] override
	MaterialVisShadeUniforms matUniforms{};
	// Resident VisBuffer slot filter (UINT32_MAX = default to stable materialId for backwards compatibility).
	// Allows resolving a compiled pipeline by stable materialId while filtering tiles/pixels by resident slot!
	uint32_t targetMaterialSlot = UINT32_MAX;
	uint32_t primaryBinDispatchCount = 0u;      // Primary: classified tile bin count
	uint32_t tileSizePx = 8u;                   // Primary: threadgroup width/height (e.g. 8x8)
	uint32_t viewportWidth = 0u;                // Overflow: full-screen width
	uint32_t viewportHeight = 0u;               // Overflow: full-screen height
};

struct MaterialTextureBindingState {
	id<MTLTexture> textureArray = nil;
	id<MTLBuffer> bindingsBuffer = nil;
	std::vector<MaterialTextureSlotBinding> bindings{};
	uint32_t bindingCount = 0u;
	uint64_t revision = 0ull;
	uint64_t appliedGeneration = 0ull;
	bool completeAndResident = false;
};

struct CompiledMetalLibraryArtifact {
	CompiledMaterialShader compiled{};
	id<MTLLibrary> library = nil;
	id<MTLFunction> batchFn = nil;
	id<MTLFunction> visPrimaryFn = nil;
	id<MTLFunction> visOverflowFn = nil;
	id<MTLFunction> frameGBufferFn = nil;
	id<MTLFunction> visGBufferFn = nil;
	double libraryCompileTimeUs = 0.0;
};

struct BuiltMaterialPipelineArtifact {
	MaterialPipelineEntry entry{};
	bool cacheHit = false;
	bool archiveHit = false;
};

[[nodiscard]] inline bool validateMaterialTextureBindingsComplete(
	const std::vector<uint32_t>& requiredSlots, id<MTLTexture> texArray,
	const std::vector<MaterialTextureSlotBinding>& bindings, uint32_t& outFirstMissingSlot ) noexcept {
	outFirstMissingSlot = 0xFFFFFFFFu;
	if ( requiredSlots.empty() ) {
		return true;
	}
	if ( texArray == nil || texArray.textureType != MTLTextureType2DArray ) {
		outFirstMissingSlot = requiredSlots[0];
		return false;
	}
	const uint32_t arrayLen = static_cast<uint32_t>( texArray.arrayLength );
	for ( const uint32_t slot : requiredSlots ) {
		if ( slot >= bindings.size() ) {
			outFirstMissingSlot = slot;
			return false;
		}
		const MaterialTextureSlotBinding& b = bindings[slot];
		const bool ok =
			( ( b.flags & engine::materials::kMatTexFlagBoundAndResident ) ==
			  engine::materials::kMatTexFlagBoundAndResident ) &&
			( b.arraySlice != 0xFFFFFFFFu ) && ( b.arraySlice < arrayLen ) && ( b.width > 0u ) && ( b.height > 0u ) &&
			( b.totalMips == 0u || b.residentMip < b.totalMips );
		if ( !ok ) {
			outFirstMissingSlot = slot;
			return false;
		}
	}
	return true;
}

[[nodiscard]] inline GraphResult<CompiledMetalLibraryArtifact>
compileStandaloneMetal31Library( id<MTLDevice> device, const MaterialGraphCompilerConfig& cfg,
								 const CompiledMaterialShader& compiled ) {
	if ( device == nil ) {
		return graphErr<CompiledMetalLibraryArtifact>( GraphErrorCode::DeviceUnavailable, compiled.graphName,
													   "No attached MTLDevice for Metal 3.1 shader compilation" );
	}
	const auto t0 = std::chrono::steady_clock::now();

	std::string compileSrc = compiled.metalSource;
	if ( cfg.strictMetalWarningsAsErrors ) {
		const std::string pragmas =
			" _Pragma(\"clang diagnostic error \\\"-Wunused-variable\\\"\")"
			" _Pragma(\"clang diagnostic error \\\"-Wunused-parameter\\\"\")"
			" _Pragma(\"clang diagnostic error \\\"-Wunused-value\\\"\")"
			" _Pragma(\"clang diagnostic error \\\"-Wuninitialized\\\"\")"
			" _Pragma(\"clang diagnostic error \\\"-Wreturn-type\\\"\")";
		const std::string_view anchor = "using namespace metal;";
		const size_t pos = compileSrc.find( anchor );
		if ( pos != std::string::npos ) {
			compileSrc.insert( pos + anchor.size(), pragmas );
		}
	}

	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
#if defined( __MAC_15_0 )
	if ( @available( macOS 15.0, * ) ) {
		opts.mathMode = cfg.useSafeMathMode ? MTLMathModeSafe : MTLMathModeFast;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	}
#endif

	NSString* nsSrc = [[NSString alloc] initWithBytes:compileSrc.data()
											   length:compileSrc.size()
											 encoding:NSUTF8StringEncoding];
	if ( nsSrc == nil ) {
		return graphErr<CompiledMetalLibraryArtifact>( GraphErrorCode::MetalCompileError, compiled.graphName,
													   "Failed converting generated Metal 3.1 source to NSString" );
	}

	NSError* compileErr = nil;
	id<MTLLibrary> lib = [device newLibraryWithSource:nsSrc options:opts error:&compileErr];
	if ( lib == nil ) {
		std::string detail = "Metal 3.1 shader compilation failed";
		if ( compileErr != nil && compileErr.localizedDescription != nil &&
			 compileErr.localizedDescription.UTF8String != nullptr ) {
			detail += ": ";
			detail += compileErr.localizedDescription.UTF8String;
		}
		return graphErr<CompiledMetalLibraryArtifact>( GraphErrorCode::MetalCompileError, compiled.graphName,
													   std::move( detail ) );
	}
	if ( cfg.strictMetalWarningsAsErrors && compileErr != nil ) {
		std::string detail = "Metal 3.1 shader emitted compiler warning under strict -Werror";
		if ( compileErr.localizedDescription != nil && compileErr.localizedDescription.UTF8String != nullptr ) {
			detail += ": ";
			detail += compileErr.localizedDescription.UTF8String;
		}
		return graphErr<CompiledMetalLibraryArtifact>( GraphErrorCode::MetalWarningAsError, compiled.graphName,
													   std::move( detail ) );
	}

	auto loadFn = [&]( const std::string& fnName ) -> id<MTLFunction> {
		NSString* nsName = [[NSString alloc] initWithBytes:fnName.data()
													length:fnName.size()
												  encoding:NSUTF8StringEncoding];
		return nsName != nil ? [lib newFunctionWithName:nsName] : nil;
	};

	id<MTLFunction> batchFn = loadFn( compiled.kernelFunctionName );
	id<MTLFunction> visPrimaryFn = loadFn( compiled.visPrimaryKernelName );
	id<MTLFunction> visOverflowFn = loadFn( compiled.visOverflowKernelName );
	id<MTLFunction> frameGBufferFn = loadFn( compiled.frameGBufferKernelName );
	id<MTLFunction> visGBufferFn = loadFn( compiled.visGBufferKernelName );
	if ( batchFn == nil || visPrimaryFn == nil || visOverflowFn == nil || frameGBufferFn == nil ||
		 visGBufferFn == nil ) {
		return graphErr<CompiledMetalLibraryArtifact>(
			GraphErrorCode::MetalCompileError, compiled.graphName,
			"Generated Metal 3.1 library missing required compute entry points (" + compiled.kernelFunctionName +
				", " + compiled.visPrimaryKernelName + ", " + compiled.visOverflowKernelName + ", " +
				compiled.frameGBufferKernelName + ", " + compiled.visGBufferKernelName + ")" );
	}

	const auto t1 = std::chrono::steady_clock::now();
	CompiledMetalLibraryArtifact art{};
	art.compiled = compiled;
	art.library = lib;
	art.batchFn = batchFn;
	art.visPrimaryFn = visPrimaryFn;
	art.visOverflowFn = visOverflowFn;
	art.frameGBufferFn = frameGBufferFn;
	art.visGBufferFn = visGBufferFn;
	art.libraryCompileTimeUs = std::chrono::duration<double, std::micro>( t1 - t0 ).count();
	return graphOk<CompiledMetalLibraryArtifact>( std::move( art ) );
}

class MaterialPipelineRegistry : public engine::materials::ICompiledMaterialProvider {
	struct PublishedTable {
		std::vector<MaterialPipelineEntry> entries{};
		std::vector<uint32_t> materialIdToSlot{};               // Direct O(1) index by persistent materialId
		std::vector<uint64_t> materialAppliedGeneration{};      // Monotonic latest applied generation per materialId
		std::vector<MaterialTextureBindingState> texBindings{}; // Persistent per-materialId texture bindings
		engine::core::FlatHashMap<Sha256Digest, uint32_t, Sha256DigestHash> sha256ToSlot{};
		engine::core::FlatHashMap<uint64_t, uint32_t> hash64ToSlot{};
	};

	id<MTLDevice> device_ = nil;
	id<MTLBuffer> statusSinkBuf_ = nil;        // 4 B atomic status sink when caller passes nil
	id<MTLBuffer> dummyInstanceBuf_ = nil;     // 144 B zeroed buffer for optional VisBuffer instances slot
	id<MTLBuffer> dummyInstanceIdsBuf_ = nil;  // 4 B zeroed buffer for optional VisBuffer instance-id slot
	id<MTLBuffer> dummySceneMatBuf_ = nil;     // 64 B zeroed buffer for optional GpuMaterialSlotRecord slot
	MaterialGraphCompilerConfig cfg_{};
	engine::streaming::ShaderPipelineStreamer streamer_{};
	bool streamerInitialized_ = false;
	std::atomic<const PublishedTable*> published_{ nullptr };
	std::vector<std::unique_ptr<PublishedTable>> ownedTables_{};
	uint32_t nextMaterialId_ = 0u;
	uint32_t invalidationEpoch_ = 0u;
	mutable std::atomic<uint64_t> cacheHits_{ 0ull };
	mutable std::atomic<uint64_t> cacheMisses_{ 0ull };
	mutable std::atomic<uint64_t> archiveHits_{ 0ull };
	mutable std::atomic<uint64_t> invalidationCount_{ 0ull };
	mutable std::atomic<uint64_t> staleGenerationRejections_{ 0ull };

	static constexpr uint32_t kInvalidSlot = UINT32_MAX;

	void publishNewTable( std::unique_ptr<PublishedTable> nextTable ) {
		const PublishedTable* raw = nextTable.get();
		ownedTables_.push_back( std::move( nextTable ) );
		published_.store( raw, std::memory_order_release );
	}

	const PublishedTable* ensureTable() {
		const PublishedTable* cur = published_.load( std::memory_order_acquire );
		if ( cur == nullptr ) {
			auto initTbl = std::make_unique<PublishedTable>();
			publishNewTable( std::move( initTbl ) );
			cur = published_.load( std::memory_order_acquire );
		}
		return cur;
	}

	[[nodiscard]] id<MTLBuffer> uploadBindingBuffer( std::span<const MaterialTextureSlotBinding> bindings ) const {
		if ( device_ == nil || bindings.empty() ) {
			return nil;
		}
		const size_t bytes = bindings.size() * sizeof( MaterialTextureSlotBinding );
		id<MTLBuffer> buf = [device_ newBufferWithBytes:bindings.data()
												 length:bytes
												options:MTLResourceStorageModeShared];
		return buf;
	}

	static void attachTextureStateToEntry( MaterialPipelineEntry& e, MaterialTextureBindingState* state ) {
		if ( state != nullptr ) {
			e.boundTextureArray = state->textureArray;
			e.boundTexBindingsBuf = state->bindingsBuffer;
			e.boundTexBindings = state->bindings;
			e.boundTexBindingCount = state->bindingCount;
			e.textureBindingRevision = state->revision;
		} else {
			e.boundTextureArray = nil;
			e.boundTexBindingsBuf = nil;
			e.boundTexBindings.clear();
			e.boundTexBindingCount = 0u;
			e.textureBindingRevision = 0ull;
		}
		uint32_t missingSlot = 0xFFFFFFFFu;
		const bool complete =
			!e.usesTextures ||
			( e.boundTexBindingsBuf != nil &&
			  validateMaterialTextureBindingsComplete( e.requiredTextureSlots, e.boundTextureArray,
													   e.boundTexBindings, missingSlot ) );
		e.texturesCompleteAndResident = complete;
		if ( state != nullptr ) {
			state->completeAndResident = complete;
		}
	}

	static bool computeTextureStateComplete( const MaterialPipelineEntry& e,
											 const MaterialTextureBindingState* state,
											 uint32_t& outMissingSlot ) noexcept {
		outMissingSlot = 0xFFFFFFFFu;
		if ( !e.usesTextures ) {
			return true;
		}
		if ( state == nullptr || state->bindingsBuffer == nil ) {
			if ( !e.requiredTextureSlots.empty() ) {
				outMissingSlot = e.requiredTextureSlots[0];
			}
			return false;
		}
		return validateMaterialTextureBindingsComplete( e.requiredTextureSlots, state->textureArray, state->bindings,
														outMissingSlot );
	}

public:
	MaterialPipelineRegistry() = default;
	MaterialPipelineRegistry( const MaterialPipelineRegistry& ) = delete;
	MaterialPipelineRegistry& operator=( const MaterialPipelineRegistry& ) = delete;

	void initialize( id<MTLDevice> device, const MaterialGraphCompilerConfig& cfg ) {
		device_ = device;
		cfg_ = cfg;
		nextMaterialId_ = 0u;
		invalidationEpoch_ = 0u;
		cacheHits_.store( 0ull, std::memory_order_relaxed );
		cacheMisses_.store( 0ull, std::memory_order_relaxed );
		archiveHits_.store( 0ull, std::memory_order_relaxed );
		invalidationCount_.store( 0ull, std::memory_order_relaxed );
		staleGenerationRejections_.store( 0ull, std::memory_order_relaxed );
		streamerInitialized_ = false;

		if ( device_ != nil ) {
			const uint32_t zeroU32 = 0u;
			statusSinkBuf_ = [device_ newBufferWithBytes:&zeroU32
												  length:sizeof( uint32_t )
												 options:MTLResourceStorageModeShared];
			const std::array<uint8_t, 144> zeroInst{};
			dummyInstanceBuf_ = [device_ newBufferWithBytes:zeroInst.data()
													 length:zeroInst.size()
													options:MTLResourceStorageModeShared];
			dummyInstanceIdsBuf_ = [device_ newBufferWithBytes:&zeroU32
														length:sizeof( uint32_t )
													   options:MTLResourceStorageModeShared];
			const std::array<uint8_t, 64> zeroMat{};
			dummySceneMatBuf_ = [device_ newBufferWithBytes:zeroMat.data()
													 length:zeroMat.size()
													options:MTLResourceStorageModeShared];
			if ( cfg_.enableBinaryArchiveCache ) {
				engine::streaming::ShaderStreamerConfig sCfg{};
				sCfg.autoPopulateArchive = true;
				sCfg.maximizeConcurrentCompilation = true;
				auto st = streamer_.initialize( device_, sCfg );
				streamerInitialized_ = static_cast<bool>( st );
			}
		}

		auto initial = std::make_unique<PublishedTable>();
		const uint32_t cap = std::max<uint32_t>( cfg_.initialPipelineRegistryCapacity, 16u );
		initial->entries.reserve( cap );
		initial->materialIdToSlot.reserve( cap );
		initial->materialAppliedGeneration.reserve( cap );
		initial->texBindings.reserve( cap );
		initial->sha256ToSlot.reserve( cap );
		initial->hash64ToSlot.reserve( cap );
		ownedTables_.clear();
		publishNewTable( std::move( initial ) );
	}

	// ---- Persistent MTLBinaryArchive Lifecycle (delegated to ShaderPipelineStreamer) ----

	[[nodiscard]] GraphResult<engine::fx::Unit> openBinaryArchive( const std::string& path ) {
		if ( !streamerInitialized_ ) {
			return graphErr<engine::fx::Unit>( GraphErrorCode::BinaryArchiveError, path,
											   "ShaderPipelineStreamer is not initialized" );
		}
		auto st = streamer_.openBinaryArchive( path );
		if ( !st ) {
			return graphErr<engine::fx::Unit>( GraphErrorCode::BinaryArchiveError, path,
											   "Failed opening MTLBinaryArchive: " + streamer_.lastError() );
		}
		return graphOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] GraphResult<engine::fx::Unit> saveBinaryArchive( const std::string& path ) {
		if ( !streamerInitialized_ ) {
			return graphErr<engine::fx::Unit>( GraphErrorCode::BinaryArchiveError, path,
											   "ShaderPipelineStreamer is not initialized" );
		}
		auto st = streamer_.saveBinaryArchive( path );
		if ( !st ) {
			return graphErr<engine::fx::Unit>( GraphErrorCode::BinaryArchiveError, path,
											   "Failed saving MTLBinaryArchive: " + streamer_.lastError() );
		}
		return graphOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	// ---- Zero-Allocation, Lockless Steady-State Hot-Path Lookups ----

	[[nodiscard]] const MaterialPipelineEntry* findByMaterialId( uint32_t materialId ) const noexcept {
		const PublishedTable* tbl = published_.load( std::memory_order_acquire );
		if ( tbl == nullptr || materialId >= tbl->materialIdToSlot.size() ) {
			return nullptr;
		}
		const uint32_t slot = tbl->materialIdToSlot[materialId];
		return ( slot < tbl->entries.size() ) ? &tbl->entries[slot] : nullptr;
	}

	[[nodiscard]] const MaterialPipelineEntry* findBySha256( const Sha256Digest& digest ) const noexcept {
		const PublishedTable* tbl = published_.load( std::memory_order_acquire );
		if ( tbl == nullptr ) {
			return nullptr;
		}
		const uint32_t* slot = tbl->sha256ToSlot.findPtr( digest );
		if ( slot == nullptr || *slot >= tbl->entries.size() ) {
			return nullptr;
		}
		cacheHits_.fetch_add( 1ull, std::memory_order_relaxed );
		return &tbl->entries[*slot];
	}

	[[nodiscard]] const MaterialPipelineEntry* findByHash64( uint64_t hash64 ) const noexcept {
		const PublishedTable* tbl = published_.load( std::memory_order_acquire );
		if ( tbl == nullptr ) {
			return nullptr;
		}
		const uint32_t* slot = tbl->hash64ToSlot.findPtr( hash64 );
		if ( slot == nullptr || *slot >= tbl->entries.size() ) {
			return nullptr;
		}
		cacheHits_.fetch_add( 1ull, std::memory_order_relaxed );
		return &tbl->entries[*slot];
	}

	[[nodiscard]] const MaterialTextureBindingState* findTextureBindings( uint32_t materialId ) const noexcept {
		const PublishedTable* tbl = published_.load( std::memory_order_acquire );
		if ( tbl == nullptr || materialId >= tbl->texBindings.size() ) {
			return nullptr;
		}
		return &tbl->texBindings[materialId];
	}

	[[nodiscard]] uint64_t latestAppliedGeneration( uint32_t materialId ) const noexcept {
		const PublishedTable* tbl = published_.load( std::memory_order_acquire );
		if ( tbl == nullptr || materialId >= tbl->materialAppliedGeneration.size() ) {
			return 0ull;
		}
		return tbl->materialAppliedGeneration[materialId];
	}

	[[nodiscard]] uint64_t latestAppliedTextureGeneration( uint32_t materialId ) const noexcept {
		const PublishedTable* tbl = published_.load( std::memory_order_acquire );
		if ( tbl == nullptr || materialId >= tbl->texBindings.size() ) {
			return 0ull;
		}
		return tbl->texBindings[materialId].appliedGeneration;
	}

	[[nodiscard]] id<MTLComputePipelineState> pipelineForMaterialId( uint32_t materialId ) const noexcept {
		const MaterialPipelineEntry* e = findByMaterialId( materialId );
		return e != nullptr ? e->computePipelineState : nil;
	}
	[[nodiscard]] id<MTLComputePipelineState> visPrimaryPipelineForMaterialId( uint32_t materialId ) const noexcept {
		const MaterialPipelineEntry* e = findByMaterialId( materialId );
		return e != nullptr ? e->visPrimaryPipelineState : nil;
	}
	[[nodiscard]] id<MTLComputePipelineState> visOverflowPipelineForMaterialId( uint32_t materialId ) const noexcept {
		const MaterialPipelineEntry* e = findByMaterialId( materialId );
		return e != nullptr ? e->visOverflowPipelineState : nil;
	}

	// ---- Immediate Cache & PSO Invalidation (zero stale PSOs after edits!) ----

	// Immediately evicts the active PSO mapping for `materialId` and removes its
	// content-hash cache entries if no other materialId references that slot.
	bool invalidateMaterial( uint32_t materialId ) {
		const PublishedTable* cur = published_.load( std::memory_order_acquire );
		if ( cur == nullptr || materialId >= cur->materialIdToSlot.size() ) {
			return false;
		}
		const uint32_t oldSlot = cur->materialIdToSlot[materialId];
		if ( oldSlot == kInvalidSlot || oldSlot >= cur->entries.size() ) {
			return false;
		}
		auto next = std::make_unique<PublishedTable>( *cur );
		next->materialIdToSlot[materialId] = kInvalidSlot;
		bool stillReferenced = false;
		for ( uint32_t s : next->materialIdToSlot ) {
			if ( s == oldSlot ) {
				stillReferenced = true;
				break;
			}
		}
		if ( !stillReferenced ) {
			const MaterialPipelineEntry& oldEntry = next->entries[oldSlot];
			next->sha256ToSlot.erase( oldEntry.contentSha256 );
			next->hash64ToSlot.erase( oldEntry.contentHash64 );
		}
		++invalidationEpoch_;
		invalidationCount_.fetch_add( 1ull, std::memory_order_relaxed );
		publishNewTable( std::move( next ) );
		return true;
	}

	// Invalidates the SHA-256 / Hash64 cache entry for `materialId` while preserving
	// the live `materialIdToSlot[materialId]` PSO for atomic keep-previous rollback.
	bool invalidateCacheForMaterial( uint32_t materialId ) {
		const PublishedTable* cur = published_.load( std::memory_order_acquire );
		if ( cur == nullptr || materialId >= cur->materialIdToSlot.size() ) {
			return false;
		}
		const uint32_t oldSlot = cur->materialIdToSlot[materialId];
		if ( oldSlot == kInvalidSlot || oldSlot >= cur->entries.size() ) {
			return false;
		}
		auto next = std::make_unique<PublishedTable>( *cur );
		const MaterialPipelineEntry& oldEntry = next->entries[oldSlot];
		next->sha256ToSlot.erase( oldEntry.contentSha256 );
		next->hash64ToSlot.erase( oldEntry.contentHash64 );
		++invalidationEpoch_;
		invalidationCount_.fetch_add( 1ull, std::memory_order_relaxed );
		publishNewTable( std::move( next ) );
		return true;
	}

	// ---- Per-Material Real Texture Residency Binding & Invalidation (ZERO fallback!) ----

	[[nodiscard]] GraphResult<uint32_t>
	setMaterialTextureBindings( uint32_t materialId, id<MTLTexture> textureArray,
								std::span<const MaterialTextureSlotBinding> bindings,
								uint64_t generation = 0ull ) {
		if ( device_ == nil ) {
			return graphErr<uint32_t>( GraphErrorCode::DeviceUnavailable, "MaterialPipelineRegistry",
									   "Cannot bind textures without attached MTLDevice" );
		}
		const PublishedTable* cur = ensureTable();
		if ( generation > 0ull && materialId < cur->texBindings.size() &&
			 generation < cur->texBindings[materialId].appliedGeneration ) {
			staleGenerationRejections_.fetch_add( 1ull, std::memory_order_relaxed );
			return graphErr<uint32_t>(
				GraphErrorCode::StaleGeneration, "materialId=" + std::to_string( materialId ),
				"Rejected stale texture binding generation " + std::to_string( generation ) + " (< applied " +
					std::to_string( cur->texBindings[materialId].appliedGeneration ) + ")" );
		}
		auto next = std::make_unique<PublishedTable>( *cur );
		if ( materialId >= next->texBindings.size() ) {
			next->texBindings.resize( size_t( materialId ) + 1u );
		}
		MaterialTextureBindingState& state = next->texBindings[materialId];
		state.textureArray = textureArray;
		state.bindings.assign( bindings.begin(), bindings.end() );
		state.bindingCount = static_cast<uint32_t>( bindings.size() );
		state.bindingsBuffer = uploadBindingBuffer( bindings );
		++state.revision;
		state.appliedGeneration = ( generation > 0ull ) ? generation : ( state.appliedGeneration + 1ull );

		bool validForActivePso = true;
		uint32_t missingSlot = 0xFFFFFFFFu;
		state.completeAndResident = false;
		if ( materialId < next->materialIdToSlot.size() ) {
			const uint32_t slot = next->materialIdToSlot[materialId];
			if ( slot < next->entries.size() ) {
				const bool complete = computeTextureStateComplete( next->entries[slot], &state, missingSlot );
				state.completeAndResident = complete;
				if ( next->entries[slot].materialId == materialId ) {
					attachTextureStateToEntry( next->entries[slot], &state );
				}
				if ( next->entries[slot].usesTextures && !complete ) {
					validForActivePso = false;
				}
			}
		}
		const uint32_t newRev = static_cast<uint32_t>( state.revision );
		publishNewTable( std::move( next ) );

		if ( !validForActivePso && cfg_.strictUnboundTextureFailure ) {
			return graphErr<uint32_t>(
				GraphErrorCode::UnboundTextureSlot, "materialId=" + std::to_string( materialId ),
				"Required texture slot " + std::to_string( missingSlot ) +
					" is missing, non-resident, or out-of-range in bound Texture2DArray" );
		}
		return graphOk<uint32_t>( newRev );
	}

	[[nodiscard]] GraphResult<uint32_t>
	updateMaterialTextureSlot( uint32_t materialId, uint32_t textureSlot, id<MTLTexture> textureArray,
							   const MaterialTextureSlotBinding& binding, uint64_t generation = 0ull ) {
		const PublishedTable* cur = ensureTable();
		if ( generation > 0ull && materialId < cur->texBindings.size() &&
			 generation < cur->texBindings[materialId].appliedGeneration ) {
			staleGenerationRejections_.fetch_add( 1ull, std::memory_order_relaxed );
			return graphErr<uint32_t>(
				GraphErrorCode::StaleGeneration, "materialId=" + std::to_string( materialId ),
				"Rejected stale texture slot update generation " + std::to_string( generation ) + " (< applied " +
					std::to_string( cur->texBindings[materialId].appliedGeneration ) + ")" );
		}
		std::vector<MaterialTextureSlotBinding> merged{};
		id<MTLTexture> activeArray = textureArray;
		if ( materialId < cur->texBindings.size() ) {
			merged = cur->texBindings[materialId].bindings;
			if ( activeArray == nil ) {
				activeArray = cur->texBindings[materialId].textureArray;
			}
		}
		if ( textureSlot >= merged.size() ) {
			MaterialTextureSlotBinding unbound{};
			unbound.arraySlice = 0xFFFFFFFFu;
			unbound.flags = engine::materials::kMatTexFlagNone;
			merged.resize( size_t( textureSlot ) + 1u, unbound );
		}
		merged[textureSlot] = binding;
		return setMaterialTextureBindings( materialId, activeArray, merged, generation );
	}

	// Immediately marks `textureSlot` unbound/non-resident for `materialId`, causing
	// hot-path encoders to refuse dispatch immediately rather than drawing stale or white textures.
	bool invalidateTextureBinding( uint32_t materialId, uint32_t textureSlot, uint64_t generation = 0ull ) {
		const PublishedTable* cur = published_.load( std::memory_order_acquire );
		if ( cur == nullptr || materialId >= cur->texBindings.size() ) {
			return false;
		}
		if ( generation > 0ull && generation < cur->texBindings[materialId].appliedGeneration ) {
			staleGenerationRejections_.fetch_add( 1ull, std::memory_order_relaxed );
			return false;
		}
		auto next = std::make_unique<PublishedTable>( *cur );
		MaterialTextureBindingState& state = next->texBindings[materialId];
		if ( textureSlot < state.bindings.size() ) {
			state.bindings[textureSlot].arraySlice = 0xFFFFFFFFu;
			state.bindings[textureSlot].flags = engine::materials::kMatTexFlagNone;
			state.bindingsBuffer = uploadBindingBuffer( state.bindings );
		}
		++state.revision;
		state.appliedGeneration = ( generation > 0ull ) ? generation : ( state.appliedGeneration + 1ull );
		state.completeAndResident = false;
		if ( materialId < next->materialIdToSlot.size() ) {
			const uint32_t slot = next->materialIdToSlot[materialId];
			if ( slot < next->entries.size() ) {
				uint32_t missingSlot = 0xFFFFFFFFu;
				state.completeAndResident = computeTextureStateComplete( next->entries[slot], &state, missingSlot );
				if ( next->entries[slot].materialId == materialId ) {
					attachTextureStateToEntry( next->entries[slot], &state );
				}
			}
		}
		invalidationCount_.fetch_add( 1ull, std::memory_order_relaxed );
		publishNewTable( std::move( next ) );
		return true;
	}

	// ---- Internal Stage Helpers Used by Both Direct Calls & Composed `engine::fx::Effect` Pipeline ----

	[[nodiscard]] GraphResult<BuiltMaterialPipelineArtifact>
	hydratePipelinesFromLibrary( const CompiledMetalLibraryArtifact& libArt, uint32_t materialId,
								 bool forceInvalidate = false ) {
		if ( device_ == nil ) {
			return graphErr<BuiltMaterialPipelineArtifact>( GraphErrorCode::DeviceUnavailable,
															libArt.compiled.graphName,
															"MaterialPipelineRegistry has no attached MTLDevice" );
		}
		const PublishedTable* cur = ensureTable();
		const uint32_t assignedId = ( materialId == UINT32_MAX ) ? nextMaterialId_ : materialId;

		// Fast path: exact SHA-256 cache hit when not forced to invalidate
		if ( !forceInvalidate ) {
			if ( const uint32_t* existingSlot = cur->sha256ToSlot.findPtr( libArt.compiled.contentSha256 ) ) {
				BuiltMaterialPipelineArtifact hit{};
				hit.entry = cur->entries[*existingSlot];
				hit.entry.materialId = assignedId;
				hit.cacheHit = true;
				hit.archiveHit = hit.entry.compiledFromBinaryArchive;
				return graphOk<BuiltMaterialPipelineArtifact>( std::move( hit ) );
			}
		}

		if ( cfg_.maxPipelineRegistryEntries > 0u &&
			 cur->entries.size() >= size_t( cfg_.maxPipelineRegistryEntries ) ) {
			return graphErr<BuiltMaterialPipelineArtifact>(
				GraphErrorCode::RegistryCapacityExceeded, libArt.compiled.graphName,
				"MaterialPipelineRegistry reached max_pipeline_registry_entries (" +
					std::to_string( cfg_.maxPipelineRegistryEntries ) + ")" );
		}

		const auto t0 = std::chrono::steady_clock::now();
		id<MTLComputePipelineState> batchPso = nil;
		id<MTLComputePipelineState> visPrimaryPso = nil;
		id<MTLComputePipelineState> visOverflowPso = nil;
		id<MTLComputePipelineState> frameGBufPso = nil;
		id<MTLComputePipelineState> visGBufPso = nil;
		engine::streaming::PsoHandle batchH{};
		engine::streaming::PsoHandle visPrimaryH{};
		engine::streaming::PsoHandle visOverflowH{};
		engine::streaming::PsoHandle frameGBufH{};
		engine::streaming::PsoHandle visGBufH{};
		bool anyArchiveHit = false;

		if ( streamerInitialized_ && cfg_.enableBinaryArchiveCache ) {
			const std::string libName =
				forceInvalidate
					? ( "mat_" + libArt.compiled.contentSha256Hex + "_e" + std::to_string( invalidationEpoch_ + 1u ) )
					: ( "mat_" + libArt.compiled.contentSha256Hex );
			auto regRes = streamer_.registerLibrary( libName, libArt.library );
			if ( !regRes ) {
				return graphErr<BuiltMaterialPipelineArtifact>(
					GraphErrorCode::BinaryArchiveError, libArt.compiled.graphName,
					"ShaderPipelineStreamer::registerLibrary failed: " + streamer_.lastError() );
			}

			const uint64_t archHitsBefore = streamer_.telemetry().archiveHitCount;

			auto buildOne = [&]( const std::string& fnName,
								 engine::streaming::PsoHandle& outH ) -> GraphResult<id<MTLComputePipelineState>> {
				engine::streaming::ComputePsoDesc desc{};
				desc.libraryName = libName;
				desc.functionName = fnName;
				auto hRes = streamer_.compileTier0Compute( desc, false );
				if ( !hRes ) {
					return graphErr<id<MTLComputePipelineState>>(
						GraphErrorCode::MetalCompileError, libArt.compiled.graphName,
						"ShaderPipelineStreamer::compileTier0Compute failed for '" + fnName +
							"': " + streamer_.lastError() );
				}
				outH = hRes.value();
				auto resolved = streamer_.resolveCompute( outH );
				if ( resolved.pipeline == nil ) {
					return graphErr<id<MTLComputePipelineState>>(
						GraphErrorCode::MetalCompileError, libArt.compiled.graphName,
						"Resolved nil MTLComputePipelineState for '" + fnName + "'" );
				}
				return graphOk<id<MTLComputePipelineState>>( resolved.pipeline );
			};

			auto r0 = buildOne( libArt.compiled.kernelFunctionName, batchH );
			if ( !r0 )
				return GraphResult<BuiltMaterialPipelineArtifact>::failure( std::move( r0 ).error() );
			auto r1 = buildOne( libArt.compiled.visPrimaryKernelName, visPrimaryH );
			if ( !r1 )
				return GraphResult<BuiltMaterialPipelineArtifact>::failure( std::move( r1 ).error() );
			auto r2 = buildOne( libArt.compiled.visOverflowKernelName, visOverflowH );
			if ( !r2 )
				return GraphResult<BuiltMaterialPipelineArtifact>::failure( std::move( r2 ).error() );
			auto r3 = buildOne( libArt.compiled.frameGBufferKernelName, frameGBufH );
			if ( !r3 )
				return GraphResult<BuiltMaterialPipelineArtifact>::failure( std::move( r3 ).error() );
			auto r4 = buildOne( libArt.compiled.visGBufferKernelName, visGBufH );
			if ( !r4 )
				return GraphResult<BuiltMaterialPipelineArtifact>::failure( std::move( r4 ).error() );

			batchPso = r0.value();
			visPrimaryPso = r1.value();
			visOverflowPso = r2.value();
			frameGBufPso = r3.value();
			visGBufPso = r4.value();
			const uint64_t archHitsAfter = streamer_.telemetry().archiveHitCount;
			if ( archHitsAfter > archHitsBefore ) {
				anyArchiveHit = true;
				archiveHits_.fetch_add( archHitsAfter - archHitsBefore, std::memory_order_relaxed );
			}
		} else {
			auto directPso = [&]( id<MTLFunction> fn, const std::string& name )
				-> GraphResult<id<MTLComputePipelineState>> {
				NSError* psoErr = nil;
				id<MTLComputePipelineState> pso = [device_ newComputePipelineStateWithFunction:fn error:&psoErr];
				if ( pso == nil ) {
					std::string msg = "Failed creating MTLComputePipelineState for '" + name + "'";
					if ( psoErr != nil && psoErr.localizedDescription != nil &&
						 psoErr.localizedDescription.UTF8String != nullptr ) {
						msg += ": ";
						msg += psoErr.localizedDescription.UTF8String;
					}
					return graphErr<id<MTLComputePipelineState>>( GraphErrorCode::MetalCompileError,
																  libArt.compiled.graphName, std::move( msg ) );
				}
				return graphOk<id<MTLComputePipelineState>>( pso );
			};
			auto r0 = directPso( libArt.batchFn, libArt.compiled.kernelFunctionName );
			if ( !r0 )
				return GraphResult<BuiltMaterialPipelineArtifact>::failure( std::move( r0 ).error() );
			auto r1 = directPso( libArt.visPrimaryFn, libArt.compiled.visPrimaryKernelName );
			if ( !r1 )
				return GraphResult<BuiltMaterialPipelineArtifact>::failure( std::move( r1 ).error() );
			auto r2 = directPso( libArt.visOverflowFn, libArt.compiled.visOverflowKernelName );
			if ( !r2 )
				return GraphResult<BuiltMaterialPipelineArtifact>::failure( std::move( r2 ).error() );
			auto r3 = directPso( libArt.frameGBufferFn, libArt.compiled.frameGBufferKernelName );
			if ( !r3 )
				return GraphResult<BuiltMaterialPipelineArtifact>::failure( std::move( r3 ).error() );
			auto r4 = directPso( libArt.visGBufferFn, libArt.compiled.visGBufferKernelName );
			if ( !r4 )
				return GraphResult<BuiltMaterialPipelineArtifact>::failure( std::move( r4 ).error() );
			batchPso = r0.value();
			visPrimaryPso = r1.value();
			visOverflowPso = r2.value();
			frameGBufPso = r3.value();
			visGBufPso = r4.value();
		}

		const auto t1 = std::chrono::steady_clock::now();

		MaterialPipelineEntry entry{};
		entry.materialId = assignedId;
		entry.slotIndex = static_cast<uint32_t>( cur->entries.size() );
		entry.invalidationEpoch = invalidationEpoch_;
		entry.graphName = libArt.compiled.graphName;
		entry.evalFunctionName = libArt.compiled.evalFunctionName;
		entry.kernelFunctionName = libArt.compiled.kernelFunctionName;
		entry.visPrimaryKernelName = libArt.compiled.visPrimaryKernelName;
		entry.visOverflowKernelName = libArt.compiled.visOverflowKernelName;
		entry.frameGBufferKernelName = libArt.compiled.frameGBufferKernelName;
		entry.visGBufferKernelName = libArt.compiled.visGBufferKernelName;
		entry.contentSha256 = libArt.compiled.contentSha256;
		entry.contentSha256Hex = libArt.compiled.contentSha256Hex;
		entry.contentHash64 = libArt.compiled.contentHash64;
		entry.textureSlotCount = libArt.compiled.textureSlotCount;
		entry.requiredTextureSlots = libArt.compiled.requiredTextureSlots;
		entry.usesTextures = libArt.compiled.usesTextures;
		entry.usesAnalyticDerivatives = true;
		entry.whiteFurnace = libArt.compiled.whiteFurnace;
		entry.compileTimeUs =
			libArt.libraryCompileTimeUs + std::chrono::duration<double, std::micro>( t1 - t0 ).count();
		entry.compiledFromBinaryArchive = anyArchiveHit;
		entry.threadExecutionWidth = static_cast<uint32_t>( batchPso.threadExecutionWidth );
		entry.maxThreadsPerThreadgroup = static_cast<uint32_t>( batchPso.maxTotalThreadsPerThreadgroup );
		entry.staticThreadgroupMemoryBytes = static_cast<size_t>( batchPso.staticThreadgroupMemoryLength );
		entry.library = libArt.library;
		entry.kernelFunction = libArt.batchFn;
		entry.visPrimaryFunction = libArt.visPrimaryFn;
		entry.visOverflowFunction = libArt.visOverflowFn;
		entry.frameGBufferFunction = libArt.frameGBufferFn;
		entry.visGBufferFunction = libArt.visGBufferFn;
		entry.computePipelineState = batchPso;
		entry.visPrimaryPipelineState = visPrimaryPso;
		entry.visOverflowPipelineState = visOverflowPso;
		entry.frameGBufferPipelineState = frameGBufPso;
		entry.visGBufferPipelineState = visGBufPso;
		entry.batchPsoHandle = batchH;
		entry.visPrimaryPsoHandle = visPrimaryH;
		entry.visOverflowPsoHandle = visOverflowH;
		entry.frameGBufferPsoHandle = frameGBufH;
		entry.visGBufferPsoHandle = visGBufH;

		BuiltMaterialPipelineArtifact built{};
		built.entry = std::move( entry );
		built.cacheHit = false;
		built.archiveHit = anyArchiveHit;
		return graphOk<BuiltMaterialPipelineArtifact>( std::move( built ) );
	}

	[[nodiscard]] GraphResult<BuiltMaterialPipelineArtifact>
	bindTexturesForBuiltArtifact( const BuiltMaterialPipelineArtifact& inBuilt, uint32_t materialId,
								  bool requireTexturesResidentNow ) const {
		BuiltMaterialPipelineArtifact out = inBuilt;
		const PublishedTable* cur = published_.load( std::memory_order_acquire );
		const uint32_t targetId = ( materialId == UINT32_MAX ) ? out.entry.materialId : materialId;
		const MaterialTextureBindingState* state =
			( cur != nullptr && targetId < cur->texBindings.size() ) ? &cur->texBindings[targetId] : nullptr;
		uint32_t missingSlot = 0xFFFFFFFFu;
		const bool complete = computeTextureStateComplete( out.entry, state, missingSlot );
		if ( state != nullptr ) {
			out.entry.boundTextureArray = state->textureArray;
			out.entry.boundTexBindingsBuf = state->bindingsBuffer;
			out.entry.boundTexBindings = state->bindings;
			out.entry.boundTexBindingCount = state->bindingCount;
			out.entry.textureBindingRevision = state->revision;
		} else {
			out.entry.boundTextureArray = nil;
			out.entry.boundTexBindingsBuf = nil;
			out.entry.boundTexBindings.clear();
			out.entry.boundTexBindingCount = 0u;
			out.entry.textureBindingRevision = 0ull;
		}
		out.entry.texturesCompleteAndResident = complete;

		if ( requireTexturesResidentNow && cfg_.strictUnboundTextureFailure && out.entry.usesTextures && !complete ) {
			return graphErr<BuiltMaterialPipelineArtifact>(
				GraphErrorCode::UnboundTextureSlot, out.entry.graphName,
				"Material requires texture slot " + std::to_string( missingSlot ) +
					" which is unbound or non-resident (silent fallback forbidden)" );
		}
		return graphOk<BuiltMaterialPipelineArtifact>( std::move( out ) );
	}

	[[nodiscard]] GraphResult<MaterialPipelineRegistration>
	atomicPublishBuiltArtifact( const BuiltMaterialPipelineArtifact& ready, uint32_t materialId,
								uint32_t editRevision, bool forceInvalidate = false, uint64_t generation = 0ull ) {
		const PublishedTable* cur = ensureTable();
		const uint32_t assignedId = ( materialId == UINT32_MAX ) ? nextMaterialId_ : materialId;
		const uint64_t curAppliedGen =
			( assignedId < cur->materialAppliedGeneration.size() ) ? cur->materialAppliedGeneration[assignedId] : 0ull;

		// Strict stale-generation guard: NEVER clobber a newer applied pipeline with an older generation!
		if ( generation > 0ull && generation < curAppliedGen ) {
			staleGenerationRejections_.fetch_add( 1ull, std::memory_order_relaxed );
			return graphErr<MaterialPipelineRegistration>(
				GraphErrorCode::StaleGeneration, ready.entry.graphName,
				"Rejected stale material pipeline generation " + std::to_string( generation ) +
					" (< latest applied " + std::to_string( curAppliedGen ) + " for materialId=" +
					std::to_string( assignedId ) + ")" );
		}

		// Fast path: cache hit already mapped to targetId, textures match, and generation non-advancing -> ZERO heap allocs!
		if ( !forceInvalidate && ready.cacheHit && ( generation == 0ull || generation == curAppliedGen ) ) {
			if ( const uint32_t* existingSlot = cur->sha256ToSlot.findPtr( ready.entry.contentSha256 ) ) {
				const MaterialPipelineEntry& existing = cur->entries[*existingSlot];
				if ( assignedId < cur->materialIdToSlot.size() && cur->materialIdToSlot[assignedId] == *existingSlot &&
					 existing.texturesCompleteAndResident == ready.entry.texturesCompleteAndResident ) {
					cacheHits_.fetch_add( 1ull, std::memory_order_relaxed );
					return graphOk<MaterialPipelineRegistration>( MaterialPipelineRegistration{
						assignedId, *existingSlot, existing.editRevision, curAppliedGen, existing.contentSha256,
						existing.contentHash64, true, existing.compiledFromBinaryArchive,
						existing.texturesCompleteAndResident, &existing } );
				}
			}
		}

		auto next = std::make_unique<PublishedTable>( *cur );
		if ( assignedId >= next->materialIdToSlot.size() ) {
			next->materialIdToSlot.resize( size_t( assignedId ) + 1u, kInvalidSlot );
		}
		if ( assignedId >= next->materialAppliedGeneration.size() ) {
			next->materialAppliedGeneration.resize( size_t( assignedId ) + 1u, 0ull );
		}
		if ( assignedId >= next->texBindings.size() ) {
			next->texBindings.resize( size_t( assignedId ) + 1u );
		}

		const uint64_t appliedGen = ( generation > 0ull ) ? generation : ( curAppliedGen + 1ull );
		uint32_t targetSlot = kInvalidSlot;
		bool isCacheHit = ready.cacheHit;

		if ( !forceInvalidate ) {
			if ( const uint32_t* existingSlot = next->sha256ToSlot.findPtr( ready.entry.contentSha256 ) ) {
				targetSlot = *existingSlot;
				isCacheHit = true;
				next->materialIdToSlot[assignedId] = targetSlot;
				next->materialAppliedGeneration[assignedId] = appliedGen;
				uint32_t missingSlot = 0xFFFFFFFFu;
				next->texBindings[assignedId].completeAndResident =
					computeTextureStateComplete( next->entries[targetSlot], &next->texBindings[assignedId], missingSlot );
				if ( next->entries[targetSlot].materialId == assignedId ) {
					next->entries[targetSlot].generation = appliedGen;
					attachTextureStateToEntry( next->entries[targetSlot], &next->texBindings[assignedId] );
				}
				cacheHits_.fetch_add( 1ull, std::memory_order_relaxed );
			}
		}

		if ( targetSlot == kInvalidSlot ) {
			cacheMisses_.fetch_add( 1ull, std::memory_order_relaxed );
			targetSlot = static_cast<uint32_t>( next->entries.size() );
			MaterialPipelineEntry entry = ready.entry;
			entry.materialId = assignedId;
			entry.slotIndex = targetSlot;
			entry.editRevision = editRevision;
			entry.generation = appliedGen;
			attachTextureStateToEntry( entry, &next->texBindings[assignedId] );
			next->entries.push_back( std::move( entry ) );
			next->materialIdToSlot[assignedId] = targetSlot;
			next->materialAppliedGeneration[assignedId] = appliedGen;
			next->sha256ToSlot.insert_or_assign( next->entries[targetSlot].contentSha256, targetSlot );
			next->hash64ToSlot.insert_or_assign( next->entries[targetSlot].contentHash64, targetSlot );
			if ( forceInvalidate ) {
				++invalidationEpoch_;
			}
		}

		nextMaterialId_ = std::max( nextMaterialId_, assignedId + 1u );
		const PublishedTable* nextRaw = next.get();
		publishNewTable( std::move( next ) );
		const MaterialPipelineEntry& ref = nextRaw->entries[targetSlot];
		return graphOk<MaterialPipelineRegistration>( MaterialPipelineRegistration{
			assignedId, targetSlot, ref.editRevision, appliedGen, ref.contentSha256, ref.contentHash64, isCacheHit,
			ref.compiledFromBinaryArchive, ref.texturesCompleteAndResident, &ref } );
	}

	// ---- Direct Registration Conveniences ----

	[[nodiscard]] GraphResult<MaterialPipelineRegistration>
	registerCompiled( const CompiledMaterialShader& compiled, uint32_t materialId = UINT32_MAX,
					  bool forceInvalidate = false, uint32_t editRevision = 0u, uint64_t generation = 0ull ) {
		const PublishedTable* cur = ensureTable();
		if ( materialId != UINT32_MAX && generation > 0ull && materialId < cur->materialAppliedGeneration.size() &&
			 generation < cur->materialAppliedGeneration[materialId] ) {
			staleGenerationRejections_.fetch_add( 1ull, std::memory_order_relaxed );
			return graphErr<MaterialPipelineRegistration>(
				GraphErrorCode::StaleGeneration, compiled.graphName,
				"Rejected stale material registration generation " + std::to_string( generation ) );
		}
		// Zero-allocation fast path on exact SHA-256 + materialId cache hit!
		if ( !forceInvalidate ) {
			if ( const uint32_t* existingSlot = cur->sha256ToSlot.findPtr( compiled.contentSha256 ) ) {
				const MaterialPipelineEntry& existing = cur->entries[*existingSlot];
				const uint32_t targetId = ( materialId == UINT32_MAX ) ? existing.materialId : materialId;
				const uint64_t curAppliedGen = ( targetId < cur->materialAppliedGeneration.size() )
												   ? cur->materialAppliedGeneration[targetId]
												   : existing.generation;
				if ( targetId < cur->materialIdToSlot.size() && cur->materialIdToSlot[targetId] == *existingSlot &&
					 ( generation == 0ull || generation == curAppliedGen ) ) {
					cacheHits_.fetch_add( 1ull, std::memory_order_relaxed );
					return graphOk<MaterialPipelineRegistration>( MaterialPipelineRegistration{
						targetId, *existingSlot, existing.editRevision, curAppliedGen, existing.contentSha256,
						existing.contentHash64, true, existing.compiledFromBinaryArchive,
						existing.texturesCompleteAndResident, &existing } );
				}
				BuiltMaterialPipelineArtifact hit{};
				hit.entry = existing;
				hit.cacheHit = true;
				hit.archiveHit = existing.compiledFromBinaryArchive;
				return atomicPublishBuiltArtifact( hit, targetId, editRevision, false, generation );
			}
		}

		auto libRes = compileStandaloneMetal31Library( device_, cfg_, compiled );
		if ( !libRes ) {
			return GraphResult<MaterialPipelineRegistration>::failure( std::move( libRes ).error() );
		}
		auto builtRes = hydratePipelinesFromLibrary( libRes.value(), materialId, forceInvalidate );
		if ( !builtRes ) {
			return GraphResult<MaterialPipelineRegistration>::failure( std::move( builtRes ).error() );
		}
		auto boundRes = bindTexturesForBuiltArtifact( builtRes.value(), materialId, false );
		if ( !boundRes ) {
			return GraphResult<MaterialPipelineRegistration>::failure( std::move( boundRes ).error() );
		}
		return atomicPublishBuiltArtifact( boundRes.value(), materialId, editRevision, forceInvalidate, generation );
	}

	[[nodiscard]] GraphResult<MaterialPipelineRegistration>
	compileAndRegister( const MaterialGraph& graph, uint32_t materialId = UINT32_MAX,
						bool forceInvalidate = false, uint32_t editRevision = 0u, uint64_t generation = 0ull ) {
		auto compiledRes = MaterialGraphCompiler::compile( graph, cfg_ );
		if ( !compiledRes ) {
			return GraphResult<MaterialPipelineRegistration>::failure( std::move( compiledRes ).error() );
		}
		return registerCompiled( compiledRes.value(), materialId, forceInvalidate, editRevision, generation );
	}

	[[nodiscard]] GraphResult<MaterialPipelineRegistration>
	compileJsonAndRegister( std::string_view jsonText, uint32_t materialId = UINT32_MAX,
							std::string_view sourceLabel = "<json>", bool forceInvalidate = false ) {
		auto compiledRes = MaterialGraphCompiler::compileJson( jsonText, cfg_, sourceLabel );
		if ( !compiledRes ) {
			return GraphResult<MaterialPipelineRegistration>::failure( std::move( compiledRes ).error() );
		}
		return registerCompiled( compiledRes.value(), materialId, forceInvalidate );
	}

	// ---- Lockless, Zero-C++-Allocation Hot-Path Compute Encoders (ZERO white fallback!) ----

	[[nodiscard]] bool encodeTileShade( id<MTLComputeCommandEncoder> enc, uint32_t materialId,
										const MaterialTileUniforms& uniforms, id<MTLBuffer> inputBuffer,
										id<MTLBuffer> outputBuffer, id<MTLTexture> textureArrayOverride = nil,
										id<MTLBuffer> texBindingsBufOverride = nil,
										id<MTLBuffer> evalStatusBuffer = nil ) const noexcept {
		const PublishedTable* tbl = published_.load( std::memory_order_acquire );
		if ( tbl == nullptr || materialId >= tbl->materialIdToSlot.size() ) {
			return false;
		}
		const uint32_t slot = tbl->materialIdToSlot[materialId];
		if ( slot >= tbl->entries.size() ) {
			return false;
		}
		const MaterialPipelineEntry* entry = &tbl->entries[slot];
		if ( entry->computePipelineState == nil || enc == nil || inputBuffer == nil || outputBuffer == nil ||
			 uniforms.sampleCount == 0u ) {
			return false;
		}
		MaterialTileUniforms u = uniforms;
		if ( entry->usesTextures ) {
			const MaterialTextureBindingState* texState =
				( materialId < tbl->texBindings.size() ) ? &tbl->texBindings[materialId] : nullptr;
			const bool usingRegistry = ( textureArrayOverride == nil && texBindingsBufOverride == nil );
			id<MTLTexture> texToBind =
				( textureArrayOverride != nil )
					? textureArrayOverride
					: ( texState != nullptr ? texState->textureArray : entry->boundTextureArray );
			id<MTLBuffer> bindBuf =
				( texBindingsBufOverride != nil )
					? texBindingsBufOverride
					: ( texState != nullptr ? texState->bindingsBuffer : entry->boundTexBindingsBuf );
			if ( texToBind == nil || bindBuf == nil ) {
				return false; // Explicit failure: NEVER substitute a silent white fallback texture!
			}
			const bool regComplete =
				texState != nullptr ? texState->completeAndResident : entry->texturesCompleteAndResident;
			if ( usingRegistry && !regComplete ) {
				return false;
			}
			if ( texBindingsBufOverride == nil ) {
				u.texBindingCount = texState != nullptr ? texState->bindingCount : entry->boundTexBindingCount;
			}
			u.flags |= kMatTileFlagHasTextureArray;
			if ( evalStatusBuffer != nil ) {
				u.flags |= kMatTileFlagHasEvalStatusBuf;
			}
			[enc setBuffer:bindBuf offset:0u atIndex:3u];
			[enc setBuffer:( evalStatusBuffer != nil ? evalStatusBuffer : statusSinkBuf_ ) offset:0u atIndex:4u];
			[enc setTexture:texToBind atIndex:0u];
		}
		[enc setComputePipelineState:entry->computePipelineState];
		[enc setBytes:&u length:sizeof( MaterialTileUniforms ) atIndex:0u];
		[enc setBuffer:inputBuffer offset:0u atIndex:1u];
		[enc setBuffer:outputBuffer offset:0u atIndex:2u];
		const NSUInteger desiredTg =
			std::max<NSUInteger>( 1u, NSUInteger( cfg_.tileThreadgroupWidth ) * NSUInteger( cfg_.tileThreadgroupHeight ) );
		const NSUInteger tg =
			std::min<NSUInteger>( desiredTg, entry->computePipelineState.maxTotalThreadsPerThreadgroup );
		[enc dispatchThreads:MTLSizeMake( uniforms.sampleCount, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		return true;
	}

	// Primary Visibility-Buffer Tile-Bin Shade Encoder (1 threadgroup per classified MaterialTileBinGpu)
	[[nodiscard]] bool encodeVisTileShadePrimary( id<MTLComputeCommandEncoder> enc, uint32_t materialId,
												  const VisBufferShadeBindings& vb ) const noexcept {
		const PublishedTable* tbl = published_.load( std::memory_order_acquire );
		if ( tbl == nullptr || materialId >= tbl->materialIdToSlot.size() ) {
			return false;
		}
		const uint32_t slot = tbl->materialIdToSlot[materialId];
		if ( slot >= tbl->entries.size() ) {
			return false;
		}
		const MaterialPipelineEntry* entry = &tbl->entries[slot];
		if ( entry->visPrimaryPipelineState == nil || enc == nil ||
			 vb.visUniformsBuf == nil || vb.visBuffer == nil || vb.meshletsBuf == nil || vb.verticesBuf == nil ||
			 vb.localIndicesBuf == nil || vb.tileBinsBuf == nil || vb.tileBinCountBuf == nil ||
			 vb.outRadiance == nil || vb.outNormalRoughness == nil || vb.outThermalAcoustic == nil ||
			 vb.outMechanicalEmission == nil || vb.primaryBinDispatchCount == 0u ) {
			return false;
		}
		MaterialVisShadeUniforms mu = vb.matUniforms;
		mu.targetMaterialId = ( vb.targetMaterialSlot != UINT32_MAX ) ? vb.targetMaterialSlot : materialId;
		if ( vb.instancesBuf != nil && vb.meshletInstanceIdsBuf != nil ) {
			mu.flags |= kMatTileFlagHasInstanceTable;
		} else {
			mu.flags &= ~kMatTileFlagHasInstanceTable;
		}
		if ( entry->usesTextures ) {
			const MaterialTextureBindingState* texState =
				( materialId < tbl->texBindings.size() ) ? &tbl->texBindings[materialId] : nullptr;
			const bool usingRegistry = ( vb.textureArrayOverride == nil && vb.texBindingsBufOverride == nil );
			id<MTLTexture> texToBind =
				( vb.textureArrayOverride != nil )
					? vb.textureArrayOverride
					: ( texState != nullptr ? texState->textureArray : entry->boundTextureArray );
			id<MTLBuffer> bindBuf =
				( vb.texBindingsBufOverride != nil )
					? vb.texBindingsBufOverride
					: ( texState != nullptr ? texState->bindingsBuffer : entry->boundTexBindingsBuf );
			if ( texToBind == nil || bindBuf == nil ) {
				return false; // Explicit failure: ZERO white fallback!
			}
			const bool regComplete =
				texState != nullptr ? texState->completeAndResident : entry->texturesCompleteAndResident;
			if ( usingRegistry && !regComplete ) {
				return false;
			}
			if ( vb.texBindingsBufOverride == nil ) {
				mu.texBindingCount = texState != nullptr ? texState->bindingCount : entry->boundTexBindingCount;
			}
			mu.flags |= kMatTileFlagHasTextureArray;
			[enc setBuffer:bindBuf offset:0u atIndex:11u];
			[enc setTexture:texToBind atIndex:4u];
		}

		[enc setComputePipelineState:entry->visPrimaryPipelineState];
		[enc setBuffer:vb.visUniformsBuf offset:0u atIndex:0u];
		[enc setBuffer:vb.visBuffer offset:0u atIndex:1u];
		[enc setBuffer:vb.meshletsBuf offset:0u atIndex:2u];
		[enc setBuffer:vb.verticesBuf offset:0u atIndex:3u];
		[enc setBuffer:vb.localIndicesBuf offset:0u atIndex:4u];
		[enc setBuffer:vb.tileBinsBuf offset:0u atIndex:5u];
		[enc setBuffer:vb.tileBinCountBuf offset:0u atIndex:6u];
		[enc setBuffer:( vb.instancesBuf != nil ? vb.instancesBuf : dummyInstanceBuf_ ) offset:0u atIndex:7u];
		[enc setBuffer:( vb.meshletInstanceIdsBuf != nil ? vb.meshletInstanceIdsBuf : dummyInstanceIdsBuf_ )
				offset:0u
			   atIndex:8u];
		[enc setBytes:&mu length:sizeof( MaterialVisShadeUniforms ) atIndex:9u];
		[enc setBuffer:( vb.errorCountBuf != nil ? vb.errorCountBuf : statusSinkBuf_ ) offset:0u atIndex:10u];
		[enc setTexture:vb.outRadiance atIndex:0u];
		[enc setTexture:vb.outNormalRoughness atIndex:1u];
		[enc setTexture:vb.outThermalAcoustic atIndex:2u];
		[enc setTexture:vb.outMechanicalEmission atIndex:3u];

		const NSUInteger ts = std::max<NSUInteger>( 1u, vb.tileSizePx );
		[enc dispatchThreadgroups:MTLSizeMake( vb.primaryBinDispatchCount, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( ts, ts, 1u )];
		return true;
	}

	// Overflow Visibility-Buffer Full-Screen Shade Encoder (pixel-exact parity with Primary tiles!)
	[[nodiscard]] bool encodeVisTileShadeOverflow( id<MTLComputeCommandEncoder> enc, uint32_t materialId,
												   const VisBufferShadeBindings& vb ) const noexcept {
		const PublishedTable* tbl = published_.load( std::memory_order_acquire );
		if ( tbl == nullptr || materialId >= tbl->materialIdToSlot.size() ) {
			return false;
		}
		const uint32_t slot = tbl->materialIdToSlot[materialId];
		if ( slot >= tbl->entries.size() ) {
			return false;
		}
		const MaterialPipelineEntry* entry = &tbl->entries[slot];
		if ( entry->visOverflowPipelineState == nil || enc == nil ||
			 vb.visUniformsBuf == nil || vb.visBuffer == nil || vb.meshletsBuf == nil || vb.verticesBuf == nil ||
			 vb.localIndicesBuf == nil || vb.outRadiance == nil || vb.outNormalRoughness == nil ||
			 vb.outThermalAcoustic == nil || vb.outMechanicalEmission == nil || vb.viewportWidth == 0u ||
			 vb.viewportHeight == 0u ) {
			return false;
		}
		MaterialVisShadeUniforms mu = vb.matUniforms;
		mu.targetMaterialId = ( vb.targetMaterialSlot != UINT32_MAX ) ? vb.targetMaterialSlot : materialId;
		if ( vb.instancesBuf != nil && vb.meshletInstanceIdsBuf != nil ) {
			mu.flags |= kMatTileFlagHasInstanceTable;
		} else {
			mu.flags &= ~kMatTileFlagHasInstanceTable;
		}
		if ( entry->usesTextures ) {
			const MaterialTextureBindingState* texState =
				( materialId < tbl->texBindings.size() ) ? &tbl->texBindings[materialId] : nullptr;
			const bool usingRegistry = ( vb.textureArrayOverride == nil && vb.texBindingsBufOverride == nil );
			id<MTLTexture> texToBind =
				( vb.textureArrayOverride != nil )
					? vb.textureArrayOverride
					: ( texState != nullptr ? texState->textureArray : entry->boundTextureArray );
			id<MTLBuffer> bindBuf =
				( vb.texBindingsBufOverride != nil )
					? vb.texBindingsBufOverride
					: ( texState != nullptr ? texState->bindingsBuffer : entry->boundTexBindingsBuf );
			if ( texToBind == nil || bindBuf == nil ) {
				return false; // Explicit failure: ZERO white fallback!
			}
			const bool regComplete =
				texState != nullptr ? texState->completeAndResident : entry->texturesCompleteAndResident;
			if ( usingRegistry && !regComplete ) {
				return false;
			}
			if ( vb.texBindingsBufOverride == nil ) {
				mu.texBindingCount = texState != nullptr ? texState->bindingCount : entry->boundTexBindingCount;
			}
			mu.flags |= kMatTileFlagHasTextureArray;
			[enc setBuffer:bindBuf offset:0u atIndex:9u];
			[enc setTexture:texToBind atIndex:4u];
		}

		[enc setComputePipelineState:entry->visOverflowPipelineState];
		[enc setBuffer:vb.visUniformsBuf offset:0u atIndex:0u];
		[enc setBuffer:vb.visBuffer offset:0u atIndex:1u];
		[enc setBuffer:vb.meshletsBuf offset:0u atIndex:2u];
		[enc setBuffer:vb.verticesBuf offset:0u atIndex:3u];
		[enc setBuffer:vb.localIndicesBuf offset:0u atIndex:4u];
		[enc setBuffer:( vb.instancesBuf != nil ? vb.instancesBuf : dummyInstanceBuf_ ) offset:0u atIndex:5u];
		[enc setBuffer:( vb.meshletInstanceIdsBuf != nil ? vb.meshletInstanceIdsBuf : dummyInstanceIdsBuf_ )
				offset:0u
			   atIndex:6u];
		[enc setBytes:&mu length:sizeof( MaterialVisShadeUniforms ) atIndex:7u];
		[enc setBuffer:( vb.errorCountBuf != nil ? vb.errorCountBuf : statusSinkBuf_ ) offset:0u atIndex:8u];
		[enc setTexture:vb.outRadiance atIndex:0u];
		[enc setTexture:vb.outNormalRoughness atIndex:1u];
		[enc setTexture:vb.outThermalAcoustic atIndex:2u];
		[enc setTexture:vb.outMechanicalEmission atIndex:3u];

		const NSUInteger tgW = std::max<NSUInteger>( 1u, cfg_.tileThreadgroupWidth );
		const NSUInteger tgH = std::max<NSUInteger>( 1u, cfg_.tileThreadgroupHeight );
		[enc dispatchThreads:MTLSizeMake( vb.viewportWidth, vb.viewportHeight, 1u )
			threadsPerThreadgroup:MTLSizeMake( tgW, tgH, 1u )];
		return true;
	}

	// ---- ICompiledMaterialProvider: Atomic Opt-In Live Frame Shading (Standard & VisBuffer) ----

	[[nodiscard]] bool encodeStandardGBufferMaterials(
		const engine::materials::CompiledMaterialFrameShadeDesc& desc ) const noexcept override {
		constexpr uint32_t kUseCompiledFlag = 1u << 5u; // engine::render::scene::kGpuMatUseCompiledPipeline
		const PublishedTable* tbl = published_.load( std::memory_order_acquire );
		if ( desc.commandBuffer == nil || desc.depthTex == nil || desc.matAuxTex == nil || desc.gbufATex == nil ||
			 desc.gbufBTex == nil || desc.width == 0u || desc.height == 0u ) {
			return false;
		}
		auto lookupReady = [&]( uint32_t matId, __strong id<MTLTexture>& outTexArr, __strong id<MTLBuffer>& outTexBuf,
								uint32_t& outTexCount ) noexcept -> const MaterialPipelineEntry* {
			outTexArr = nil;
			outTexBuf = nil;
			outTexCount = 0u;
			if ( tbl == nullptr || matId >= tbl->materialIdToSlot.size() ) {
				return nullptr;
			}
			const uint32_t slot = tbl->materialIdToSlot[matId];
			if ( slot >= tbl->entries.size() ) {
				return nullptr;
			}
			const MaterialPipelineEntry* e = &tbl->entries[slot];
			if ( e->frameGBufferPipelineState == nil ) {
				return nullptr;
			}
			if ( e->usesTextures ) {
				const MaterialTextureBindingState* ts =
					( matId < tbl->texBindings.size() ) ? &tbl->texBindings[matId] : nullptr;
				outTexArr = ( ts != nullptr ) ? ts->textureArray : e->boundTextureArray;
				outTexBuf = ( ts != nullptr ) ? ts->bindingsBuffer : e->boundTexBindingsBuf;
				outTexCount = ( ts != nullptr ) ? ts->bindingCount : e->boundTexBindingCount;
				const bool complete = ( ts != nullptr ) ? ts->completeAndResident : e->texturesCompleteAndResident;
				if ( outTexArr == nil || outTexBuf == nil || !complete ) {
					return nullptr;
				}
			}
			return e;
		};

		bool anyToDispatch = false;
		if ( desc.activeMaterialCount > 0u && desc.activeMaterialIds != nullptr ) {
			for ( uint32_t i = 0u; i < desc.activeMaterialCount; ++i ) {
				const uint32_t matId = desc.activeMaterialIds[i];
				const bool req =
					( desc.activeMaterialFlags != nullptr ) && ( ( desc.activeMaterialFlags[i] & kUseCompiledFlag ) != 0u );
				id<MTLTexture> tArr = nil;
				id<MTLBuffer> tBuf = nil;
				uint32_t tCnt = 0u;
				const MaterialPipelineEntry* e = lookupReady( matId, tArr, tBuf, tCnt );
				if ( e == nullptr ) {
					if ( req ) {
						return false; // Missing or unbound required compiled pipeline -> fail loudly!
					}
					if ( tbl != nullptr && matId < tbl->materialIdToSlot.size() &&
						 tbl->materialIdToSlot[matId] < tbl->entries.size() &&
						 tbl->entries[tbl->materialIdToSlot[matId]].usesTextures ) {
						return false;
					}
					continue;
				}
				anyToDispatch = true;
			}
		} else if ( tbl != nullptr ) {
			for ( uint32_t matId = 0u; matId < static_cast<uint32_t>( tbl->materialIdToSlot.size() ); ++matId ) {
				if ( tbl->materialIdToSlot[matId] < tbl->entries.size() ) {
					anyToDispatch = true;
					break;
				}
			}
		}

		if ( !anyToDispatch ) {
			return true;
		}

		id<MTLComputeCommandEncoder> enc = [desc.commandBuffer computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		enc.label = @"OrraMaterialGraph.StandardGBufferShade";
		const NSUInteger tgW = std::max<NSUInteger>( 1u, cfg_.tileThreadgroupWidth );
		const NSUInteger tgH = std::max<NSUInteger>( 1u, cfg_.tileThreadgroupHeight );

		auto dispatchMat = [&]( uint32_t matId ) noexcept {
			id<MTLTexture> tArr = nil;
			id<MTLBuffer> tBuf = nil;
			uint32_t tCnt = 0u;
			const MaterialPipelineEntry* e = lookupReady( matId, tArr, tBuf, tCnt );
			if ( e == nullptr ) {
				return;
			}
			MaterialFrameGBufferUniforms fu{};
			fu.invViewProj = desc.invViewProj;
			fu.cameraPosCmAndTime = desc.cameraPosCmAndTime;
			fu.sunDirAndIntensity = desc.sunDirAndIntensity;
			fu.targetMaterialId = matId;
			fu.texBindingCount = tCnt;
			fu.flags = e->usesTextures ? kMatTileFlagHasTextureArray : kMatTileFlagNone;

			[enc setComputePipelineState:e->frameGBufferPipelineState];
			[enc setBytes:&fu length:sizeof( fu ) atIndex:0u];
			[enc setBuffer:statusSinkBuf_ offset:0u atIndex:1u];
			[enc setTexture:desc.depthTex atIndex:0u];
			[enc setTexture:desc.matAuxTex atIndex:1u];
			[enc setTexture:desc.gbufATex atIndex:2u];
			[enc setTexture:desc.gbufBTex atIndex:3u];
			if ( e->usesTextures ) {
				[enc setBuffer:tBuf offset:0u atIndex:2u];
				[enc setTexture:tArr atIndex:4u];
			}
			[enc dispatchThreads:MTLSizeMake( desc.width, desc.height, 1u )
				threadsPerThreadgroup:MTLSizeMake( tgW, tgH, 1u )];
		};

		if ( desc.activeMaterialCount > 0u && desc.activeMaterialIds != nullptr ) {
			for ( uint32_t i = 0u; i < desc.activeMaterialCount; ++i ) {
				const uint32_t matId = desc.activeMaterialIds[i];
				bool dup = false;
				for ( uint32_t j = 0u; j < i; ++j ) {
					if ( desc.activeMaterialIds[j] == matId ) {
						dup = true;
						break;
					}
				}
				if ( !dup ) {
					dispatchMat( matId );
				}
			}
		} else if ( tbl != nullptr ) {
			for ( uint32_t matId = 0u; matId < static_cast<uint32_t>( tbl->materialIdToSlot.size() ); ++matId ) {
				if ( tbl->materialIdToSlot[matId] < tbl->entries.size() ) {
					dispatchMat( matId );
				}
			}
		}
		[enc endEncoding];
		return true;
	}

	[[nodiscard]] bool encodeVisGBufferMaterials(
		const engine::materials::CompiledMaterialVisShadeDesc& desc ) const noexcept override {
		constexpr uint32_t kUseCompiledFlag = 1u << 5u; // engine::render::scene::kGpuMatUseCompiledPipeline
		const PublishedTable* tbl = published_.load( std::memory_order_acquire );
		if ( desc.commandBuffer == nil || desc.visUniformsBytes == nullptr || desc.visUniformsSize != 384u ||
			 desc.visBuffer == nil || desc.meshletsBuf == nil || desc.verticesBuf == nil ||
			 desc.localIndicesBuf == nil || desc.gbufATex == nil || desc.gbufBTex == nil ||
			 desc.viewportWidth == 0u || desc.viewportHeight == 0u ) {
			return false;
		}
		auto lookupReady = [&]( uint32_t matId, __strong id<MTLTexture>& outTexArr, __strong id<MTLBuffer>& outTexBuf,
								uint32_t& outTexCount ) noexcept -> const MaterialPipelineEntry* {
			outTexArr = nil;
			outTexBuf = nil;
			outTexCount = 0u;
			if ( tbl == nullptr || matId >= tbl->materialIdToSlot.size() ) {
				return nullptr;
			}
			const uint32_t slot = tbl->materialIdToSlot[matId];
			if ( slot >= tbl->entries.size() ) {
				return nullptr;
			}
			const MaterialPipelineEntry* e = &tbl->entries[slot];
			if ( e->visGBufferPipelineState == nil ) {
				return nullptr;
			}
			if ( e->usesTextures ) {
				const MaterialTextureBindingState* ts =
					( matId < tbl->texBindings.size() ) ? &tbl->texBindings[matId] : nullptr;
				outTexArr = ( ts != nullptr ) ? ts->textureArray : e->boundTextureArray;
				outTexBuf = ( ts != nullptr ) ? ts->bindingsBuffer : e->boundTexBindingsBuf;
				outTexCount = ( ts != nullptr ) ? ts->bindingCount : e->boundTexBindingCount;
				const bool complete = ( ts != nullptr ) ? ts->completeAndResident : e->texturesCompleteAndResident;
				if ( outTexArr == nil || outTexBuf == nil || !complete ) {
					return nullptr;
				}
			}
			return e;
		};

		bool anyToDispatch = false;
		if ( desc.activeMaterialCount > 0u && desc.activeMaterialIds != nullptr ) {
			for ( uint32_t i = 0u; i < desc.activeMaterialCount; ++i ) {
				const uint32_t matId = desc.activeMaterialIds[i];
				const bool req =
					( desc.activeMaterialFlags != nullptr ) && ( ( desc.activeMaterialFlags[i] & kUseCompiledFlag ) != 0u );
				id<MTLTexture> tArr = nil;
				id<MTLBuffer> tBuf = nil;
				uint32_t tCnt = 0u;
				const MaterialPipelineEntry* e = lookupReady( matId, tArr, tBuf, tCnt );
				if ( e == nullptr ) {
					if ( req ) {
						return false;
					}
					if ( tbl != nullptr && matId < tbl->materialIdToSlot.size() &&
						 tbl->materialIdToSlot[matId] < tbl->entries.size() &&
						 tbl->entries[tbl->materialIdToSlot[matId]].usesTextures ) {
						return false;
					}
					continue;
				}
				anyToDispatch = true;
			}
		} else if ( tbl != nullptr ) {
			for ( uint32_t matId = 0u; matId < static_cast<uint32_t>( tbl->materialIdToSlot.size() ); ++matId ) {
				if ( tbl->materialIdToSlot[matId] < tbl->entries.size() ) {
					anyToDispatch = true;
					break;
				}
			}
		}

		if ( !anyToDispatch ) {
			return true;
		}

		id<MTLComputeCommandEncoder> enc = [desc.commandBuffer computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		enc.label = @"OrraMaterialGraph.VisBufferGBufferShade";
		const NSUInteger tgW = std::max<NSUInteger>( 1u, cfg_.tileThreadgroupWidth );
		const NSUInteger tgH = std::max<NSUInteger>( 1u, cfg_.tileThreadgroupHeight );
		id<MTLBuffer> sceneMats = ( desc.gpuMaterialsBuf != nil ) ? desc.gpuMaterialsBuf : dummySceneMatBuf_;
		const NSUInteger sceneMatsOff =
			( desc.gpuMaterialsBuf != nil ) ? static_cast<NSUInteger>( desc.gpuMaterialsOffset ) : 0u;

		auto dispatchMat = [&]( uint32_t matId ) noexcept {
			id<MTLTexture> tArr = nil;
			id<MTLBuffer> tBuf = nil;
			uint32_t tCnt = 0u;
			const MaterialPipelineEntry* e = lookupReady( matId, tArr, tBuf, tCnt );
			if ( e == nullptr ) {
				return;
			}
			MaterialVisGBufferUniforms mu{};
			mu.sunDirAndIntensity = desc.sunDirAndIntensity;
			mu.targetMaterialId = matId;
			mu.texBindingCount = tCnt;
			mu.gpuMaterialCount = ( desc.gpuMaterialsBuf != nil ) ? desc.gpuMaterialCount : 0u;
			mu.flags = ( desc.hasInstanceTable ? kMatTileFlagHasInstanceTable : 0u ) |
					   ( e->usesTextures ? kMatTileFlagHasTextureArray : 0u );
			mu.timeSec = desc.timeSec;

			[enc setComputePipelineState:e->visGBufferPipelineState];
			[enc setBytes:desc.visUniformsBytes length:desc.visUniformsSize atIndex:0u];
			[enc setBuffer:desc.visBuffer offset:0u atIndex:1u];
			[enc setBuffer:desc.meshletsBuf offset:0u atIndex:2u];
			[enc setBuffer:desc.verticesBuf offset:0u atIndex:3u];
			[enc setBuffer:desc.localIndicesBuf offset:0u atIndex:4u];
			[enc setBuffer:( desc.instancesBuf != nil ? desc.instancesBuf : dummyInstanceBuf_ ) offset:0u atIndex:5u];
			[enc setBuffer:( desc.meshletInstIdsBuf != nil ? desc.meshletInstIdsBuf : dummyInstanceIdsBuf_ )
					offset:0u
				   atIndex:6u];
			[enc setBuffer:sceneMats offset:sceneMatsOff atIndex:7u];
			[enc setBytes:&mu length:sizeof( mu ) atIndex:8u];
			[enc setBuffer:statusSinkBuf_ offset:0u atIndex:9u];
			[enc setTexture:desc.gbufATex atIndex:0u];
			[enc setTexture:desc.gbufBTex atIndex:1u];
			if ( e->usesTextures ) {
				[enc setBuffer:tBuf offset:0u atIndex:10u];
				[enc setTexture:tArr atIndex:2u];
			}
			[enc dispatchThreads:MTLSizeMake( desc.viewportWidth, desc.viewportHeight, 1u )
				threadsPerThreadgroup:MTLSizeMake( tgW, tgH, 1u )];
		};

		if ( desc.activeMaterialCount > 0u && desc.activeMaterialIds != nullptr ) {
			for ( uint32_t i = 0u; i < desc.activeMaterialCount; ++i ) {
				const uint32_t matId = desc.activeMaterialIds[i];
				bool dup = false;
				for ( uint32_t j = 0u; j < i; ++j ) {
					if ( desc.activeMaterialIds[j] == matId ) {
						dup = true;
						break;
					}
				}
				if ( !dup ) {
					dispatchMat( matId );
				}
			}
		} else if ( tbl != nullptr ) {
			for ( uint32_t matId = 0u; matId < static_cast<uint32_t>( tbl->materialIdToSlot.size() ); ++matId ) {
				if ( tbl->materialIdToSlot[matId] < tbl->entries.size() ) {
					dispatchMat( matId );
				}
			}
		}
		[enc endEncoding];
		return true;
	}

	// Synchronous batch execution helper returning GPU kernel time in microseconds (0 C++ heap allocs!)
	[[nodiscard]] double dispatchBatchSync( id<MTLCommandQueue> queue, uint32_t materialId,
											const MaterialTileUniforms& uniforms, id<MTLBuffer> inputBuffer,
											id<MTLBuffer> outputBuffer, id<MTLTexture> textureArrayOverride = nil,
											id<MTLBuffer> texBindingsBufOverride = nil,
											id<MTLBuffer> evalStatusBuffer = nil ) const noexcept {
		if ( queue == nil || uniforms.sampleCount == 0u ) {
			return -1.0;
		}
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		if ( cmd == nil ) {
			return -1.0;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( !encodeTileShade( enc, materialId, uniforms, inputBuffer, outputBuffer, textureArrayOverride,
							   texBindingsBufOverride, evalStatusBuffer ) ) {
			[enc endEncoding];
			return -1.0;
		}
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			return -1.0;
		}
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1e6;
	}

	[[nodiscard]] id<MTLDevice> device() const noexcept { return device_; }
	[[nodiscard]] uint32_t pipelineCount() const noexcept {
		const PublishedTable* tbl = published_.load( std::memory_order_acquire );
		return tbl != nullptr ? static_cast<uint32_t>( tbl->entries.size() ) : 0u;
	}
	[[nodiscard]] uint64_t cacheHits() const noexcept { return cacheHits_.load( std::memory_order_relaxed ); }
	[[nodiscard]] uint64_t cacheMisses() const noexcept { return cacheMisses_.load( std::memory_order_relaxed ); }
	[[nodiscard]] uint64_t binaryArchiveHits() const noexcept { return archiveHits_.load( std::memory_order_relaxed ); }
	[[nodiscard]] uint64_t invalidations() const noexcept {
		return invalidationCount_.load( std::memory_order_relaxed );
	}
	[[nodiscard]] uint64_t staleGenerationRejections() const noexcept {
		return staleGenerationRejections_.load( std::memory_order_relaxed );
	}
	[[nodiscard]] const MaterialGraphCompilerConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const engine::streaming::ShaderPipelineStreamer& shaderStreamer() const noexcept {
		return streamer_;
	}
};

// ============================================================================
// 12. Real Composed `engine::fx::Effect` 5-Stage Material Pipeline
//     Services -> Pure Stage Effects -> `.lift<MaterialBuildEnv>().flatMap(...)`
//     Short-circuits cleanly on failure so Stage 5 NEVER overwrites a live PSO!
// ============================================================================

struct MaterialGraphValidationService {
	const MaterialGraphCompilerConfig* config = nullptr;
};

struct MaterialMetalCompileService {
	id<MTLDevice> device = nil;
	const MaterialGraphCompilerConfig* config = nullptr;
};

struct MaterialBinaryArchiveService {
	MaterialPipelineRegistry* registry = nullptr;
};

struct MaterialTextureResidencyService {
	MaterialPipelineRegistry* registry = nullptr;
};

struct MaterialPipelineSwapService {
	MaterialPipelineRegistry* registry = nullptr;
};

using MaterialBuildEnv = engine::fx::Env<MaterialGraphValidationService, MaterialMetalCompileService,
										 MaterialBinaryArchiveService, MaterialTextureResidencyService,
										 MaterialPipelineSwapService>;

// Stage 1: Validate DAG, reject OSL/cycles/type-errors/injection, run White-Furnace audit, emit Metal 3.1 + SHA-256
[[nodiscard]] inline auto validateAndAuditGraphEffect( MaterialGraph graph ) {
	return engine::fx::defer<CompiledMaterialShader, GraphDiagnostic, MaterialGraphValidationService>(
		[graph = std::move( graph )]( const MaterialGraphValidationService& svc )
			-> GraphResult<CompiledMaterialShader> {
			if ( svc.config == nullptr ) {
				return graphErr<CompiledMaterialShader>( GraphErrorCode::InvalidParameterRange, graph.name,
														 "MaterialGraphValidationService missing config" );
			}
			return MaterialGraphCompiler::compile( graph, *svc.config );
		} );
}

// Stage 2: Compile standalone Metal 3.1 source to live MTLLibrary + Batch/Primary/Overflow MTLFunctions
[[nodiscard]] inline auto compileMetalLibraryEffect( CompiledMaterialShader compiled ) {
	return engine::fx::defer<CompiledMetalLibraryArtifact, GraphDiagnostic, MaterialMetalCompileService>(
		[compiled = std::move( compiled )]( const MaterialMetalCompileService& svc )
			-> GraphResult<CompiledMetalLibraryArtifact> {
			if ( svc.config == nullptr || svc.device == nil ) {
				return graphErr<CompiledMetalLibraryArtifact>( GraphErrorCode::DeviceUnavailable, compiled.graphName,
															   "MaterialMetalCompileService missing device or config" );
			}
			return compileStandaloneMetal31Library( svc.device, *svc.config, compiled );
		} );
}

// Stage 3: Hydrate Batch + Primary + Overflow PSOs through ShaderPipelineStreamer & MTLBinaryArchive
[[nodiscard]] inline auto hydrateArchivedPipelinesEffect( CompiledMetalLibraryArtifact libArt, uint32_t materialId,
														  bool forceInvalidate = false ) {
	return engine::fx::defer<BuiltMaterialPipelineArtifact, GraphDiagnostic, MaterialBinaryArchiveService>(
		[libArt = std::move( libArt ), materialId, forceInvalidate]( const MaterialBinaryArchiveService& svc )
			-> GraphResult<BuiltMaterialPipelineArtifact> {
			if ( svc.registry == nullptr ) {
				return graphErr<BuiltMaterialPipelineArtifact>( GraphErrorCode::DeviceUnavailable,
																libArt.compiled.graphName,
																"MaterialBinaryArchiveService missing registry" );
			}
			return svc.registry->hydratePipelinesFromLibrary( libArt, materialId, forceInvalidate );
		} );
}

// Stage 4: Bind & strictly verify all declared texture slots & Foundry ORCK mip residency (ZERO fallback!)
[[nodiscard]] inline auto bindMaterialTextureResidencyEffect( BuiltMaterialPipelineArtifact built, uint32_t materialId,
															  bool requireTexturesResidentNow = false ) {
	return engine::fx::defer<BuiltMaterialPipelineArtifact, GraphDiagnostic, MaterialTextureResidencyService>(
		[built = std::move( built ), materialId, requireTexturesResidentNow](
			const MaterialTextureResidencyService& svc ) -> GraphResult<BuiltMaterialPipelineArtifact> {
			if ( svc.registry == nullptr ) {
				return graphErr<BuiltMaterialPipelineArtifact>( GraphErrorCode::DeviceUnavailable,
																built.entry.graphName,
																"MaterialTextureResidencyService missing registry" );
			}
			return svc.registry->bindTexturesForBuiltArtifact( built, materialId, requireTexturesResidentNow );
		} );
}

// Stage 5: Atomic release-store PSO swap into live lockless registry (unreachable on any earlier stage failure!)
[[nodiscard]] inline auto atomicSwapMaterialPipelineEffect( BuiltMaterialPipelineArtifact ready, uint32_t materialId,
															uint32_t editRevision, bool forceInvalidate = false,
															uint64_t generation = 0ull ) {
	return engine::fx::defer<MaterialPipelineRegistration, GraphDiagnostic, MaterialPipelineSwapService>(
		[ready = std::move( ready ), materialId, editRevision, forceInvalidate,
		 generation]( const MaterialPipelineSwapService& svc ) -> GraphResult<MaterialPipelineRegistration> {
			if ( svc.registry == nullptr ) {
				return graphErr<MaterialPipelineRegistration>( GraphErrorCode::DeviceUnavailable,
															   ready.entry.graphName,
															   "MaterialPipelineSwapService missing registry" );
			}
			return svc.registry->atomicPublishBuiltArtifact( ready, materialId, editRevision, forceInvalidate,
															 generation );
		} );
}

// Composed 5-Stage Effect Pipeline over `MaterialBuildEnv` (real `.lift<MaterialBuildEnv>().flatMap(...)`)
[[nodiscard]] inline auto buildAndPublishMaterialPipelineEffect( uint32_t materialId, uint32_t editRevision,
																 MaterialGraph graph, bool forceInvalidate = false,
																 bool requireTexturesResidentNow = false,
																 uint64_t generation = 0ull ) {
	return validateAndAuditGraphEffect( std::move( graph ) )
		.template lift<MaterialBuildEnv>()
		.flatMap( []( const CompiledMaterialShader& compiled ) {
			return compileMetalLibraryEffect( compiled ).template lift<MaterialBuildEnv>();
		} )
		.flatMap( [materialId, forceInvalidate]( const CompiledMetalLibraryArtifact& libArt ) {
			return hydrateArchivedPipelinesEffect( libArt, materialId, forceInvalidate )
				.template lift<MaterialBuildEnv>();
		} )
		.flatMap( [materialId, requireTexturesResidentNow]( const BuiltMaterialPipelineArtifact& built ) {
			return bindMaterialTextureResidencyEffect( built, materialId, requireTexturesResidentNow )
				.template lift<MaterialBuildEnv>();
		} )
		.flatMap( [materialId, editRevision, forceInvalidate,
				   generation]( const BuiltMaterialPipelineArtifact& ready ) {
			return atomicSwapMaterialPipelineEffect( ready, materialId, editRevision, forceInvalidate, generation )
				.template lift<MaterialBuildEnv>();
		} );
}

// ============================================================================
// 13. Event- & Effect-Driven `SystemScheduler` Bridge (`MaterialGraphSchedulerBridge`)
//     - Registers as a 0 Hz `TickMode::EventDriven`, `startAsleep = true` domain
//     - Wakes ONLY on `MaterialGraphEditedEvent` / `MaterialTextureReboundEvent`
//     - Sleeps immediately via `TickOutcome::sleepUntilEvent()` (ZERO polling!)
//     - Atomic keep-previous-PSO rollback on any compile/audit/residency failure
// ============================================================================

class MaterialGraphSchedulerBridge {
	struct PendingGraphEdit {
		uint32_t materialId = 0u;
		uint32_t editRevision = 0u;
		uint64_t generation = 0ull;
		MaterialGraph graph{};
		uint32_t flags = kMatEditFlagNone;
	};

	struct PendingTextureRebind {
		uint32_t materialId = 0u;
		uint32_t textureSlot = 0u;
		uint32_t bindingRevision = 0u;
		uint64_t generation = 0ull;
		id<MTLTexture> textureArray = nil;
		MaterialTextureSlotBinding binding{};
	};

	MaterialPipelineRegistry* registry_ = nullptr;
	std::string archivePath_{};
	engine::events::DomainId domainId_ = engine::events::kGlobalDomain;
	engine::events::EventCursor<MaterialGraphEditedEvent> editCursor_{};
	engine::events::EventCursor<MaterialTextureReboundEvent> texCursor_{};
	engine::core::FlatHashMap<uint64_t, PendingGraphEdit> pendingEdits_{};
	engine::core::FlatHashMap<uint64_t, PendingTextureRebind> pendingRebinds_{};
	uint64_t nextToken_ = 1ull;
	uint32_t nextEditRevision_ = 1u;
	uint32_t nextBindingRevision_ = 1u;
	uint64_t nextGraphGeneration_ = 1ull;
	uint64_t nextTexGeneration_ = 1ull;
	uint64_t processedEditEvents_ = 0ull;
	uint64_t processedRebindEvents_ = 0ull;
	uint64_t staleEventsIgnored_ = 0ull;
	uint64_t successfulPublishes_ = 0ull;
	uint64_t failedPublishes_ = 0ull;
	uint64_t preservedPreviousPsoRollbacks_ = 0ull;
	GraphDiagnostic lastFailureDiagnostic_{};

	static uint32_t packCompiledFlags( const MaterialPipelineEntry* e, bool cacheHit, bool invalidatedPrev ) noexcept {
		uint32_t f = kMatCompiledFlagNone;
		if ( e != nullptr ) {
			if ( e->usesTextures ) {
				f |= kMatCompiledFlagUsesTextures;
			}
			if ( e->usesAnalyticDerivatives ) {
				f |= kMatCompiledFlagUsesAnalyticDerivs;
			}
		}
		if ( cacheHit ) {
			f |= kMatCompiledFlagCacheHit;
		}
		if ( invalidatedPrev ) {
			f |= kMatCompiledFlagInvalidatedPrev;
		}
		return f;
	}

	engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>
	runScheduledTick( const engine::tick::TickEnv& env ) {
		if ( registry_ == nullptr ) {
			return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
				engine::tick::TickError::domainFault( domainId_, 1u ) );
		}
		const auto& rt = env.get<engine::events::EventRuntime>();

		// 1. Drain texture rebind events first so co-scheduled graph edits observe updated residency
		auto texDrainRes =
			engine::tick::inTick( engine::events::drainEffect<MaterialTextureReboundEvent>( texCursor_ ) ).run( env );
		if ( !texDrainRes ) {
			return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
				std::move( texDrainRes ).error() );
		}
		const auto& texSlice = texDrainRes.value();
		for ( size_t i = 0u; i < texSlice.size(); ++i ) {
			const MaterialTextureReboundEvent& ev = texSlice[i].payload;
			PendingTextureRebind pending{};
			bool foundPayload = false;
			if ( PendingTextureRebind* ptr = pendingRebinds_.findPtr( ev.rebindPayloadToken ) ) {
				pending = std::move( *ptr );
				pendingRebinds_.erase( ev.rebindPayloadToken );
				foundPayload = true;
			}
			// Stale generation guard: ignore any texture event older than latest applied generation for materialId!
			const uint64_t latestTexGen = registry_->latestAppliedTextureGeneration( ev.materialId );
			if ( ev.generation < latestTexGen ) {
				++staleEventsIgnored_;
				continue;
			}
			++processedRebindEvents_;

			const bool isUnbind =
				( ( ev.flags & engine::materials::kMatTexFlagBoundAndResident ) !=
				  engine::materials::kMatTexFlagBoundAndResident ) ||
				( foundPayload && pending.textureArray == nil );
			if ( isUnbind ) {
				(void)registry_->invalidateTextureBinding( ev.materialId, ev.textureSlot, ev.generation );
				const MaterialPipelineEntry* cur = registry_->findByMaterialId( ev.materialId );
				const MaterialTextureBindingState* ts = registry_->findTextureBindings( ev.materialId );
				const bool incomplete =
					( ts != nullptr ) ? !ts->completeAndResident : ( cur != nullptr && !cur->texturesCompleteAndResident );
				if ( cur != nullptr && cur->usesTextures && incomplete ) {
					MaterialPipelineFailedEvent failEv{};
					failEv.materialId = ev.materialId;
					failEv.editRevision = ev.bindingRevision;
					failEv.generation = ev.generation;
					failEv.errorCode = static_cast<uint32_t>( GraphErrorCode::UnboundTextureSlot );
					failEv.stageCode = kMatStageTextureRebind;
					failEv.preservedLivePso = 0u;
					auto emitSt = engine::events::emit<MaterialPipelineFailedEvent>( failEv ).run( rt );
					if ( !emitSt ) {
						return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
							engine::tick::TickError::fromEvent( emitSt.error(), domainId_ ) );
					}
				}
			} else if ( foundPayload ) {
				auto bindRes = registry_->updateMaterialTextureSlot( ev.materialId, ev.textureSlot,
																	 pending.textureArray, pending.binding,
																	 ev.generation );
				if ( !bindRes ) {
					if ( bindRes.error().code == GraphErrorCode::StaleGeneration ) {
						++staleEventsIgnored_;
						continue;
					}
					lastFailureDiagnostic_ = bindRes.error();
					MaterialPipelineFailedEvent failEv{};
					failEv.materialId = ev.materialId;
					failEv.editRevision = ev.bindingRevision;
					failEv.generation = ev.generation;
					failEv.errorCode = static_cast<uint32_t>( bindRes.error().code );
					failEv.stageCode = kMatStageTextureRebind;
					failEv.preservedLivePso = ( registry_->findByMaterialId( ev.materialId ) != nullptr ) ? 1u : 0u;
					auto emitSt = engine::events::emit<MaterialPipelineFailedEvent>( failEv ).run( rt );
					if ( !emitSt ) {
						return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
							engine::tick::TickError::fromEvent( emitSt.error(), domainId_ ) );
					}
				} else if ( const MaterialPipelineEntry* cur = registry_->findByMaterialId( ev.materialId ) ) {
					const MaterialTextureBindingState* ts = registry_->findTextureBindings( ev.materialId );
					const bool texOk =
						( ts != nullptr ) ? ts->completeAndResident : cur->texturesCompleteAndResident;
					MaterialPipelineReadyEvent readyEv{};
					readyEv.materialId = ev.materialId;
					readyEv.editRevision = cur->editRevision;
					readyEv.generation = std::max( cur->generation, ev.generation );
					readyEv.pipelineHash64 = cur->contentHash64;
					readyEv.compiledFlags = packCompiledFlags( cur, true, false );
					readyEv.archiveHit = cur->compiledFromBinaryArchive ? 1u : 0u;
					readyEv.texturesResident = texOk ? 1u : 0u;
					readyEv.hasVisPrimary = ( cur->visPrimaryPipelineState != nil ) ? 1u : 0u;
					readyEv.hasVisOverflow = ( cur->visOverflowPipelineState != nil ) ? 1u : 0u;
					auto emitSt = engine::events::emit<MaterialPipelineReadyEvent>( readyEv ).run( rt );
					if ( !emitSt ) {
						return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
							engine::tick::TickError::fromEvent( emitSt.error(), domainId_ ) );
					}
				}
			}
		}

		// 2. Drain ordered MaterialGraphEditedEvent stream and execute composed 5-stage fx::Effect pipeline
		auto editDrainRes =
			engine::tick::inTick( engine::events::drainEffect<MaterialGraphEditedEvent>( editCursor_ ) ).run( env );
		if ( !editDrainRes ) {
			return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
				std::move( editDrainRes ).error() );
		}
		const auto& editSlice = editDrainRes.value();

		const MaterialGraphValidationService valSvc{ &registry_->config() };
		const MaterialMetalCompileService compSvc{ registry_->device(), &registry_->config() };
		const MaterialBinaryArchiveService archSvc{ registry_ };
		const MaterialTextureResidencyService texSvc{ registry_ };
		const MaterialPipelineSwapService swapSvc{ registry_ };
		const MaterialBuildEnv buildEnv = engine::fx::makeEnv( valSvc, compSvc, archSvc, texSvc, swapSvc );

		for ( size_t i = 0u; i < editSlice.size(); ++i ) {
			const MaterialGraphEditedEvent& ev = editSlice[i].payload;
			PendingGraphEdit* ptr = pendingEdits_.findPtr( ev.graphPayloadToken );
			if ( ptr == nullptr ) {
				continue;
			}
			PendingGraphEdit pending = std::move( *ptr );
			pendingEdits_.erase( ev.graphPayloadToken );

			// Strict stale generation guard: ignore any edit event whose generation < latest applied generation!
			const uint64_t latestAppliedGen = registry_->latestAppliedGeneration( ev.materialId );
			if ( ev.generation < latestAppliedGen ) {
				++staleEventsIgnored_;
				continue;
			}
			++processedEditEvents_;

			const bool hadPrevPso = ( registry_->findByMaterialId( ev.materialId ) != nullptr );
			const bool forceInv = ( ( ev.flags & kMatEditFlagForceInvalidate ) != 0u );
			const bool reqTexNow = ( ( ev.flags & kMatEditFlagRequireTexturesResidentNow ) != 0u );
			if ( forceInv ) {
				// Invalidates SHA-256 cache immediately while preserving live PSO for atomic rollback!
				(void)registry_->invalidateCacheForMaterial( ev.materialId );
			}

			auto buildRes = buildAndPublishMaterialPipelineEffect( ev.materialId, ev.editRevision,
																   std::move( pending.graph ), forceInv, reqTexNow,
																   ev.generation )
								.run( buildEnv );
			if ( buildRes ) {
				++successfulPublishes_;
				const MaterialPipelineRegistration& reg = buildRes.value();
				if ( ( ev.flags & kMatEditFlagSaveBinaryArchive ) != 0u && !archivePath_.empty() ) {
					(void)registry_->saveBinaryArchive( archivePath_ );
				}
				MaterialPipelineReadyEvent readyEv{};
				readyEv.materialId = reg.materialId;
				readyEv.editRevision = ev.editRevision;
				readyEv.generation = reg.generation;
				readyEv.pipelineHash64 = reg.contentHash64;
				readyEv.compiledFlags = packCompiledFlags( reg.entry, reg.cacheHit, hadPrevPso && forceInv );
				readyEv.archiveHit = reg.archiveHit ? 1u : 0u;
				readyEv.texturesResident = reg.texturesCompleteAndResident ? 1u : 0u;
				readyEv.hasVisPrimary = ( reg.entry != nullptr && reg.entry->visPrimaryPipelineState != nil ) ? 1u : 0u;
				readyEv.hasVisOverflow =
					( reg.entry != nullptr && reg.entry->visOverflowPipelineState != nil ) ? 1u : 0u;
				auto emitSt = engine::events::emit<MaterialPipelineReadyEvent>( readyEv ).run( rt );
				if ( !emitSt ) {
					return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
						engine::tick::TickError::fromEvent( emitSt.error(), domainId_ ) );
				}
			} else if ( buildRes.error().code == GraphErrorCode::StaleGeneration ) {
				++staleEventsIgnored_;
			} else {
				++failedPublishes_;
				lastFailureDiagnostic_ = buildRes.error();
				if ( hadPrevPso ) {
					++preservedPreviousPsoRollbacks_;
				}
				MaterialPipelineFailedEvent failEv{};
				failEv.materialId = ev.materialId;
				failEv.editRevision = ev.editRevision;
				failEv.generation = ev.generation;
				failEv.errorCode = static_cast<uint32_t>( buildRes.error().code );
				failEv.stageCode = inferStageCodeFromError( buildRes.error().code );
				failEv.preservedLivePso = hadPrevPso ? 1u : 0u;
				auto emitSt = engine::events::emit<MaterialPipelineFailedEvent>( failEv ).run( rt );
				if ( !emitSt ) {
					return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
						engine::tick::TickError::fromEvent( emitSt.error(), domainId_ ) );
				}
			}
		}

		// Go immediately back to sleep until the next MaterialGraphEditedEvent / MaterialTextureReboundEvent!
		return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::success(
			engine::tick::TickOutcome::sleepUntilEvent() );
	}

public:
	MaterialGraphSchedulerBridge() = default;
	MaterialGraphSchedulerBridge( const MaterialGraphSchedulerBridge& ) = delete;
	MaterialGraphSchedulerBridge& operator=( const MaterialGraphSchedulerBridge& ) = delete;

	void setBinaryArchivePath( std::string path ) { archivePath_ = std::move( path ); }

	// Registers our 0 Hz EventDriven domain on `scheduler` and wires its EventBus wakeups.
	engine::events::DomainId
	registerOnScheduler( engine::tick::SystemScheduler& scheduler, engine::events::EventBus& bus,
						 MaterialPipelineRegistry& registry,
						 engine::tick::DomainId domainId = engine::events::kGlobalDomain ) {
		domainId = scheduler.resolveApplicationDomain( "MaterialGraphCompiler", domainId );
		registry_ = &registry;
		editCursor_ = bus.subscribe<MaterialGraphEditedEvent>();
		texCursor_ = bus.subscribe<MaterialTextureReboundEvent>();

		engine::tick::DomainConfig cfg{};
		cfg.id = domainId;
		cfg.mode = engine::tick::TickMode::EventDriven;
		cfg.rate = engine::tick::TickRate::eventDriven();
		cfg.startAsleep = true;
		cfg.parallelSafe = false;
		cfg.priority = 20u;
		cfg.reads = 0ull;
		cfg.writes = engine::tick::mask( engine::tick::Resource::RenderState );

		// Captures ONLY `this` (8 bytes -> 0 heap allocs inside 128 B TickEffect SBO!)
		MaterialGraphSchedulerBridge* self = this;
		auto tickPlan = engine::fx::defer<engine::tick::TickOutcome, engine::tick::TickError, engine::tick::TickEnv>(
			[self]( const engine::tick::TickEnv& env ) { return self->runScheduledTick( env ); } );

		domainId_ = scheduler.registerApplicationContractDomain<MaterialCompilerDomainContract>(
			"MaterialGraphCompiler", std::move( cfg ), std::move( tickPlan ) );
		return domainId_;
	}

	// Stages an authored graph edit with explicit monotonic generation and immediately wakes the domain!
	uint32_t stageGraphEditWithGeneration( engine::tick::SystemScheduler& scheduler, uint32_t materialId,
										   MaterialGraph graph, uint64_t generation,
										   uint32_t flags = kMatEditFlagForceInvalidate ) {
		const uint64_t token = nextToken_++;
		const uint32_t rev = nextEditRevision_++;
		pendingEdits_.insert_or_assign(
			token, PendingGraphEdit{ materialId, rev, generation, std::move( graph ), flags } );
		MaterialGraphEditedEvent ev{};
		ev.materialId = materialId;
		ev.flags = flags;
		ev.editRevision = rev;
		ev.generation = generation;
		ev.graphPayloadToken = token;
		(void)scheduler.publishImmediateAndWake( domainId_, ev );
		return rev;
	}

	// Stages an authored graph edit (auto-assigns monotonic generation >= 1) and immediately wakes the domain!
	uint32_t stageGraphEdit( engine::tick::SystemScheduler& scheduler, uint32_t materialId, MaterialGraph graph,
							 uint32_t flags = kMatEditFlagForceInvalidate ) {
		const uint64_t gen = nextGraphGeneration_++;
		return stageGraphEditWithGeneration( scheduler, materialId, std::move( graph ), gen, flags );
	}

	// Stages a texture slot rebind/unbind with explicit generation and wakes the domain!
	uint32_t stageTextureRebindWithGeneration( engine::tick::SystemScheduler& scheduler, uint32_t materialId,
											   uint32_t textureSlot, id<MTLTexture> textureArray,
											   const MaterialTextureSlotBinding& binding, uint64_t generation ) {
		const uint64_t token = nextToken_++;
		const uint32_t rev = nextBindingRevision_++;
		pendingRebinds_.insert_or_assign(
			token, PendingTextureRebind{ materialId, textureSlot, rev, generation, textureArray, binding } );
		MaterialTextureReboundEvent ev{};
		ev.materialId = materialId;
		ev.textureSlot = textureSlot;
		ev.generation = generation;
		ev.rebindPayloadToken = token;
		ev.gpuResourceId = binding.gpuResourceIdOrOffset;
		ev.bindingRevision = rev;
		ev.arraySlice = binding.arraySlice;
		ev.residentMip = binding.residentMip;
		ev.totalMips = binding.totalMips;
		ev.flags = binding.flags;
		(void)scheduler.publishImmediateAndWake( domainId_, ev );
		return rev;
	}

	// Stages a texture slot rebind (or unbind/invalidation when flags == 0 / texArray == nil) and wakes domain!
	uint32_t stageTextureRebind( engine::tick::SystemScheduler& scheduler, uint32_t materialId, uint32_t textureSlot,
								 id<MTLTexture> textureArray, const MaterialTextureSlotBinding& binding ) {
		const uint64_t gen = nextTexGeneration_++;
		return stageTextureRebindWithGeneration( scheduler, materialId, textureSlot, textureArray, binding, gen );
	}

	[[nodiscard]] engine::events::DomainId domainId() const noexcept { return domainId_; }
	[[nodiscard]] uint64_t processedEditEvents() const noexcept { return processedEditEvents_; }
	[[nodiscard]] uint64_t processedRebindEvents() const noexcept { return processedRebindEvents_; }
	[[nodiscard]] uint64_t staleEventsIgnored() const noexcept { return staleEventsIgnored_; }
	[[nodiscard]] uint64_t successfulPublishes() const noexcept { return successfulPublishes_; }
	[[nodiscard]] uint64_t failedPublishes() const noexcept { return failedPublishes_; }
	[[nodiscard]] uint64_t preservedPreviousPsoRollbacks() const noexcept { return preservedPreviousPsoRollbacks_; }
	[[nodiscard]] const GraphDiagnostic& lastFailureDiagnostic() const noexcept { return lastFailureDiagnostic_; }
};

#endif // defined(__OBJC__) && defined(__APPLE__)

} // namespace engine::materials::graph

// ============================================================================
// 14. Non-Colliding Canonical Aliases in `namespace engine::materials`
//     (Zero ODR conflict with SubstrateMaterial.hpp's legacy bytecode compiler)
// ============================================================================

namespace engine::materials {

using graph::CompiledMaterialShader;
using graph::DistanceCm;
using graph::DistanceMeters;
using graph::GraphDiagnostic;
using graph::GraphErrorCode;
using graph::GraphResult;
using graph::kCmToMeters;
using graph::kMetersToCm;
using graph::makeMaterialEvalInputFromSceneCm;
using graph::MaterialCompilerDomainContract;
using graph::MaterialEvalInput;
using graph::MaterialEvalOutput;
using graph::MaterialGraphBuilder;
using graph::MaterialGraphCompilerConfig;
using graph::materialMetersToSceneCm;
using graph::MaterialOutputFlags;
using graph::MaterialTileFlags;
using graph::MaterialTileUniforms;
using graph::MaterialVisShadeUniforms;
using graph::NodeRef;
using graph::parseMaterialGraphJson;
using graph::PhysicalCouplingProperties;
using graph::PinType;
using graph::sceneCmToMaterialMeters;
using graph::Sha256Digest;
using graph::SwizzleMask;
using graph::ThicknessCm;
using graph::ThicknessMeters;
using graph::toGpuMaterialRecord;
using graph::unpackMaterialOutputFlags;
using graph::WhiteFurnaceGraphAudit;
using graph::WorldPosCm;
using graph::WorldPosMeters;
using LayeredMaterialGraph = graph::MaterialGraph;
using LayeredMaterialGraphCompiler = graph::MaterialGraphCompiler;

#if defined( __OBJC__ ) && defined( __APPLE__ )
using graph::atomicSwapMaterialPipelineEffect;
using graph::bindMaterialTextureResidencyEffect;
using graph::buildAndPublishMaterialPipelineEffect;
using graph::BuiltMaterialPipelineArtifact;
using graph::CompiledMetalLibraryArtifact;
using graph::compileMetalLibraryEffect;
using graph::hydrateArchivedPipelinesEffect;
using graph::makeTextureBindingFromOrck;
using graph::MaterialBinaryArchiveService;
using graph::MaterialBuildEnv;
using graph::MaterialGraphSchedulerBridge;
using graph::MaterialGraphValidationService;
using graph::MaterialMetalCompileService;
using graph::MaterialPipelineEntry;
using graph::MaterialPipelineRegistration;
using graph::MaterialPipelineRegistry;
using graph::MaterialPipelineSwapService;
using graph::MaterialTextureBindingState;
using graph::MaterialTextureResidencyService;
using graph::validateAndAuditGraphEffect;
using graph::VisBufferShadeBindings;
#endif

} // namespace engine::materials

#endif // ORRA_ENGINE_MATERIALS_MATERIAL_GRAPH_COMPILER_HPP_INCLUDED
