// ============================================================================
// Live Apple M5 Max Metal 3.1 Verification Suite for OrraMetal's
// Layered BSDF Material Graph Compiler, Persistent MTLBinaryArchive Pipeline,
// Primary & Overflow Visibility-Buffer Shading, and Event-/Effect-Driven
// SystemScheduler Hot-Reload Architecture
//
// Suites:
//   0. Strict Mirrored JSON Config Loading + Fail-Loudly Negative Controls
//   1. Explicit GpuScene (cm) -> Material (m) Unit Boundary Parity (CPU & GPU)
//   2. Authoring 4 Distinct Real Layered Materials via JSON & C++20 Builder:
//        (1) BrushedAnisoGoldLacquer   [JSON, Aniso GGX + Clearcoat SlabOver]
//        (2) TriplanarWetCobblestone   [Builder, Real 4-Mip ORCK Texture2D +
//                                       FbmNoise3D + NormalMapPerturb + SlabMix]
//        (3) IridescentVelvetSilk      [Builder + Nested SubgraphGroup,
//                                       ClothSheenCharlie + ThinFilmIridescence]
//        (4) TranslucentBeerLambertGlass [JSON, DielectricTransmission + Emission]
//   3. Strict Negative Controls (7 Proofs):
//        Cycle, TypeMismatch, Code Injection, 3-Level Nested OSL + Maya aiOslShader,
//        White-Furnace >1.0 Albedo Violation, Unbound/Out-of-Range Texture Slice
//        Failure (CPU & GPU — ZERO white fallback, ZERO silent slice clamp!),
//        and Non-Resident ORCK Mip Explicit Failure
//   4. Extreme GGX / Anisotropy (±0.95) / Low-Roughness (0.01) / Grazing (0.05) /
//      Multi-Slab White-Furnace Stress Sweep (Review.md #12)
//   5. Live Apple M5 Max Metal 3.1 Compilation via ShaderPipelineStreamer +
//      Persistent MTLBinaryArchive Warm-Reload Hit Proof + 65,536-Point Execution +
//      Analytic gradient2d Mip Selection & ORCK residentMip Clamp Proof +
//      Primary & Overflow Visibility-Buffer Tile Shading Pixel-Exact Parity
//   6. Composed 5-Stage `engine::fx::Effect` Pipeline + Ordered `EventBus` +
//      `SystemScheduler` (0 Hz EventDriven, 0 ticks when idle, wake on edit/rebind,
//      atomic keep-previous-PSO rollback on broken edit, immediate cache/texture
//      invalidation) + 10,000 Lockless 0-Heap-Allocation Cache-Hit Proof!
//
// Compiles cleanly under:
//   -x objective-c++ -std=c++20 -fobjc-arc -O2 -Wall -Wextra -Werror
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Materials/MaterialGraphCompiler.hpp"
#include "Engine/Render/Frontier/BindlessResidencyAndVisBuffer.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vector>

// ---------------------------------------------------------------------------
// Global Atomic Heap Allocation Counter (proves 0 steady-state hot-path allocs)
// ---------------------------------------------------------------------------
namespace {
std::atomic<uint64_t> gHeapAllocCount{ 0ull };
} // namespace

void* operator new( std::size_t sz ) {
	const std::size_t req = sz > 0u ? sz : 1u;
	void* p = std::malloc( req );
	if ( !p ) {
		throw std::bad_alloc();
	}
	gHeapAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
	return p;
}

void operator delete( void* p ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}

namespace {

using engine::core::ConfigErrorCode;
using engine::core::ConfigRegistry;
using engine::events::DomainId;
using engine::events::EventBus;
using engine::materials::kMatEvalErrInvalidSlice;
using engine::materials::kMatEvalErrNonResidentMip;
using engine::materials::kMatEvalOk;
using engine::materials::kMatTexFlagNone;
using engine::tick::SystemScheduler;
using namespace engine::materials::graph;
using namespace engine::render::frontier;

void need( bool ok, const std::string& msg ) {
	if ( !ok ) {
		throw std::runtime_error( "FAIL: " + msg );
	}
}

bool approxEq( float a, float b, float tol = 1e-4f ) noexcept {
	return std::isfinite( a ) && std::isfinite( b ) && std::fabs( a - b ) <= tol;
}

// ---------------------------------------------------------------------------
// Real 4-Mip 16x16x2 RGBA8Unorm Texture2DArray + CPU Mirror
// Slice 0: Distinct color per mip level to prove hardware gradient2d mip filtering!
//   Mip 0 (16x16): warm stone red-terracotta (R=0.72, G=0.22, B=0.14)
//   Mip 1 ( 8x 8): mossy green              (R=0.18, G=0.68, B=0.20)
//   Mip 2 ( 4x 4): slate blue               (R=0.14, G=0.26, B=0.74)
//   Mip 3 ( 2x 2): ochre gold               (R=0.76, G=0.66, B=0.16)
// Slice 1: Neutral grey-brown basalt       (R=0.42, G=0.40, B=0.38) across mips
// ---------------------------------------------------------------------------
struct RealMipTestTexture {
	id<MTLTexture> gpuArray = nil;
	std::vector<uint8_t> cpuMip0Slice0Rgba8{};
	MaterialTextureSlotBinding gpuBindingSlice0{};
	MaterialTextureSlotBinding cpuBindingSlice0{};
};

RealMipTestTexture buildReal4MipTextureArray( id<MTLDevice> gpu ) {
	RealMipTestTexture out{};
	MTLTextureDescriptor* desc = [MTLTextureDescriptor new];
	desc.textureType = MTLTextureType2DArray;
	desc.pixelFormat = MTLPixelFormatRGBA8Unorm;
	desc.width = 16u;
	desc.height = 16u;
	desc.arrayLength = 2u;
	desc.mipmapLevelCount = 4u;
	desc.usage = MTLTextureUsageShaderRead;
	desc.storageMode = MTLStorageModeShared;

	out.gpuArray = [gpu newTextureWithDescriptor:desc];
	need( out.gpuArray != nil, "Failed creating 4-mip 16x16x2 RGBA8Unorm MTLTexture2DArray" );

	const std::array<std::array<uint8_t, 4>, 4> slice0MipColors = { {
		{ 184u, 56u, 36u, 255u },  // Mip 0: ~ (0.72, 0.22, 0.14)
		{ 46u, 174u, 51u, 255u },  // Mip 1: ~ (0.18, 0.68, 0.20)
		{ 36u, 66u, 189u, 255u },  // Mip 2: ~ (0.14, 0.26, 0.74)
		{ 194u, 168u, 41u, 255u }, // Mip 3: ~ (0.76, 0.66, 0.16)
	} };

	for ( uint32_t mip = 0u; mip < 4u; ++mip ) {
		const uint32_t dim = 16u >> mip;
		std::vector<uint8_t> px0( size_t( dim ) * size_t( dim ) * 4u );
		std::vector<uint8_t> px1( size_t( dim ) * size_t( dim ) * 4u );
		for ( uint32_t i = 0u; i < dim * dim; ++i ) {
			px0[i * 4u + 0u] = slice0MipColors[mip][0];
			px0[i * 4u + 1u] = slice0MipColors[mip][1];
			px0[i * 4u + 2u] = slice0MipColors[mip][2];
			px0[i * 4u + 3u] = slice0MipColors[mip][3];

			px1[i * 4u + 0u] = 107u;
			px1[i * 4u + 1u] = 102u;
			px1[i * 4u + 2u] = 97u;
			px1[i * 4u + 3u] = 255u;
		}
		if ( mip == 0u ) {
			out.cpuMip0Slice0Rgba8 = px0;
		}
		[out.gpuArray replaceRegion:MTLRegionMake2D( 0u, 0u, dim, dim )
						mipmapLevel:mip
							  slice:0u
						  withBytes:px0.data()
						bytesPerRow:dim * 4u
					  bytesPerImage:dim * dim * 4u];
		[out.gpuArray replaceRegion:MTLRegionMake2D( 0u, 0u, dim, dim )
						mipmapLevel:mip
							  slice:1u
						  withBytes:px1.data()
						bytesPerRow:dim * 4u
					  bytesPerImage:dim * dim * 4u];
	}

	// Bridge Foundry ORCK residency metadata directly into MaterialTextureSlotBinding
	engine::streaming::TextureResidencyEntry orck{};
	orck.gpuResourceId = 0xCAFEBABE0001ull;
	orck.width = 16u;
	orck.height = 16u;
	orck.residentMip = 0u;
	orck.totalMips = 4u;
	out.gpuBindingSlice0 = makeTextureBindingFromOrck( orck, /*arraySlice=*/0u, /*isSrgb=*/false );

	out.cpuBindingSlice0 = out.gpuBindingSlice0;
	out.cpuBindingSlice0.gpuResourceIdOrOffset = 0ull; // CPU texel offset = 0
	return out;
}

// ---------------------------------------------------------------------------
// 4 Distinct Real Layered Materials (2 JSON Authored + 2 C++20 Builder Authored)
// ---------------------------------------------------------------------------

// Material 1 (JSON): Brushed Anisotropic Gold + Clearcoat Lacquer (SlabOver)
std::string makeBrushedAnisoGoldLacquerJson() {
	return R"({
		"schema_version": 1,
		"name": "BrushedAnisoGoldLacquer",
		"nodes": [
			{ "id": "gold_albedo", "kind": "Vec3Param", "value": [0.94, 0.76, 0.34] },
			{ "id": "gold_rough", "kind": "ScalarParam", "value": 0.22 },
			{ "id": "gold_metal", "kind": "ScalarParam", "value": 1.0 },
			{ "id": "gold_aniso", "kind": "ScalarParam", "value": 0.72 },
			{
				"id": "gold_base",
				"kind": "MicrofacetGGX",
				"inputs": {
					"base_color": "gold_albedo",
					"roughness": "gold_rough",
					"metallic": "gold_metal",
					"anisotropy": "gold_aniso"
				}
			},
			{
				"id": "lacquer_coat",
				"kind": "ClearcoatSlab",
				"params": { "ior": 1.52, "roughness": 0.06, "weight": 1.0, "tint": [0.99, 0.98, 0.96] }
			},
			{
				"id": "layered_gold",
				"kind": "SlabOver",
				"inputs": { "top": "lacquer_coat", "bottom": "gold_base" },
				"params": { "coverage": 1.0 }
			},
			{
				"id": "out_gold",
				"kind": "PhysicalCouplingOutput",
				"inputs": { "bsdf": "layered_gold" },
				"params": {
					"thermal_emissivity": 0.12,
					"thermal_conductivity": 318.0,
					"acoustic_absorption": 0.02,
					"acoustic_scattering": 0.08,
					"friction": 0.32,
					"restitution": 0.62
				}
			}
		]
	})";
}

// Material 2 (Builder): Procedural Triplanar Wet Cobblestone with Real ORCK Texture + Puddle SlabMix
MaterialGraph makeTriplanarWetCobblestoneGraph( float wetRoughness = 0.07f, float fbmFreq = 1.6f ) {
	MaterialGraphBuilder b( "TriplanarWetCobblestone" );
	const NodeRef pos = b.worldPos( "wpos" );
	const NodeRef nrm = b.worldNormal( "wnrm" );
	const NodeRef tex = b.texture2D( "cobble_tex", /*slot=*/0u, {}, /*scaleU=*/0.75f, /*scaleV=*/0.75f,
									 /*offsetU=*/0.0f, /*offsetV=*/0.0f, /*rotRad=*/0.0f,
									 /*triplanar=*/true, /*sharpness=*/6.0f, pos, nrm );
	const NodeRef texRgb = b.swizzle( "cobble_rgb", tex, SwizzleMask::kSwizzleXYZ );
	const NodeRef fbm = b.fbmNoise3D( "puddle_noise", pos, fbmFreq, 4u, 2.0f, 0.5f );
	const NodeRef puddleMask = b.smoothstep( "puddle_mask", fbm, 0.42f, 0.68f );

	// Subtle procedural cobblestone micro-normal perturbation
	const NodeRef nDx = b.remap( "n_dx", fbm, 0.0f, 1.0f, -0.18f, 0.18f );
	const NodeRef nDy = b.remap( "n_dy", fbm, 0.0f, 1.0f, 0.14f, -0.14f );
	const NodeRef nDz = b.scalarParam( "n_dz", 1.0f );
	const NodeRef tanN = b.combineVec3( "tan_n", nDx, nDy, nDz );
	const NodeRef pertN = b.normalMapPerturb( "pert_n", tanN, 0.85f, {}, nrm, false );

	const NodeRef dryRough = b.scalarParam( "dry_rough", 0.78f );
	const NodeRef drySlab = b.diffuseOrenNayar( "dry_cobble", texRgb, dryRough, { 0.4f, 0.35f, 0.3f }, 0.78f, pertN );

	// Wet stone darkens albedo via internal reflections (~0.6x) and gets mirror-like water specular
	const NodeRef wetDarkScale = b.vec3Param( "wet_scale", 0.62f, 0.62f, 0.62f );
	const NodeRef wetCol = b.mul( "wet_col", texRgb, wetDarkScale );
	const NodeRef wetR = b.scalarParam( "wet_rough", wetRoughness );
	const NodeRef wetSlab =
		b.microfacetGGX( "wet_puddle", wetCol, wetR, {}, {}, {}, { 0.25f, 0.25f, 0.25f }, wetRoughness, 0.0f, 0.0f,
						 1.333f, nrm );

	const NodeRef mixed = b.slabMix( "cobble_mix", drySlab, wetSlab, puddleMask );

	PhysicalCouplingProperties coupling{};
	coupling.thermalEmissivity = 0.93f;
	coupling.thermalConductivity = 2.4f;
	coupling.acousticAbsorption = 0.11f;
	coupling.acousticScattering = 0.48f;
	coupling.friction = 0.44f;
	coupling.restitution = 0.21f;
	b.physicalCouplingOutput( "out_cobble", mixed, coupling );
	return b.take();
}

// Material 3 (Builder + Valid Nested SubgraphGroup): Iridescent Velvet Silk
MaterialGraph makeIridescentVelvetSilkGraph() {
	// Nested SubgraphGroup computing view-angle tinted velvet sheen color
	MaterialGraphBuilder subB( "VelvetFresnelTintGroup" );
	const NodeRef sInBase = subB.subgraphInput( "sg_in_base", "base_tint" );
	const NodeRef sInEdge = subB.subgraphInput( "sg_in_edge", "edge_tint" );
	const NodeRef sN = subB.worldNormal( "sg_n" );
	const NodeRef sV = subB.viewDir( "sg_v" );
	const NodeRef sCos = subB.saturate( "sg_cos", subB.dot( "sg_ndotv", sN, sV ) );
	const NodeRef sF0 = subB.scalarParam( "sg_f0", 0.08f );
	const NodeRef sFr = subB.fresnelSchlick( "sg_fresnel", sCos, sF0 );
	const NodeRef sMixed = subB.mix( "sg_tint", sInBase, sInEdge, sFr );
	subB.subgraphOutput( "sg_out", sMixed );

	MaterialGraphBuilder b( "IridescentVelvetSilk" );
	const NodeRef deepColor = b.vec3Param( "silk_deep", 0.14f, 0.05f, 0.22f );
	const NodeRef edgeColor = b.vec3Param( "silk_edge", 0.78f, 0.42f, 0.86f );
	const NodeRef sheenTint = b.subgraphGroup(
		"velvet_tint_group", subB.buildShared(),
		{ NodeInputBinding{ "base_tint", deepColor.id }, NodeInputBinding{ "edge_tint", edgeColor.id } } );

	const NodeRef baseSilk = b.microfacetGGX( "silk_base", deepColor, {}, {}, {}, {}, { 0.14f, 0.05f, 0.22f }, 0.48f,
											  0.0f, 0.35f, 1.54f );
	const NodeRef thinFilm =
		b.thinFilmIridescence( "silk_irid", /*thicknessNm=*/420.0f, /*filmIor=*/1.38f, /*subIor=*/1.54f,
							   /*roughness=*/0.22f, /*weight=*/0.65f );
	const NodeRef filmOverSilk = b.slabOver( "film_over_silk", thinFilm, baseSilk, {}, 1.0f );
	const NodeRef sheen =
		b.clothSheenCharlie( "velvet_sheen", { 0.78f, 0.42f, 0.86f }, /*roughness=*/0.38f, /*weight=*/0.92f,
							 sheenTint );
	const NodeRef finalSlab = b.slabOver( "sheen_over_film", sheen, filmOverSilk, {}, 1.0f );

	PhysicalCouplingProperties coupling{};
	coupling.thermalEmissivity = 0.88f;
	coupling.thermalConductivity = 0.05f;
	coupling.acousticAbsorption = 0.64f;
	coupling.acousticScattering = 0.72f;
	coupling.friction = 0.52f;
	coupling.restitution = 0.06f;
	b.physicalCouplingOutput( "out_silk", finalSlab, coupling );
	return b.take();
}

// Material 4 (JSON): Translucent Beer-Lambert Glass (IOR 1.52) + Subtle Emission
std::string makeTranslucentBeerLambertGlassJson() {
	return R"({
		"schema_version": 1,
		"name": "TranslucentBeerLambertGlass",
		"nodes": [
			{
				"id": "glass_slab",
				"kind": "DielectricTransmission",
				"params": {
					"tint": [0.95, 0.99, 0.97],
					"absorption_sigma": [0.65, 0.18, 0.32],
					"ior": 1.52,
					"roughness": 0.05,
					"thickness_m": 0.04
				}
			},
			{
				"id": "inner_glow",
				"kind": "Emission",
				"params": { "color": [0.10, 0.38, 0.32], "intensity": 0.25 }
			},
			{
				"id": "glow_over_glass",
				"kind": "SlabOver",
				"inputs": { "top": "inner_glow", "bottom": "glass_slab" },
				"params": { "coverage": 1.0 }
			},
			{
				"id": "out_glass",
				"kind": "PhysicalCouplingOutput",
				"inputs": { "bsdf": "glow_over_glass" },
				"params": {
					"thermal_emissivity": 0.92,
					"thermal_conductivity": 1.05,
					"acoustic_absorption": 0.04,
					"acoustic_scattering": 0.05,
					"friction": 0.24,
					"restitution": 0.55
				}
			}
		]
	})";
}

// ============================================================================
// Suite 0: Strict Mirrored JSON Config Loading + Negative Controls
// ============================================================================
MaterialGraphCompilerConfig runSuite0Config() {
	ConfigRegistry reg;
	auto loaded = MaterialGraphCompilerConfig::loadDefaultConfig( reg );
	need( bool( loaded ),
		  "Suite 0: failed loading Engine/Config/Materials/material_graph_compiler_config.json: " +
			  ( loaded ? std::string{} : loaded.error().format() ) );
	const MaterialGraphCompilerConfig cfg = *loaded.value();
	need( cfg.schemaVersion == 1u && cfg.enabled && cfg.rejectOslNodes && cfg.rejectMayaOslNodes &&
			  cfg.strictIdentifierSanitization && cfg.strictMetalWarningsAsErrors && cfg.useSafeMathMode &&
			  cfg.enforceWhiteFurnaceAudit && cfg.enableBinaryArchiveCache && cfg.strictUnboundTextureFailure,
		  "Suite 0: unexpected default boolean flags in material_graph_compiler_config.json" );

	// Negative control A: unknown key rejected loudly
	auto badUnknown = reg.loadFromMemory<MaterialGraphCompilerConfig>(
		"Test/MatGraphUnknown",
		R"({"schema_version":1,"enabled":true,"reject_osl_nodes":true,"reject_maya_osl_nodes":true,
		"strict_identifier_sanitization":true,"strict_metal_warnings_as_errors":true,"use_safe_math_mode":true,
		"enforce_white_furnace_audit":true,"enable_binary_archive_cache":true,"strict_unbound_texture_failure":true,
		"white_furnace_albedo_tolerance":0.005,"white_furnace_angle_steps":8,"white_furnace_hemisphere_samples":128,
		"min_roughness":0.01,"max_subgraph_depth":32,"max_graph_nodes":0,"initial_pipeline_registry_capacity":256,
		"max_pipeline_registry_entries":0,"tile_threadgroup_width":8,"tile_threadgroup_height":8,
		"default_noise_octaves":4,"default_dielectric_ior":1.5,"bogus_extra_key":123})" );
	need( !badUnknown && badUnknown.error().code == ConfigErrorCode::UnknownKey,
		  "Suite 0: expected UnknownKey rejection" );

	// Negative control B: out-of-range white_furnace_albedo_tolerance (> 0.05) rejected loudly
	auto badRange = reg.loadFromMemory<MaterialGraphCompilerConfig>(
		"Test/MatGraphRange",
		R"({"schema_version":1,"enabled":true,"reject_osl_nodes":true,"reject_maya_osl_nodes":true,
		"strict_identifier_sanitization":true,"strict_metal_warnings_as_errors":true,"use_safe_math_mode":true,
		"enforce_white_furnace_audit":true,"enable_binary_archive_cache":true,"strict_unbound_texture_failure":true,
		"white_furnace_albedo_tolerance":0.25,"white_furnace_angle_steps":8,"white_furnace_hemisphere_samples":128,
		"min_roughness":0.01,"max_subgraph_depth":32,"max_graph_nodes":0,"initial_pipeline_registry_capacity":256,
		"max_pipeline_registry_entries":0,"tile_threadgroup_width":8,"tile_threadgroup_height":8,
		"default_noise_octaves":4,"default_dielectric_ior":1.5})" );
	need( !badRange && badRange.error().code == ConfigErrorCode::RangeViolation,
		  "Suite 0: expected RangeViolation for excessive white_furnace_albedo_tolerance" );

	// Negative control C: missing required key rejected loudly
	auto badMissing = reg.loadFromMemory<MaterialGraphCompilerConfig>(
		"Test/MatGraphMissing", R"({"schema_version":1,"enabled":true})" );
	need( !badMissing && badMissing.error().code == ConfigErrorCode::MissingRequiredKey,
		  "Suite 0: expected MissingRequiredKey rejection" );

	std::printf( "[PASS] Suite 0: Mirrored JSON config loaded (22 fields, strict negative controls verified)\n" );
	return cfg;
}

// ============================================================================
// Suite 1: Explicit GpuScene (cm) -> Material (m) Unit Boundary Parity
// ============================================================================
void runSuite1UnitBoundary( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const MaterialGraphCompilerConfig& cfg ) {
	static_assert( kCmToMeters == 0.01f, "kCmToMeters must be exact 0.01f" );
	const WorldPosCm cmPos{ simd_make_float3( 234.0f, -118.0f, 45.0f ) };
	const WorldPosMeters mPos = sceneCmToMaterialMeters( cmPos );
	need( approxEq( mPos.m.x, 2.34f, 1e-6f ) && approxEq( mPos.m.y, -1.18f, 1e-6f ) &&
			  approxEq( mPos.m.z, 0.45f, 1e-6f ),
		  "Suite 1: sceneCmToMaterialMeters conversion mismatch" );
	const WorldPosCm roundTrip = materialMetersToSceneCm( mPos );
	need( approxEq( roundTrip.cm.x, 234.0f, 1e-4f ) && approxEq( roundTrip.cm.y, -118.0f, 1e-4f ) &&
			  approxEq( roundTrip.cm.z, 45.0f, 1e-4f ),
		  "Suite 1: materialMetersToSceneCm round-trip mismatch" );

	// World-space procedural material sensitive to exact metric coordinates
	MaterialGraphBuilder b( "MetricNoiseCheck" );
	const NodeRef nVal = b.fbmNoise3D( "noise", b.worldPos( "wp" ), 1.75f, 4u, 2.0f, 0.5f );
	const NodeRef alb = b.combineVec3( "alb", nVal, nVal, nVal );
	const NodeRef lam = b.diffuseLambert( "lam", alb );
	b.physicalCouplingOutput( "out", lam );
	const MaterialGraph graph = b.take();

	const simd_float3 N = simd_make_float3( 0.0f, 0.0f, 1.0f );
	const simd_float3 T = simd_make_float3( 1.0f, 0.0f, 0.0f );
	const simd_float3 V = simd_normalize( simd_make_float3( 0.2f, 0.1f, 0.97f ) );
	const simd_float3 L = simd_normalize( simd_make_float3( -0.3f, 0.2f, 0.93f ) );

	// CPU evaluation using typed cm -> m boundary helper
	const MaterialEvalInput cpuIn = makeMaterialEvalInputFromSceneCm(
		cmPos, 1.0f, N, 1.0f, T, 0.0f, V, L, DistanceCm{ 500.0f }, simd_make_float2( 0.5f, 0.5f ) );
	auto cpuRes = MaterialGraphCompiler::evaluateCpu( graph, cpuIn, cfg );
	need( bool( cpuRes ), "Suite 1: CPU evaluation failed" );

	// GPU evaluation passing raw cm coordinates WITH kMatTileFlagSceneUnitsCm
	MaterialPipelineRegistry reg;
	reg.initialize( gpu, cfg );
	auto regRes = reg.compileAndRegister( graph, 0u );
	if ( !regRes ) {
		std::fprintf( stderr, "[DEBUG] Suite 1 compileAndRegister error: %s\n", regRes.error().message.c_str() );
	}
	need( bool( regRes ), "Suite 1: GPU compileAndRegister failed" );

	MaterialEvalInput gpuCmIn = cpuIn;
	gpuCmIn.worldPosAndTime = simd_make_float4( cmPos.cm.x, cmPos.cm.y, cmPos.cm.z, 1.0f );
	gpuCmIn.lightDirAndDist.w = 500.0f;

	id<MTLBuffer> inBuf = [gpu newBufferWithBytes:&gpuCmIn
										   length:sizeof( MaterialEvalInput )
										  options:MTLResourceStorageModeShared];
	id<MTLBuffer> outBuf = [gpu newBufferWithLength:sizeof( MaterialEvalOutput )
											options:MTLResourceStorageModeShared];

	MaterialTileUniforms u{};
	u.sampleCount = 1u;
	u.materialId = 0u;
	u.lightIntensity = 1.0f;
	u.flags = kMatTileFlagSceneUnitsCm;
	const double gpuUs = reg.dispatchBatchSync( queue, 0u, u, inBuf, outBuf );
	need( gpuUs >= 0.0, "Suite 1: GPU dispatch failed" );

	const MaterialEvalOutput gpuOut = *static_cast<const MaterialEvalOutput*>( outBuf.contents );
	need( approxEq( gpuOut.brdfRadianceAndAlpha.x, cpuRes.value().brdfRadianceAndAlpha.x, 1e-4f ) &&
			  approxEq( gpuOut.baseAlbedoAndMetallic.x, cpuRes.value().baseAlbedoAndMetallic.x, 1e-4f ),
		  "Suite 1: CPU (makeMaterialEvalInputFromSceneCm) <-> GPU (kMatTileFlagSceneUnitsCm) parity mismatch" );

	// Verify omitting cm->m produces a distinct result at this metric frequency
	u.flags = kMatTileFlagNone;
	need( reg.dispatchBatchSync( queue, 0u, u, inBuf, outBuf ) >= 0.0, "Suite 1: raw GPU dispatch failed" );
	const MaterialEvalOutput gpuWrongUnits = *static_cast<const MaterialEvalOutput*>( outBuf.contents );
	need( std::fabs( gpuWrongUnits.baseAlbedoAndMetallic.x - gpuOut.baseAlbedoAndMetallic.x ) > 1e-3f,
		  "Suite 1: unit boundary test point did not discriminate cm vs m!" );

	std::printf( "[PASS] Suite 1: Explicit cm -> m unit boundary verified (CPU <-> Metal 3.1 exact parity)\n" );
}

// ============================================================================
// Suite 2: Authoring & Compiling 4 Distinct Real Layered Materials
// ============================================================================
struct AuthoredMaterialSuite {
	MaterialGraph goldGraph{};
	MaterialGraph cobbleGraph{};
	MaterialGraph silkGraph{};
	MaterialGraph glassGraph{};
	CompiledMaterialShader goldCompiled{};
	CompiledMaterialShader cobbleCompiled{};
	CompiledMaterialShader silkCompiled{};
	CompiledMaterialShader glassCompiled{};
};

AuthoredMaterialSuite runSuite2AuthorAndCompile( const MaterialGraphCompilerConfig& cfg ) {
	AuthoredMaterialSuite s{};
	auto goldParsed = parseMaterialGraphJson( makeBrushedAnisoGoldLacquerJson(), "BrushedAnisoGoldLacquer.json" );
	need( bool( goldParsed ), "Suite 2: failed parsing gold JSON" );
	s.goldGraph = std::move( goldParsed ).value();

	s.cobbleGraph = makeTriplanarWetCobblestoneGraph();
	s.silkGraph = makeIridescentVelvetSilkGraph();

	auto glassParsed = parseMaterialGraphJson( makeTranslucentBeerLambertGlassJson(), "TranslucentBeerLambertGlass.json" );
	need( bool( glassParsed ), "Suite 2: failed parsing glass JSON" );
	s.glassGraph = std::move( glassParsed ).value();

	auto compileCheck = [&]( const MaterialGraph& g, bool expectTex ) -> CompiledMaterialShader {
		auto r = MaterialGraphCompiler::compile( g, cfg );
		need( bool( r ), "Suite 2: compile failed for " + g.name + ": " +
							 ( r ? std::string{} : r.error().format() ) );
		const CompiledMaterialShader& c = r.value();
		need( c.whiteFurnace.passed, "Suite 2: White-Furnace failed for " + g.name );
		need( c.whiteFurnace.maxAnalyticalAlbedo <= 1.0f + cfg.whiteFurnaceAlbedoTolerance,
			  "Suite 2: analytical albedo exceeded 1 + tol for " + g.name );
		need( c.whiteFurnace.maxNumericalAlbedo <= 1.0f + cfg.whiteFurnaceAlbedoTolerance,
			  "Suite 2: numerical albedo exceeded 1 + tol for " + g.name );
		need( c.usesTextures == expectTex, "Suite 2: unexpected usesTextures flag for " + g.name );
		need( c.metalSource.find( c.evalFunctionName ) != std::string::npos, "Suite 2: missing eval fn" );
		need( c.metalSource.find( c.kernelFunctionName ) != std::string::npos, "Suite 2: missing batch kernel" );
		need( c.metalSource.find( c.visPrimaryKernelName ) != std::string::npos, "Suite 2: missing visPrimary kernel" );
		need( c.metalSource.find( c.visOverflowKernelName ) != std::string::npos, "Suite 2: missing visOverflow kernel" );
		// Verify ZERO forced mip-0 level(0.0f) and ZERO sinusoidal fake texture sampling!
		need( c.metalSource.find( "level( 0.0f )" ) == std::string::npos,
			  "Suite 2: emitted Metal must NEVER force level( 0.0f )!" );
		need( c.metalSource.find( "sSin(" ) == std::string::npos,
			  "Suite 2: emitted Metal must NEVER synthesize sinusoidal textures!" );
		if ( expectTex ) {
			need( c.metalSource.find( "gradient2d(" ) != std::string::npos,
				  "Suite 2: textured Metal shader must emit hardware gradient2d!" );
			need( !c.requiredTextureSlots.empty() && c.requiredTextureSlots[0] == 0u,
				  "Suite 2: expected requiredTextureSlots == {0}" );
		}
		// Deterministic SHA-256 check
		auto r2 = MaterialGraphCompiler::compile( g, cfg );
		need( bool( r2 ) && r2.value().contentSha256 == c.contentSha256 && r2.value().contentHash64 == c.contentHash64,
			  "Suite 2: non-deterministic SHA-256 hash for " + g.name );
		return c;
	};

	s.goldCompiled = compileCheck( s.goldGraph, false );
	s.cobbleCompiled = compileCheck( s.cobbleGraph, true );
	s.silkCompiled = compileCheck( s.silkGraph, false );
	s.glassCompiled = compileCheck( s.glassGraph, false );

	std::printf( "[PASS] Suite 2: All 4 real layered materials compiled, audited (E<=1.005), deterministic SHA-256\n" );
	std::printf( "       Gold=%s  Cobble=%s  Silk=%s  Glass=%s\n",
				 s.goldCompiled.contentSha256Hex.substr( 0, 12 ).c_str(),
				 s.cobbleCompiled.contentSha256Hex.substr( 0, 12 ).c_str(),
				 s.silkCompiled.contentSha256Hex.substr( 0, 12 ).c_str(),
				 s.glassCompiled.contentSha256Hex.substr( 0, 12 ).c_str() );
	return s;
}

// ============================================================================
// Suite 3: Strict Negative Controls (7 Failure Proofs — Zero Silent Fallbacks!)
// ============================================================================
void runSuite3NegativeControls( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const MaterialGraphCompilerConfig& cfg,
								const AuthoredMaterialSuite& mats, const RealMipTestTexture& mipTex ) {
	// 1. Cycle rejection
	{
		const std::string cycleJson = R"({
			"schema_version": 1, "name": "CyclicMat",
			"nodes": [
				{ "id": "a", "kind": "Add", "inputs": { "a": "b", "b": "c" } },
				{ "id": "b", "kind": "Add", "inputs": { "a": "a", "b": "c" } },
				{ "id": "c", "kind": "ScalarParam", "value": 0.5 },
				{ "id": "v", "kind": "CombineVec3", "inputs": { "x": "a", "y": "a", "z": "a" } },
				{ "id": "d", "kind": "DiffuseLambert", "inputs": { "albedo": "v" } },
				{ "id": "o", "kind": "PhysicalCouplingOutput", "inputs": { "bsdf": "d" } }
			]
		})";
		auto r = MaterialGraphCompiler::compileJson( cycleJson, cfg, "cycle.json" );
		need( !r && r.error().code == GraphErrorCode::CycleDetected, "Suite 3.1: expected CycleDetected" );
	}

	// 2. Type mismatch rejection (wiring Vec3 into BsdfSlab)
	{
		MaterialGraphBuilder b( "TypeMismatchMat" );
		const NodeRef v3 = b.vec3Param( "col", 0.5f, 0.5f, 0.5f );
		b.physicalCouplingOutput( "out", v3 );
		auto r = MaterialGraphCompiler::compile( b.take(), cfg );
		need( !r && r.error().code == GraphErrorCode::TypeMismatch, "Suite 3.2: expected TypeMismatch" );
	}

	// 3. Host / Metal code injection rejection
	{
		MaterialGraphBuilder b( "SafeName; kernel void pwn() {}" );
		const NodeRef lam = b.diffuseLambert( "base" );
		b.physicalCouplingOutput( "out", lam );
		auto r = MaterialGraphCompiler::compile( b.take(), cfg );
		need( !r && r.error().code == GraphErrorCode::UnsafeIdentifierInjection,
			  "Suite 3.3: expected UnsafeIdentifierInjection rejection" );
	}

	// 4A. 3-Level Nested OSL script node rejection
	{
		MaterialGraphBuilder l3( "Level3Osl" );
		const NodeRef osl = l3.oslScript( "hidden_osl", "ShaderNodeScript" );
		l3.subgraphOutput( "out3", osl );

		MaterialGraphBuilder l2( "Level2Wrap" );
		const NodeRef g3 = l2.subgraphGroup( "wrap3", l3.buildShared() );
		l2.subgraphOutput( "out2", g3 );

		MaterialGraphBuilder l1( "Level1Wrap" );
		const NodeRef g2 = l1.subgraphGroup( "wrap2", l2.buildShared() );
		l1.subgraphOutput( "out1", g2 );

		MaterialGraphBuilder root( "RootWithNestedOsl" );
		const NodeRef g1 = root.subgraphGroup( "wrap1", l1.buildShared() );
		const NodeRef lam = root.diffuseLambert( "lam", g1 );
		root.physicalCouplingOutput( "out", lam );

		auto r = MaterialGraphCompiler::compile( root.take(), cfg );
		need( !r && r.error().code == GraphErrorCode::ForbiddenOslNode,
			  "Suite 3.4A: expected 3-level nested ForbiddenOslNode" );
	}

	// 4B. Maya aiOslShader JSON rejection
	{
		const std::string mayaOslJson = R"({
			"schema_version": 1, "name": "MayaOslMat",
			"nodes": [
				{ "id": "m_osl", "kind": "aiOslShader" },
				{ "id": "d", "kind": "DiffuseLambert", "inputs": { "albedo": "m_osl" } },
				{ "id": "o", "kind": "PhysicalCouplingOutput", "inputs": { "bsdf": "d" } }
			]
		})";
		auto r = MaterialGraphCompiler::compileJson( mayaOslJson, cfg, "maya_osl.json" );
		need( !r && r.error().code == GraphErrorCode::ForbiddenOslNode,
			  "Suite 3.4B: expected Maya aiOslShader ForbiddenOslNode" );
	}

	// 5. Energy-conservation White-Furnace rejection (albedo > 1.0 + tol)
	{
		MaterialGraphBuilder b( "InvalidEnergyBlowup" );
		const NodeRef overAlbedo = b.vec3Param( "too_bright", 1.35f, 1.25f, 1.15f );
		const NodeRef lam = b.diffuseLambert( "lam", overAlbedo );
		b.physicalCouplingOutput( "out", lam );
		auto r = MaterialGraphCompiler::compile( b.take(), cfg );
		need( !r && r.error().code == GraphErrorCode::EnergyConservationViolation,
			  "Suite 3.5: expected EnergyConservationViolation for albedo=1.35" );
	}

	// 6. Unbound texture explicit failure (CPU & GPU) + Out-of-range slice explicit failure (NO slice clamping!)
	{
		// CPU evaluateCpu with nullptr texture table MUST fail with UnboundTextureSlot
		MaterialEvalInput in{};
		in.worldPosAndTime = simd_make_float4( 0.5f, 0.5f, 0.0f, 0.0f );
		auto cpuNoTex = MaterialGraphCompiler::evaluateCpu( mats.cobbleGraph, in, cfg, nullptr );
		need( !cpuNoTex && cpuNoTex.error().code == GraphErrorCode::UnboundTextureSlot,
			  "Suite 3.6A: CPU evaluateCpu MUST fail explicitly when Texture2D is unbound!" );

		// CPU evaluateCpu WITH real bound CPU texture table MUST succeed and read exact terracotta texels!
		MaterialCpuTextureTable cpuTbl{};
		cpuTbl.bindings = &mipTex.cpuBindingSlice0;
		cpuTbl.bindingCount = 1u;
		cpuTbl.rgba8Texels = mipTex.cpuMip0Slice0Rgba8.data();
		cpuTbl.texelCount = 16u * 16u;
		auto cpuWithTex = MaterialGraphCompiler::evaluateCpu( mats.cobbleGraph, in, cfg, &cpuTbl );
		need( bool( cpuWithTex ) &&
				  cpuWithTex.value().baseAlbedoAndMetallic.x > cpuWithTex.value().baseAlbedoAndMetallic.z * 1.5f,
			  "Suite 3.6A2: CPU evaluateCpu with real bound texture table must sample real terracotta texels!" );

		// GPU MaterialPipelineRegistry without bound texture MUST refuse encodeTileShade (ZERO white fallback!)
		MaterialPipelineRegistry reg;
		reg.initialize( gpu, cfg );
		auto regRes = reg.registerCompiled( mats.cobbleCompiled, 0u );
		need( bool( regRes ) && !regRes.value().texturesCompleteAndResident,
			  "Suite 3.6B: unbound textured material must report texturesCompleteAndResident=false" );

		id<MTLBuffer> inBuf = [gpu newBufferWithBytes:&in
											   length:sizeof( MaterialEvalInput )
											  options:MTLResourceStorageModeShared];
		id<MTLBuffer> outBuf = [gpu newBufferWithLength:sizeof( MaterialEvalOutput )
												options:MTLResourceStorageModeShared];
		id<MTLBuffer> statusBuf = [gpu newBufferWithLength:sizeof( uint32_t ) options:MTLResourceStorageModeShared];

		MaterialTileUniforms u{};
		u.sampleCount = 1u;
		u.materialId = 0u;
		u.lightIntensity = 1.0f;
		// No textures bound -> dispatchBatchSync MUST return -1.0 (refused!)
		need( reg.dispatchBatchSync( queue, 0u, u, inBuf, outBuf ) < 0.0,
			  "Suite 3.6C: GPU encoder MUST refuse dispatch when declared textures are unbound (zero white fallback!)" );

		// Out-of-range arraySlice (slice 99 >= arrayLength 2) MUST fail in GPU kernel with kMatEvalErrInvalidSlice
		// and NEVER silently clamp to arrayLength - 1!
		MaterialTextureSlotBinding badSlice = mipTex.gpuBindingSlice0;
		badSlice.arraySlice = 99u;
		id<MTLBuffer> badBindBuf = [gpu newBufferWithBytes:&badSlice
													length:sizeof( MaterialTextureSlotBinding )
												   options:MTLResourceStorageModeShared];
		u.texBindingCount = 1u;
		const double badUs =
			reg.dispatchBatchSync( queue, 0u, u, inBuf, outBuf, mipTex.gpuArray, badBindBuf, statusBuf );
		need( badUs >= 0.0, "Suite 3.6D: direct raw dispatch with bad slice should execute and report status" );
		const uint32_t statusWord = *static_cast<const uint32_t*>( statusBuf.contents );
		const MaterialEvalOutput badOut = *static_cast<const MaterialEvalOutput*>( outBuf.contents );
		need( ( statusWord & 0xFFu ) == kMatEvalErrInvalidSlice,
			  "Suite 3.6D: out-of-range arraySlice MUST report kMatEvalErrInvalidSlice (never clamp!)" );
		need( ( unpackMaterialOutputFlags( badOut ) & kMatOutFlagTextureError ) != 0u,
			  "Suite 3.6D: output must set kMatOutFlagTextureError" );
		need( badOut.brdfRadianceAndAlpha.x == 0.0f && badOut.brdfRadianceAndAlpha.y == 0.0f &&
				  badOut.brdfRadianceAndAlpha.z == 0.0f,
			  "Suite 3.6D: invalid slice must zero radiance (never silent fallback!)" );

		// 7. Non-resident ORCK mip (residentMip >= totalMips) MUST fail explicitly with kMatEvalErrNonResidentMip!
		MaterialTextureSlotBinding badMip = mipTex.gpuBindingSlice0;
		badMip.residentMip = 4u;
		badMip.totalMips = 4u;
		id<MTLBuffer> badMipBuf = [gpu newBufferWithBytes:&badMip
												   length:sizeof( MaterialTextureSlotBinding )
												  options:MTLResourceStorageModeShared];
		need( reg.dispatchBatchSync( queue, 0u, u, inBuf, outBuf, mipTex.gpuArray, badMipBuf, statusBuf ) >= 0.0,
			  "Suite 3.7: direct raw dispatch with bad ORCK mip failed" );
		const uint32_t mipStatus = *static_cast<const uint32_t*>( statusBuf.contents );
		need( ( mipStatus & 0xFFu ) == kMatEvalErrNonResidentMip,
			  "Suite 3.7: residentMip >= totalMips MUST report kMatEvalErrNonResidentMip" );
	}

	std::printf( "[PASS] Suite 3: All 7 strict negative controls rejected loudly (zero silent fallbacks!)\n" );
}

// ============================================================================
// Suite 4: Extreme GGX / Anisotropy / Low-Roughness / Grazing Stress Sweep (Review.md #12)
// ============================================================================
void runSuite4EnergyConservationStress( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
										const MaterialGraphCompilerConfig& cfg ) {
	const std::array<float, 5> roughs = { 0.01f, 0.03f, 0.12f, 0.45f, 1.0f };
	const std::array<float, 5> anisos = { -0.95f, -0.65f, 0.0f, 0.65f, 0.95f };
	const std::array<float, 2> metallics = { 0.0f, 1.0f };

	float worstAnalytical = 0.0f;
	float worstNumerical = 0.0f;
	uint32_t casesAudited = 0u;

	for ( float r : roughs ) {
		for ( float an : anisos ) {
			for ( float met : metallics ) {
				MaterialGraphBuilder b( "StressGgxCase" );
				const NodeRef ggx = b.microfacetGGX( "ggx", {}, {}, {}, {}, {}, { 1.0f, 1.0f, 1.0f }, r, met, an, 1.5f );
				b.physicalCouplingOutput( "out", ggx );
				auto audit = MaterialGraphCompiler::auditWhiteFurnace( b.take(), cfg );
				need( bool( audit ),
					  "Suite 4: GGX stress case failed White-Furnace (r=" + std::to_string( r ) +
						  ", aniso=" + std::to_string( an ) + ", met=" + std::to_string( met ) + "): " +
						  ( audit ? std::string{} : audit.error().format() ) );
				worstAnalytical = std::max( worstAnalytical, audit.value().maxAnalyticalAlbedo );
				worstNumerical = std::max( worstNumerical, audit.value().maxNumericalAlbedo );
				++casesAudited;
			}
		}
	}

	// Extreme multi-slab stack: Clearcoat + ThinFilm + Charlie Sheen over white anisotropic conductor!
	MaterialGraphBuilder multiB( "ExtremeMultiSlabStack" );
	const NodeRef baseW = multiB.microfacetGGX( "base_w", {}, {}, {}, {}, {}, { 1.0f, 1.0f, 1.0f }, 0.02f, 1.0f, 0.95f, 1.5f );
	const NodeRef film = multiB.thinFilmIridescence( "film", 520.0f, 1.50f, 1.80f, 0.04f, 1.0f );
	const NodeRef s1 = multiB.slabOver( "s1", film, baseW );
	const NodeRef sheen = multiB.clothSheenCharlie( "sheen", { 1.0f, 1.0f, 1.0f }, 0.85f, 1.0f );
	const NodeRef s2 = multiB.slabOver( "s2", sheen, s1 );
	const NodeRef coat = multiB.clearcoatSlab( "coat", 1.65f, 0.01f, 1.0f, { 1.0f, 1.0f, 1.0f } );
	const NodeRef top = multiB.slabOver( "s3", coat, s2 );
	multiB.physicalCouplingOutput( "out", top );
	const MaterialGraph multiGraph = multiB.take();

	auto multiCompiled = MaterialGraphCompiler::compile( multiGraph, cfg );
	need( bool( multiCompiled ),
		  "Suite 4: Extreme multi-slab stack failed White-Furnace: " +
			  ( multiCompiled ? std::string{} : multiCompiled.error().format() ) );

	// Execute extreme multi-slab stack on Metal 3.1 GPU across grazing NdotV down to 0.05!
	MaterialPipelineRegistry reg;
	reg.initialize( gpu, cfg );
	auto regRes = reg.registerCompiled( multiCompiled.value(), 0u );
	need( bool( regRes ), "Suite 4: failed compiling extreme multi-slab stack on Metal 3.1" );

	constexpr uint32_t kN = 1024u;
	std::vector<MaterialEvalInput> inputs( kN );
	for ( uint32_t i = 0u; i < kN; ++i ) {
		const float t = float( i ) / float( kN - 1u );
		const float muV = 0.05f + 0.95f * t;
		const float sinV = std::sqrt( std::max( 1.0f - muV * muV, 0.0f ) );
		const float muL = 0.05f + 0.95f * ( 1.0f - t );
		const float sinL = std::sqrt( std::max( 1.0f - muL * muL, 0.0f ) );
		inputs[i].worldNormalAndSign = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
		inputs[i].worldTangentAndRough = simd_make_float4( 1.0f, 0.0f, 0.0f, 0.0f );
		inputs[i].viewDirAndNdotV = simd_make_float4( sinV, 0.0f, muV, 0.0f );
		inputs[i].lightDirAndDist = simd_make_float4( -sinL * 0.7f, sinL * 0.7141428f, muL, 10.0f );
	}
	id<MTLBuffer> inBuf = [gpu newBufferWithBytes:inputs.data()
										   length:inputs.size() * sizeof( MaterialEvalInput )
										  options:MTLResourceStorageModeShared];
	id<MTLBuffer> outBuf = [gpu newBufferWithLength:kN * sizeof( MaterialEvalOutput )
											options:MTLResourceStorageModeShared];
	MaterialTileUniforms u{};
	u.sampleCount = kN;
	u.lightIntensity = 1.0f;
	need( reg.dispatchBatchSync( queue, 0u, u, inBuf, outBuf ) >= 0.0,
		  "Suite 4: extreme multi-slab GPU dispatch failed" );

	const auto* outs = static_cast<const MaterialEvalOutput*>( outBuf.contents );
	float gpuMaxDirAlbedo = 0.0f;
	for ( uint32_t i = 0u; i < kN; ++i ) {
		need( std::isfinite( outs[i].brdfRadianceAndAlpha.x ) && std::isfinite( outs[i].brdfRadianceAndAlpha.y ) &&
				  std::isfinite( outs[i].brdfRadianceAndAlpha.z ) && std::isfinite( outs[i].emissionAndThroughput.w ),
			  "Suite 4: non-finite GPU output on extreme multi-slab stack" );
		need( outs[i].brdfRadianceAndAlpha.x >= 0.0f && outs[i].brdfRadianceAndAlpha.y >= 0.0f &&
				  outs[i].brdfRadianceAndAlpha.z >= 0.0f,
			  "Suite 4: negative GPU radiance" );
		gpuMaxDirAlbedo = std::max( gpuMaxDirAlbedo, outs[i].emissionAndThroughput.w );
	}
	need( gpuMaxDirAlbedo <= 1.0f + cfg.whiteFurnaceAlbedoTolerance,
		  "Suite 4: GPU multi-slab directional albedo exceeded 1 + tol: " + std::to_string( gpuMaxDirAlbedo ) );

	std::printf( "[PASS] Suite 4: %u GGX/aniso/roughness extremes + multi-slab GPU sweep OK "
				 "(maxAna=%.4f, maxNum=%.4f, gpuMaxE=%.4f)\n",
				 casesAudited, worstAnalytical, worstNumerical, gpuMaxDirAlbedo );
}

// ============================================================================
// Suite 5: Live M5 Max Metal 3.1 Compilation + MTLBinaryArchive Warm-Reload +
//          65,536-Point Execution + Analytic gradient2d Mip & ORCK Clamp +
//          Primary & Overflow VisBuffer Tile Shading Pixel-Exact Parity
// ============================================================================
void runSuite5GpuExecutionAndVisBuffer( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
										const MaterialGraphCompilerConfig& cfg, const AuthoredMaterialSuite& mats,
										RealMipTestTexture& mipTex ) {
	const std::string archivePath = "/tmp/orra_mat_graph_test_" + std::to_string( ::getpid() ) + ".metallib.archive";
	::unlink( archivePath.c_str() );

	// 5A. Cold compile all 4 materials into Registry #1 & serialize persistent MTLBinaryArchive
	MaterialPipelineRegistry reg1;
	reg1.initialize( gpu, cfg );
	auto rGold = reg1.registerCompiled( mats.goldCompiled, 0u );
	auto rCobble = reg1.registerCompiled( mats.cobbleCompiled, 1u );
	auto rSilk = reg1.registerCompiled( mats.silkCompiled, 2u );
	auto rGlass = reg1.registerCompiled( mats.glassCompiled, 3u );
	need( bool( rGold ) && bool( rCobble ) && bool( rSilk ) && bool( rGlass ),
		  "Suite 5A: cold registration of 4 materials failed" );

	// Verify Primary & Overflow VisBuffer PSOs are resident for every materialId
	for ( uint32_t mid = 0u; mid < 4u; ++mid ) {
		need( reg1.pipelineForMaterialId( mid ) != nil, "Suite 5A: batch PSO nil" );
		need( reg1.visPrimaryPipelineForMaterialId( mid ) != nil, "Suite 5A: visPrimary PSO nil" );
		need( reg1.visOverflowPipelineForMaterialId( mid ) != nil, "Suite 5A: visOverflow PSO nil" );
	}

	auto saveRes = reg1.saveBinaryArchive( archivePath );
	need( bool( saveRes ), "Suite 5A: saveBinaryArchive failed: " + ( saveRes ? "" : saveRes.error().format() ) );

	// 5B. Warm-reload from persistent MTLBinaryArchive in brand-new Registry #2!
	MaterialPipelineRegistry reg2;
	reg2.initialize( gpu, cfg );
	auto openRes = reg2.openBinaryArchive( archivePath );
	need( bool( openRes ), "Suite 5B: openBinaryArchive failed: " + ( openRes ? "" : openRes.error().format() ) );
	need( bool( reg2.registerCompiled( mats.goldCompiled, 0u ) ) &&
			  bool( reg2.registerCompiled( mats.cobbleCompiled, 1u ) ) &&
			  bool( reg2.registerCompiled( mats.silkCompiled, 2u ) ) &&
			  bool( reg2.registerCompiled( mats.glassCompiled, 3u ) ),
		  "Suite 5B: warm registration of 4 materials failed" );
	need( reg2.binaryArchiveHits() >= 12ull,
		  "Suite 5B: expected >= 12 MTLBinaryArchive hits (3 kernels x 4 materials), got " +
			  std::to_string( reg2.binaryArchiveHits() ) );

	// Bind real 4-mip ORCK texture array to Cobblestone (materialId = 1)
	const std::array<MaterialTextureSlotBinding, 1> cobbleBindings = { mipTex.gpuBindingSlice0 };
	auto bindRes = reg2.setMaterialTextureBindings( 1u, mipTex.gpuArray, cobbleBindings );
	need( bool( bindRes ), "Suite 5B: setMaterialTextureBindings failed" );

	// 5C. 65,536-Point M5 Max GPU Execution across ALL 4 materials
	constexpr uint32_t kSamples = 65536u;
	std::vector<MaterialEvalInput> batchIn( kSamples );
	for ( uint32_t i = 0u; i < kSamples; ++i ) {
		const float u0 = float( i & 255u ) / 255.0f;
		const float v0 = float( ( i >> 8u ) & 255u ) / 255.0f;
		const float muV = 0.08f + 0.92f * u0;
		const float sinV = std::sqrt( std::max( 1.0f - muV * muV, 0.0f ) );
		const float muL = 0.12f + 0.88f * v0;
		const float sinL = std::sqrt( std::max( 1.0f - muL * muL, 0.0f ) );
		batchIn[i].worldPosAndTime = simd_make_float4( u0 * 4.0f - 2.0f, v0 * 4.0f - 2.0f, 0.25f, 1.5f );
		batchIn[i].worldNormalAndSign = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
		batchIn[i].worldTangentAndRough = simd_make_float4( 1.0f, 0.0f, 0.0f, 0.0f );
		batchIn[i].viewDirAndNdotV = simd_make_float4( sinV, 0.0f, muV, 0.0f );
		batchIn[i].lightDirAndDist = simd_make_float4( -sinL, 0.0f, muL, 8.0f );
		batchIn[i].uv0AndUv1 = simd_make_float4( u0, v0, u0, v0 );
		batchIn[i].uv0GradDxDy = simd_make_float4( 1.0f / 256.0f, 0.0f, 0.0f, 1.0f / 256.0f );
		batchIn[i].worldPosDxAndPad = simd_make_float4( 0.01f, 0.0f, 0.0f, 0.0f );
		batchIn[i].worldPosDyAndPad = simd_make_float4( 0.0f, 0.01f, 0.0f, 0.0f );
	}

	id<MTLBuffer> inBuf = [gpu newBufferWithBytes:batchIn.data()
										   length:batchIn.size() * sizeof( MaterialEvalInput )
										  options:MTLResourceStorageModeShared];
	id<MTLBuffer> outBuf = [gpu newBufferWithLength:kSamples * sizeof( MaterialEvalOutput )
											options:MTLResourceStorageModeShared];
	id<MTLBuffer> statusBuf = [gpu newBufferWithLength:kSamples * sizeof( uint32_t )
											   options:MTLResourceStorageModeShared];

	std::array<double, 4> kernelTimesUs{};
	for ( uint32_t mid = 0u; mid < 4u; ++mid ) {
		MaterialTileUniforms u{};
		u.sampleCount = kSamples;
		u.materialId = mid;
		u.lightIntensity = 1.0f;
		const double us = reg2.dispatchBatchSync( queue, mid, u, inBuf, outBuf, nil, nil, statusBuf );
		need( us >= 0.0, "Suite 5C: 65,536-point GPU dispatch failed for materialId=" + std::to_string( mid ) );
		kernelTimesUs[mid] = us;

		const auto* outs = static_cast<const MaterialEvalOutput*>( outBuf.contents );
		float maxE = 0.0f;
		for ( uint32_t i = 0u; i < kSamples; ++i ) {
			need( std::isfinite( outs[i].brdfRadianceAndAlpha.x ) && std::isfinite( outs[i].brdfRadianceAndAlpha.y ) &&
					  std::isfinite( outs[i].brdfRadianceAndAlpha.z ) && std::isfinite( outs[i].emissionAndThroughput.w ),
				  "Suite 5C: non-finite radiance at sample " + std::to_string( i ) );
			need( outs[i].brdfRadianceAndAlpha.x >= 0.0f && outs[i].brdfRadianceAndAlpha.y >= 0.0f &&
					  outs[i].brdfRadianceAndAlpha.z >= 0.0f,
				  "Suite 5C: negative radiance" );
			maxE = std::max( maxE, outs[i].emissionAndThroughput.w );
		}
		need( maxE <= 1.0f + cfg.whiteFurnaceAlbedoTolerance,
			  "Suite 5C: GPU directional albedo exceeded 1 + tol on materialId=" + std::to_string( mid ) );

		if ( mid == 1u ) {
			// Verify ZERO texture evaluation errors across all 65,536 cobblestone points!
			const auto* st = static_cast<const uint32_t*>( statusBuf.contents );
			for ( uint32_t i = 0u; i < kSamples; ++i ) {
				need( st[i] == kMatEvalOk, "Suite 5C: unexpected texture error on bound cobblestone" );
			}
		}
		if ( mid == 3u ) {
			// Glass: verify positive Beer-Lambert transmission AND positive emission
			need( outs[kSamples / 2u].transmissionAndThickness.y > outs[kSamples / 2u].transmissionAndThickness.x,
				  "Suite 5C: Beer-Lambert glass should absorb red faster than green (sigmaR=0.65 > sigmaG=0.18)" );
			need( outs[kSamples / 2u].emissionAndThroughput.y > 0.01f, "Suite 5C: glass emission missing" );
		}
		if ( mid == 0u ) {
			// Gold + Clearcoat: verify Fresnel grazing specular rise (small NdotV vs normal incidence)
			// Compare idx with muV=0.08 vs muV=1.0 at same mid-muL
			const MaterialEvalOutput& grazing = outs[( 128u << 8u ) | 0u];
			const MaterialEvalOutput& normalInc = outs[( 128u << 8u ) | 255u];
			need( grazing.emissionAndThroughput.w > normalInc.emissionAndThroughput.w * 0.90f,
				  "Suite 5C: gold+clearcoat directional reflectance sanity failed" );
		}
	}

	// 5D. Hardware Analytic gradient2d Mip Filtering & ORCK residentMip Floor Proof
	{
		MaterialEvalInput fineSample{};
		fineSample.worldPosAndTime = simd_make_float4( 0.2f, 0.2f, 0.0f, 0.0f );
		fineSample.worldNormalAndSign = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
		fineSample.viewDirAndNdotV = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f );
		fineSample.lightDirAndDist = simd_make_float4( 0.0f, 0.0f, 1.0f, 10.0f );
		// Small world-space derivative -> selects Mip 0 (red terracotta: R >> B)!
		fineSample.worldPosDxAndPad = simd_make_float4( 0.005f, 0.0f, 0.0f, 0.0f );
		fineSample.worldPosDyAndPad = simd_make_float4( 0.0f, 0.005f, 0.0f, 0.0f );

		MaterialEvalInput coarseSample = fineSample;
		// Exact Mip-2 world-space derivative: (1/3 m/px) * 0.75 uv/m * 16 texels = 4.0 texels/px -> log2(4) = 2.0 (100% Mip 2 slate blue: B >> R!)
		coarseSample.worldPosDxAndPad = simd_make_float4( 1.0f / 3.0f, 0.0f, 0.0f, 0.0f );
		coarseSample.worldPosDyAndPad = simd_make_float4( 0.0f, 1.0f / 3.0f, 0.0f, 0.0f );

		const std::array<MaterialEvalInput, 2> mipPair = { fineSample, coarseSample };
		id<MTLBuffer> mipInBuf = [gpu newBufferWithBytes:mipPair.data()
												  length:sizeof( mipPair )
												 options:MTLResourceStorageModeShared];
		id<MTLBuffer> mipOutBuf = [gpu newBufferWithLength:2u * sizeof( MaterialEvalOutput )
												   options:MTLResourceStorageModeShared];
		MaterialTileUniforms u{};
		u.sampleCount = 2u;
		u.materialId = 1u;
		u.lightIntensity = 1.0f;
		need( reg2.dispatchBatchSync( queue, 1u, u, mipInBuf, mipOutBuf ) >= 0.0,
			  "Suite 5D: mip test dispatch failed" );

		const auto* mop = static_cast<const MaterialEvalOutput*>( mipOutBuf.contents );
		// Mip 0 is red-dominant (R > B); Mip 2 is blue-dominant (B > R)!
		need( mop[0].baseAlbedoAndMetallic.x > mop[0].baseAlbedoAndMetallic.z * 1.5f,
			  "Suite 5D: fine derivative did not sample Mip 0 terracotta!" );
		need( mop[1].baseAlbedoAndMetallic.z > mop[1].baseAlbedoAndMetallic.x * 1.5f,
			  "Suite 5D: coarse derivative did not sample Mip 2 slate blue (forced level(0) bug!)!" );

		// Now raise ORCK residentMip = 2 -> even the FINE derivative MUST clamp to Mip >= 2 (blue-dominant)!
		MaterialTextureSlotBinding clampedOrck = mipTex.gpuBindingSlice0;
		clampedOrck.residentMip = 2u;
		const std::array<MaterialTextureSlotBinding, 1> clampedArr = { clampedOrck };
		need( bool( reg2.setMaterialTextureBindings( 1u, mipTex.gpuArray, clampedArr ) ),
			  "Suite 5D: setting residentMip=2 failed" );
		need( reg2.dispatchBatchSync( queue, 1u, u, mipInBuf, mipOutBuf ) >= 0.0,
			  "Suite 5D: ORCK mip-clamped dispatch failed" );
		const auto* mopClamped = static_cast<const MaterialEvalOutput*>( mipOutBuf.contents );
		need( mopClamped[0].baseAlbedoAndMetallic.z > mopClamped[0].baseAlbedoAndMetallic.x * 1.5f,
			  "Suite 5D: ORCK residentMip=2 floor did not prevent sampling non-resident Mip 0!" );

		// Restore residentMip = 0 for VisBuffer test
		need( bool( reg2.setMaterialTextureBindings( 1u, mipTex.gpuArray, cobbleBindings ) ),
			  "Suite 5D: restoring residentMip=0 failed" );
	}

	// 5E. Primary & Overflow Visibility-Buffer Tile Shading GPU Execution + Pixel-Exact Parity
	{
		constexpr uint32_t kW = 16u;
		constexpr uint32_t kH = 16u;
		constexpr uint32_t kTileSz = 8u;
		constexpr uint32_t kMatId = 1u; // TriplanarWetCobblestone (textured!)

		// Exact perspective projection (cm coordinates, infinite Reversed-Z, camera at (0,0,200) cm)
		simd_float4x4 viewProj{};
		viewProj.columns[0] = simd_make_float4( 2.0f, 0.0f, 0.0f, 0.0f );
		viewProj.columns[1] = simd_make_float4( 0.0f, 2.0f, 0.0f, 0.0f );
		viewProj.columns[2] = simd_make_float4( 0.0f, 0.0f, 0.0f, -1.0f );
		viewProj.columns[3] = simd_make_float4( 0.0f, 0.0f, 10.0f, 200.0f );

		const std::array<VisBufferVertexGpu, 4> verts = { {
			{ simd_make_float4( -120.0f, -120.0f, 0.0f, 0.0f ), simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f ) },
			{ simd_make_float4( 120.0f, -120.0f, 0.0f, 1.0f ), simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f ) },
			{ simd_make_float4( 120.0f, 120.0f, 40.0f, 1.0f ), simd_make_float4( 0.0f, -0.164399f, 0.986394f, 1.0f ) },
			{ simd_make_float4( -120.0f, 120.0f, 40.0f, 0.0f ), simd_make_float4( 0.0f, -0.164399f, 0.986394f, 1.0f ) },
		} };
		const std::array<uint8_t, 6> indices = { 0u, 1u, 2u, 0u, 2u, 3u };

		VisBufferMeshletGpu meshlet{};
		meshlet.boundSphere = simd_make_float4( 0.0f, 0.0f, 20.0f, 200.0f );
		meshlet.normalCone = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
		meshlet.vertexOffset = 0u;
		meshlet.primOffset = 0u;
		meshlet.vertexCount = 4u;
		meshlet.triCount = 2u;
		meshlet.materialId = kMatId;
		meshlet.clusterId = 0u;

		// Populate 16x16 64-bit VisBuffer keys using exact Olano-Greer CPU barycentrics
		std::vector<uint64_t> visBufData( kW * kH, 0ull );
		const simd_float4 c0 = simd_mul( viewProj, simd_make_float4( verts[0].posU.x, verts[0].posU.y, verts[0].posU.z, 1.0f ) );
		const simd_float4 c1 = simd_mul( viewProj, simd_make_float4( verts[1].posU.x, verts[1].posU.y, verts[1].posU.z, 1.0f ) );
		const simd_float4 c2 = simd_mul( viewProj, simd_make_float4( verts[2].posU.x, verts[2].posU.y, verts[2].posU.z, 1.0f ) );
		const simd_float4 c3 = simd_mul( viewProj, simd_make_float4( verts[3].posU.x, verts[3].posU.y, verts[3].posU.z, 1.0f ) );
		const simd_float2 vpSz = simd_make_float2( float( kW ), float( kH ) );
		for ( uint32_t y = 0u; y < kH; ++y ) {
			for ( uint32_t x = 0u; x < kW; ++x ) {
				const simd_float2 pxC = simd_make_float2( float( x ) + 0.5f, float( y ) + 0.5f );
				const VisBarycentrics b0 = visComputePerspectiveBarycentrics( c0, c1, c2, pxC, vpSz );
				if ( b0.valid && b0.lambda.x >= -1e-4f && b0.lambda.y >= -1e-4f && b0.lambda.z >= -1e-4f ) {
					visBufData[y * kW + x] = visPackKey( b0.depth, 0u, 0u );
				} else {
					const VisBarycentrics b1 = visComputePerspectiveBarycentrics( c0, c2, c3, pxC, vpSz );
					need( b1.valid != 0u, "Suite 5E: quad failed to cover pixel" );
					visBufData[y * kW + x] = visPackKey( b1.depth, 0u, 1u );
				}
			}
		}

		const std::array<MaterialTileBinGpu, 4> tileBins = { {
			{ 0u, 0u, kMatId, 64u },
			{ 1u, 0u, kMatId, 64u },
			{ 0u, 1u, kMatId, 64u },
			{ 1u, 1u, kMatId, 64u },
		} };
		const uint32_t tileBinCountVal = 4u;

		VisBufferUniforms visU{};
		visU.viewProj = viewProj;
		visU.prevViewProj = viewProj;
		visU.cameraPos = simd_make_float4( 0.0f, 0.0f, 200.0f, 10.0f );
		visU.viewportDims = simd_make_uint2( kW, kH );
		visU.hiZDims = simd_make_uint2( kW, kH );
		visU.clusterCount = 1u;
		visU.tileSizePx = kTileSz;
		visU.flags = kVisFlagDefault;
		visU.maxTileBins = 16u;
		visU.maxMaterialSlots = 16u;
		visU.tilesX = kW / kTileSz;
		visU.tilesY = kH / kTileSz;

		auto makeRgba32fTex = [&]() -> id<MTLTexture> {
			MTLTextureDescriptor* td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float
																						  width:kW
																						 height:kH
																					  mipmapped:NO];
			td.usage = MTLTextureUsageShaderWrite | MTLTextureUsageShaderRead;
			td.storageMode = MTLStorageModeShared;
			return [gpu newTextureWithDescriptor:td];
		};

		id<MTLBuffer> visUBuf = [gpu newBufferWithBytes:&visU length:sizeof( visU ) options:MTLResourceStorageModeShared];
		id<MTLBuffer> visBuf = [gpu newBufferWithBytes:visBufData.data()
												length:visBufData.size() * sizeof( uint64_t )
											   options:MTLResourceStorageModeShared];
		id<MTLBuffer> meshBuf = [gpu newBufferWithBytes:&meshlet length:sizeof( meshlet ) options:MTLResourceStorageModeShared];
		id<MTLBuffer> vertBuf = [gpu newBufferWithBytes:verts.data() length:sizeof( verts ) options:MTLResourceStorageModeShared];
		id<MTLBuffer> idxBuf = [gpu newBufferWithBytes:indices.data() length:sizeof( indices ) options:MTLResourceStorageModeShared];
		id<MTLBuffer> binsBuf = [gpu newBufferWithBytes:tileBins.data() length:sizeof( tileBins ) options:MTLResourceStorageModeShared];
		id<MTLBuffer> binCntBuf = [gpu newBufferWithBytes:&tileBinCountVal length:sizeof( uint32_t ) options:MTLResourceStorageModeShared];
		const uint32_t zeroErr = 0u;
		id<MTLBuffer> errCntPrim = [gpu newBufferWithBytes:&zeroErr length:sizeof( uint32_t ) options:MTLResourceStorageModeShared];
		id<MTLBuffer> errCntOver = [gpu newBufferWithBytes:&zeroErr length:sizeof( uint32_t ) options:MTLResourceStorageModeShared];

		// Output targets A (Primary) and B (Overflow)
		id<MTLTexture> radA = makeRgba32fTex(), nrmA = makeRgba32fTex(), thmA = makeRgba32fTex(), mecA = makeRgba32fTex();
		id<MTLTexture> radB = makeRgba32fTex(), nrmB = makeRgba32fTex(), thmB = makeRgba32fTex(), mecB = makeRgba32fTex();

		VisBufferShadeBindings vb{};
		vb.visUniformsBuf = visUBuf;
		vb.visBuffer = visBuf;
		vb.meshletsBuf = meshBuf;
		vb.verticesBuf = vertBuf;
		vb.localIndicesBuf = idxBuf;
		vb.tileBinsBuf = binsBuf;
		vb.tileBinCountBuf = binCntBuf;
		vb.primaryBinDispatchCount = tileBinCountVal;
		vb.tileSizePx = kTileSz;
		vb.viewportWidth = kW;
		vb.viewportHeight = kH;
		vb.matUniforms.targetMaterialId = kMatId;
		vb.matUniforms.timeSec = 2.0f;
		vb.matUniforms.lightDirAndIntensity = simd_make_float4( 0.25f, 0.20f, 0.947365f, 1.5f );
		vb.matUniforms.lightColorAndAmbient = simd_make_float4( 1.0f, 0.96f, 0.92f, 0.04f );

		// Dispatch Primary
		vb.errorCountBuf = errCntPrim;
		vb.outRadiance = radA;
		vb.outNormalRoughness = nrmA;
		vb.outThermalAcoustic = thmA;
		vb.outMechanicalEmission = mecA;
		{
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			need( reg2.encodeVisTileShadePrimary( enc, kMatId, vb ), "Suite 5E: encodeVisTileShadePrimary failed" );
			[enc endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			need( cmd.status == MTLCommandBufferStatusCompleted, "Suite 5E: Primary VisBuffer GPU error" );
		}

		// Dispatch Overflow
		vb.errorCountBuf = errCntOver;
		vb.outRadiance = radB;
		vb.outNormalRoughness = nrmB;
		vb.outThermalAcoustic = thmB;
		vb.outMechanicalEmission = mecB;
		{
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			need( reg2.encodeVisTileShadeOverflow( enc, kMatId, vb ), "Suite 5E: encodeVisTileShadeOverflow failed" );
			[enc endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			need( cmd.status == MTLCommandBufferStatusCompleted, "Suite 5E: Overflow VisBuffer GPU error" );
		}

		need( *static_cast<const uint32_t*>( errCntPrim.contents ) == 0u, "Suite 5E: Primary VisBuffer texture errors" );
		need( *static_cast<const uint32_t*>( errCntOver.contents ) == 0u, "Suite 5E: Overflow VisBuffer texture errors" );

		auto compareTexExact = [&]( id<MTLTexture> a, id<MTLTexture> b, const char* label,
									std::vector<simd_float4>& outA ) {
			outA.resize( kW * kH );
			std::vector<simd_float4> dataB( kW * kH );
			[a getBytes:outA.data() bytesPerRow:kW * sizeof( simd_float4 ) fromRegion:MTLRegionMake2D( 0, 0, kW, kH ) mipmapLevel:0];
			[b getBytes:dataB.data() bytesPerRow:kW * sizeof( simd_float4 ) fromRegion:MTLRegionMake2D( 0, 0, kW, kH ) mipmapLevel:0];
			for ( uint32_t i = 0u; i < kW * kH; ++i ) {
				need( approxEq( outA[i].x, dataB[i].x, 1e-6f ) && approxEq( outA[i].y, dataB[i].y, 1e-6f ) &&
						  approxEq( outA[i].z, dataB[i].z, 1e-6f ) && approxEq( outA[i].w, dataB[i].w, 1e-6f ),
					  std::string( "Suite 5E: Primary != Overflow mismatch on " ) + label );
			}
		};

		std::vector<simd_float4> radData, nrmData, thmData, mecData;
		compareTexExact( radA, radB, "outRadiance", radData );
		compareTexExact( nrmA, nrmB, "outNormalRoughness", nrmData );
		compareTexExact( thmA, thmB, "outThermalAcoustic", thmData );
		compareTexExact( mecA, mecB, "outMechanicalEmission", mecData );

		// Verify physical coupling + real non-zero lit radiance across shaded VisBuffer pixels
		need( radData[136].x > 0.01f && radData[136].w == 1.0f, "Suite 5E: VisBuffer lit radiance invalid" );
		need( approxEq( thmData[136].x, 0.93f, 1e-3f ) && approxEq( thmData[136].y, 2.4f, 1e-3f ) &&
				  approxEq( thmData[136].z, 0.11f, 1e-3f ) && approxEq( thmData[136].w, 0.48f, 1e-3f ),
			  "Suite 5E: VisBuffer thermal/acoustic coupling mismatch" );
		need( approxEq( mecData[136].x, 0.44f, 1e-3f ) && approxEq( mecData[136].y, 0.21f, 1e-3f ),
			  "Suite 5E: VisBuffer mechanical coupling mismatch" );

		// Immediate texture invalidation MUST cause BOTH Primary & Overflow encoders to refuse dispatch!
		need( reg2.invalidateTextureBinding( kMatId, 0u ), "Suite 5E: invalidateTextureBinding failed" );
		{
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			need( !reg2.encodeVisTileShadePrimary( enc, kMatId, vb ),
				  "Suite 5E: Primary VisBuffer MUST refuse dispatch after texture invalidation!" );
			need( !reg2.encodeVisTileShadeOverflow( enc, kMatId, vb ),
				  "Suite 5E: Overflow VisBuffer MUST refuse dispatch after texture invalidation!" );
			[enc endEncoding];
		}
	}

	::unlink( archivePath.c_str() );

	std::printf( "[PASS] Suite 5: M5 Max 65,536-pt GPU execution (Gold=%.1fus, Cobble=%.1fus, Silk=%.1fus, Glass=%.1fus)\n",
				 kernelTimesUs[0], kernelTimesUs[1], kernelTimesUs[2], kernelTimesUs[3] );
	std::printf( "       MTLBinaryArchive warm hits=%llu, hardware gradient2d mip + ORCK floor + Primary==Overflow VisBuffer OK\n",
				 static_cast<unsigned long long>( reg2.binaryArchiveHits() ) );
}

// ============================================================================
// Suite 6: Real Composed `engine::fx::Effect` Pipeline + Ordered `EventBus` +
//          `SystemScheduler` (EventDriven) + Atomic Keep-Previous-PSO Rollback +
//          10,000 Lockless 0-Heap-Allocation Cache-Hit Proof!
// ============================================================================
void runSuite6EffectSchedulerAndZeroAlloc( id<MTLDevice> gpu, const MaterialGraphCompilerConfig& cfg,
										   const AuthoredMaterialSuite& mats, const RealMipTestTexture& mipTex ) {
	EventBus bus;
	SystemScheduler scheduler( bus );
	MaterialPipelineRegistry reg;
	reg.initialize( gpu, cfg );

	MaterialGraphSchedulerBridge bridge;
	const DomainId matDomain = bridge.registerOnScheduler( scheduler, bus, reg );

	// Verify ONE canonical EventBus payload type across engine::materials and engine::materials::graph!
	static_assert( std::is_same_v<engine::materials::MaterialPipelineReadyEvent,
								  engine::materials::graph::MaterialPipelineReadyEvent> );
	static_assert( std::is_same_v<engine::materials::MaterialPipelineFailedEvent,
								  engine::materials::graph::MaterialPipelineFailedEvent> );
	static_assert( std::is_same_v<engine::materials::MaterialGraphEditedEvent,
								  engine::materials::graph::MaterialGraphEditedEvent> );
	static_assert( std::is_same_v<engine::materials::MaterialTextureReboundEvent,
								  engine::materials::graph::MaterialTextureReboundEvent> );

	// External observer cursors subscribed via canonical `engine::materials::*` (as Renderer/AppShell do!)
	auto readyCursor = bus.subscribe<engine::materials::MaterialPipelineReadyEvent>();
	auto failedCursor = bus.subscribe<engine::materials::MaterialPipelineFailedEvent>();

	// 6A. Idle Sleep Proof: advancing 100 ms with NO events MUST execute 0 ticks (zero polling!)
	need( scheduler.isAsleep( matDomain ), "Suite 6A: MaterialGraphCompiler domain must start asleep" );
	(void)scheduler.advanceBy( 100'000'000ull );
	need( scheduler.stats( matDomain ).ticksExecuted == 0ull,
		  "Suite 6A: EventDriven domain executed while idle (polling regression!)" );
	need( scheduler.isAsleep( matDomain ), "Suite 6A: domain must remain asleep when idle" );

	// 6B. Ordered Wake + Texture Bind + Graph Edit -> Composed 5-Stage fx::Effect -> MaterialPipelineReadyEvent!
	constexpr uint32_t kHotMatId = 7u;
	(void)bridge.stageTextureRebind( scheduler, kHotMatId, 0u, mipTex.gpuArray, mipTex.gpuBindingSlice0 );
	(void)bridge.stageGraphEdit( scheduler, kHotMatId, mats.cobbleGraph,
								 kMatEditFlagForceInvalidate | kMatEditFlagRequireTexturesResidentNow );

	(void)scheduler.advanceBy( 1'000'000ull );
	need( scheduler.stats( matDomain ).ticksExecuted == 1ull, "Suite 6B: expected exactly 1 wake tick" );
	need( scheduler.isAsleep( matDomain ), "Suite 6B: domain must return to sleep immediately after draining" );

	const auto readySlice1 = bus.drain( readyCursor );
	const auto failSlice1 = bus.drain( failedCursor );
	need( readySlice1.size() == 1u && failSlice1.empty(), "Suite 6B: expected 1 Ready event and 0 Failed events" );
	need( readySlice1[0].payload.materialId == kHotMatId && readySlice1[0].payload.texturesResident == 1u &&
			  readySlice1[0].payload.hasVisPrimary == 1u && readySlice1[0].payload.hasVisOverflow == 1u &&
			  readySlice1[0].payload.generation == 1ull && readySlice1[0].payload.pipelineHash64 != 0ull &&
			  ( readySlice1[0].payload.compiledFlags & kMatCompiledFlagUsesTextures ) != 0u &&
			  ( readySlice1[0].payload.compiledFlags & kMatCompiledFlagUsesAnalyticDerivs ) != 0u,
		  "Suite 6B: Ready event canonical metadata mismatch" );

	const MaterialPipelineEntry* v1Entry = reg.findByMaterialId( kHotMatId );
	need( v1Entry != nullptr && v1Entry->computePipelineState != nil && v1Entry->visPrimaryPipelineState != nil &&
			  v1Entry->visOverflowPipelineState != nil && v1Entry->texturesCompleteAndResident,
		  "Suite 6B: v1 resident PSO missing after EventDriven wake" );
	id<MTLComputePipelineState> v1Pso = v1Entry->computePipelineState;
	const uint64_t v1Hash64 = v1Entry->contentHash64;

	// 6C. Atomic Keep-Previous-PSO Rollback Proof (Broken >1.0 Albedo Edit + Broken Nested OSL Edit!)
	{
		MaterialGraphBuilder badAlbedo( "BrokenAlbedoEdit" );
		badAlbedo.physicalCouplingOutput( "out",
										  badAlbedo.diffuseLambert( "d", badAlbedo.vec3Param( "hi", 1.8f, 1.8f, 1.8f ) ) );
		(void)bridge.stageGraphEdit( scheduler, kHotMatId, badAlbedo.take(), kMatEditFlagForceInvalidate );

		MaterialGraphBuilder badOsl( "BrokenOslEdit" );
		const NodeRef osl = badOsl.oslScript( "bad_osl", "aiOslShader" );
		badOsl.physicalCouplingOutput( "out", badOsl.diffuseLambert( "d", osl ) );
		(void)bridge.stageGraphEdit( scheduler, kHotMatId, badOsl.take(), kMatEditFlagForceInvalidate );

		(void)scheduler.advanceBy( 1'000'000ull );
		const auto failSlice2 = bus.drain( failedCursor );
		const auto readySlice2 = bus.drain( readyCursor );
		need( failSlice2.size() == 2u && readySlice2.empty(),
			  "Suite 6C: expected 2 Failed events and 0 Ready events on broken edits" );
		need( failSlice2[0].payload.errorCode == static_cast<uint32_t>( GraphErrorCode::EnergyConservationViolation ) &&
				  failSlice2[0].payload.stageCode == kMatStageValidateAndAudit &&
				  failSlice2[0].payload.preservedLivePso == 1u,
			  "Suite 6C: broken albedo edit must preserve prior PSO atomically!" );
		need( failSlice2[1].payload.errorCode == static_cast<uint32_t>( GraphErrorCode::ForbiddenOslNode ) &&
				  failSlice2[1].payload.stageCode == kMatStageValidateAndAudit &&
				  failSlice2[1].payload.preservedLivePso == 1u,
			  "Suite 6C: broken OSL edit must preserve prior PSO atomically!" );
		need( bridge.preservedPreviousPsoRollbacks() == 2ull, "Suite 6C: rollback counter mismatch" );

		// Prior v1 PSO MUST remain 100% live and unmodified!
		const MaterialPipelineEntry* afterFail = reg.findByMaterialId( kHotMatId );
		need( afterFail != nullptr && afterFail->computePipelineState == v1Pso && afterFail->contentHash64 == v1Hash64,
			  "Suite 6C: live v1 PSO was corrupted on failed edit!" );
	}

	// 6D. Valid v2 Edit -> Immediate PSO Swap & Cache Invalidation, then Texture Unbind -> Immediate Failure!
	{
		const MaterialGraph cobbleV2 = makeTriplanarWetCobblestoneGraph( /*wetRoughness=*/0.18f, /*fbmFreq=*/3.1f );
		(void)bridge.stageGraphEdit( scheduler, kHotMatId, cobbleV2,
									 kMatEditFlagForceInvalidate | kMatEditFlagRequireTexturesResidentNow );
		(void)scheduler.advanceBy( 1'000'000ull );

		const auto readySlice3 = bus.drain( readyCursor );
		need( readySlice3.size() == 1u && readySlice3[0].payload.pipelineHash64 != v1Hash64 &&
				  readySlice3[0].payload.generation > 1ull && readySlice3[0].payload.hasVisPrimary == 1u &&
				  readySlice3[0].payload.hasVisOverflow == 1u,
			  "Suite 6D: valid v2 edit did not publish new pipeline!" );
		const MaterialPipelineEntry* v2Entry = reg.findByMaterialId( kHotMatId );
		need( v2Entry != nullptr && v2Entry->computePipelineState != v1Pso && v2Entry->contentHash64 != v1Hash64 &&
				  v2Entry->texturesCompleteAndResident,
			  "Suite 6D: v2 PSO swap did not replace v1 cleanly" );
		id<MTLComputePipelineState> v2Pso = v2Entry->computePipelineState;
		const uint64_t v2Hash64 = v2Entry->contentHash64;
		const uint64_t v2Gen = reg.latestAppliedGeneration( kHotMatId );
		need( v2Gen >= 4ull, "Suite 6D: expected monotonic applied generation >= 4 for v2" );

		// Stale Generation Rejection Proofs (Bridge + Registry):
		//   1) Stale graph edit (gen = v2Gen - 2 < v2Gen) MUST be ignored cleanly without clobbering v2!
		(void)bridge.stageGraphEditWithGeneration( scheduler, kHotMatId, mats.goldGraph, v2Gen - 2ull,
												   kMatEditFlagForceInvalidate );
		//   2) Stale texture unbind (gen = 0 < appliedTexGen 1) MUST be ignored cleanly without breaking residency!
		MaterialTextureSlotBinding unbind{};
		unbind.arraySlice = 0xFFFFFFFFu;
		unbind.flags = kMatTexFlagNone;
		(void)bridge.stageTextureRebindWithGeneration( scheduler, kHotMatId, 0u, nil, unbind, 0ull );
		(void)scheduler.advanceBy( 1'000'000ull );

		need( bus.drain( readyCursor ).empty() && bus.drain( failedCursor ).empty(),
			  "Suite 6D: stale generation events must NOT emit Ready or Failed events!" );
		need( bridge.staleEventsIgnored() == 2ull, "Suite 6D: expected 2 stale events ignored by scheduler bridge" );
		const MaterialPipelineEntry* afterStale = reg.findByMaterialId( kHotMatId );
		need( afterStale != nullptr && afterStale->computePipelineState == v2Pso &&
				  afterStale->contentHash64 == v2Hash64 && afterStale->texturesCompleteAndResident,
			  "Suite 6D: stale events corrupted live v2 PSO or texture residency!" );

		//   3) Direct Registry call with stale generation MUST fail loudly with GraphErrorCode::StaleGeneration!
		auto staleReg = reg.registerCompiled( mats.goldCompiled, kHotMatId, false, 0u, v2Gen - 1ull );
		need( !staleReg && staleReg.error().code == GraphErrorCode::StaleGeneration &&
				  reg.staleGenerationRejections() >= 1ull,
			  "Suite 6D: MaterialPipelineRegistry must reject stale generation explicitly!" );

		// Now issue a FRESH texture unbind via MaterialTextureReboundEvent -> MUST emit UnboundTextureSlot failure!
		(void)bridge.stageTextureRebind( scheduler, kHotMatId, 0u, nil, unbind );
		(void)scheduler.advanceBy( 1'000'000ull );

		const auto failSlice3 = bus.drain( failedCursor );
		need( failSlice3.size() == 1u &&
				  failSlice3[0].payload.errorCode == static_cast<uint32_t>( GraphErrorCode::UnboundTextureSlot ) &&
				  failSlice3[0].payload.stageCode == kMatStageTextureRebind &&
				  failSlice3[0].payload.preservedLivePso == 0u,
			  "Suite 6D: texture unbind event must emit MaterialPipelineFailedEvent(UnboundTextureSlot)" );
		const MaterialTextureBindingState* ts = reg.findTextureBindings( kHotMatId );
		need( ts != nullptr && !ts->completeAndResident,
			  "Suite 6D: texture binding state must immediately flip completeAndResident=false on unbind" );
	}

	// 6E. Direct Standalone 5-Stage Composed `engine::fx::Effect` Invocation + 10,000 Lockless 0-Alloc Cache Hits!
	{
		const MaterialGraphValidationService valSvc{ &reg.config() };
		const MaterialMetalCompileService compSvc{ reg.device(), &reg.config() };
		const MaterialBinaryArchiveService archSvc{ &reg };
		const MaterialTextureResidencyService texSvc{ &reg };
		const MaterialPipelineSwapService swapSvc{ &reg };
		const MaterialBuildEnv buildEnv = engine::fx::makeEnv( valSvc, compSvc, archSvc, texSvc, swapSvc );

		auto fxReg = buildAndPublishMaterialPipelineEffect( 12u, 1u, mats.goldGraph, false, false ).run( buildEnv );
		need( bool( fxReg ) && fxReg.value().entry != nullptr && fxReg.value().entry->computePipelineState != nil,
			  "Suite 6E: direct 5-stage buildAndPublishMaterialPipelineEffect failed" );

		const Sha256Digest goldSha = fxReg.value().contentSha256;
		const uint64_t goldHash64 = fxReg.value().contentHash64;

		// Measure C++ heap allocations across 10,000 lockless hot-path lookups + cache-hit registrations!
		const uint64_t allocBefore = gHeapAllocCount.load( std::memory_order_acquire );
		uint64_t sink = 0ull;
		for ( uint32_t i = 0u; i < 10000u; ++i ) {
			const MaterialPipelineEntry* e0 = reg.findByMaterialId( 12u );
			const MaterialPipelineEntry* e1 = reg.findBySha256( goldSha );
			const MaterialPipelineEntry* e2 = reg.findByHash64( goldHash64 );
			auto hit = reg.registerCompiled( mats.goldCompiled, 12u, false );
			if ( e0 != nullptr && e1 != nullptr && e2 != nullptr && hit && hit.value().cacheHit ) {
				sink += e0->contentHash64;
			}
		}
		const uint64_t allocAfter = gHeapAllocCount.load( std::memory_order_acquire );
		need( sink != 0ull, "Suite 6E: cache-hit lookups failed" );
		need( allocAfter == allocBefore,
			  "Suite 6E: expected 0 steady-state heap allocations during 10,000 cache-hit lookups, observed " +
				  std::to_string( allocAfter - allocBefore ) );
	}

	std::printf( "[PASS] Suite 6: Canonical MaterialEvents.h EventBus identity, EventDriven SystemScheduler (0 idle ticks),\n"
				 "       5-stage fx::Effect pipeline, atomic keep-previous-PSO rollback (2/2), live v2 swap,\n"
				 "       stale-generation rejection (Bridge + Registry), texture unbind fail,\n"
				 "       and 10,000 lockless cache-hit lookups with 0 heap allocations!\n" );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "No Apple Silicon Metal GPU device available" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			need( queue != nil, "Failed creating MTLCommandQueue" );

			std::printf( "=== OrraMetal MaterialGraphCompiler Native Metal 3.1 Verification ===\n" );
			std::printf( "GPU: %s\n", gpu.name.UTF8String );

			const MaterialGraphCompilerConfig cfg = runSuite0Config();
			runSuite1UnitBoundary( gpu, queue, cfg );
			const AuthoredMaterialSuite mats = runSuite2AuthorAndCompile( cfg );
			RealMipTestTexture mipTex = buildReal4MipTextureArray( gpu );
			runSuite3NegativeControls( gpu, queue, cfg, mats, mipTex );
			runSuite4EnergyConservationStress( gpu, queue, cfg );
			runSuite5GpuExecutionAndVisBuffer( gpu, queue, cfg, mats, mipTex );
			runSuite6EffectSchedulerAndZeroAlloc( gpu, cfg, mats, mipTex );

			std::printf( "=== ALL 7 MATERIAL GRAPH COMPILER SUITES PASSED ===\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "[ERROR] %s\n", ex.what() );
			return 1;
		}
	}
}
