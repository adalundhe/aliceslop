#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Units.hpp"
#include "Engine/Materials/MaterialEvents.h"
#include "Engine/Render/FramePacer.hpp"
#include "Engine/Render/FrameSyncRing.h"
#include "Engine/Render/FrameSyncRing.hpp"
#include "Engine/Render/Graph/RenderGraph.hpp"
#include "Engine/Render/Scene/GpuScene.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"
#include <filesystem>
#include <fstream>
#include <iterator>
#endif

namespace engine::render {

inline constexpr uint32_t kEngineFrameMinDimension = 64u;
inline constexpr uint32_t kEngineFrameMaxDimension = 7680u;
inline constexpr uint32_t kEngineFrameMaxCustomPasses = 128u;
inline constexpr uint32_t kEngineFrameMaxFrontierHooksPerStage = 4u;
inline constexpr uint32_t kEngineFrameSummaryMagic = 0x055A1080u;

enum class EngineFrameRendererError : uint8_t {
	DeviceUnavailable = 0,
	InvalidConfig,
	NotInitialized,
	InvalidOutputTexture,
	InvalidAsyncBuffer,
	SyncInitFailed,
	ShaderInitFailed,
	FrameBeginFailed,
	GraphCompileFailed,
	GraphExecuteFailed,
	CommandBufferUnavailable,
	AsyncSyncFailed,
	FrameEndFailed,
	SyncDrainFailed,
	CustomPassLimitExceeded,
	InvalidStage,
	FrontierHookLimitExceeded,
	MissingStageAttachmentWrite,
	MissingGeometryProducer,
	MissingShadowProducer,
	MissingMaterialBinding,
	HardwareRayTracingUnsupported,
};

[[nodiscard]] constexpr std::string_view engineFrameRendererErrorName( EngineFrameRendererError err ) noexcept {
	switch ( err ) {
		case EngineFrameRendererError::DeviceUnavailable:
			return "DeviceUnavailable";
		case EngineFrameRendererError::InvalidConfig:
			return "InvalidConfig";
		case EngineFrameRendererError::NotInitialized:
			return "NotInitialized";
		case EngineFrameRendererError::InvalidOutputTexture:
			return "InvalidOutputTexture";
		case EngineFrameRendererError::InvalidAsyncBuffer:
			return "InvalidAsyncBuffer";
		case EngineFrameRendererError::SyncInitFailed:
			return "SyncInitFailed";
		case EngineFrameRendererError::ShaderInitFailed:
			return "ShaderInitFailed";
		case EngineFrameRendererError::FrameBeginFailed:
			return "FrameBeginFailed";
		case EngineFrameRendererError::GraphCompileFailed:
			return "GraphCompileFailed";
		case EngineFrameRendererError::GraphExecuteFailed:
			return "GraphExecuteFailed";
		case EngineFrameRendererError::CommandBufferUnavailable:
			return "CommandBufferUnavailable";
		case EngineFrameRendererError::AsyncSyncFailed:
			return "AsyncSyncFailed";
		case EngineFrameRendererError::FrameEndFailed:
			return "FrameEndFailed";
		case EngineFrameRendererError::SyncDrainFailed:
			return "SyncDrainFailed";
		case EngineFrameRendererError::CustomPassLimitExceeded:
			return "CustomPassLimitExceeded";
		case EngineFrameRendererError::InvalidStage:
			return "InvalidStage";
		case EngineFrameRendererError::FrontierHookLimitExceeded:
			return "FrontierHookLimitExceeded";
		case EngineFrameRendererError::MissingStageAttachmentWrite:
			return "MissingStageAttachmentWrite";
		case EngineFrameRendererError::MissingGeometryProducer:
			return "MissingGeometryProducer";
		case EngineFrameRendererError::MissingShadowProducer:
			return "MissingShadowProducer";
		case EngineFrameRendererError::MissingMaterialBinding:
			return "MissingMaterialBinding";
		case EngineFrameRendererError::HardwareRayTracingUnsupported:
			return "HardwareRayTracingUnsupported";
	}
	return "Unknown";
}

enum class EngineRenderStage : uint8_t {
	AsyncComputePrepass = 0,
	ViewDependentStreaming,
	GpuVisibility,
	DepthAndGBuffer,
	Shadows,
	DirectLighting,
	GiRadiance,
	Reflections,
	AtmosphereAndClouds,
	CoupledOitVfx,
	HdrCompose,
	CinemaOptics,
	TaaAndUpscale,
	HdrGradingAndScopes,
	UiOverlay,
	Present,
	Count,
};

inline constexpr size_t kEngineRenderStageCount = static_cast<size_t>( EngineRenderStage::Count );

[[nodiscard]] constexpr std::string_view engineRenderStageName( EngineRenderStage stage ) noexcept {
	switch ( stage ) {
		case EngineRenderStage::AsyncComputePrepass:
			return "AsyncComputePrepass";
		case EngineRenderStage::ViewDependentStreaming:
			return "ViewDependentStreaming";
		case EngineRenderStage::GpuVisibility:
			return "GpuVisibility";
		case EngineRenderStage::DepthAndGBuffer:
			return "DepthAndGBuffer";
		case EngineRenderStage::Shadows:
			return "Shadows";
		case EngineRenderStage::DirectLighting:
			return "DirectLighting";
		case EngineRenderStage::GiRadiance:
			return "GiRadiance";
		case EngineRenderStage::Reflections:
			return "Reflections";
		case EngineRenderStage::AtmosphereAndClouds:
			return "AtmosphereAndClouds";
		case EngineRenderStage::CoupledOitVfx:
			return "CoupledOitVfx";
		case EngineRenderStage::HdrCompose:
			return "HdrCompose";
		case EngineRenderStage::CinemaOptics:
			return "CinemaOptics";
		case EngineRenderStage::TaaAndUpscale:
			return "TaaAndUpscale";
		case EngineRenderStage::HdrGradingAndScopes:
			return "HdrGradingAndScopes";
		case EngineRenderStage::UiOverlay:
			return "UiOverlay";
		case EngineRenderStage::Present:
			return "Present";
		case EngineRenderStage::Count:
			return "Count";
	}
	return "Unknown";
}

enum EngineStageFlagBits : uint32_t {
	kStageFlagNone = 0u,
	kStageFlagViewStreaming = 1u << 0u,
	kStageFlagGpuVisibility = 1u << 1u,
	kStageFlagAsyncCompute = 1u << 2u,
	kStageFlagShadows = 1u << 3u,
	kStageFlagGiAndReflections = 1u << 4u,
	kStageFlagAtmosphereAndClouds = 1u << 5u,
	kStageFlagCoupledOitVfx = 1u << 6u,
	kStageFlagCinemaOptics = 1u << 7u,
	kStageFlagTaaAndUpscale = 1u << 8u,
	kStageFlagHdrGradingAndScopes = 1u << 9u,
	kStageFlagUiOverlay = 1u << 10u,
};

enum EngineSceneFlagBits : uint32_t {
	kSceneFlagNone = 0u,
	kSceneFlagHasAlbedoTexArray = 1u << 0u,
	kSceneFlagHasExternalUiTex = 1u << 1u,
	kSceneFlagHasGpuSceneInstances = 1u << 2u,
	kSceneFlagHasGpuSceneMaterials = 1u << 3u,
	kSceneFlagHasSceneTlas = 1u << 4u,
	kSceneFlagHasGpuVisibleRefs = 1u << 5u,
	kSceneFlagHasClusterRemap = 1u << 6u,
};

inline constexpr float kEngineMetersToCm = scene::kGpuSceneUnitsPerMeter;
inline constexpr float kEngineCmToMeters = scene::kGpuSceneMetersPerUnit;

// ============================================================================
// Coarse Typed Render & Host Events (Published on the Existing engine::events::EventBus)
// Trivially copyable, frame/surface/batch granularity (never per-pixel/per-sample).
// Note: Scene frame freeze ownership lives canonically in `engine::render::scene::SceneFrameFrozenEvent`
// (`Engine/Render/Scene/GpuScene.hpp`) so the engine maintains ONE frozen-scene event & frame ticket.
// ============================================================================
struct HostSurfaceStateEvent {
	uint32_t width = 0u;
	uint32_t height = 0u;
	uint32_t generation = 0u;
	uint8_t resized = 0u;
	uint8_t suspended = 0u;
	uint8_t drawableLost = 0u;
	uint8_t cameraCut = 0u;
	uint8_t fovChanged = 0u;
	uint8_t pad0 = 0u;
	uint16_t pad1 = 0u;
};
static_assert( std::is_trivially_copyable_v<HostSurfaceStateEvent> );

using engine::materials::MaterialPipelineFailedEvent;
using engine::materials::MaterialPipelineReadyEvent;
static_assert( std::is_trivially_copyable_v<MaterialPipelineReadyEvent> );
static_assert( std::is_trivially_copyable_v<MaterialPipelineFailedEvent> );

struct FrameSubmissionOutcomeEvent {
	uint64_t frameTicket = 0ull;
	uint64_t sceneFrameIndex = 0ull;
	uint32_t frameIndex = 0u;
	uint32_t pixelDigest = 0u;
	uint32_t stageFlagsDigest = 0u;
	uint8_t succeeded = 0u;
	uint8_t errorCode = 0u;
	uint8_t gpuSubmitted = 0u;
	uint8_t captured = 0u;
};
static_assert( std::is_trivially_copyable_v<FrameSubmissionOutcomeEvent> );

enum EngineAttachmentBit : uint32_t {
	kAttachBitNone = 0u,
	kAttachBitDepth = 1u << 0u,
	kAttachBitGBufferA = 1u << 1u,
	kAttachBitGBufferB = 1u << 2u,
	kAttachBitMotion = 1u << 3u,
	kAttachBitShadowMask = 1u << 4u,
	kAttachBitDirectLight = 1u << 5u,
	kAttachBitGiRadiance = 1u << 6u,
	kAttachBitReflections = 1u << 7u,
	kAttachBitAtmosphere = 1u << 8u,
	kAttachBitOitVfx = 1u << 9u,
	kAttachBitHdrScene = 1u << 10u,
	kAttachBitOpticsHdr = 1u << 11u,
	kAttachBitTaaOutput = 1u << 12u,
	kAttachBitLdrPresent = 1u << 13u,
	kAttachBitUiColor = 1u << 14u,
	kAttachBitOutput = 1u << 15u,
};

struct EngineFrameRendererConfig {
	uint32_t renderWidth = 1920u;
	uint32_t renderHeight = 1080u;
	bool hdrFormatFp16 = true;
	bool enableViewDependentStreaming = true;
	bool enableGpuVisibility = true;
	bool enableAsyncComputePrepass = true;
	bool enableShadows = true;
	bool enableHardwareRayTracing = false; // Opt-in hardware RT; software contact & raster shadows stay independently usable!
	bool enableGiAndReflections = true;
	bool enableAtmosphereAndClouds = true;
	bool enableCoupledOitVfx = true;
	bool enableCinemaOptics = true;
	bool enableTaaAndUpscale = true;
	bool enableHdrGradingAndScopes = true;
	bool enableUiOverlay = true;
	bool enableTransientHeapAliasing = true;
	std::string aotMetallibPath = "Saved/OrraMetal/Engine.metallib";
	std::string binaryArchivePath = "Saved/OrraMetal/EnginePso.metalarchive";
	uint32_t maxCustomPasses = 32u;

	[[nodiscard]] bool operator==( const EngineFrameRendererConfig& ) const = default;

	[[nodiscard]] bool isValid() const noexcept {
		if ( renderWidth < kEngineFrameMinDimension || renderWidth > kEngineFrameMaxDimension ) {
			return false;
		}
		if ( renderHeight < kEngineFrameMinDimension || renderHeight > kEngineFrameMaxDimension ) {
			return false;
		}
		if ( maxCustomPasses > kEngineFrameMaxCustomPasses ) {
			return false;
		}
		return true;
	}

	[[nodiscard]] uint32_t stageFlagMask() const noexcept {
		uint32_t mask = kStageFlagNone;
		if ( enableViewDependentStreaming ) {
			mask |= kStageFlagViewStreaming;
		}
		if ( enableGpuVisibility ) {
			mask |= kStageFlagGpuVisibility;
		}
		if ( enableAsyncComputePrepass ) {
			mask |= kStageFlagAsyncCompute;
		}
		if ( enableShadows ) {
			mask |= kStageFlagShadows;
		}
		if ( enableGiAndReflections ) {
			mask |= kStageFlagGiAndReflections;
		}
		if ( enableAtmosphereAndClouds ) {
			mask |= kStageFlagAtmosphereAndClouds;
		}
		if ( enableCoupledOitVfx ) {
			mask |= kStageFlagCoupledOitVfx;
		}
		if ( enableCinemaOptics ) {
			mask |= kStageFlagCinemaOptics;
		}
		if ( enableTaaAndUpscale ) {
			mask |= kStageFlagTaaAndUpscale;
		}
		if ( enableHdrGradingAndScopes ) {
			mask |= kStageFlagHdrGradingAndScopes;
		}
		if ( enableUiOverlay ) {
			mask |= kStageFlagUiOverlay;
		}
		return mask;
	}

	[[nodiscard]] static engine::core::ConfigResult<EngineFrameRendererConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		EngineFrameRendererConfig cfg{};
		cfg.renderWidth = r.requireUint( "render_width", kEngineFrameMinDimension, kEngineFrameMaxDimension );
		cfg.renderHeight = r.requireUint( "render_height", kEngineFrameMinDimension, kEngineFrameMaxDimension );
		cfg.hdrFormatFp16 = r.requireBool( "hdr_format_fp16" );
		cfg.enableViewDependentStreaming = r.requireBool( "enable_view_dependent_streaming" );
		cfg.enableGpuVisibility = r.requireBool( "enable_gpu_visibility" );
		cfg.enableAsyncComputePrepass = r.requireBool( "enable_async_compute_prepass" );
		cfg.enableShadows = r.requireBool( "enable_shadows" );
		cfg.enableHardwareRayTracing = r.requireBool( "enable_hardware_ray_tracing" );
		cfg.enableGiAndReflections = r.requireBool( "enable_gi_and_reflections" );
		cfg.enableAtmosphereAndClouds = r.requireBool( "enable_atmosphere_and_clouds" );
		cfg.enableCoupledOitVfx = r.requireBool( "enable_coupled_oit_vfx" );
		cfg.enableCinemaOptics = r.requireBool( "enable_cinema_optics" );
		cfg.enableTaaAndUpscale = r.requireBool( "enable_taa_and_upscale" );
		cfg.enableHdrGradingAndScopes = r.requireBool( "enable_hdr_grading_and_scopes" );
		cfg.enableUiOverlay = r.requireBool( "enable_ui_overlay" );
		cfg.enableTransientHeapAliasing = r.requireBool( "enable_transient_heap_aliasing" );
		cfg.aotMetallibPath = r.requireString( "aot_metallib_path", true );
		cfg.binaryArchivePath = r.requireString( "binary_archive_path", true );
		cfg.maxCustomPasses = r.requireUint( "max_custom_passes", 0u, kEngineFrameMaxCustomPasses );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<EngineFrameRendererConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<EngineFrameRendererConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const EngineFrameRendererConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<EngineFrameRendererConfig>( "Render/EngineFrameRenderer" );
	}
};

struct EngineFrameTargets {
	graph::TextureHandle hDepth{};
	graph::TextureHandle hGBufferA{};
	graph::TextureHandle hGBufferB{};
	graph::TextureHandle hMotion{};
	graph::TextureHandle hShadowMask{};
	graph::TextureHandle hDirectLight{};
	graph::TextureHandle hGiRadiance{};
	graph::TextureHandle hReflections{};
	graph::TextureHandle hAtmosphere{};
	graph::TextureHandle hOitVfx{};
	graph::TextureHandle hHdrScene{};
	graph::TextureHandle hOpticsHdr{};
	graph::TextureHandle hTaaOutput{};
	graph::TextureHandle hLdrPresent{};
	graph::TextureHandle hUiColor{};
	graph::TextureHandle hOutput{};
};

struct EngineCameraView {
	engine::units::Pos3Meters position{ 0.0f, 0.0f, 1.7f };
	simd_float3 forward{ 1.0f, 0.0f, 0.0f };
	simd_float3 up{ 0.0f, 0.0f, 1.0f };
	simd_float3 sunDirection{ 0.4f, 0.3f, 0.8660254f };
	simd_float3 sunColor{ 1.0f, 0.97f, 0.92f };
	float sunIntensity = 3.2f;
	engine::units::Degrees verticalFov{ 50.0f };
	engine::units::Meters nearPlane{ 0.05f };
	engine::units::Meters farPlane{ 2000.0f };
	float exposure = 1.0f;
	float uiAlpha = 0.25f;
	simd_float2 jitterPx{ 0.0f, 0.0f };
	bool cameraCut = false;
	bool useExplicitMatrices = false;
	simd_float4x4 explicitViewProj = matrix_identity_float4x4;
	simd_float4x4 explicitPrevViewProj = matrix_identity_float4x4;
	simd_float4x4 explicitInvViewProj = matrix_identity_float4x4;

	[[nodiscard]] simd_float3 positionCm() const noexcept {
		return position.raw() * kEngineMetersToCm;
	}

	// Builds right-handed Z-up Reversed-Z world(cm)->clip matrix (matching VisBuffer & GpuScene 1:1).
	[[nodiscard]] simd_float4x4 computeViewProjCm( uint32_t width, uint32_t height ) const noexcept {
		if ( useExplicitMatrices ) {
			return explicitViewProj;
		}
		const simd_float3 fwd = simd_length( forward ) > 1e-5f ? simd_normalize( forward )
															   : simd_make_float3( 1.0f, 0.0f, 0.0f );
		const simd_float3 upRef =
			simd_length( up ) > 1e-5f ? simd_normalize( up ) : simd_make_float3( 0.0f, 0.0f, 1.0f );
		simd_float3 right = simd_cross( fwd, upRef );
		if ( simd_length( right ) <= 1e-5f ) {
			right = simd_cross( fwd, simd_make_float3( 0.0f, 1.0f, 0.0f ) );
		}
		right = simd_normalize( right );
		const simd_float3 camUp = simd_normalize( simd_cross( right, fwd ) );
		const simd_float3 eyeCm = positionCm();
		const float tx = -simd_dot( right, eyeCm );
		const float ty = -simd_dot( camUp, eyeCm );
		const float tz = -simd_dot( fwd, eyeCm );
		const simd_float4x4 view{
			simd_make_float4( right.x, camUp.x, fwd.x, 0.0f ),
			simd_make_float4( right.y, camUp.y, fwd.y, 0.0f ),
			simd_make_float4( right.z, camUp.z, fwd.z, 0.0f ),
			simd_make_float4( tx, ty, tz, 1.0f ),
		};
		const float aspect = static_cast<float>( std::max<uint32_t>( width, 1u ) ) /
							 static_cast<float>( std::max<uint32_t>( height, 1u ) );
		const float halfFovRad =
			std::clamp( verticalFov.raw(), 5.0f, 165.0f ) * ( 3.14159265358979323846f / 360.0f );
		const float p11 = 1.0f / std::tan( halfFovRad );
		const float p00 = p11 / std::max( aspect, 1e-4f );
		const float nCm = std::max( nearPlane.raw() * kEngineMetersToCm, 1.0f );
		const float fCm = std::max( farPlane.raw() * kEngineMetersToCm, nCm + 100.0f );
		const float a = -nCm / ( fCm - nCm );
		const float b = ( fCm * nCm ) / ( fCm - nCm );
		const float jx = ( 2.0f * jitterPx.x ) / static_cast<float>( std::max<uint32_t>( width, 1u ) );
		const float jy = -( 2.0f * jitterPx.y ) / static_cast<float>( std::max<uint32_t>( height, 1u ) );
		const simd_float4x4 proj{
			simd_make_float4( p00, 0.0f, 0.0f, 0.0f ),
			simd_make_float4( 0.0f, p11, 0.0f, 0.0f ),
			simd_make_float4( jx, jy, a, 1.0f ),
			simd_make_float4( 0.0f, 0.0f, b, 0.0f ),
		};
		return simd_mul( proj, view );
	}
};

// Shared 336-byte POD uploaded per frame into FrameSyncRing's lock-free UMA arena.
// Exact 1:1 ABI match with FrameUniforms in EngineFrameRenderer.metal.
struct alignas( 16 ) EngineFrameUniforms {
	uint32_t width = 1920u;
	uint32_t height = 1080u;
	uint32_t frameIndex = 0u;
	uint32_t frameSeed = 0u;
	uint32_t stageFlags = 0u;
	uint32_t reservedWorkCount = 0u;
	uint32_t lightCount = 0u;
	uint32_t instanceCount = 0u;
	uint32_t materialCount = 0u;
	uint32_t sceneFlags = 0u;
	float dtSec = 1.0f / 60.0f;
	float elapsedSec = 0.0f;
	float exposure = 1.0f;
	float uiAlpha = 0.25f;
	float taaMinBlend = 0.08f;
	float taaMaxBlend = 0.50f;
	simd_float4 cameraPosNear{ 0.0f, 0.0f, 170.0f, 5.0f };
	simd_float4 cameraForwardFar{ 1.0f, 0.0f, 0.0f, 200000.0f };
	simd_float4 sunDirAndIntensity{ 0.4f, 0.3f, 0.8660254f, 3.2f };
	simd_float4 sunColorAndHistoryValid{ 1.0f, 0.97f, 0.92f, 0.0f };
	simd_float4 jitterCurrPrev{ 0.0f, 0.0f, 0.0f, 0.0f };
	simd_float4x4 viewProj = matrix_identity_float4x4;
	simd_float4x4 prevViewProj = matrix_identity_float4x4;
	simd_float4x4 invViewProj = matrix_identity_float4x4;
};
static_assert( sizeof( EngineFrameUniforms ) == 336 );

// Async GPU->CPU readback summary written per frame by Present into FrameSyncRing's readback ring.
struct EngineFrameGpuSummary {
	uint32_t magic = 0u;
	uint32_t frameIndex = 0u;
	uint32_t stageFlagsDigest = 0u;
	uint32_t pixelDigest = 0u;
	float centerR = 0.0f;
	float centerG = 0.0f;
	float centerB = 0.0f;
	float centerA = 0.0f;
};
static_assert( sizeof( EngineFrameGpuSummary ) == 32 );

// Non-allocating GPU completion callback signature invoked on Metal's async completion handler.
using FrameGpuCompletedCallbackFn = void ( * )( void* userContext, uint64_t frameTicket, uint32_t frameIndex,
												uint64_t summaryReadbackOffset, bool gpuCompletedOk ) noexcept;

// Standard Baseline Indexed Mesh Vertex & Draw Batch PODs (exact 1:1 ABI with EngineFrameRenderer.metal).
// Enables ordinary baseline consumers to rasterize real triangle geometry & directional shadow maps
// using canonical GpuInstanceRecord + GpuMaterialSlotRecord with ZERO Frontier opt-in!
struct alignas( 16 ) StandardMeshVertex {
	simd_float4 posU{ 0.0f, 0.0f, 0.0f, 0.0f };	   // xyz = local position (cm), w = texcoord U
	simd_float4 normalV{ 0.0f, 0.0f, 1.0f, 0.0f }; // xyz = local unit normal, w = texcoord V
};
static_assert( sizeof( StandardMeshVertex ) == 32 );

struct alignas( 16 ) StandardMeshDrawBatch {
	uint32_t vertexOffset = 0u;
	uint32_t indexOffset = 0u;
	uint32_t indexCount = 0u;
	uint32_t instanceIndex = 0u; // index into GpuInstanceRecord[]
};
static_assert( sizeof( StandardMeshDrawBatch ) == 16 );

struct alignas( 16 ) BaselineDrawUniforms {
	simd_float4x4 shadowViewProj = matrix_identity_float4x4;
	uint32_t instanceIndex = 0u;
	uint32_t vertexOffset = 0u;
	float shadowDepthBias = 0.0006f;
	uint32_t pad0 = 0u;
};
static_assert( sizeof( BaselineDrawUniforms ) == 80 );

// Common Frame Input & Scene Binding Contract (consumes GpuScene.h ABI directly — zero parallel scene stack!).
struct EngineFrameInput {
	EngineCameraView camera{};
	uint64_t sceneFrameIndex = 0ull;
	uint32_t frameSeed = 1u;
	uint64_t explicitTimestampNs = 0ull;
	bool useExplicitTimestamp = false;
	bool paceToNextFrame = false;
	bool invalidateTemporalHistory = false;
	// Optional CPU-side spans of canonical GpuScene.h records (uploaded zero-alloc via FrameSyncRing UMA arena
	// when the caller does not pass live GPU buffers directly).
	std::span<const scene::GpuInstanceRecord> gpuInstances{};
	std::span<const scene::GpuMaterialSlotRecord> gpuMaterials{};
	std::span<const scene::GpuLightRecord> gpuLights{};
	// Optional standard baseline indexed triangle mesh spans (zero Frontier dependency).
	std::span<const StandardMeshVertex> standardMeshVertices{};
	std::span<const uint32_t> standardMeshIndices{};
	std::span<const StandardMeshDrawBatch> standardMeshDraws{};
	FrameGpuCompletedCallbackFn onGpuCompleted = nullptr;
	void* onGpuCompletedContext = nullptr;
#ifdef __OBJC__
	id<MTLBuffer> externalAsyncBuffer = nil;
	uint32_t externalAsyncWordCount = 0u;
	// Direct zero-copy GPU Scene Metal buffers (precedence over CPU spans when non-nil).
	// Note: gpuLightCount MUST be the high-water slot bound (GpuScene::lights().size()) so removed
	// slots never drop live lights at higher indices; kernels check kGpuLightFlagEnabled per record.
	id<MTLBuffer> gpuInstanceBuffer = nil;
	uint32_t gpuInstanceCount = 0u;
	id<MTLBuffer> gpuMaterialBuffer = nil;
	uint32_t gpuMaterialCount = 0u;
	id<MTLBuffer> gpuLightBuffer = nil;
	uint32_t gpuLightCount = 0u;
	id<MTLBuffer> standardMeshVertexBuffer = nil;
	id<MTLBuffer> standardMeshIndexBuffer = nil;
	id<MTLBuffer> gpuVisibleRefsBuffer = nil;
	id<MTLBuffer> gpuComplexVisibleRefsBuffer = nil;
	id<MTLBuffer> gpuSimpleIndirectDrawsBuffer = nil;
	id<MTLBuffer> gpuComplexIndirectDrawsBuffer = nil;
	id<MTLBuffer> gpuSimpleSummaryArgsBuffer = nil;
	id<MTLBuffer> gpuComplexSummaryArgsBuffer = nil;
	id<MTLBuffer> gpuSimplePhaseRangeBuffer = nil;
	id<MTLBuffer> gpuComplexPhaseRangeBuffer = nil;
	id<MTLBuffer> gpuInstanceClusterRemapBuffer = nil;
	id<MTLBuffer> gpuRemapDispatchArgsBuffer = nil;
	id<MTLBuffer> gpuSceneCountersBuffer = nil;
	bool hasAttachedGpuScene = false;
	id<MTLTexture> albedoTextureArray = nil;
	id<MTLTexture> externalUiTexture = nil;
	id<MTLAccelerationStructure> sceneTlas = nil;
	NSArray<id<MTLAccelerationStructure>>* sceneBlasList = nil;
	id<MTLDrawable> presentDrawable = nil;
	// Optional pre-allocated bounded staging texture blitted directly on the same command buffer (0 stalls).
	id<MTLTexture> captureBlitDestination = nil;
#endif
};

struct EngineFramePlan {
	EngineFrameTargets targets{};
	graph::CompileReport compileReport{};
	double aliasedSavingsRatio = 1.0;
};

enum class FrontierStageHookMode : uint8_t {
	AugmentAfterBuiltin = 0u,
	AugmentBeforeBuiltin = 1u,
	ReplaceBuiltin = 2u,
};

enum class FrontierSubsystemKind : uint8_t {
	Custom = 0u,
	VisibilityBuffer,
	AsyncRenderGraph,
	UnifiedTlas,
	MetalFxUpscaling,
	SpatiotemporalDenoiser,
	Dynamic4DGS,
	NeuralRadianceCache,
	CheckerboardTaa,
	HiZPyramid,
	StylizedAndXrModes,
	GlintPolarizedVrs,
	CoupledOitVfx,
	VolumetricBeams,
	WaveOpticsLenses,
	MasterGafferAndDi,
};

[[nodiscard]] constexpr std::string_view frontierSubsystemKindName( FrontierSubsystemKind kind ) noexcept {
	switch ( kind ) {
		case FrontierSubsystemKind::Custom:
			return "Custom";
		case FrontierSubsystemKind::VisibilityBuffer:
			return "VisibilityBuffer";
		case FrontierSubsystemKind::AsyncRenderGraph:
			return "AsyncRenderGraph";
		case FrontierSubsystemKind::UnifiedTlas:
			return "UnifiedTlas";
		case FrontierSubsystemKind::MetalFxUpscaling:
			return "MetalFxUpscaling";
		case FrontierSubsystemKind::SpatiotemporalDenoiser:
			return "SpatiotemporalDenoiser";
		case FrontierSubsystemKind::Dynamic4DGS:
			return "Dynamic4DGS";
		case FrontierSubsystemKind::NeuralRadianceCache:
			return "NeuralRadianceCache";
		case FrontierSubsystemKind::CheckerboardTaa:
			return "CheckerboardTaa";
		case FrontierSubsystemKind::HiZPyramid:
			return "HiZPyramid";
		case FrontierSubsystemKind::StylizedAndXrModes:
			return "StylizedAndXrModes";
		case FrontierSubsystemKind::GlintPolarizedVrs:
			return "GlintPolarizedVrs";
		case FrontierSubsystemKind::CoupledOitVfx:
			return "CoupledOitVfx";
		case FrontierSubsystemKind::VolumetricBeams:
			return "VolumetricBeams";
		case FrontierSubsystemKind::WaveOpticsLenses:
			return "WaveOpticsLenses";
		case FrontierSubsystemKind::MasterGafferAndDi:
			return "MasterGafferAndDi";
	}
	return "Unknown";
}

struct FrontierStageHookHandle {
	static constexpr uint32_t kInvalidSlot = UINT32_MAX;

	EngineRenderStage stage = EngineRenderStage::Count;
	uint32_t slot = kInvalidSlot;
	uint32_t generation = 0u;

	[[nodiscard]] constexpr bool valid() const noexcept {
		return static_cast<size_t>( stage ) < kEngineRenderStageCount &&
			   slot < kEngineFrameMaxFrontierHooksPerStage && generation != 0u;
	}

	[[nodiscard]] constexpr bool operator==( const FrontierStageHookHandle& ) const noexcept = default;
};

struct FrontierStageHookInfo {
	std::array<char, 64> label{};
	EngineRenderStage stage = EngineRenderStage::Count;
	FrontierSubsystemKind subsystem = FrontierSubsystemKind::Custom;
	FrontierStageHookMode mode = FrontierStageHookMode::AugmentAfterBuiltin;
	uint32_t generation = 0u;
	uint64_t totalInvocations = 0ull;
	double lastCpuEncodeUs = 0.0;
	bool active = false;
	bool ranLastFrame = false;
};

struct FrontierStageBindings {
	std::array<uint32_t, kEngineRenderStageCount> hooksPerStage{};
	std::array<uint32_t, kEngineRenderStageCount> subsystemMaskPerStage{};
	uint32_t totalRegisteredHooks = 0u;
	uint32_t boundStageCount = 0u;

	[[nodiscard]] constexpr uint32_t countFor( EngineRenderStage stage ) const noexcept {
		const size_t idx = static_cast<size_t>( stage );
		return idx < kEngineRenderStageCount ? hooksPerStage[idx] : 0u;
	}

	[[nodiscard]] constexpr bool hasStage( EngineRenderStage stage ) const noexcept {
		return countFor( stage ) > 0u;
	}

	[[nodiscard]] constexpr bool hasSubsystem( EngineRenderStage stage,
											   FrontierSubsystemKind kind ) const noexcept {
		const size_t idx = static_cast<size_t>( stage );
		const uint32_t bit = static_cast<uint32_t>( kind );
		if ( idx >= kEngineRenderStageCount || bit >= 32u ) {
			return false;
		}
		return ( subsystemMaskPerStage[idx] & ( 1u << bit ) ) != 0u;
	}
};

struct FrontierFrameTelemetry {
	uint32_t registeredHookCount = 0u;
	uint32_t executedHookCount = 0u;
	uint32_t executedStageCount = 0u;
	uint32_t replacedBuiltinStageCount = 0u;
	double totalHookCpuEncodeUs = 0.0;
	std::array<uint32_t, kEngineRenderStageCount> executedHooksPerStage{};
	std::array<double, kEngineRenderStageCount> stageHookCpuUs{};
	uint64_t cumulativeHookInvocations = 0ull;
};

enum class ShadowBackendUsed : uint8_t {
	None = 0u,
	RasterShadowMap = 1u,
	MetalRayApiCompute = 2u,
	HardwareIntersectorRayTracing = 3u,
};

struct RayTracingCapabilityReport {
	bool metalRayApiSupported = false;
	bool hardwareIntersectorSupported = false;
};

#ifdef __OBJC__
[[nodiscard]] inline RayTracingCapabilityReport queryRayTracingCapability( id<MTLDevice> device ) noexcept {
	RayTracingCapabilityReport rep{};
	if ( device == nil ) {
		return rep;
	}
	rep.metalRayApiSupported = [device supportsRaytracing];
	if ( rep.metalRayApiSupported ) {
		if ( @available( macOS 14.0, * ) ) {
			rep.hardwareIntersectorSupported = [device supportsFamily:MTLGPUFamilyApple9];
		}
	}
	return rep;
}
#endif

struct EngineFrameStats {
	uint64_t frameTicket = 0ull;
	uint64_t sceneFrameIndex = 0ull;
	uint32_t frameIndex = 0u;
	uint32_t slotIndex = kFrameSyncInvalidSlot;
	uint32_t livePassCount = 0u;
	uint32_t culledPassCount = 0u;
	uint32_t liveTransientCount = 0u;
	uint32_t memorylessCount = 0u;
	size_t unaliasedTransientBytes = 0u;
	size_t transientHeapBytes = 0u;
	size_t backingHeapCapacityBytes = 0u;
	double aliasedSavingsRatio = 1.0;
	double peakVramSavedPercent = 0.0;
	double cpuCompileUs = 0.0;
	double cpuEncodeUs = 0.0;
	uint64_t uploadBytesUsed = 0ull;
	uint64_t readbackBytesUsed = 0ull;
	uint64_t summaryReadbackOffset = 0ull;
	uint32_t fenceCount = 0u;
	uint64_t asyncComputeTicket = 0ull;
	double dtSec = 0.0;
	double elapsedSec = 0.0;
	bool usedAotMetallib = false;
	bool usedBinaryArchive = false;
	bool deterministicDrained = false;
	bool temporalHistoryValid = false;
	uint64_t temporalHistoryResetCount = 0ull;
	uint32_t writtenAttachmentMask = 0u;
	bool usedHardwareRtShadows = false;
	ShadowBackendUsed shadowBackendUsed = ShadowBackendUsed::None;
	RayTracingCapabilityReport rtCapability{};
	bool presentedDrawable = false;
	bool captureBlitEncoded = false;
	FramePacerStats pacerStats{};
	FrameSyncStats syncStats{};
	FrontierFrameTelemetry frontierTelemetry{};
};

namespace detail {

[[nodiscard]] inline uint64_t frameRendererSteadyNowNs() noexcept {
	return static_cast<uint64_t>( std::chrono::duration_cast<std::chrono::nanoseconds>(
									  std::chrono::steady_clock::now().time_since_epoch() )
									  .count() );
}

[[nodiscard]] inline EngineFrameTargets
declareStandardTargets( graph::RenderGraph& g, const EngineFrameRendererConfig& cfg,
						graph::TextureFormat depthFormat = graph::TextureFormat::R32Float ) {
	using namespace graph;
	const uint32_t w = cfg.renderWidth;
	const uint32_t h = cfg.renderHeight;
	const uint32_t hw = std::max<uint32_t>( 1u, w / 2u );
	const uint32_t hh = std::max<uint32_t>( 1u, h / 2u );
	const uint32_t qw = std::max<uint32_t>( 1u, w / 4u );
	const uint32_t qh = std::max<uint32_t>( 1u, h / 4u );
	constexpr uint32_t kRw = kTexUsageShaderRead | kTexUsageShaderWrite;
	constexpr uint32_t kRwRt = kTexUsageShaderRead | kTexUsageShaderWrite | kTexUsageRenderTarget;
	const TextureFormat hdrFmt = cfg.hdrFormatFp16 ? TextureFormat::RGBA16Float : TextureFormat::RG11B10Float;

	EngineFrameTargets t{};
	t.hDepth = g.createTexture( "Depth", TextureDesc::tex2D( w, h, depthFormat, kRwRt ) );
	t.hGBufferA = g.createTexture( "GBufferA", TextureDesc::tex2D( w, h, TextureFormat::RGBA8Unorm, kRwRt ) );
	t.hGBufferB = g.createTexture( "GBufferB", TextureDesc::tex2D( w, h, TextureFormat::RGBA16Float, kRwRt ) );
	t.hMotion = g.createTexture( "Motion", TextureDesc::tex2D( w, h, TextureFormat::RG16Float, kRwRt ) );
	t.hShadowMask = g.createTexture( "ShadowMask", TextureDesc::tex2D( hw, hh, TextureFormat::R16Float, kRw ) );
	t.hDirectLight =
		g.createTexture( "DirectLight", TextureDesc::tex2D( w, h, TextureFormat::RG11B10Float, kRw ) );
	t.hGiRadiance =
		g.createTexture( "GiRadiance", TextureDesc::tex2D( qw, qh, TextureFormat::RG11B10Float, kRw ) );
	t.hReflections =
		g.createTexture( "Reflections", TextureDesc::tex2D( qw, qh, TextureFormat::RG11B10Float, kRw ) );
	t.hAtmosphere =
		g.createTexture( "Atmosphere", TextureDesc::tex2D( qw, qh, TextureFormat::RGBA16Float, kRw ) );
	t.hOitVfx = g.createTexture( "OitVfx", TextureDesc::tex2D( qw, qh, TextureFormat::RGBA16Float, kRw ) );
	t.hHdrScene = g.createTexture( "HdrScene", TextureDesc::tex2D( w, h, hdrFmt, kRw ) );
	t.hOpticsHdr = g.createTexture( "OpticsHdr", TextureDesc::tex2D( w, h, hdrFmt, kRw ) );
	t.hTaaOutput = g.createTexture( "TaaOutput", TextureDesc::tex2D( w, h, hdrFmt, kRw ) );
	t.hLdrPresent = g.createTexture( "LdrPresent", TextureDesc::tex2D( w, h, TextureFormat::RGBA8Unorm, kRw ) );
	t.hUiColor = g.createTexture( "UiColor", TextureDesc::tex2D( w, h, TextureFormat::RGBA8Unorm, kRw ) );
	return t;
}

template <class MakeExecFn>
inline void registerStandardPasses( graph::RenderGraph& g, const EngineFrameRendererConfig& cfg,
									const EngineFrameTargets& t, MakeExecFn&& makeExec ) {
	using namespace graph;

	const PassHandle pStream = g.addPass(
		"ViewDependentStreaming", []( PassBuilder& ) {},
		makeExec( EngineRenderStage::ViewDependentStreaming ) );

	(void)g.addPass(
		"GpuVisibility",
		[&]( PassBuilder& b ) {
			if ( cfg.enableViewDependentStreaming && cfg.enableGpuVisibility ) {
				b.dependsOn( pStream );
			}
			b.write( t.hMotion );
		},
		makeExec( EngineRenderStage::GpuVisibility ) );

	(void)g.addPass(
		"DepthAndGBuffer",
		[&]( PassBuilder& b ) {
			if ( cfg.enableGpuVisibility ) {
				b.readWrite( t.hMotion );
			} else {
				if ( cfg.enableViewDependentStreaming ) {
					b.dependsOn( pStream );
				}
				b.write( t.hMotion );
			}
			b.write( t.hDepth );
			b.write( t.hGBufferA );
			b.write( t.hGBufferB );
		},
		makeExec( EngineRenderStage::DepthAndGBuffer ) );

	(void)g.addPass(
		"Shadows",
		[&]( PassBuilder& b ) {
			b.read( t.hDepth );
			b.read( t.hGBufferB );
			b.write( t.hShadowMask );
		},
		makeExec( EngineRenderStage::Shadows ) );

	(void)g.addPass(
		"DirectLighting",
		[&]( PassBuilder& b ) {
			b.read( t.hDepth );
			b.read( t.hGBufferA );
			b.read( t.hGBufferB );
			if ( cfg.enableShadows ) {
				b.read( t.hShadowMask );
			}
			b.write( t.hDirectLight );
		},
		makeExec( EngineRenderStage::DirectLighting ) );

	// Concurrent fan-out readers of Depth + GBuffer + DirectLight for real indirect bounce and reflections.
	(void)g.addPass(
		"GiRadiance",
		[&]( PassBuilder& b ) {
			b.read( t.hDepth );
			b.read( t.hGBufferA );
			b.read( t.hGBufferB );
			b.read( t.hDirectLight );
			b.write( t.hGiRadiance );
		},
		makeExec( EngineRenderStage::GiRadiance ) );

	(void)g.addPass(
		"Reflections",
		[&]( PassBuilder& b ) {
			b.read( t.hDepth );
			b.read( t.hGBufferA );
			b.read( t.hGBufferB );
			b.read( t.hDirectLight );
			b.write( t.hReflections );
		},
		makeExec( EngineRenderStage::Reflections ) );

	(void)g.addPass(
		"AtmosphereAndClouds",
		[&]( PassBuilder& b ) {
			b.read( t.hDepth );
			b.read( t.hDirectLight );
			b.write( t.hAtmosphere );
		},
		makeExec( EngineRenderStage::AtmosphereAndClouds ) );

	(void)g.addPass(
		"CoupledOitVfx",
		[&]( PassBuilder& b ) {
			b.read( t.hDirectLight );
			b.write( t.hOitVfx );
		},
		makeExec( EngineRenderStage::CoupledOitVfx ) );

	const PassHandle pHdrCompose = g.addPass(
		"HdrCompose",
		[&]( PassBuilder& b ) {
			b.read( t.hDirectLight );
			if ( cfg.enableGiAndReflections ) {
				b.read( t.hGiRadiance );
				b.read( t.hReflections );
			}
			if ( cfg.enableAtmosphereAndClouds ) {
				b.read( t.hAtmosphere );
			}
			if ( cfg.enableCoupledOitVfx ) {
				b.read( t.hOitVfx );
			}
			b.write( t.hHdrScene );
		},
		makeExec( EngineRenderStage::HdrCompose ) );

	const PassHandle pCinemaOptics = g.addPass(
		"CinemaOptics",
		[&]( PassBuilder& b ) {
			b.read( t.hHdrScene );
			b.write( t.hOpticsHdr );
		},
		makeExec( EngineRenderStage::CinemaOptics ) );

	const TextureHandle afterOptics = cfg.enableCinemaOptics ? t.hOpticsHdr : t.hHdrScene;
	const PassHandle afterOpticsPass = cfg.enableCinemaOptics ? pCinemaOptics : pHdrCompose;

	const PassHandle pTaaAndUpscale = g.addPass(
		"TaaAndUpscale",
		[&]( PassBuilder& b ) {
			b.read( afterOptics );
			b.read( t.hDepth );
			b.read( t.hMotion );
			b.write( t.hTaaOutput );
		},
		makeExec( EngineRenderStage::TaaAndUpscale ) );

	const TextureHandle afterTaa = cfg.enableTaaAndUpscale ? t.hTaaOutput : afterOptics;
	const PassHandle afterTaaPass = cfg.enableTaaAndUpscale ? pTaaAndUpscale : afterOpticsPass;

	const PassHandle pHdrGrading = g.addPass(
		"HdrGradingAndScopes",
		[&]( PassBuilder& b ) {
			b.read( afterTaa );
			b.write( t.hLdrPresent );
		},
		makeExec( EngineRenderStage::HdrGradingAndScopes ) );

	const TextureHandle presentSrc = cfg.enableHdrGradingAndScopes ? t.hLdrPresent : afterTaa;
	const PassHandle presentSrcPass = cfg.enableHdrGradingAndScopes ? pHdrGrading : afterTaaPass;

	// Schedule UiOverlay after the final scene target so UiColor aliases freed GBuffer/HDR heap bytes.
	(void)g.addPass(
		"UiOverlay",
		[&]( PassBuilder& b ) {
			b.dependsOn( presentSrcPass );
			b.write( t.hUiColor );
		},
		makeExec( EngineRenderStage::UiOverlay ) );

	(void)g.addPass(
		"Present",
		[&]( PassBuilder& b ) {
			b.read( presentSrc );
			if ( cfg.enableUiOverlay ) {
				b.read( t.hUiColor );
			}
			b.write( t.hOutput );
		},
		makeExec( EngineRenderStage::Present ) );
}

} // namespace detail

// Pure-C++20 offline/headless RenderGraph compilation planner (no Metal/ObjC required).
[[nodiscard]] inline engine::fx::Result<EngineFramePlan, EngineFrameRendererError>
planEngineFrame( const EngineFrameRendererConfig& cfg ) {
	if ( !cfg.isValid() ) {
		return engine::fx::Result<EngineFramePlan, EngineFrameRendererError>::failure(
			EngineFrameRendererError::InvalidConfig );
	}
	graph::RenderGraphConfig rgCfg{};
	rgCfg.initialPassCapacity = 32u + cfg.maxCustomPasses;
	rgCfg.initialResourceCapacity = 32u + cfg.maxCustomPasses * 2u;
	rgCfg.enableDeadPassCulling = true;
	rgCfg.enableHeapAliasing = cfg.enableTransientHeapAliasing;
	rgCfg.enableMemorylessPromotion = true;

	graph::RenderGraph g( rgCfg );
	EngineFrameTargets targets = detail::declareStandardTargets( g, cfg );
	targets.hOutput =
		g.createTexture( "OutputExport", graph::TextureDesc::tex2D( cfg.renderWidth, cfg.renderHeight,
																	graph::TextureFormat::RGBA8Unorm,
																	graph::kTexUsageShaderWrite ) );
	g.exportTexture( targets.hOutput );

	detail::registerStandardPasses( g, cfg, targets, []( EngineRenderStage ) {
#ifdef __OBJC__
		return []( id<MTLCommandBuffer>, const graph::PassResources& ) {};
#else
		return []() {};
#endif
	} );

	auto comp = g.compile();
	if ( !comp ) {
		return engine::fx::Result<EngineFramePlan, EngineFrameRendererError>::failure(
			EngineFrameRendererError::GraphCompileFailed );
	}
	EngineFramePlan plan{};
	plan.targets = targets;
	plan.compileReport = comp.value();
	plan.aliasedSavingsRatio = ( plan.compileReport.aliasedHeapBytes > 0u )
								   ? ( static_cast<double>( plan.compileReport.unaliasedBytes ) /
									   static_cast<double>( plan.compileReport.aliasedHeapBytes ) )
								   : 1.0;
	return engine::fx::Result<EngineFramePlan, EngineFrameRendererError>::success( plan );
}

#ifdef __OBJC__

struct RenderGraphExecutionContext {
	id<MTLCommandBuffer> commandBuffer = nil;
	const graph::PassResources* resources = nullptr;
	uint32_t renderWidth = 0u;
	uint32_t renderHeight = 0u;
	bool deferEndSync = false;

	[[nodiscard]] id<MTLTexture> texture( graph::TextureHandle h ) const noexcept {
		return resources != nullptr ? resources->texture( h ) : nil;
	}

	void beginSync( id<MTLComputeCommandEncoder> enc ) const noexcept {
		if ( resources != nullptr ) {
			resources->beginSync( enc );
		}
	}

	void endSync( id<MTLComputeCommandEncoder> enc ) const noexcept {
		if ( resources != nullptr && !deferEndSync ) {
			resources->endSync( enc );
		}
	}

	void beginSync( id<MTLRenderCommandEncoder> enc,
					MTLRenderStages waitStages = MTLRenderStageVertex |
												 MTLRenderStageFragment ) const noexcept {
		if ( resources != nullptr ) {
			resources->beginSync( enc, waitStages );
		}
	}

	void endSync( id<MTLRenderCommandEncoder> enc,
				  MTLRenderStages afterStages = MTLRenderStageFragment ) const noexcept {
		if ( resources != nullptr && !deferEndSync ) {
			resources->endSync( enc, afterStages );
		}
	}

	void beginSync( id<MTLBlitCommandEncoder> enc ) const noexcept {
		if ( resources != nullptr ) {
			resources->beginSync( enc );
		}
	}

	void endSync( id<MTLBlitCommandEncoder> enc ) const noexcept {
		if ( resources != nullptr && !deferEndSync ) {
			resources->endSync( enc );
		}
	}
};

struct EngineFrameContext {
	uint64_t frameTicket = 0ull;
	uint64_t sceneFrameIndex = 0ull;
	uint32_t slotIndex = kFrameSyncInvalidSlot;
	double dtSec = 0.0;
	double elapsedSec = 0.0;
	EngineCameraView camera{};
	const EngineFrameInput* frameInput = nullptr;
	const EngineFrameUniforms* uniforms = nullptr;
	FrameSyncAllocation uniformAlloc{};
	FrameSyncAllocation summaryReadbackAlloc{};
	// Resolved live GpuScene.h buffers (direct zero-copy Metal buffers or UMA ring uploads).
	id<MTLBuffer> gpuInstanceBuffer = nil;
	uint64_t gpuInstanceOffset = 0ull;
	uint32_t gpuInstanceCount = 0u;
	id<MTLBuffer> gpuMaterialBuffer = nil;
	uint64_t gpuMaterialOffset = 0ull;
	uint32_t gpuMaterialCount = 0u;
	id<MTLBuffer> gpuLightBuffer = nil;
	uint64_t gpuLightOffset = 0ull;
	uint32_t gpuLightCount = 0u;
	id<MTLBuffer> gpuVisibleRefsBuffer = nil;
	id<MTLBuffer> gpuComplexVisibleRefsBuffer = nil;
	id<MTLBuffer> gpuSimpleIndirectDrawsBuffer = nil;
	id<MTLBuffer> gpuComplexIndirectDrawsBuffer = nil;
	id<MTLBuffer> gpuSimpleSummaryArgsBuffer = nil;
	id<MTLBuffer> gpuComplexSummaryArgsBuffer = nil;
	id<MTLBuffer> gpuSimplePhaseRangeBuffer = nil;
	id<MTLBuffer> gpuComplexPhaseRangeBuffer = nil;
	id<MTLBuffer> gpuInstanceClusterRemapBuffer = nil;
	id<MTLBuffer> gpuRemapDispatchArgsBuffer = nil;
	id<MTLBuffer> gpuSceneCountersBuffer = nil;
	bool hasAttachedGpuScene = false;
	// Mutable TLAS / BLAS pointers so AsyncComputePrepass producers (e.g. UnifiedSceneTlasManager)
	// can publish an updated scene TLAS directly into Shadows within the same frame.
	id<MTLAccelerationStructure> __strong* activeSceneTlas = nullptr;
	NSArray<id<MTLAccelerationStructure>>* __strong* activeSceneBlasList = nullptr;
	// Optional directional raster shadow map published by an active geometry producer (e.g. VisBuffer)
	// so Shadows resolves real PCF directional shadows completely independent of hardware ray tracing!
	id<MTLTexture> __strong* activeDirectionalShadowMap = nullptr;
	simd_float4x4* activeDirectionalShadowViewProj = nullptr;
	simd_float4x4 suggestedDirectionalShadowViewProj = matrix_identity_float4x4;
	id<MTLBuffer> standardMeshVertexBuffer = nil;
	uint64_t standardMeshVertexOffset = 0ull;
	id<MTLBuffer> standardMeshIndexBuffer = nil;
	uint64_t standardMeshIndexOffset = 0ull;
	std::span<const StandardMeshDrawBatch> standardMeshDraws{};
	id<MTLBuffer> asyncComputeBuffer = nil;
	uint32_t asyncComputeWordCount = 0u;
	uint64_t* pendingAsyncComputeTicket = nullptr;
	bool* asyncWaitFailed = nullptr;
	bool* stageContractFailed = nullptr;
	EngineFrameRendererError* stageFailCode = nullptr;
	uint32_t* writtenAttachmentMask = nullptr;
	engine::materials::ICompiledMaterialProvider* compiledMaterialProvider = nullptr;
	const uint32_t* activeMaterialIds = nullptr;
	const uint32_t* activeMaterialFlags = nullptr;
	uint32_t activeMaterialCount = 0u;
	FrameSyncRing* syncRing = nullptr;
	RenderGraphExecutionContext* graphExec = nullptr;

	// Current & previous frame matrices (world cm -> Reversed-Z clip) and persistent temporal history textures.
	simd_float4x4 viewProj = matrix_identity_float4x4;
	simd_float4x4 prevViewProj = matrix_identity_float4x4;
	simd_float4x4 invViewProj = matrix_identity_float4x4;
	id<MTLTexture> historyColorTexture = nil;
	id<MTLTexture> prevDepthTexture = nil;
	id<MTLTexture> nextHistoryColorTexture = nil;
	id<MTLTexture> nextPrevDepthTexture = nil;
	id<MTLTexture> albedoTextureArray = nil;
	id<MTLTexture> externalUiTexture = nil;
	bool historyValid = false;

	graph::TextureHandle hDepth{};
	graph::TextureHandle hGBufferA{};
	graph::TextureHandle hGBufferB{};
	graph::TextureHandle hMotion{};
	graph::TextureHandle hShadowMask{};
	graph::TextureHandle hDirectLight{};
	graph::TextureHandle hGiRadiance{};
	graph::TextureHandle hReflections{};
	graph::TextureHandle hAtmosphere{};
	graph::TextureHandle hOitVfx{};
	graph::TextureHandle hHdrScene{};
	graph::TextureHandle hOpticsHdr{};
	graph::TextureHandle hTaaOutput{};
	graph::TextureHandle hLdrPresent{};
	graph::TextureHandle hUiColor{};
	graph::TextureHandle hOutput{};

	[[nodiscard]] FrameSyncRing& ring() const noexcept { return *syncRing; }
	[[nodiscard]] RenderGraphExecutionContext& exec() const noexcept { return *graphExec; }
	[[nodiscard]] uint32_t attachmentBitFor( graph::TextureHandle h ) const noexcept {
		if ( !h.valid() ) {
			return kAttachBitNone;
		}
		if ( h == hDepth ) return kAttachBitDepth;
		if ( h == hGBufferA ) return kAttachBitGBufferA;
		if ( h == hGBufferB ) return kAttachBitGBufferB;
		if ( h == hMotion ) return kAttachBitMotion;
		if ( h == hShadowMask ) return kAttachBitShadowMask;
		if ( h == hDirectLight ) return kAttachBitDirectLight;
		if ( h == hGiRadiance ) return kAttachBitGiRadiance;
		if ( h == hReflections ) return kAttachBitReflections;
		if ( h == hAtmosphere ) return kAttachBitAtmosphere;
		if ( h == hOitVfx ) return kAttachBitOitVfx;
		if ( h == hHdrScene ) return kAttachBitHdrScene;
		if ( h == hOpticsHdr ) return kAttachBitOpticsHdr;
		if ( h == hTaaOutput ) return kAttachBitTaaOutput;
		if ( h == hLdrPresent ) return kAttachBitLdrPresent;
		if ( h == hUiColor ) return kAttachBitUiColor;
		if ( h == hOutput ) return kAttachBitOutput;
		return kAttachBitNone;
	}
	void markAttachmentBitsWritten( uint32_t bits ) const noexcept {
		if ( writtenAttachmentMask != nullptr ) {
			*writtenAttachmentMask |= bits;
		}
	}
	void markAttachmentWritten( graph::TextureHandle h ) const noexcept {
		markAttachmentBitsWritten( attachmentBitFor( h ) );
	}
	void failStage( EngineFrameRendererError code ) const noexcept {
		if ( stageFailCode != nullptr ) {
			*stageFailCode = code;
		}
		if ( stageContractFailed != nullptr ) {
			*stageContractFailed = true;
		}
	}
	[[nodiscard]] bool wasAttachmentWritten( graph::TextureHandle h ) const noexcept {
		const uint32_t bit = attachmentBitFor( h );
		return bit != kAttachBitNone && writtenAttachmentMask != nullptr &&
			   ( ( *writtenAttachmentMask & bit ) == bit );
	}
	// Idempotent GPU-side ordering barrier for stage/custom callbacks reading asyncComputeBuffer
	// before Present (which otherwise waits lazily right before Present to maximize async overlap).
	[[nodiscard]] bool waitForAsyncCompute() const noexcept {
		if ( pendingAsyncComputeTicket == nullptr || *pendingAsyncComputeTicket == 0ull ) {
			return true;
		}
		if ( syncRing == nullptr || graphExec == nullptr || graphExec->commandBuffer == nil ) {
			if ( asyncWaitFailed != nullptr ) {
				*asyncWaitFailed = true;
			}
			return false;
		}
		if ( !syncRing->waitComputeOnGraphics( graphExec->commandBuffer, *pendingAsyncComputeTicket ) ) {
			if ( asyncWaitFailed != nullptr ) {
				*asyncWaitFailed = true;
			}
			return false;
		}
		*pendingAsyncComputeTicket = 0ull;
		return true;
	}
	[[nodiscard]] id<MTLTexture> texture( graph::TextureHandle h ) const noexcept {
		return graphExec != nullptr ? graphExec->texture( h ) : nil;
	}
};

// Note: All built-in Metal 3.1 compute kernels live authoritatively in
// `OrraMetal/Engine/Render/EngineFrameRenderer.metal` (single source of truth;
// zero duplicated placeholder MSL embedded in this header).

// Composable RenderGraph-driven master frame renderer binding RenderGraph (untracked
// placement MTLHeap aliasing + all-readers MTLFence sync), FrameSyncRing (64-bit
// MTLSharedEvent timelines + UMA bump arena + async readback + Graphics<->AsyncCompute
// handoff), FramePacer, and ShaderPipelineStreamer (AOT metallib + MTLBinaryArchive).
class EngineFrameRenderer {
public:
	using StageCallback = graph::SmallCallable<void( const EngineFrameContext& ), 256>;
	using FrontierStageHookFn = StageCallback;
	using CustomPassSetupFn = graph::SmallCallable<void( graph::PassBuilder&, const EngineFrameTargets& ), 256>;
	using CustomPassExecFn = graph::SmallCallable<void( const EngineFrameContext& ), 256>;

private:
	enum class BuiltinKernel : uint8_t {
		ClearSkyMotion = 0,
		ClearEmptyScene,
		ShadowsHwRt,
		ShadowsEmptyScene,
		BaselineShadowMapResolve,
		DirectLighting,
		GiRadiance,
		Reflections,
		Atmosphere,
		CoupledOitVfx,
		HdrCompose,
		CinemaOptics,
		TaaUpscale,
		HdrGrading,
		UiOverlay,
		PresentSummary,
		Present,
		Count,
	};

	static constexpr size_t kBuiltinKernelCount = static_cast<size_t>( BuiltinKernel::Count );

	struct CustomPassEntry {
		std::array<char, 64> name{};
		CustomPassSetupFn setup{};
		CustomPassExecFn exec{};
		bool active = false;
	};

	struct FrontierHookSlot {
		std::array<char, 64> label{};
		FrontierSubsystemKind subsystem = FrontierSubsystemKind::Custom;
		FrontierStageHookMode mode = FrontierStageHookMode::AugmentAfterBuiltin;
		FrontierStageHookFn callback{};
		uint32_t generation = 0u;
		uint64_t totalInvocations = 0ull;
		double lastCpuEncodeUs = 0.0;
		bool active = false;
		bool ranLastFrame = false;
	};

	EngineFrameRendererConfig cfg_{};
	id<MTLDevice> device_ = nil;
	FrameSyncRing syncRing_{};
	FramePacer pacer_{};
	graph::RenderGraph renderGraph_{};
	engine::streaming::ShaderPipelineStreamer ownedStreamer_{};
	engine::streaming::ShaderPipelineStreamer* activeStreamer_ = nullptr;

	std::array<id<MTLComputePipelineState>, kBuiltinKernelCount> builtinPsos_{};
	std::string builtinShaderLibName_{};
	id<MTLLibrary> builtinShaderLib_ = nil;
	id<MTLRenderPipelineState> baselineMeshPso_ = nil;
	id<MTLRenderPipelineState> baselineMeshWithMatIdPso_ = nil;
	id<MTLRenderPipelineState> baselineShadowPso_ = nil;
	id<MTLDepthStencilState> baselineRevZDepthState_ = nil;
	id<MTLTexture> baselineHardwareDepthTex_ = nil;
	id<MTLTexture> compiledMatAuxTex_ = nil;
	id<MTLFence> compiledMatHandoverFence_ = nil;
	id<MTLTexture> baselineShadowMapTex_ = nil;
	uint32_t baselineDepthWidth_ = 0u;
	uint32_t baselineDepthHeight_ = 0u;
	uint32_t compiledMatAuxWidth_ = 0u;
	uint32_t compiledMatAuxHeight_ = 0u;
	MTLPixelFormat baselineDepthColorFmt_ = MTLPixelFormatInvalid;
	MTLPixelFormat baselineWithMatDepthColorFmt_ = MTLPixelFormatInvalid;
	engine::materials::ICompiledMaterialProvider* compiledMaterialProvider_ = nullptr;
	std::vector<uint32_t> activeMaterialIdsScratch_{};
	std::vector<uint32_t> activeMaterialFlagsScratch_{};
	simd_float4x4 activeBaselineShadowVp_ = matrix_identity_float4x4;
	std::array<StageCallback, kEngineRenderStageCount> stageCallbacks_{};
	std::array<std::array<FrontierHookSlot, kEngineFrameMaxFrontierHooksPerStage>, kEngineRenderStageCount>
		frontierHooks_{};
	std::array<uint32_t, kEngineRenderStageCount> frontierHookCounts_{};
	uint32_t totalFrontierHooks_ = 0u;
	uint32_t nextFrontierHookGen_ = 1u;
	uint64_t cumulativeFrontierHookInvocations_ = 0ull;
	FrontierFrameTelemetry activeFrontierTelemetry_{};
	FrontierFrameTelemetry lastFrontierTelemetry_{};
	std::vector<CustomPassEntry> customPasses_{};

	id<MTLTexture> dummyReadTex_ = nil;
	id<MTLTexture> dummyAlbedoTexArray_ = nil;
	id<MTLBuffer> dummyLightBuf_ = nil;

	// Persistent ping-pong temporal history (HDR color + Reversed-Z depth) with explicit cut/FOV/resize invalidation.
	std::array<id<MTLTexture>, 2> taaHistoryColor_{};
	std::array<id<MTLTexture>, 2> taaHistoryDepth_{};
	uint32_t taaHistoryReadIndex_ = 0u;
	uint32_t taaHistoryWidth_ = 0u;
	uint32_t taaHistoryHeight_ = 0u;
	bool temporalHistoryValid_ = false;
	std::atomic<bool> asyncHistoryInvalidated_{ false };
	uint64_t temporalHistoryResetCount_ = 0ull;
	simd_float4x4 prevFrameViewProj_ = matrix_identity_float4x4;
	simd_float2 prevFrameJitterPx_{ 0.0f, 0.0f };
	float prevFrameFovDeg_ = 0.0f;

	// Fused builtin compute encoder state (collapses consecutive pure-compute stages into 1 encoder).
	id<MTLComputeCommandEncoder> activeComputeEnc_ = nil;
	std::array<uint64_t, 4> activeEncSignaledFences_{};
	std::array<uint64_t, 4> activeEncPendingBarrierFences_{};
	bool activeEncHasDispatched_ = false;

	uint64_t prevGraphicsReadyTicket_ = 0ull;
	uint64_t activeAsyncComputeTicket_ = 0ull;
	bool activeAsyncWaitFailed_ = false;
	bool activeStageContractFailed_ = false;
	EngineFrameRendererError activeStageFailCode_ = EngineFrameRendererError::MissingStageAttachmentWrite;
	bool activeUsedHwRtShadows_ = false;
	ShadowBackendUsed activeShadowBackendUsed_ = ShadowBackendUsed::None;
	RayTracingCapabilityReport rtCapability_{};
	uint32_t activeWrittenAttachmentMask_ = 0u;
	id<MTLAccelerationStructure> activeSceneTlas_ = nil;
	NSArray<id<MTLAccelerationStructure>>* activeSceneBlasList_ = nil;
	bool usedAotMetallib_ = false;
	bool usedBinaryArchive_ = false;
	bool initialized_ = false;
	graph::TextureFormat depthFormat_ = graph::TextureFormat::R32Float;

	// Active-frame ephemeral state stored inline so RenderGraph pass lambdas stay <= 16 bytes (0 allocs).
	EngineFrameTargets activeTargets_{};
	EngineFrameUniforms activeUniforms_{};
	EngineFrameContext activeFrameCtx_{};
	RenderGraphExecutionContext activeGraphExec_{};
	id<MTLTexture> activeExternalShadowMap_ = nil;
	simd_float4x4 activeExternalShadowVp_ = matrix_identity_float4x4;

	[[nodiscard]] id<MTLTexture> nonNullReadTex( const graph::PassResources& r,
												 graph::TextureHandle h ) const noexcept {
		id<MTLTexture> t = r.texture( h );
		return t != nil ? t : dummyReadTex_;
	}

	static void dispatch2D( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso, uint32_t width,
							uint32_t height ) noexcept {
		const NSUInteger w = std::max<NSUInteger>( 1u, width );
		const NSUInteger h = std::max<NSUInteger>( 1u, height );
		const NSUInteger tgW = std::min<NSUInteger>( 16u, pso.threadExecutionWidth );
		const NSUInteger tgH =
			std::max<NSUInteger>( 1u, std::min<NSUInteger>( 16u, pso.maxTotalThreadsPerThreadgroup /
																	 std::max<NSUInteger>( 1u, tgW ) ) );
		[enc dispatchThreads:MTLSizeMake( w, h, 1 ) threadsPerThreadgroup:MTLSizeMake( tgW, tgH, 1 )];
	}

	static void dispatch1D( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso,
							uint32_t count ) noexcept {
		const NSUInteger n = std::max<NSUInteger>( 1u, count );
		const NSUInteger tg = std::min<NSUInteger>( 256u, pso.maxTotalThreadsPerThreadgroup );
		[enc dispatchThreads:MTLSizeMake( n, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( tg, 1, 1 )];
	}

	[[nodiscard]] static bool expandShaderIncludes( const std::filesystem::path& filePath,
													const std::filesystem::path& orraRoot,
													std::vector<std::string>& visited,
													std::string& outSrc,
													uint32_t depth = 0u ) {
		if ( depth > 16u ) {
			return false;
		}
		std::error_code ec{};
		const std::filesystem::path canonical = std::filesystem::weakly_canonical( filePath, ec );
		const std::string key = ec ? filePath.lexically_normal().string() : canonical.string();
		if ( std::find( visited.begin(), visited.end(), key ) != visited.end() ) {
			return true;
		}
		visited.push_back( key );

		std::ifstream file( filePath );
		if ( !file ) {
			return false;
		}
		std::string line{};
		while ( std::getline( file, line ) ) {
			if ( !line.empty() && line.back() == '\r' ) {
				line.pop_back();
			}
			std::string_view sv( line );
			while ( !sv.empty() && ( sv.front() == ' ' || sv.front() == '\t' ) ) {
				sv.remove_prefix( 1u );
			}
			if ( sv.starts_with( "#pragma once" ) ) {
				continue;
			}
			if ( sv.starts_with( "#include" ) ) {
				std::string_view rest = sv.substr( 8u );
				while ( !rest.empty() && ( rest.front() == ' ' || rest.front() == '\t' ) ) {
					rest.remove_prefix( 1u );
				}
				if ( !rest.empty() && rest.front() == '"' ) {
					rest.remove_prefix( 1u );
					const size_t q = rest.find( '"' );
					if ( q != std::string_view::npos && q > 0u ) {
						const std::string rel( rest.substr( 0u, q ) );
						std::filesystem::path incPath = filePath.parent_path() / rel;
						if ( !std::filesystem::exists( incPath, ec ) ) {
							incPath = orraRoot / rel;
						}
						if ( !std::filesystem::exists( incPath, ec ) ) {
							return false;
						}
						if ( !expandShaderIncludes( incPath, orraRoot, visited, outSrc, depth + 1u ) ) {
							return false;
						}
						outSrc.push_back( '\n' );
						continue;
					}
				}
			}
			outSrc.append( line );
			outSrc.push_back( '\n' );
		}
		return true;
	}

	[[nodiscard]] static std::string loadBuiltinShaderSource() {
		const std::array<std::pair<std::filesystem::path, std::filesystem::path>, 3> candidates = { {
			{ std::filesystem::path( __FILE__ ).parent_path() / "EngineFrameRenderer.metal",
			  std::filesystem::path( __FILE__ ).parent_path().parent_path().parent_path() },
			{ std::filesystem::path( "OrraMetal/Engine/Render/EngineFrameRenderer.metal" ),
			  std::filesystem::path( "OrraMetal" ) },
			{ std::filesystem::path( "Engine/Render/EngineFrameRenderer.metal" ), std::filesystem::current_path() },
		} };
		for ( const auto& [shaderPath, rootPath] : candidates ) {
			std::error_code ec{};
			if ( !std::filesystem::exists( shaderPath, ec ) ) {
				continue;
			}
			std::vector<std::string> visited{};
			std::string expanded{};
			expanded.reserve( 65536u );
			if ( expandShaderIncludes( shaderPath, rootPath, visited, expanded ) && !expanded.empty() ) {
				return expanded;
			}
		}
		return {};
	}

	[[nodiscard]] bool ensureTemporalHistoryTextures() noexcept {
		if ( device_ == nil ) {
			return false;
		}
		const MTLPixelFormat colorFmt =
			cfg_.hdrFormatFp16 ? MTLPixelFormatRGBA16Float : MTLPixelFormatRG11B10Float;
		if ( taaHistoryWidth_ == cfg_.renderWidth && taaHistoryHeight_ == cfg_.renderHeight &&
			 taaHistoryColor_[0] != nil && taaHistoryColor_[1] != nil &&
			 taaHistoryColor_[0].pixelFormat == colorFmt &&
			 taaHistoryDepth_[0] != nil && taaHistoryDepth_[1] != nil ) {
			return true;
		}
		taaHistoryColor_.fill( nil );
		taaHistoryDepth_.fill( nil );
		for ( uint32_t i = 0u; i < 2u; ++i ) {
			MTLTextureDescriptor* cd =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:colorFmt
																   width:cfg_.renderWidth
																  height:cfg_.renderHeight
															   mipmapped:NO];
			cd.storageMode = MTLStorageModePrivate;
			cd.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			taaHistoryColor_[i] = [device_ newTextureWithDescriptor:cd];

			MTLTextureDescriptor* dd =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
																   width:cfg_.renderWidth
																  height:cfg_.renderHeight
															   mipmapped:NO];
			dd.storageMode = MTLStorageModePrivate;
			dd.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			taaHistoryDepth_[i] = [device_ newTextureWithDescriptor:dd];
			if ( taaHistoryColor_[i] == nil || taaHistoryDepth_[i] == nil ) {
				taaHistoryColor_.fill( nil );
				taaHistoryDepth_.fill( nil );
				taaHistoryWidth_ = 0u;
				taaHistoryHeight_ = 0u;
				return false;
			}
			taaHistoryColor_[i].label =
				[NSString stringWithFormat:@"OrraMetal.EngineFrameRenderer.TaaHistoryColor.%u", i];
			taaHistoryDepth_[i].label =
				[NSString stringWithFormat:@"OrraMetal.EngineFrameRenderer.TaaHistoryDepth.%u", i];
		}
		taaHistoryWidth_ = cfg_.renderWidth;
		taaHistoryHeight_ = cfg_.renderHeight;
		if ( temporalHistoryValid_ ) {
			temporalHistoryResetCount_ += 1ull;
		}
		temporalHistoryValid_ = false;
		return true;
	}

	[[nodiscard]] static uint32_t requiredOutputAttachmentBits( EngineRenderStage stage ) noexcept {
		switch ( stage ) {
			case EngineRenderStage::GpuVisibility:
				return kAttachBitMotion;
			case EngineRenderStage::DepthAndGBuffer:
				return kAttachBitDepth | kAttachBitGBufferA | kAttachBitGBufferB | kAttachBitMotion;
			case EngineRenderStage::Shadows:
				return kAttachBitShadowMask;
			case EngineRenderStage::DirectLighting:
				return kAttachBitDirectLight;
			case EngineRenderStage::GiRadiance:
				return kAttachBitGiRadiance;
			case EngineRenderStage::Reflections:
				return kAttachBitReflections;
			case EngineRenderStage::AtmosphereAndClouds:
				return kAttachBitAtmosphere;
			case EngineRenderStage::CoupledOitVfx:
				return kAttachBitOitVfx;
			case EngineRenderStage::HdrCompose:
				return kAttachBitHdrScene;
			case EngineRenderStage::CinemaOptics:
				return kAttachBitOpticsHdr;
			case EngineRenderStage::TaaAndUpscale:
				return kAttachBitTaaOutput;
			case EngineRenderStage::HdrGradingAndScopes:
				return kAttachBitLdrPresent;
			case EngineRenderStage::UiOverlay:
				return kAttachBitUiColor;
			case EngineRenderStage::Present:
				return kAttachBitOutput;
			case EngineRenderStage::AsyncComputePrepass:
			case EngineRenderStage::ViewDependentStreaming:
			case EngineRenderStage::Count:
				return kAttachBitNone;
		}
		return kAttachBitNone;
	}

	[[nodiscard]] static const char* builtinKernelName( BuiltinKernel k ) noexcept {
		static constexpr std::array<const char*, kBuiltinKernelCount> kFnNames = {
			"orraClearSkyMotionPass",	"orraClearEmptyScenePass", "orraShadowsHwRtPass",
			"orraShadowsEmptyScenePass", "orraBaselineShadowMapResolvePass", "orraDirectLightingPass",
			"orraGiRadiancePass",		"orraReflectionsPass",	   "orraAtmospherePass",
			"orraCoupledOitVfxPass",	"orraHdrComposePass",	   "orraCinemaOpticsPass",
			"orraTaaUpscalePass",		"orraHdrGradingPass",	   "orraUiOverlayPass",
			"orraPresentSummaryPass",	"orraPresentPass",
		};
		return kFnNames[static_cast<size_t>( k )];
	}

	[[nodiscard]] bool isBuiltinKernelNeededForConfig( BuiltinKernel k ) const noexcept {
		switch ( k ) {
			case BuiltinKernel::ClearSkyMotion:
				return cfg_.enableGpuVisibility;
			case BuiltinKernel::ClearEmptyScene:
			case BuiltinKernel::DirectLighting:
			case BuiltinKernel::HdrCompose:
			case BuiltinKernel::PresentSummary:
			case BuiltinKernel::Present:
				return true;
			case BuiltinKernel::ShadowsHwRt:
				return cfg_.enableShadows && cfg_.enableHardwareRayTracing && ( device_ != nil ) &&
					   [device_ supportsRaytracing];
			case BuiltinKernel::ShadowsEmptyScene:
				return cfg_.enableShadows;
			case BuiltinKernel::BaselineShadowMapResolve:
				return false; // Compiled lazily ONLY when standard baseline mesh shadow map is actually used!
			case BuiltinKernel::GiRadiance:
			case BuiltinKernel::Reflections:
				return cfg_.enableGiAndReflections;
			case BuiltinKernel::Atmosphere:
				return cfg_.enableAtmosphereAndClouds;
			case BuiltinKernel::CoupledOitVfx:
				return cfg_.enableCoupledOitVfx;
			case BuiltinKernel::CinemaOptics:
				return cfg_.enableCinemaOptics;
			case BuiltinKernel::TaaUpscale:
				return cfg_.enableTaaAndUpscale;
			case BuiltinKernel::HdrGrading:
				return cfg_.enableHdrGradingAndScopes;
			case BuiltinKernel::UiOverlay:
				return cfg_.enableUiOverlay;
			case BuiltinKernel::Count:
				return false;
		}
		return false;
	}

	[[nodiscard]] id<MTLComputePipelineState> ensureBuiltinKernelPso( BuiltinKernel k ) noexcept {
		const size_t idx = static_cast<size_t>( k );
		if ( idx >= kBuiltinKernelCount ) {
			return nil;
		}
		if ( builtinPsos_[idx] != nil ) {
			return builtinPsos_[idx];
		}
		if ( activeStreamer_ == nullptr || builtinShaderLibName_.empty() ) {
			return nil;
		}
		engine::streaming::ComputePsoDesc desc{};
		desc.libraryName = builtinShaderLibName_;
		desc.functionName = builtinKernelName( k );
		auto psoHandle = activeStreamer_->compileTier0Compute( desc, false );
		if ( !psoHandle ) {
			return nil;
		}
		const auto resolved = activeStreamer_->resolveCompute( psoHandle.value() );
		builtinPsos_[idx] = resolved.pipeline;
		return builtinPsos_[idx];
	}

	[[nodiscard]] bool ensureBaselineRasterPipelines( MTLPixelFormat depthColorFmt ) noexcept {
		if ( device_ == nil ) {
			return false;
		}
		if ( baselineShaderLibrary() == nil ) {
			return false;
		}
		if ( baselineRevZDepthState_ == nil ) {
			MTLDepthStencilDescriptor* ds = [MTLDepthStencilDescriptor new];
			ds.depthCompareFunction = MTLCompareFunctionGreaterEqual; // Reversed-Z!
			ds.depthWriteEnabled = YES;
			baselineRevZDepthState_ = [device_ newDepthStencilStateWithDescriptor:ds];
			if ( baselineRevZDepthState_ == nil ) {
				return false;
			}
		}
		if ( baselineMeshPso_ == nil || baselineDepthColorFmt_ != depthColorFmt ) {
			id<MTLFunction> vfn = [builtinShaderLib_ newFunctionWithName:@"orraBaselineMeshVertex"];
			id<MTLFunction> ffn = [builtinShaderLib_ newFunctionWithName:@"orraBaselineMeshFragment"];
			if ( vfn == nil || ffn == nil ) {
				return false;
			}
			MTLRenderPipelineDescriptor* rp = [MTLRenderPipelineDescriptor new];
			rp.label = @"OrraMetal.EngineFrameRenderer.BaselineMeshMRT";
			rp.vertexFunction = vfn;
			rp.fragmentFunction = ffn;
			rp.colorAttachments[0].pixelFormat = depthColorFmt;
			rp.colorAttachments[1].pixelFormat = MTLPixelFormatRGBA8Unorm;
			rp.colorAttachments[2].pixelFormat = MTLPixelFormatRGBA16Float;
			rp.colorAttachments[3].pixelFormat = MTLPixelFormatRG16Float;
			rp.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
			NSError* err = nil;
			baselineMeshPso_ = [device_ newRenderPipelineStateWithDescriptor:rp error:&err];
			if ( baselineMeshPso_ == nil ) {
				return false;
			}
			baselineDepthColorFmt_ = depthColorFmt;
		}
		if ( baselineHardwareDepthTex_ == nil || baselineDepthWidth_ != cfg_.renderWidth ||
			 baselineDepthHeight_ != cfg_.renderHeight ) {
			MTLTextureDescriptor* dd =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
																   width:cfg_.renderWidth
																  height:cfg_.renderHeight
															   mipmapped:NO];
			dd.storageMode = MTLStorageModePrivate;
			dd.usage = MTLTextureUsageRenderTarget;
			baselineHardwareDepthTex_ = [device_ newTextureWithDescriptor:dd];
			if ( baselineHardwareDepthTex_ == nil ) {
				return false;
			}
			baselineHardwareDepthTex_.label = @"OrraMetal.EngineFrameRenderer.BaselineHwDepth";
			baselineDepthWidth_ = cfg_.renderWidth;
			baselineDepthHeight_ = cfg_.renderHeight;
		}
		return true;
	}

	// Lazily allocated ONLY when an opt-in ICompiledMaterialProvider is attached (0 B on ordinary clients!).
	[[nodiscard]] bool ensureCompiledMaterialAuxResources( MTLPixelFormat depthColorFmt ) noexcept {
		if ( device_ == nil || baselineShaderLibrary() == nil ) {
			return false;
		}
		if ( baselineMeshWithMatIdPso_ == nil || baselineWithMatDepthColorFmt_ != depthColorFmt ) {
			id<MTLFunction> vfn = [builtinShaderLib_ newFunctionWithName:@"orraBaselineMeshVertex"];
			id<MTLFunction> ffn = [builtinShaderLib_ newFunctionWithName:@"orraBaselineMeshWithMatIdFragment"];
			if ( vfn == nil || ffn == nil ) {
				return false;
			}
			MTLRenderPipelineDescriptor* rp = [MTLRenderPipelineDescriptor new];
			rp.label = @"OrraMetal.EngineFrameRenderer.BaselineMeshWithMatIdMRT";
			rp.vertexFunction = vfn;
			rp.fragmentFunction = ffn;
			rp.colorAttachments[0].pixelFormat = depthColorFmt;
			rp.colorAttachments[1].pixelFormat = MTLPixelFormatRGBA8Unorm;
			rp.colorAttachments[2].pixelFormat = MTLPixelFormatRGBA16Float;
			rp.colorAttachments[3].pixelFormat = MTLPixelFormatRG16Float;
			rp.colorAttachments[4].pixelFormat = MTLPixelFormatRGBA32Uint;
			rp.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
			NSError* err = nil;
			baselineMeshWithMatIdPso_ = [device_ newRenderPipelineStateWithDescriptor:rp error:&err];
			if ( baselineMeshWithMatIdPso_ == nil ) {
				return false;
			}
			baselineWithMatDepthColorFmt_ = depthColorFmt;
		}
		if ( compiledMatAuxTex_ == nil || compiledMatAuxWidth_ != cfg_.renderWidth ||
			 compiledMatAuxHeight_ != cfg_.renderHeight ) {
			MTLTextureDescriptor* ad =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Uint
																   width:cfg_.renderWidth
																  height:cfg_.renderHeight
															   mipmapped:NO];
			ad.storageMode = MTLStorageModePrivate;
			ad.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
			compiledMatAuxTex_ = [device_ newTextureWithDescriptor:ad];
			if ( compiledMatAuxTex_ == nil ) {
				return false;
			}
			compiledMatAuxTex_.label = @"OrraMetal.EngineFrameRenderer.CompiledMatAux";
			compiledMatAuxWidth_ = cfg_.renderWidth;
			compiledMatAuxHeight_ = cfg_.renderHeight;
		}
		if ( compiledMatHandoverFence_ == nil ) {
			compiledMatHandoverFence_ = [device_ newFence];
			if ( compiledMatHandoverFence_ == nil ) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] bool ensureBaselineShadowResources() noexcept {
		if ( device_ == nil || baselineShaderLibrary() == nil ) {
			return false;
		}
		if ( baselineRevZDepthState_ == nil ) {
			MTLDepthStencilDescriptor* ds = [MTLDepthStencilDescriptor new];
			ds.depthCompareFunction = MTLCompareFunctionGreaterEqual;
			ds.depthWriteEnabled = YES;
			baselineRevZDepthState_ = [device_ newDepthStencilStateWithDescriptor:ds];
			if ( baselineRevZDepthState_ == nil ) {
				return false;
			}
		}
		if ( baselineShadowPso_ == nil ) {
			id<MTLFunction> vfn = [builtinShaderLib_ newFunctionWithName:@"orraBaselineShadowVertex"];
			if ( vfn == nil ) {
				return false;
			}
			MTLRenderPipelineDescriptor* rp = [MTLRenderPipelineDescriptor new];
			rp.label = @"OrraMetal.EngineFrameRenderer.BaselineShadowMap";
			rp.vertexFunction = vfn;
			rp.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
			NSError* err = nil;
			baselineShadowPso_ = [device_ newRenderPipelineStateWithDescriptor:rp error:&err];
			if ( baselineShadowPso_ == nil ) {
				return false;
			}
		}
		if ( baselineShadowMapTex_ == nil ) {
			MTLTextureDescriptor* sd =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
																   width:1024u
																  height:1024u
															   mipmapped:NO];
			sd.storageMode = MTLStorageModePrivate;
			sd.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
			baselineShadowMapTex_ = [device_ newTextureWithDescriptor:sd];
			if ( baselineShadowMapTex_ == nil ) {
				return false;
			}
			baselineShadowMapTex_.label = @"OrraMetal.EngineFrameRenderer.BaselineShadowMap";
		}
		return ensureBuiltinKernelPso( BuiltinKernel::BaselineShadowMapResolve ) != nil;
	}

	[[nodiscard]] id<MTLLibrary> baselineShaderLibrary() noexcept {
		if ( builtinShaderLib_ != nil ) {
			return builtinShaderLib_;
		}
		if ( device_ == nil ) {
			return nil;
		}
		if ( usedAotMetallib_ && !cfg_.aotMetallibPath.empty() ) {
			NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:cfg_.aotMetallibPath.c_str()]];
			builtinShaderLib_ = [device_ newLibraryWithURL:url error:nil];
		}
		if ( builtinShaderLib_ == nil ) {
			const std::string src = loadBuiltinShaderSource();
			if ( !src.empty() ) {
				MTLCompileOptions* opts = [MTLCompileOptions new];
				if ( @available( macOS 14.0, * ) ) {
					opts.languageVersion = MTLLanguageVersion3_1;
				}
				NSError* err = nil;
				builtinShaderLib_ = [device_ newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
														  options:opts
															error:&err];
			}
		}
		return builtinShaderLib_;
	}

	[[nodiscard]] simd_float4x4 computeBaselineShadowViewProj() const noexcept {
		simd_float3 sunDir = simd_length( activeFrameCtx_.camera.sunDirection ) > 1e-5f
								 ? simd_normalize( activeFrameCtx_.camera.sunDirection )
								 : simd_make_float3( 0.4f, 0.3f, 0.8660254f );
		// Mirror selectPrimaryShadowLightIndex on CPU so shadow map matches lighting 1:1.
		if ( activeFrameCtx_.frameInput != nullptr && !activeFrameCtx_.frameInput->gpuLights.empty() ) {
			float bestPower = -1.0f;
			uint32_t bestEnt = UINT32_MAX;
			for ( const auto& l : activeFrameCtx_.frameInput->gpuLights ) {
				if ( ( l.flags & ( scene::kGpuLightFlagEnabled | scene::kGpuLightFlagCastShadows ) ) !=
					 ( scene::kGpuLightFlagEnabled | scene::kGpuLightFlagCastShadows ) ) {
					continue;
				}
				const float p = std::max( l.colorIntensity.w, 0.0f ) *
								( 0.2126f * std::max( l.colorIntensity.x, 0.0f ) +
								  0.7152f * std::max( l.colorIntensity.y, 0.0f ) +
								  0.0722f * std::max( l.colorIntensity.z, 0.0f ) );
				if ( p > bestPower + 1e-5f || ( std::fabs( p - bestPower ) <= 1e-5f && l.entityIndex < bestEnt ) ) {
					bestPower = p;
					bestEnt = l.entityIndex;
					if ( l.kind == scene::kGpuLightDirectional ) {
						const simd_float3 d = -l.directionInnerCos.xyz;
						if ( simd_length( d ) > 1e-5f ) {
							sunDir = simd_normalize( d );
						}
					}
				}
			}
		}
		const simd_float3 focusCm = activeFrameCtx_.camera.positionCm() +
									simd_normalize( activeFrameCtx_.camera.forward ) * 400.0f;
		const simd_float3 lightFwd = -sunDir;
		const simd_float3 upRef = ( std::fabs( lightFwd.z ) > 0.95f ) ? simd_make_float3( 1.0f, 0.0f, 0.0f )
																	  : simd_make_float3( 0.0f, 0.0f, 1.0f );
		const simd_float3 right = simd_normalize( simd_cross( lightFwd, upRef ) );
		const simd_float3 up = simd_normalize( simd_cross( right, lightFwd ) );
		const simd_float3 eye = focusCm - lightFwd * 1500.0f;
		const simd_float4x4 view{
			simd_make_float4( right.x, up.x, lightFwd.x, 0.0f ),
			simd_make_float4( right.y, up.y, lightFwd.y, 0.0f ),
			simd_make_float4( right.z, up.z, lightFwd.z, 0.0f ),
			simd_make_float4( -simd_dot( right, eye ), -simd_dot( up, eye ), -simd_dot( lightFwd, eye ), 1.0f ),
		};
		// Reversed-Z orthographic projection spanning [-1000, +1000] cm XY and [10, 4000] cm depth.
		const float invExtent = 1.0f / 1000.0f;
		const float nearCm = 10.0f;
		const float farCm = 4000.0f;
		const float a = -1.0f / ( farCm - nearCm );
		const float b = farCm / ( farCm - nearCm );
		const simd_float4x4 ortho{
			simd_make_float4( invExtent, 0.0f, 0.0f, 0.0f ),
			simd_make_float4( 0.0f, invExtent, 0.0f, 0.0f ),
			simd_make_float4( 0.0f, 0.0f, a, 0.0f ),
			simd_make_float4( 0.0f, 0.0f, b, 1.0f ),
		};
		return simd_mul( ortho, view );
	}

	[[nodiscard]] bool compileBuiltinPipelines( engine::streaming::ShaderPipelineStreamer& streamer ) {
		std::string libName = "OrraEngineFrameBuiltin";
		usedAotMetallib_ = false;
		builtinShaderLib_ = nil;

		if ( !cfg_.aotMetallibPath.empty() ) {
			NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:cfg_.aotMetallibPath.c_str()]];
			id<MTLLibrary> aotLib = [device_ newLibraryWithURL:url error:nil];
			bool allKernelsPresent =
				( aotLib != nil ) && ( [aotLib newFunctionWithName:@"orraEngineFrameAbiV3"] != nil );
			if ( allKernelsPresent ) {
				for ( size_t i = 0u; i < kBuiltinKernelCount; ++i ) {
					const char* fnName = builtinKernelName( static_cast<BuiltinKernel>( i ) );
					if ( [aotLib newFunctionWithName:[NSString stringWithUTF8String:fnName]] == nil ) {
						allKernelsPresent = false;
						break;
					}
				}
			}
			if ( allKernelsPresent && streamer.registerLibrary( "OrraEngineFrameAot", aotLib ) ) {
				libName = "OrraEngineFrameAot";
				builtinShaderLib_ = aotLib;
				usedAotMetallib_ = true;
			}
		}

		if ( !usedAotMetallib_ ) {
			const std::string shaderSrc = loadBuiltinShaderSource();
			if ( shaderSrc.empty() ) {
				return false;
			}
			auto srcRes = streamer.loadLibraryFromSource( libName, shaderSrc );
			if ( !srcRes ) {
				return false;
			}
		}

		builtinShaderLibName_ = libName;
		// Compile ONLY the built-in compute PSOs required by the active config (zero unneeded specialist PSOs!).
		for ( size_t i = 0u; i < kBuiltinKernelCount; ++i ) {
			const auto k = static_cast<BuiltinKernel>( i );
			if ( !isBuiltinKernelNeededForConfig( k ) ) {
				continue;
			}
			if ( ensureBuiltinKernelPso( k ) == nil ) {
				return false;
			}
		}
		return true;
	}

	static constexpr uint32_t kTrackedFenceLimit = 256u;

	static bool fenceBitTest( const std::array<uint64_t, 4>& bits, uint32_t fi ) noexcept {
		return fi < kTrackedFenceLimit && ( ( bits[fi >> 6u] & ( 1ull << ( fi & 63u ) ) ) != 0ull );
	}

	static void fenceBitSet( std::array<uint64_t, 4>& bits, uint32_t fi ) noexcept {
		if ( fi < kTrackedFenceLimit ) {
			bits[fi >> 6u] |= ( 1ull << ( fi & 63u ) );
		}
	}

	void flushActiveComputeEncoder() noexcept {
		if ( activeComputeEnc_ != nil ) {
			[activeComputeEnc_ endEncoding];
			activeComputeEnc_ = nil;
		}
		activeEncSignaledFences_.fill( 0ull );
		activeEncPendingBarrierFences_.fill( 0ull );
		activeEncHasDispatched_ = false;
	}

	id<MTLComputeCommandEncoder> acquireComputeEncoderForBuiltin( id<MTLCommandBuffer> cmd,
																  const graph::PassResources& r,
																  bool waitBeginSync,
																  bool allowFuse ) noexcept {
		if ( !allowFuse ) {
			flushActiveComputeEncoder();
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			if ( enc != nil && waitBeginSync ) {
				r.beginSync( enc );
			}
			return enc;
		}

		// If any wait fence exceeds the 256-bit inline tracker, close and open a fresh encoder.
		if ( activeComputeEnc_ != nil && waitBeginSync ) {
			for ( uint32_t i = 0u; i < r.waitFenceCount(); ++i ) {
				if ( r.waitFenceIndex( i ) >= kTrackedFenceLimit ) {
					flushActiveComputeEncoder();
					break;
				}
			}
		}

		if ( activeComputeEnc_ == nil ) {
			activeComputeEnc_ = [cmd computeCommandEncoder];
			activeEncSignaledFences_.fill( 0ull );
			activeEncPendingBarrierFences_.fill( 0ull );
			activeEncHasDispatched_ = false;
		}
		if ( activeComputeEnc_ == nil ) {
			return nil;
		}

		if ( waitBeginSync ) {
			bool needsIntraEncoderBarrier = false;
			for ( uint32_t i = 0u; i < r.waitFenceCount(); ++i ) {
				const uint32_t fi = r.waitFenceIndex( i );
				if ( fenceBitTest( activeEncSignaledFences_, fi ) ) {
					if ( fenceBitTest( activeEncPendingBarrierFences_, fi ) ) {
						needsIntraEncoderBarrier = true;
					}
				} else {
					r.waitSingleFence( activeComputeEnc_, fi );
				}
			}
			if ( needsIntraEncoderBarrier && activeEncHasDispatched_ ) {
				[activeComputeEnc_ memoryBarrierWithScope:MTLBarrierScopeBuffers | MTLBarrierScopeTextures];
				activeEncPendingBarrierFences_.fill( 0ull );
			}
		}
		return activeComputeEnc_;
	}

	void finishComputeEncoderForBuiltin( id<MTLComputeCommandEncoder> enc, const graph::PassResources& r,
										 bool signalEndSync, bool allowFuse ) noexcept {
		if ( enc == nil ) {
			return;
		}
		if ( !allowFuse ) {
			if ( signalEndSync ) {
				r.endSync( enc );
			}
			[enc endEncoding];
			return;
		}
		activeEncHasDispatched_ = true;
		if ( signalEndSync && r.hasSignalFence() ) {
			r.endSync( enc );
			const uint32_t sigFi = r.signalFenceIndex();
			if ( sigFi < kTrackedFenceLimit ) {
				fenceBitSet( activeEncSignaledFences_, sigFi );
				fenceBitSet( activeEncPendingBarrierFences_, sigFi );
			} else {
				flushActiveComputeEncoder();
			}
		}
	}

	void executeBuiltinStage( EngineRenderStage stage, id<MTLCommandBuffer> cmd,
							  const graph::PassResources& r, bool waitBeginSync = true,
							  bool signalEndSync = true, bool allowFuse = true ) noexcept {
		const auto& uAlloc = activeFrameCtx_.uniformAlloc;
		if ( !uAlloc.valid() ) {
			flushActiveComputeEncoder();
			return;
		}

		auto encodeCompute = [&]( BuiltinKernel k, auto&& bindFn ) {
			id<MTLComputePipelineState> pso = ensureBuiltinKernelPso( k );
			if ( pso == nil ) {
				flushActiveComputeEncoder();
				return;
			}
			id<MTLComputeCommandEncoder> enc =
				acquireComputeEncoderForBuiltin( cmd, r, waitBeginSync, allowFuse );
			if ( enc == nil ) {
				return;
			}
			[enc setComputePipelineState:pso];
			[enc setBuffer:uAlloc.buffer offset:static_cast<NSUInteger>( uAlloc.offsetBytes ) atIndex:0];
			bindFn( enc, pso );
			finishComputeEncoderForBuiltin( enc, r, signalEndSync, allowFuse );
		};

		const auto& t = activeTargets_;
		id<MTLBuffer> lightsBuf =
			activeFrameCtx_.gpuLightBuffer != nil ? activeFrameCtx_.gpuLightBuffer : dummyLightBuf_;
		const NSUInteger lightsOff =
			activeFrameCtx_.gpuLightBuffer != nil ? static_cast<NSUInteger>( activeFrameCtx_.gpuLightOffset ) : 0u;
		id<MTLTexture> extUi =
			activeFrameCtx_.externalUiTexture != nil ? activeFrameCtx_.externalUiTexture : dummyReadTex_;

		switch ( stage ) {
			case EngineRenderStage::ViewDependentStreaming: {
				// No synthetic residency table dispatch: real streaming executes via registered stage hooks.
				break;
			}
			case EngineRenderStage::GpuVisibility: {
				encodeCompute( BuiltinKernel::ClearSkyMotion,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> mot = r.texture( t.hMotion );
								   [enc setTexture:mot atIndex:0];
								   dispatch2D( enc, pso, static_cast<uint32_t>( mot.width ),
											   static_cast<uint32_t>( mot.height ) );
							   } );
				activeWrittenAttachmentMask_ |= kAttachBitMotion;
				break;
			}
			case EngineRenderStage::DepthAndGBuffer: {
				if ( !activeFrameCtx_.standardMeshDraws.empty() ) {
					if ( activeFrameCtx_.standardMeshVertexBuffer == nil ||
						 activeFrameCtx_.standardMeshIndexBuffer == nil ||
						 activeFrameCtx_.gpuInstanceBuffer == nil || activeFrameCtx_.gpuInstanceCount == 0u ) {
						flushActiveComputeEncoder();
						activeStageFailCode_ = EngineFrameRendererError::MissingGeometryProducer;
						activeStageContractFailed_ = true;
						break;
					}
					if ( activeFrameCtx_.gpuMaterialBuffer == nil || activeFrameCtx_.gpuMaterialCount == 0u ) {
						flushActiveComputeEncoder();
						activeStageFailCode_ = EngineFrameRendererError::MissingMaterialBinding;
						activeStageContractFailed_ = true;
						break;
					}
					bool invalidBatch = false;
					bool missingMaterial = false;
					for ( const StandardMeshDrawBatch& db : activeFrameCtx_.standardMeshDraws ) {
						if ( db.indexCount == 0u ) {
							continue;
						}
						if ( db.instanceIndex >= activeFrameCtx_.gpuInstanceCount ) {
							invalidBatch = true;
							break;
						}
						if ( activeFrameCtx_.frameInput != nullptr &&
							 db.instanceIndex < activeFrameCtx_.frameInput->gpuInstances.size() ) {
							const uint32_t matSlot =
								activeFrameCtx_.frameInput->gpuInstances[db.instanceIndex].materialSlotId;
							if ( matSlot >= activeFrameCtx_.gpuMaterialCount ) {
								missingMaterial = true;
								break;
							}
						}
					}
					if ( invalidBatch || missingMaterial ) {
						flushActiveComputeEncoder();
						activeStageFailCode_ = missingMaterial ? EngineFrameRendererError::MissingMaterialBinding
															   : EngineFrameRendererError::MissingGeometryProducer;
						activeStageContractFailed_ = true;
						break;
					}
					flushActiveComputeEncoder();
					id<MTLTexture> dep = r.texture( t.hDepth );
					id<MTLTexture> gbA = r.texture( t.hGBufferA );
					id<MTLTexture> gbB = r.texture( t.hGBufferB );
					id<MTLTexture> mot = r.texture( t.hMotion );
					if ( dep == nil || gbA == nil || gbB == nil || mot == nil ||
						 !ensureBaselineRasterPipelines( dep.pixelFormat ) ) {
						activeStageFailCode_ = EngineFrameRendererError::MissingGeometryProducer;
						activeStageContractFailed_ = true;
						break;
					}
					const bool useCompiledMats = ( compiledMaterialProvider_ != nullptr );
					if ( useCompiledMats && !ensureCompiledMaterialAuxResources( dep.pixelFormat ) ) {
						activeStageFailCode_ = EngineFrameRendererError::MissingMaterialBinding;
						activeStageContractFailed_ = true;
						break;
					}
					MTLRenderPassDescriptor* rpd = [MTLRenderPassDescriptor renderPassDescriptor];
					rpd.colorAttachments[0].texture = dep;
					rpd.colorAttachments[0].loadAction = MTLLoadActionClear;
					rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
					rpd.colorAttachments[0].clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 1.0 );
					rpd.colorAttachments[1].texture = gbA;
					rpd.colorAttachments[1].loadAction = MTLLoadActionClear;
					rpd.colorAttachments[1].storeAction = MTLStoreActionStore;
					rpd.colorAttachments[1].clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 0.0 );
					rpd.colorAttachments[2].texture = gbB;
					rpd.colorAttachments[2].loadAction = MTLLoadActionClear;
					rpd.colorAttachments[2].storeAction = MTLStoreActionStore;
					rpd.colorAttachments[2].clearColor = MTLClearColorMake( 0.0, 0.0, 1.0, 1.0 );
					rpd.colorAttachments[3].texture = mot;
					rpd.colorAttachments[3].loadAction =
						cfg_.enableGpuVisibility ? MTLLoadActionLoad : MTLLoadActionClear;
					rpd.colorAttachments[3].storeAction = MTLStoreActionStore;
					rpd.colorAttachments[3].clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 1.0 );
					if ( useCompiledMats ) {
						rpd.colorAttachments[4].texture = compiledMatAuxTex_;
						rpd.colorAttachments[4].loadAction = MTLLoadActionClear;
						rpd.colorAttachments[4].storeAction = MTLStoreActionStore;
						rpd.colorAttachments[4].clearColor =
							MTLClearColorMake( 0.0, 0.0, static_cast<double>( UINT32_MAX ), 0.0 );
					}
					rpd.depthAttachment.texture = baselineHardwareDepthTex_;
					rpd.depthAttachment.loadAction = MTLLoadActionClear;
					rpd.depthAttachment.storeAction = MTLStoreActionDontCare;
					rpd.depthAttachment.clearDepth = 0.0; // Reversed-Z far = 0.0!

					id<MTLRenderCommandEncoder> renc = [cmd renderCommandEncoderWithDescriptor:rpd];
					if ( renc == nil ) {
						activeStageFailCode_ = EngineFrameRendererError::GraphExecuteFailed;
						activeStageContractFailed_ = true;
						break;
					}
					if ( waitBeginSync ) {
						r.beginSync( renc, MTLRenderStageVertex | MTLRenderStageFragment );
					}
					[renc setRenderPipelineState:( useCompiledMats ? baselineMeshWithMatIdPso_ : baselineMeshPso_ )];
					[renc setDepthStencilState:baselineRevZDepthState_];
					[renc setCullMode:MTLCullModeNone];
					[renc setVertexBuffer:uAlloc.buffer
								   offset:static_cast<NSUInteger>( uAlloc.offsetBytes )
								  atIndex:0];
					[renc setVertexBuffer:activeFrameCtx_.standardMeshVertexBuffer
								   offset:static_cast<NSUInteger>( activeFrameCtx_.standardMeshVertexOffset )
								  atIndex:2];
					[renc setVertexBuffer:activeFrameCtx_.gpuInstanceBuffer
								   offset:static_cast<NSUInteger>( activeFrameCtx_.gpuInstanceOffset )
								  atIndex:3];
					[renc setFragmentBuffer:uAlloc.buffer
									 offset:static_cast<NSUInteger>( uAlloc.offsetBytes )
									atIndex:0];
					id<MTLBuffer> matBuf = activeFrameCtx_.gpuMaterialBuffer != nil
											   ? activeFrameCtx_.gpuMaterialBuffer
											   : dummyLightBuf_;
					const NSUInteger matOff = activeFrameCtx_.gpuMaterialBuffer != nil
												  ? static_cast<NSUInteger>( activeFrameCtx_.gpuMaterialOffset )
												  : 0u;
					[renc setFragmentBuffer:matBuf offset:matOff atIndex:1];
					id<MTLTexture> albArr = activeFrameCtx_.albedoTextureArray != nil
												? activeFrameCtx_.albedoTextureArray
												: dummyAlbedoTexArray_;
					[renc setFragmentTexture:albArr atIndex:0];

					for ( const StandardMeshDrawBatch& db : activeFrameCtx_.standardMeshDraws ) {
						if ( db.indexCount == 0u || db.instanceIndex >= activeFrameCtx_.gpuInstanceCount ) {
							continue;
						}
						BaselineDrawUniforms du{};
						du.instanceIndex = db.instanceIndex;
						du.vertexOffset = db.vertexOffset;
						[renc setVertexBytes:&du length:sizeof( du ) atIndex:1];
						const NSUInteger idxOff =
							static_cast<NSUInteger>( activeFrameCtx_.standardMeshIndexOffset ) +
							static_cast<NSUInteger>( db.indexOffset ) * sizeof( uint32_t );
						[renc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
										 indexCount:db.indexCount
										  indexType:MTLIndexTypeUInt32
										indexBuffer:activeFrameCtx_.standardMeshIndexBuffer
								  indexBufferOffset:idxOff];
					}
					if ( signalEndSync && !useCompiledMats ) {
						r.endSync( renc, MTLRenderStageFragment );
					}
					if ( useCompiledMats && compiledMatHandoverFence_ != nil ) {
						[renc updateFence:compiledMatHandoverFence_ afterStages:MTLRenderStageFragment];
					}
					[renc endEncoding];
					if ( useCompiledMats ) {
						// Declared MTLFence handoff from raster GBuffer -> tile-binned indirect compiled material shading.
						bool signaledGraphFence = false;
						engine::materials::CompiledMaterialFrameShadeDesc mdesc{};
						mdesc.commandBuffer = cmd;
						mdesc.gpuMaterialsBuf = activeFrameCtx_.gpuMaterialBuffer;
						mdesc.gpuMaterialsOffset = activeFrameCtx_.gpuMaterialOffset;
						mdesc.gpuMaterialCount = activeFrameCtx_.gpuMaterialCount;
						mdesc.activeMaterialIds = activeFrameCtx_.activeMaterialIds;
						mdesc.activeMaterialFlags = activeFrameCtx_.activeMaterialFlags;
						mdesc.activeMaterialCount = activeFrameCtx_.activeMaterialCount;
						mdesc.depthTex = dep;
						mdesc.matAuxTex = compiledMatAuxTex_;
						mdesc.gbufATex = gbA;
						mdesc.gbufBTex = gbB;
						mdesc.invViewProj = activeFrameCtx_.invViewProj;
						const simd_float3 camCm = activeFrameCtx_.camera.positionCm();
						mdesc.cameraPosCmAndTime =
							simd_make_float4( camCm.x, camCm.y, camCm.z, activeUniforms_.elapsedSec );
						mdesc.sunDirAndIntensity = activeUniforms_.sunDirAndIntensity;
						mdesc.width = static_cast<uint32_t>( gbA.width );
						mdesc.height = static_cast<uint32_t>( gbA.height );
						mdesc.frameSlotIndex = activeFrameCtx_.slotIndex;
						mdesc.waitFence = compiledMatHandoverFence_;
						mdesc.signalFence = signalEndSync ? r.signalFence() : nil;
						mdesc.outSignaledFence = &signaledGraphFence;
						if ( !compiledMaterialProvider_->encodeStandardGBufferMaterials( mdesc ) ) {
							activeStageFailCode_ = EngineFrameRendererError::MissingMaterialBinding;
							activeStageContractFailed_ = true;
							break;
						}
						if ( signaledGraphFence ) {
							r.markSignaled();
						} else if ( signalEndSync && r.hasSignalFence() ) {
							r.encodeEventBarrierAndMarkSignaled( cmd );
						}
					}
					activeWrittenAttachmentMask_ |=
						( kAttachBitDepth | kAttachBitGBufferA | kAttachBitGBufferB | kAttachBitMotion );
					break;
				}
				if ( activeUniforms_.instanceCount > 0u ) {
					// Zero proxy AABB fallback: non-empty scenes MUST supply standardMeshDraws or a geometry producer!
					flushActiveComputeEncoder();
					activeStageFailCode_ = EngineFrameRendererError::MissingGeometryProducer;
					activeStageContractFailed_ = true;
					break;
				}
				encodeCompute( BuiltinKernel::ClearEmptyScene,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> dep = r.texture( t.hDepth );
								   [enc setTexture:dep atIndex:0];
								   [enc setTexture:r.texture( t.hGBufferA ) atIndex:1];
								   [enc setTexture:r.texture( t.hGBufferB ) atIndex:2];
								   [enc setTexture:r.texture( t.hMotion ) atIndex:3];
								   dispatch2D( enc, pso, static_cast<uint32_t>( dep.width ),
											   static_cast<uint32_t>( dep.height ) );
							   } );
				activeWrittenAttachmentMask_ |=
					( kAttachBitDepth | kAttachBitGBufferA | kAttachBitGBufferB | kAttachBitMotion );
				break;
			}
			case EngineRenderStage::Shadows: {
				// Decoupled capability, policy, and resource construction:
				// Hardware ray tracing runs ONLY when explicitly opted-in via cfg_.enableHardwareRayTracing!
				// Software / raster directional shadow maps remain 100% available without hardware RT.
				if ( cfg_.enableHardwareRayTracing ) {
					if ( device_ == nil || ![device_ supportsRaytracing] ) {
						flushActiveComputeEncoder();
						activeStageFailCode_ = EngineFrameRendererError::HardwareRayTracingUnsupported;
						activeStageContractFailed_ = true;
						break;
					}
					if ( activeSceneTlas_ != nil ) {
						activeUsedHwRtShadows_ = true;
						activeShadowBackendUsed_ = rtCapability_.hardwareIntersectorSupported
													   ? ShadowBackendUsed::HardwareIntersectorRayTracing
													   : ShadowBackendUsed::MetalRayApiCompute;
						encodeCompute( BuiltinKernel::ShadowsHwRt,
									   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
										   id<MTLTexture> sh = r.texture( t.hShadowMask );
										   [enc setBuffer:lightsBuf offset:lightsOff atIndex:1];
										   [enc setAccelerationStructure:activeSceneTlas_ atBufferIndex:2];
										   if ( activeSceneBlasList_ != nil ) {
											   for ( id<MTLAccelerationStructure> blas in activeSceneBlasList_ ) {
												   if ( blas != nil ) {
													   [enc useResource:blas usage:MTLResourceUsageRead];
												   }
											   }
										   }
										   [enc setTexture:nonNullReadTex( r, t.hDepth ) atIndex:0];
										   [enc setTexture:nonNullReadTex( r, t.hGBufferB ) atIndex:1];
										   [enc setTexture:sh atIndex:2];
										   dispatch2D( enc, pso, static_cast<uint32_t>( sh.width ),
													   static_cast<uint32_t>( sh.height ) );
									   } );
						activeWrittenAttachmentMask_ |= kAttachBitShadowMask;
						break;
					}
					if ( activeUniforms_.instanceCount > 0u || activeExternalShadowMap_ != nil ) {
						flushActiveComputeEncoder();
						activeStageFailCode_ = EngineFrameRendererError::MissingShadowProducer;
						activeStageContractFailed_ = true;
						break;
					}
				}
				if ( activeExternalShadowMap_ != nil ) {
					// Resolve real 4-tap PCF directional shadow map published by an active geometry producer
					// (e.g. VisBuffer meshlets) — 100% independent of hardware RT and zero duplicated draws!
					activeShadowBackendUsed_ = ShadowBackendUsed::RasterShadowMap;
					BaselineDrawUniforms resolveDu{};
					resolveDu.shadowViewProj = activeExternalShadowVp_;
					resolveDu.shadowDepthBias = 0.0008f;
					encodeCompute( BuiltinKernel::BaselineShadowMapResolve,
								   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
									   id<MTLTexture> sh = r.texture( t.hShadowMask );
									   [enc setBuffer:lightsBuf offset:lightsOff atIndex:1];
									   [enc setBytes:&resolveDu length:sizeof( resolveDu ) atIndex:2];
									   [enc setTexture:nonNullReadTex( r, t.hDepth ) atIndex:0];
									   [enc setTexture:nonNullReadTex( r, t.hGBufferB ) atIndex:1];
									   [enc setTexture:activeExternalShadowMap_ atIndex:2];
									   [enc setTexture:sh atIndex:3];
									   dispatch2D( enc, pso, static_cast<uint32_t>( sh.width ),
												   static_cast<uint32_t>( sh.height ) );
								   } );
					activeWrittenAttachmentMask_ |= kAttachBitShadowMask;
					break;
				}
				const bool hasBaselineShadowDraws = !activeFrameCtx_.standardMeshDraws.empty() &&
													activeFrameCtx_.standardMeshVertexBuffer != nil &&
													activeFrameCtx_.standardMeshIndexBuffer != nil &&
													activeFrameCtx_.gpuInstanceBuffer != nil &&
													activeFrameCtx_.gpuInstanceCount > 0u;
				if ( hasBaselineShadowDraws ) {
					flushActiveComputeEncoder();
					if ( !ensureBaselineShadowResources() ) {
						activeStageFailCode_ = EngineFrameRendererError::MissingShadowProducer;
						activeStageContractFailed_ = true;
						break;
					}
					activeShadowBackendUsed_ = ShadowBackendUsed::RasterShadowMap;
					activeBaselineShadowVp_ = computeBaselineShadowViewProj();
					// 1. Render standard Reversed-Z directional shadow map depth pass.
					MTLRenderPassDescriptor* spd = [MTLRenderPassDescriptor renderPassDescriptor];
					spd.depthAttachment.texture = baselineShadowMapTex_;
					spd.depthAttachment.loadAction = MTLLoadActionClear;
					spd.depthAttachment.storeAction = MTLStoreActionStore;
					spd.depthAttachment.clearDepth = 0.0;
					id<MTLRenderCommandEncoder> senc = [cmd renderCommandEncoderWithDescriptor:spd];
					if ( senc != nil ) {
						[senc setRenderPipelineState:baselineShadowPso_];
						[senc setDepthStencilState:baselineRevZDepthState_];
						[senc setCullMode:MTLCullModeNone];
						[senc setVertexBuffer:activeFrameCtx_.standardMeshVertexBuffer
									   offset:static_cast<NSUInteger>( activeFrameCtx_.standardMeshVertexOffset )
									  atIndex:1];
						[senc setVertexBuffer:activeFrameCtx_.gpuInstanceBuffer
									   offset:static_cast<NSUInteger>( activeFrameCtx_.gpuInstanceOffset )
									  atIndex:2];
						for ( const StandardMeshDrawBatch& db : activeFrameCtx_.standardMeshDraws ) {
							if ( db.indexCount == 0u || db.instanceIndex >= activeFrameCtx_.gpuInstanceCount ) {
								continue;
							}
							BaselineDrawUniforms du{};
							du.shadowViewProj = activeBaselineShadowVp_;
							du.instanceIndex = db.instanceIndex;
							du.vertexOffset = db.vertexOffset;
							[senc setVertexBytes:&du length:sizeof( du ) atIndex:0];
							const NSUInteger idxOff =
								static_cast<NSUInteger>( activeFrameCtx_.standardMeshIndexOffset ) +
								static_cast<NSUInteger>( db.indexOffset ) * sizeof( uint32_t );
							[senc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
											 indexCount:db.indexCount
											  indexType:MTLIndexTypeUInt32
											indexBuffer:activeFrameCtx_.standardMeshIndexBuffer
									  indexBufferOffset:idxOff];
						}
						[senc endEncoding];
					}
					// 2. Resolve 4-tap PCF directional shadow mask + contact shadows into hShadowMask.
					BaselineDrawUniforms resolveDu{};
					resolveDu.shadowViewProj = activeBaselineShadowVp_;
					resolveDu.shadowDepthBias = 0.0008f;
					encodeCompute( BuiltinKernel::BaselineShadowMapResolve,
								   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
									   id<MTLTexture> sh = r.texture( t.hShadowMask );
									   [enc setBuffer:lightsBuf offset:lightsOff atIndex:1];
									   [enc setBytes:&resolveDu length:sizeof( resolveDu ) atIndex:2];
									   [enc setTexture:nonNullReadTex( r, t.hDepth ) atIndex:0];
									   [enc setTexture:nonNullReadTex( r, t.hGBufferB ) atIndex:1];
									   [enc setTexture:baselineShadowMapTex_ atIndex:2];
									   [enc setTexture:sh atIndex:3];
									   dispatch2D( enc, pso, static_cast<uint32_t>( sh.width ),
												   static_cast<uint32_t>( sh.height ) );
								   } );
					activeWrittenAttachmentMask_ |= kAttachBitShadowMask;
					break;
				}
				if ( activeUniforms_.instanceCount > 0u ) {
					// Non-empty scene with shadows enabled and NO shadow producer (neither HW RT,
					// nor VisBuffer raster shadow map, nor standard baseline shadow draws) fails loudly!
					flushActiveComputeEncoder();
					activeStageFailCode_ = EngineFrameRendererError::MissingShadowProducer;
					activeStageContractFailed_ = true;
					break;
				}
				encodeCompute( BuiltinKernel::ShadowsEmptyScene,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> sh = r.texture( t.hShadowMask );
								   [enc setBuffer:lightsBuf offset:lightsOff atIndex:1];
								   [enc setTexture:nonNullReadTex( r, t.hDepth ) atIndex:0];
								   [enc setTexture:nonNullReadTex( r, t.hGBufferB ) atIndex:1];
								   [enc setTexture:sh atIndex:2];
								   dispatch2D( enc, pso, static_cast<uint32_t>( sh.width ),
											   static_cast<uint32_t>( sh.height ) );
							   } );
				activeWrittenAttachmentMask_ |= kAttachBitShadowMask;
				break;
			}
			case EngineRenderStage::DirectLighting: {
				encodeCompute( BuiltinKernel::DirectLighting,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> dir = r.texture( t.hDirectLight );
								   [enc setBuffer:lightsBuf offset:lightsOff atIndex:1];
								   [enc setTexture:nonNullReadTex( r, t.hGBufferA ) atIndex:0];
								   [enc setTexture:nonNullReadTex( r, t.hGBufferB ) atIndex:1];
								   [enc setTexture:( cfg_.enableShadows ? nonNullReadTex( r, t.hShadowMask )
																		: dummyReadTex_ )
										   atIndex:2];
								   [enc setTexture:dir atIndex:3];
								   [enc setTexture:nonNullReadTex( r, t.hDepth ) atIndex:4];
								   dispatch2D( enc, pso, static_cast<uint32_t>( dir.width ),
											   static_cast<uint32_t>( dir.height ) );
							   } );
				activeWrittenAttachmentMask_ |= kAttachBitDirectLight;
				break;
			}
			case EngineRenderStage::GiRadiance: {
				encodeCompute( BuiltinKernel::GiRadiance,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> gi = r.texture( t.hGiRadiance );
								   [enc setTexture:nonNullReadTex( r, t.hDepth ) atIndex:0];
								   [enc setTexture:nonNullReadTex( r, t.hGBufferA ) atIndex:1];
								   [enc setTexture:nonNullReadTex( r, t.hGBufferB ) atIndex:2];
								   [enc setTexture:nonNullReadTex( r, t.hDirectLight ) atIndex:3];
								   [enc setTexture:gi atIndex:4];
								   dispatch2D( enc, pso, static_cast<uint32_t>( gi.width ),
											   static_cast<uint32_t>( gi.height ) );
							   } );
				activeWrittenAttachmentMask_ |= kAttachBitGiRadiance;
				break;
			}
			case EngineRenderStage::Reflections: {
				encodeCompute( BuiltinKernel::Reflections,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> rf = r.texture( t.hReflections );
								   [enc setTexture:nonNullReadTex( r, t.hDepth ) atIndex:0];
								   [enc setTexture:nonNullReadTex( r, t.hGBufferA ) atIndex:1];
								   [enc setTexture:nonNullReadTex( r, t.hGBufferB ) atIndex:2];
								   [enc setTexture:nonNullReadTex( r, t.hDirectLight ) atIndex:3];
								   [enc setTexture:rf atIndex:4];
								   dispatch2D( enc, pso, static_cast<uint32_t>( rf.width ),
											   static_cast<uint32_t>( rf.height ) );
							   } );
				activeWrittenAttachmentMask_ |= kAttachBitReflections;
				break;
			}
			case EngineRenderStage::AtmosphereAndClouds: {
				encodeCompute( BuiltinKernel::Atmosphere,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> atmo = r.texture( t.hAtmosphere );
								   [enc setTexture:nonNullReadTex( r, t.hDepth ) atIndex:0];
								   [enc setTexture:nonNullReadTex( r, t.hDirectLight ) atIndex:1];
								   [enc setTexture:atmo atIndex:2];
								   dispatch2D( enc, pso, static_cast<uint32_t>( atmo.width ),
											   static_cast<uint32_t>( atmo.height ) );
							   } );
				activeWrittenAttachmentMask_ |= kAttachBitAtmosphere;
				break;
			}
			case EngineRenderStage::CoupledOitVfx: {
				encodeCompute( BuiltinKernel::CoupledOitVfx,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> vfx = r.texture( t.hOitVfx );
								   [enc setTexture:nonNullReadTex( r, t.hDirectLight ) atIndex:0];
								   [enc setTexture:vfx atIndex:1];
								   dispatch2D( enc, pso, static_cast<uint32_t>( vfx.width ),
											   static_cast<uint32_t>( vfx.height ) );
							   } );
				activeWrittenAttachmentMask_ |= kAttachBitOitVfx;
				break;
			}
			case EngineRenderStage::HdrCompose: {
				encodeCompute( BuiltinKernel::HdrCompose,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> hdr = r.texture( t.hHdrScene );
								   [enc setTexture:nonNullReadTex( r, t.hDirectLight ) atIndex:0];
								   [enc setTexture:nonNullReadTex( r, t.hGiRadiance ) atIndex:1];
								   [enc setTexture:nonNullReadTex( r, t.hReflections ) atIndex:2];
								   [enc setTexture:nonNullReadTex( r, t.hAtmosphere ) atIndex:3];
								   [enc setTexture:nonNullReadTex( r, t.hOitVfx ) atIndex:4];
								   [enc setTexture:hdr atIndex:5];
								   dispatch2D( enc, pso, static_cast<uint32_t>( hdr.width ),
											   static_cast<uint32_t>( hdr.height ) );
							   } );
				activeWrittenAttachmentMask_ |= kAttachBitHdrScene;
				break;
			}
			case EngineRenderStage::CinemaOptics: {
				encodeCompute( BuiltinKernel::CinemaOptics,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> opt = r.texture( t.hOpticsHdr );
								   [enc setTexture:nonNullReadTex( r, t.hHdrScene ) atIndex:0];
								   [enc setTexture:opt atIndex:1];
								   dispatch2D( enc, pso, static_cast<uint32_t>( opt.width ),
											   static_cast<uint32_t>( opt.height ) );
							   } );
				activeWrittenAttachmentMask_ |= kAttachBitOpticsHdr;
				break;
			}
			case EngineRenderStage::TaaAndUpscale: {
				encodeCompute( BuiltinKernel::TaaUpscale, [&]( id<MTLComputeCommandEncoder> enc,
															   id<MTLComputePipelineState> pso ) {
					id<MTLTexture> taa = r.texture( t.hTaaOutput );
					const graph::TextureHandle srcH = cfg_.enableCinemaOptics ? t.hOpticsHdr : t.hHdrScene;
					id<MTLTexture> histRead = activeFrameCtx_.historyColorTexture != nil
												  ? activeFrameCtx_.historyColorTexture
												  : dummyReadTex_;
					id<MTLTexture> prevDRead =
						activeFrameCtx_.prevDepthTexture != nil ? activeFrameCtx_.prevDepthTexture : dummyReadTex_;
					id<MTLTexture> histWrite = activeFrameCtx_.nextHistoryColorTexture != nil
												   ? activeFrameCtx_.nextHistoryColorTexture
												   : taa;
					id<MTLTexture> prevDWrite =
						activeFrameCtx_.nextPrevDepthTexture != nil ? activeFrameCtx_.nextPrevDepthTexture : taa;
					[enc setTexture:nonNullReadTex( r, srcH ) atIndex:0];
					[enc setTexture:nonNullReadTex( r, t.hMotion ) atIndex:1];
					[enc setTexture:nonNullReadTex( r, t.hDepth ) atIndex:2];
					[enc setTexture:histRead atIndex:3];
					[enc setTexture:prevDRead atIndex:4];
					[enc setTexture:taa atIndex:5];
					[enc setTexture:histWrite atIndex:6];
					[enc setTexture:prevDWrite atIndex:7];
					dispatch2D( enc, pso, static_cast<uint32_t>( taa.width ),
								static_cast<uint32_t>( taa.height ) );
				} );
				activeWrittenAttachmentMask_ |= kAttachBitTaaOutput;
				break;
			}
			case EngineRenderStage::HdrGradingAndScopes: {
				encodeCompute( BuiltinKernel::HdrGrading, [&]( id<MTLComputeCommandEncoder> enc,
															   id<MTLComputePipelineState> pso ) {
					id<MTLTexture> ldr = r.texture( t.hLdrPresent );
					const graph::TextureHandle afterOptics =
						cfg_.enableCinemaOptics ? t.hOpticsHdr : t.hHdrScene;
					const graph::TextureHandle srcH = cfg_.enableTaaAndUpscale ? t.hTaaOutput : afterOptics;
					[enc setTexture:nonNullReadTex( r, srcH ) atIndex:0];
					[enc setTexture:ldr atIndex:1];
					dispatch2D( enc, pso, static_cast<uint32_t>( ldr.width ),
								static_cast<uint32_t>( ldr.height ) );
				} );
				activeWrittenAttachmentMask_ |= kAttachBitLdrPresent;
				break;
			}
			case EngineRenderStage::UiOverlay: {
				encodeCompute( BuiltinKernel::UiOverlay,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> ui = r.texture( t.hUiColor );
								   [enc setTexture:extUi atIndex:0];
								   [enc setTexture:ui atIndex:1];
								   dispatch2D( enc, pso, static_cast<uint32_t>( ui.width ),
											   static_cast<uint32_t>( ui.height ) );
							   } );
				activeWrittenAttachmentMask_ |= kAttachBitUiColor;
				break;
			}
			case EngineRenderStage::Present: {
				id<MTLComputePipelineState> sumPso = ensureBuiltinKernelPso( BuiltinKernel::PresentSummary );
				id<MTLComputePipelineState> presPso = ensureBuiltinKernelPso( BuiltinKernel::Present );
				if ( sumPso == nil || presPso == nil ) {
					flushActiveComputeEncoder();
					break;
				}
				id<MTLComputeCommandEncoder> enc =
					acquireComputeEncoderForBuiltin( cmd, r, waitBeginSync, allowFuse );
				if ( enc == nil ) {
					break;
				}
				id<MTLTexture> outTex = r.texture( t.hOutput );
				const graph::TextureHandle afterOptics =
					cfg_.enableCinemaOptics ? t.hOpticsHdr : t.hHdrScene;
				const graph::TextureHandle afterTaa = cfg_.enableTaaAndUpscale ? t.hTaaOutput : afterOptics;
				const graph::TextureHandle srcH = cfg_.enableHdrGradingAndScopes ? t.hLdrPresent : afterTaa;
				id<MTLTexture> srcTex = nonNullReadTex( r, srcH );
				id<MTLTexture> uiTex = nonNullReadTex( r, t.hUiColor );
				const simd_uint2 outDims =
					simd_make_uint2( static_cast<uint32_t>( outTex.width ),
									 static_cast<uint32_t>( outTex.height ) );

				// 1. Single-wave (32-thread) TG-SRAM pixel summary reduction over the real presented surface.
				[enc setComputePipelineState:sumPso];
				[enc setBuffer:uAlloc.buffer offset:static_cast<NSUInteger>( uAlloc.offsetBytes ) atIndex:0];
				[enc setBuffer:activeFrameCtx_.summaryReadbackAlloc.buffer
						offset:static_cast<NSUInteger>( activeFrameCtx_.summaryReadbackAlloc.offsetBytes )
					   atIndex:1];
				[enc setBytes:&outDims length:sizeof( outDims ) atIndex:2];
				[enc setTexture:srcTex atIndex:0];
				[enc setTexture:uiTex atIndex:1];
				[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u )
					threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];

				// 2. Uniform full-screen composite with zero center-wave stalls.
				[enc setComputePipelineState:presPso];
				[enc setBuffer:uAlloc.buffer offset:static_cast<NSUInteger>( uAlloc.offsetBytes ) atIndex:0];
				[enc setTexture:srcTex atIndex:0];
				[enc setTexture:uiTex atIndex:1];
				[enc setTexture:outTex atIndex:2];
				dispatch2D( enc, presPso, outDims.x, outDims.y );

				finishComputeEncoderForBuiltin( enc, r, signalEndSync, allowFuse );
				activeWrittenAttachmentMask_ |= kAttachBitOutput;
				break;
			}
			case EngineRenderStage::AsyncComputePrepass:
			case EngineRenderStage::Count:
				break;
		}
	}

	void invokeFrontierHookSlot( size_t stageIdx, FrontierHookSlot& slot ) {
		const uint64_t t0 = detail::frameRendererSteadyNowNs();
		slot.callback( activeFrameCtx_ );
		const uint64_t t1 = detail::frameRendererSteadyNowNs();
		const double elapsedUs = static_cast<double>( t1 - t0 ) * 1e-3;
		slot.lastCpuEncodeUs = elapsedUs;
		slot.totalInvocations += 1ull;
		slot.ranLastFrame = true;
		cumulativeFrontierHookInvocations_ += 1ull;
		activeFrontierTelemetry_.executedHookCount += 1u;
		activeFrontierTelemetry_.executedHooksPerStage[stageIdx] += 1u;
		activeFrontierTelemetry_.stageHookCpuUs[stageIdx] += elapsedUs;
		activeFrontierTelemetry_.totalHookCpuEncodeUs += elapsedUs;
	}

	[[nodiscard]] bool runFrontierPreAndReplaceHooks( EngineRenderStage stage ) {
		const size_t idx = static_cast<size_t>( stage );
		if ( idx >= kEngineRenderStageCount || frontierHookCounts_[idx] == 0u ) {
			return false;
		}
		auto& slots = frontierHooks_[idx];
		for ( uint32_t s = 0u; s < kEngineFrameMaxFrontierHooksPerStage; ++s ) {
			if ( slots[s].active && slots[s].mode == FrontierStageHookMode::AugmentBeforeBuiltin &&
				 slots[s].callback ) {
				invokeFrontierHookSlot( idx, slots[s] );
			}
		}
		bool replacedBuiltin = false;
		for ( uint32_t s = 0u; s < kEngineFrameMaxFrontierHooksPerStage; ++s ) {
			if ( slots[s].active && slots[s].mode == FrontierStageHookMode::ReplaceBuiltin &&
				 slots[s].callback ) {
				invokeFrontierHookSlot( idx, slots[s] );
				replacedBuiltin = true;
			}
		}
		if ( replacedBuiltin ) {
			activeFrontierTelemetry_.replacedBuiltinStageCount += 1u;
		}
		return replacedBuiltin;
	}

	void runFrontierPostHooks( EngineRenderStage stage ) {
		const size_t idx = static_cast<size_t>( stage );
		if ( idx >= kEngineRenderStageCount || frontierHookCounts_[idx] == 0u ) {
			return;
		}
		auto& slots = frontierHooks_[idx];
		for ( uint32_t s = 0u; s < kEngineFrameMaxFrontierHooksPerStage; ++s ) {
			if ( slots[s].active && slots[s].mode == FrontierStageHookMode::AugmentAfterBuiltin &&
				 slots[s].callback ) {
				invokeFrontierHookSlot( idx, slots[s] );
			}
		}
	}

	void invokeStage( EngineRenderStage stage, id<MTLCommandBuffer> cmd, const graph::PassResources& r ) {
		// Wait for AsyncComputePrepass before Shadows (if TLAS/RT structures were updated async) or Present.
		if ( ( stage == EngineRenderStage::Shadows || stage == EngineRenderStage::Present ) &&
			 activeAsyncComputeTicket_ > 0ull ) {
			flushActiveComputeEncoder();
			if ( !syncRing_.waitComputeOnGraphics( cmd, activeAsyncComputeTicket_ ) ) {
				activeAsyncWaitFailed_ = true;
				return;
			}
			activeAsyncComputeTicket_ = 0ull;
		}

		activeGraphExec_.commandBuffer = cmd;
		activeGraphExec_.resources = &r;
		activeGraphExec_.renderWidth = cfg_.renderWidth;
		activeGraphExec_.renderHeight = cfg_.renderHeight;
		activeGraphExec_.deferEndSync = false;

		const size_t idx = static_cast<size_t>( stage );
		if ( idx < kEngineRenderStageCount && stageCallbacks_[idx] ) {
			flushActiveComputeEncoder();
			if ( r.waitFenceCount() > 0u && cmd != nil ) {
				r.encodeEventBarrierWait( cmd );
			}
			stageCallbacks_[idx]( activeFrameCtx_ );
			const uint32_t reqBits = requiredOutputAttachmentBits( stage );
			if ( !activeStageContractFailed_ && reqBits != kAttachBitNone &&
				 ( activeWrittenAttachmentMask_ & reqBits ) != reqBits ) {
				activeStageFailCode_ = EngineFrameRendererError::MissingStageAttachmentWrite;
				activeStageContractFailed_ = true;
			}
			if ( r.hasSignalFence() && !r.wasSignaled() && cmd != nil ) {
				r.encodeEventBarrierAndMarkSignaled( cmd );
			}
			return;
		}
		if ( idx >= kEngineRenderStageCount || frontierHookCounts_[idx] == 0u ) {
			executeBuiltinStage( stage, cmd, r, true, true, true );
			return;
		}

		flushActiveComputeEncoder();

		const auto& slots = frontierHooks_[idx];
		uint32_t preCount = 0u;
		uint32_t replaceCount = 0u;
		uint32_t postCount = 0u;
		bool replaceNeedsEventWait = false;
		for ( uint32_t s = 0u; s < kEngineFrameMaxFrontierHooksPerStage; ++s ) {
			if ( slots[s].active && slots[s].callback ) {
				if ( slots[s].mode == FrontierStageHookMode::AugmentBeforeBuiltin ) {
					++preCount;
				} else if ( slots[s].mode == FrontierStageHookMode::ReplaceBuiltin ) {
					++replaceCount;
					if ( slots[s].subsystem == FrontierSubsystemKind::MetalFxUpscaling ||
						 slots[s].subsystem == FrontierSubsystemKind::Custom ) {
						replaceNeedsEventWait = true;
					}
				} else if ( slots[s].mode == FrontierStageHookMode::AugmentAfterBuiltin ) {
					++postCount;
				}
			}
		}
		const bool hasPreHook = ( preCount > 0u );
		const bool hasReplaceHook = ( replaceCount > 0u );
		const bool hasPostHook = ( postCount > 0u );

		// NEVER emit empty MTLFence wait/signal compute encoders (Apple Metal fences only synchronize
		// work inside the encoder that calls waitForFence/updateFence). Built-in Frontier compute hooks
		// pass PassResources directly to their real producer/consumer encoders, while opaque multi-encoder
		// stages (MetalFX, custom hooks, stage callbacks, intra-stage augmentation) use GPU MTLEvent barriers.
		if ( ( hasPreHook || ( hasReplaceHook && replaceNeedsEventWait ) ) && r.waitFenceCount() > 0u && cmd != nil ) {
			r.encodeEventBarrierWait( cmd );
		}

		// Defer endSync whenever post-hooks or multiple replace hooks follow, so downstream consumers
		// and aliased heap reuse never observe an early signal before augmentation completes.
		activeGraphExec_.deferEndSync = hasPostHook || ( replaceCount > 1u );
		const uint32_t reqBits = requiredOutputAttachmentBits( stage );

		auto& mutSlots = frontierHooks_[idx];
		if ( hasPreHook ) {
			for ( uint32_t s = 0u; s < kEngineFrameMaxFrontierHooksPerStage; ++s ) {
				if ( mutSlots[s].active && mutSlots[s].mode == FrontierStageHookMode::AugmentBeforeBuiltin &&
					 mutSlots[s].callback ) {
					invokeFrontierHookSlot( idx, mutSlots[s] );
				}
			}
			if ( cmd != nil ) {
				r.encodeEventBarrier( cmd );
			}
		}

		bool replaced = false;
		uint32_t replaceRan = 0u;
		if ( hasReplaceHook ) {
			for ( uint32_t s = 0u; s < kEngineFrameMaxFrontierHooksPerStage; ++s ) {
				if ( mutSlots[s].active && mutSlots[s].mode == FrontierStageHookMode::ReplaceBuiltin &&
					 mutSlots[s].callback ) {
					if ( replaceRan > 0u && cmd != nil ) {
						r.encodeEventBarrier( cmd );
					}
					invokeFrontierHookSlot( idx, mutSlots[s] );
					replaced = true;
					++replaceRan;
				}
			}
			if ( replaced ) {
				activeFrontierTelemetry_.replacedBuiltinStageCount += 1u;
			}
		}

		if ( !replaced ) {
			executeBuiltinStage( stage, cmd, r, !hasPreHook, !hasPostHook, false );
		} else if ( !activeStageContractFailed_ && reqBits != kAttachBitNone &&
					( activeWrittenAttachmentMask_ & reqBits ) != reqBits ) {
			// Hard contract failure: a ReplaceBuiltin producer MUST write its required stage attachments!
			activeStageFailCode_ = EngineFrameRendererError::MissingStageAttachmentWrite;
			activeStageContractFailed_ = true;
		}

		if ( hasPostHook ) {
			// Guarantee builtin / replace writes to untracked heap attachments are flushed before augmentation.
			if ( cmd != nil ) {
				r.encodeEventBarrier( cmd );
			}
			activeGraphExec_.deferEndSync = ( postCount > 1u );
			uint32_t postRan = 0u;
			for ( uint32_t s = 0u; s < kEngineFrameMaxFrontierHooksPerStage; ++s ) {
				if ( mutSlots[s].active && mutSlots[s].mode == FrontierStageHookMode::AugmentAfterBuiltin &&
					 mutSlots[s].callback ) {
					if ( postRan > 0u && cmd != nil ) {
						r.encodeEventBarrier( cmd );
					}
					invokeFrontierHookSlot( idx, mutSlots[s] );
					++postRan;
				}
			}
		}
		activeGraphExec_.deferEndSync = false;

		if ( r.hasSignalFence() && !r.wasSignaled() && cmd != nil ) {
			r.encodeEventBarrierAndMarkSignaled( cmd );
		}
	}

	void invokeCustomPass( uint32_t customIndex, id<MTLCommandBuffer> cmd, const graph::PassResources& r ) {
		flushActiveComputeEncoder();
		if ( customIndex >= customPasses_.size() || !customPasses_[customIndex].active ||
			 !customPasses_[customIndex].exec ) {
			return;
		}
		if ( r.waitFenceCount() > 0u && cmd != nil ) {
			r.encodeEventBarrierWait( cmd );
		}
		activeGraphExec_.commandBuffer = cmd;
		activeGraphExec_.resources = &r;
		activeGraphExec_.renderWidth = cfg_.renderWidth;
		activeGraphExec_.renderHeight = cfg_.renderHeight;
		activeGraphExec_.deferEndSync = false;
		customPasses_[customIndex].exec( activeFrameCtx_ );
		if ( r.hasSignalFence() && !r.wasSignaled() && cmd != nil ) {
			r.encodeEventBarrierAndMarkSignaled( cmd );
		}
	}

	void applyRenderGraphConfig() {
		graph::RenderGraphConfig rgCfg{};
		rgCfg.initialPassCapacity = 32u + cfg_.maxCustomPasses;
		rgCfg.initialResourceCapacity = 32u + cfg_.maxCustomPasses * 2u;
		rgCfg.enableDeadPassCulling = true;
		rgCfg.enableHeapAliasing = cfg_.enableTransientHeapAliasing;
		rgCfg.enableMemorylessPromotion = true;
		renderGraph_.setDevice( device_ );
		renderGraph_.setConfig( rgCfg );
		renderGraph_.reserve( rgCfg.initialResourceCapacity, rgCfg.initialPassCapacity );
	}

public:
	EngineFrameRenderer() = default;
	EngineFrameRenderer( const EngineFrameRenderer& ) = delete;
	EngineFrameRenderer& operator=( const EngineFrameRenderer& ) = delete;
	EngineFrameRenderer( EngineFrameRenderer&& ) = delete;
	EngineFrameRenderer& operator=( EngineFrameRenderer&& ) = delete;

	~EngineFrameRenderer() noexcept { shutdown(); }

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>
	init( id<MTLDevice> device, const EngineFrameRendererConfig& cfg = EngineFrameRendererConfig{},
		  const FrameSyncRingConfig& syncCfg = FrameSyncRingConfig{},
		  const FramePacerConfig& pacerCfg = FramePacerConfig{},
		  id<MTLCommandQueue> externalGraphicsQueue = nil,
		  engine::streaming::ShaderPipelineStreamer* externalShaderStreamer = nullptr ) {
		if ( device == nil ) {
			return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
				EngineFrameRendererError::DeviceUnavailable );
		}
		if ( !cfg.isValid() || !pacerCfg.isValid() ) {
			return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
				EngineFrameRendererError::InvalidConfig );
		}
		if ( cfg.enableHardwareRayTracing && ![device supportsRaytracing] ) {
			return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
				EngineFrameRendererError::HardwareRayTracingUnsupported );
		}
		if ( initialized_ ) {
			shutdown();
		}

		device_ = device;
		cfg_ = cfg;
		rtCapability_ = queryRayTracingCapability( device_ );

		auto syncRes = syncRing_.init( device_, syncCfg, externalGraphicsQueue );
		if ( !syncRes ) {
			shutdown();
			return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
				EngineFrameRendererError::SyncInitFailed );
		}

		(void)pacer_.configure( pacerCfg );
		applyRenderGraphConfig();
		customPasses_.clear();
		customPasses_.reserve( cfg_.maxCustomPasses );

		usedBinaryArchive_ = false;
		bool ownsArchiveLifecycle = false;
		if ( externalShaderStreamer != nullptr ) {
			activeStreamer_ = externalShaderStreamer;
			if ( activeStreamer_->archive() == nil ) {
				auto initRes = activeStreamer_->initialize( device_ );
				if ( !initRes ) {
					shutdown();
					return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
						EngineFrameRendererError::ShaderInitFailed );
				}
				ownsArchiveLifecycle = true;
			} else {
				usedBinaryArchive_ = true;
			}
		} else {
			activeStreamer_ = &ownedStreamer_;
			auto initRes = ownedStreamer_.initialize( device_ );
			if ( !initRes ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
					EngineFrameRendererError::ShaderInitFailed );
			}
			ownsArchiveLifecycle = true;
		}

		if ( ownsArchiveLifecycle && !cfg_.binaryArchivePath.empty() ) {
			auto archRes = activeStreamer_->openBinaryArchive( cfg_.binaryArchivePath );
			if ( archRes ) {
				usedBinaryArchive_ = true;
			}
		}

		if ( !compileBuiltinPipelines( *activeStreamer_ ) ) {
			shutdown();
			return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
				EngineFrameRendererError::ShaderInitFailed );
		}

		MTLTextureDescriptor* dummyDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
															   width:1
															  height:1
														   mipmapped:NO];
		dummyDesc.storageMode = MTLStorageModeShared;
		dummyDesc.usage = MTLTextureUsageShaderRead;
		dummyReadTex_ = [device_ newTextureWithDescriptor:dummyDesc];

		if ( dummyReadTex_ == nil ) {
			shutdown();
			return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
				EngineFrameRendererError::ShaderInitFailed );
		}
		dummyReadTex_.label = @"OrraMetal.EngineFrameRenderer.DummyRead";
		const uint32_t zeroPixel = 0u;
		[dummyReadTex_ replaceRegion:MTLRegionMake2D( 0, 0, 1, 1 )
						 mipmapLevel:0
						   withBytes:&zeroPixel
						 bytesPerRow:sizeof( uint32_t )];

		{
			MTLTextureDescriptor* arrDesc =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
																   width:1u
																  height:1u
															   mipmapped:NO];
			arrDesc.textureType = MTLTextureType2DArray;
			arrDesc.arrayLength = 1u;
			arrDesc.storageMode = MTLStorageModeShared;
			arrDesc.usage = MTLTextureUsageShaderRead;
			dummyAlbedoTexArray_ = [device_ newTextureWithDescriptor:arrDesc];
			if ( dummyAlbedoTexArray_ == nil ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
					EngineFrameRendererError::ShaderInitFailed );
			}
			const uint8_t white[4] = { 255u, 255u, 255u, 255u };
			[dummyAlbedoTexArray_ replaceRegion:MTLRegionMake2D( 0u, 0u, 1u, 1u )
									mipmapLevel:0u
										  slice:0u
									  withBytes:white
									bytesPerRow:4u
								  bytesPerImage:4u];
		}

		dummyLightBuf_ =
			[device_ newBufferWithLength:sizeof( scene::GpuLightRecord ) options:MTLResourceStorageModeShared];
		if ( dummyLightBuf_ == nil || !ensureTemporalHistoryTextures() ) {
			shutdown();
			return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
				EngineFrameRendererError::ShaderInitFailed );
		}
		std::memset( dummyLightBuf_.contents, 0, sizeof( scene::GpuLightRecord ) );

		prevGraphicsReadyTicket_ = 0ull;
		activeAsyncComputeTicket_ = 0ull;
		activeAsyncWaitFailed_ = false;
		activeStageContractFailed_ = false;
		activeStageFailCode_ = EngineFrameRendererError::MissingStageAttachmentWrite;
		activeUsedHwRtShadows_ = false;
		activeShadowBackendUsed_ = ShadowBackendUsed::None;
		activeWrittenAttachmentMask_ = 0u;
		activeSceneTlas_ = nil;
		activeSceneBlasList_ = nil;
		taaHistoryReadIndex_ = 0u;
		temporalHistoryValid_ = false;
		asyncHistoryInvalidated_.store( false, std::memory_order_relaxed );
		temporalHistoryResetCount_ = 0ull;
		prevFrameViewProj_ = matrix_identity_float4x4;
		prevFrameJitterPx_ = simd_make_float2( 0.0f, 0.0f );
		prevFrameFovDeg_ = 0.0f;
		initialized_ = true;
		return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::success( engine::fx::Unit{} );
	}

	void shutdown() noexcept {
		flushActiveComputeEncoder();
		if ( initialized_ ) {
			(void)syncRing_.drainAll();
		}
		syncRing_.shutdown();
		renderGraph_.reset();
		renderGraph_.setDevice( nil );
		if ( activeStreamer_ == &ownedStreamer_ ) {
			ownedStreamer_.shutdown();
		}
		activeStreamer_ = nullptr;
		for ( auto& pso : builtinPsos_ ) {
			pso = nil;
		}
		builtinShaderLibName_.clear();
		builtinShaderLib_ = nil;
		baselineMeshPso_ = nil;
		baselineMeshWithMatIdPso_ = nil;
		baselineShadowPso_ = nil;
		baselineRevZDepthState_ = nil;
		baselineHardwareDepthTex_ = nil;
		compiledMatAuxTex_ = nil;
		compiledMatHandoverFence_ = nil;
		baselineShadowMapTex_ = nil;
		baselineDepthWidth_ = 0u;
		baselineDepthHeight_ = 0u;
		compiledMatAuxWidth_ = 0u;
		compiledMatAuxHeight_ = 0u;
		baselineDepthColorFmt_ = MTLPixelFormatInvalid;
		baselineWithMatDepthColorFmt_ = MTLPixelFormatInvalid;
		activeMaterialIdsScratch_.clear();
		activeMaterialFlagsScratch_.clear();
		for ( auto& cb : stageCallbacks_ ) {
			cb.reset();
		}
		clearAllFrontierStageHooks();
		activeFrontierTelemetry_ = FrontierFrameTelemetry{};
		lastFrontierTelemetry_ = FrontierFrameTelemetry{};
		cumulativeFrontierHookInvocations_ = 0ull;
		customPasses_.clear();
		dummyReadTex_ = nil;
		dummyAlbedoTexArray_ = nil;
		dummyLightBuf_ = nil;
		activeSceneTlas_ = nil;
		activeSceneBlasList_ = nil;
		taaHistoryColor_.fill( nil );
		taaHistoryDepth_.fill( nil );
		taaHistoryWidth_ = 0u;
		taaHistoryHeight_ = 0u;
		taaHistoryReadIndex_ = 0u;
		temporalHistoryValid_ = false;
		asyncHistoryInvalidated_.store( false, std::memory_order_relaxed );
		temporalHistoryResetCount_ = 0ull;
		prevFrameViewProj_ = matrix_identity_float4x4;
		prevFrameJitterPx_ = simd_make_float2( 0.0f, 0.0f );
		prevFrameFovDeg_ = 0.0f;
		device_ = nil;
		prevGraphicsReadyTicket_ = 0ull;
		activeAsyncComputeTicket_ = 0ull;
		activeAsyncWaitFailed_ = false;
		activeStageContractFailed_ = false;
		activeStageFailCode_ = EngineFrameRendererError::MissingStageAttachmentWrite;
		activeUsedHwRtShadows_ = false;
		activeShadowBackendUsed_ = ShadowBackendUsed::None;
		rtCapability_ = RayTracingCapabilityReport{};
		activeWrittenAttachmentMask_ = 0u;
		usedAotMetallib_ = false;
		usedBinaryArchive_ = false;
		initialized_ = false;
	}

	void invalidateTemporalHistory() noexcept {
		if ( temporalHistoryValid_ ) {
			temporalHistoryResetCount_ += 1ull;
		}
		temporalHistoryValid_ = false;
	}
	[[nodiscard]] bool temporalHistoryValid() const noexcept { return temporalHistoryValid_; }
	[[nodiscard]] uint64_t temporalHistoryResetCount() const noexcept { return temporalHistoryResetCount_; }

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] const EngineFrameRendererConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] RayTracingCapabilityReport rayTracingCapability() const noexcept { return rtCapability_; }
	void setCompiledMaterialProvider( engine::materials::ICompiledMaterialProvider* provider ) noexcept {
		compiledMaterialProvider_ = provider;
		if ( provider == nullptr ) {
			compiledMatAuxTex_ = nil;
			compiledMatAuxWidth_ = 0u;
			compiledMatAuxHeight_ = 0u;
		}
	}
	[[nodiscard]] engine::materials::ICompiledMaterialProvider* compiledMaterialProvider() const noexcept {
		return compiledMaterialProvider_;
	}
	void setHighPrecisionDepthFp32( bool enabled ) noexcept {
		depthFormat_ = enabled ? graph::TextureFormat::R32Float : graph::TextureFormat::R16Float;
	}
	[[nodiscard]] bool highPrecisionDepthFp32() const noexcept {
		return depthFormat_ == graph::TextureFormat::R32Float;
	}
	[[nodiscard]] const FrameSyncRing& syncRing() const noexcept { return syncRing_; }
	[[nodiscard]] FrameSyncRing& syncRing() noexcept { return syncRing_; }
	[[nodiscard]] const FramePacer& pacer() const noexcept { return pacer_; }
	[[nodiscard]] FramePacer& pacer() noexcept { return pacer_; }
	[[nodiscard]] const graph::RenderGraph& renderGraph() const noexcept { return renderGraph_; }
	[[nodiscard]] const EngineFrameTargets& lastTargets() const noexcept { return activeTargets_; }
	[[nodiscard]] bool usedAotMetallib() const noexcept { return usedAotMetallib_; }
	[[nodiscard]] bool usedBinaryArchive() const noexcept { return usedBinaryArchive_; }

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>
	setConfig( const EngineFrameRendererConfig& cfg ) {
		if ( !cfg.isValid() ) {
			return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
				EngineFrameRendererError::InvalidConfig );
		}
		if ( customPasses_.size() > cfg.maxCustomPasses ) {
			return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
				EngineFrameRendererError::CustomPassLimitExceeded );
		}
		if ( initialized_ && cfg.enableHardwareRayTracing && ( device_ == nil || ![device_ supportsRaytracing] ) ) {
			return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
				EngineFrameRendererError::HardwareRayTracingUnsupported );
		}
		if ( initialized_ ) {
			const bool needsDrain = ( cfg.renderWidth != cfg_.renderWidth ) ||
									( cfg.renderHeight != cfg_.renderHeight ) ||
									( cfg.enableTransientHeapAliasing != cfg_.enableTransientHeapAliasing ) ||
									( cfg.hdrFormatFp16 != cfg_.hdrFormatFp16 ) ||
									( cfg.enableAsyncComputePrepass != cfg_.enableAsyncComputePrepass );
			if ( needsDrain ) {
				auto drainRes = syncRing_.drainAll();
				if ( !drainRes ) {
					return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
						EngineFrameRendererError::SyncDrainFailed );
				}
				prevGraphicsReadyTicket_ = 0ull;
			}
		}
		cfg_ = cfg;
		if ( initialized_ ) {
			applyRenderGraphConfig();
			if ( !ensureTemporalHistoryTextures() ) {
				return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
					EngineFrameRendererError::FrameBeginFailed );
			}
			if ( customPasses_.capacity() < cfg_.maxCustomPasses ) {
				customPasses_.reserve( cfg_.maxCustomPasses );
			}
		}
		return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::success( engine::fx::Unit{} );
	}

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>
	configurePacer( const FramePacerConfig& pacerCfg ) noexcept {
		if ( !pacerCfg.isValid() ) {
			return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
				EngineFrameRendererError::InvalidConfig );
		}
		(void)pacer_.configure( pacerCfg );
		return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::success( engine::fx::Unit{} );
	}

	template <class Fn>
	[[nodiscard]] engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>
	setStageCallback( EngineRenderStage stage, Fn&& fn ) {
		const size_t idx = static_cast<size_t>( stage );
		if ( idx >= kEngineRenderStageCount ) {
			return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
				EngineFrameRendererError::InvalidStage );
		}
		stageCallbacks_[idx] = StageCallback( std::forward<Fn>( fn ) );
		return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::success( engine::fx::Unit{} );
	}

	void clearStageCallback( EngineRenderStage stage ) noexcept {
		const size_t idx = static_cast<size_t>( stage );
		if ( idx < kEngineRenderStageCount ) {
			stageCallbacks_[idx].reset();
		}
	}

	// Zero-allocation opt-in Frontier stage hook registration (up to 4 hooks per EngineRenderStage).
	// Preserves 100% backwards compatibility: stages with 0 hooks execute zero extra branches, and
	// explicit setStageCallback() overrides retain full precedence.
	template <class Fn>
	[[nodiscard]] engine::fx::Result<FrontierStageHookHandle, EngineFrameRendererError>
	registerFrontierStageHook( EngineRenderStage stage, FrontierSubsystemKind subsystem, std::string_view label,
							   Fn&& fn,
							   FrontierStageHookMode mode = FrontierStageHookMode::AugmentAfterBuiltin ) {
		const size_t idx = static_cast<size_t>( stage );
		if ( idx >= kEngineRenderStageCount ) {
			return engine::fx::Result<FrontierStageHookHandle, EngineFrameRendererError>::failure(
				EngineFrameRendererError::InvalidStage );
		}
		auto& slots = frontierHooks_[idx];
		uint32_t freeSlot = FrontierStageHookHandle::kInvalidSlot;
		for ( uint32_t s = 0u; s < kEngineFrameMaxFrontierHooksPerStage; ++s ) {
			if ( !slots[s].active ) {
				freeSlot = s;
				break;
			}
		}
		if ( freeSlot == FrontierStageHookHandle::kInvalidSlot ) {
			return engine::fx::Result<FrontierStageHookHandle, EngineFrameRendererError>::failure(
				EngineFrameRendererError::FrontierHookLimitExceeded );
		}

		uint32_t gen = nextFrontierHookGen_++;
		if ( gen == 0u ) {
			gen = nextFrontierHookGen_++;
		}
		FrontierHookSlot& slot = slots[freeSlot];
		graph::RenderGraph::copyName( slot.label, label );
		slot.subsystem = subsystem;
		slot.mode = mode;
		slot.callback = FrontierStageHookFn( std::forward<Fn>( fn ) );
		slot.generation = gen;
		slot.totalInvocations = 0ull;
		slot.lastCpuEncodeUs = 0.0;
		slot.active = true;
		slot.ranLastFrame = false;
		frontierHookCounts_[idx] += 1u;
		totalFrontierHooks_ += 1u;

		return engine::fx::Result<FrontierStageHookHandle, EngineFrameRendererError>::success(
			FrontierStageHookHandle{ stage, freeSlot, gen } );
	}

	bool unregisterFrontierStageHook( FrontierStageHookHandle handle ) noexcept {
		if ( !handle.valid() ) {
			return false;
		}
		const size_t idx = static_cast<size_t>( handle.stage );
		FrontierHookSlot& slot = frontierHooks_[idx][handle.slot];
		if ( !slot.active || slot.generation != handle.generation ) {
			return false;
		}
		slot.callback.reset();
		slot.label.fill( '\0' );
		slot.subsystem = FrontierSubsystemKind::Custom;
		slot.mode = FrontierStageHookMode::AugmentAfterBuiltin;
		slot.generation = 0u;
		slot.totalInvocations = 0ull;
		slot.lastCpuEncodeUs = 0.0;
		slot.active = false;
		slot.ranLastFrame = false;
		if ( frontierHookCounts_[idx] > 0u ) {
			frontierHookCounts_[idx] -= 1u;
		}
		if ( totalFrontierHooks_ > 0u ) {
			totalFrontierHooks_ -= 1u;
		}
		return true;
	}

	void clearFrontierStageHooks( EngineRenderStage stage ) noexcept {
		const size_t idx = static_cast<size_t>( stage );
		if ( idx >= kEngineRenderStageCount ) {
			return;
		}
		for ( uint32_t s = 0u; s < kEngineFrameMaxFrontierHooksPerStage; ++s ) {
			FrontierHookSlot& slot = frontierHooks_[idx][s];
			if ( slot.active ) {
				slot.callback.reset();
				slot.label.fill( '\0' );
				slot.subsystem = FrontierSubsystemKind::Custom;
				slot.mode = FrontierStageHookMode::AugmentAfterBuiltin;
				slot.generation = 0u;
				slot.totalInvocations = 0ull;
				slot.lastCpuEncodeUs = 0.0;
				slot.active = false;
				slot.ranLastFrame = false;
			}
		}
		if ( totalFrontierHooks_ >= frontierHookCounts_[idx] ) {
			totalFrontierHooks_ -= frontierHookCounts_[idx];
		} else {
			totalFrontierHooks_ = 0u;
		}
		frontierHookCounts_[idx] = 0u;
	}

	void clearAllFrontierStageHooks() noexcept {
		for ( size_t idx = 0u; idx < kEngineRenderStageCount; ++idx ) {
			clearFrontierStageHooks( static_cast<EngineRenderStage>( idx ) );
		}
	}

	[[nodiscard]] bool hasFrontierStageHook( EngineRenderStage stage ) const noexcept {
		const size_t idx = static_cast<size_t>( stage );
		return idx < kEngineRenderStageCount && frontierHookCounts_[idx] > 0u;
	}

	[[nodiscard]] bool hasFrontierStageHook( FrontierStageHookHandle handle ) const noexcept {
		if ( !handle.valid() ) {
			return false;
		}
		const FrontierHookSlot& slot = frontierHooks_[static_cast<size_t>( handle.stage )][handle.slot];
		return slot.active && slot.generation == handle.generation;
	}

	[[nodiscard]] uint32_t frontierStageHookCount( EngineRenderStage stage ) const noexcept {
		const size_t idx = static_cast<size_t>( stage );
		return idx < kEngineRenderStageCount ? frontierHookCounts_[idx] : 0u;
	}

	[[nodiscard]] uint32_t totalFrontierStageHooks() const noexcept { return totalFrontierHooks_; }

	[[nodiscard]] FrontierStageBindings frontierStageBindings() const noexcept {
		FrontierStageBindings out{};
		out.totalRegisteredHooks = totalFrontierHooks_;
		for ( size_t idx = 0u; idx < kEngineRenderStageCount; ++idx ) {
			const uint32_t cnt = frontierHookCounts_[idx];
			out.hooksPerStage[idx] = cnt;
			if ( cnt == 0u ) {
				continue;
			}
			out.boundStageCount += 1u;
			uint32_t mask = 0u;
			for ( uint32_t s = 0u; s < kEngineFrameMaxFrontierHooksPerStage; ++s ) {
				const FrontierHookSlot& slot = frontierHooks_[idx][s];
				if ( slot.active ) {
					const uint32_t bit = static_cast<uint32_t>( slot.subsystem );
					if ( bit < 32u ) {
						mask |= ( 1u << bit );
					}
				}
			}
			out.subsystemMaskPerStage[idx] = mask;
		}
		return out;
	}

	[[nodiscard]] FrontierFrameTelemetry frontierTelemetry() const noexcept { return lastFrontierTelemetry_; }

	[[nodiscard]] bool inspectFrontierStageHook( FrontierStageHookHandle handle,
												 FrontierStageHookInfo& outInfo ) const noexcept {
		if ( !handle.valid() ) {
			return false;
		}
		const size_t idx = static_cast<size_t>( handle.stage );
		const FrontierHookSlot& slot = frontierHooks_[idx][handle.slot];
		if ( !slot.active || slot.generation != handle.generation ) {
			return false;
		}
		outInfo = FrontierStageHookInfo{};
		outInfo.label = slot.label;
		outInfo.stage = handle.stage;
		outInfo.subsystem = slot.subsystem;
		outInfo.mode = slot.mode;
		outInfo.generation = slot.generation;
		outInfo.totalInvocations = slot.totalInvocations;
		outInfo.lastCpuEncodeUs = slot.lastCpuEncodeUs;
		outInfo.active = slot.active;
		outInfo.ranLastFrame = slot.ranLastFrame;
		return true;
	}

	template <class SetupFn, class ExecFn>
	[[nodiscard]] engine::fx::Result<uint32_t, EngineFrameRendererError>
	addCustomPass( std::string_view name, SetupFn&& setup, ExecFn&& exec ) {
		if ( customPasses_.size() >= cfg_.maxCustomPasses ) {
			return engine::fx::Result<uint32_t, EngineFrameRendererError>::failure(
				EngineFrameRendererError::CustomPassLimitExceeded );
		}
		const uint32_t id = static_cast<uint32_t>( customPasses_.size() );
		CustomPassEntry entry{};
		graph::RenderGraph::copyName( entry.name, name );
		entry.setup = CustomPassSetupFn( std::forward<SetupFn>( setup ) );
		entry.exec = CustomPassExecFn( std::forward<ExecFn>( exec ) );
		entry.active = true;
		customPasses_.push_back( std::move( entry ) );
		return engine::fx::Result<uint32_t, EngineFrameRendererError>::success( id );
	}

	void clearCustomPasses() noexcept { customPasses_.clear(); }

	[[nodiscard]] engine::fx::Result<uint64_t, EngineFrameRendererError>
	drainAll( uint32_t timeoutMsOverride = 0u ) noexcept {
		auto res = syncRing_.drainAll( timeoutMsOverride );
		if ( !res ) {
			return engine::fx::Result<uint64_t, EngineFrameRendererError>::failure(
				EngineFrameRendererError::SyncDrainFailed );
		}
		prevGraphicsReadyTicket_ = 0ull;
		return engine::fx::Result<uint64_t, EngineFrameRendererError>::success( res.value() );
	}

	[[nodiscard]] engine::fx::Result<EngineFrameStats, EngineFrameRendererError>
	renderFrame( id<MTLTexture> outputTexture, const EngineFrameInput& frameInput = EngineFrameInput{} ) {
		return renderFrame( syncRing_.graphicsQueue(), syncRing_.effectiveComputeQueue(), outputTexture,
							frameInput );
	}

	[[nodiscard]] engine::fx::Result<EngineFrameStats, EngineFrameRendererError>
	renderFrame( id<MTLCommandQueue> commandQueue, id<MTLCommandQueue> asyncComputeQueue,
				 id<MTLTexture> outputTexture, const EngineFrameInput& frameInput = EngineFrameInput{} ) {
		if ( !initialized_ ) {
			return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
				EngineFrameRendererError::NotInitialized );
		}
		if ( outputTexture == nil || outputTexture.textureType != MTLTextureType2D ||
			 ( outputTexture.usage & MTLTextureUsageShaderWrite ) == 0u ) {
			return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
				EngineFrameRendererError::InvalidOutputTexture );
		}

		// Validate external async buffer bounds at entry before mutating sync ring or pacer state.
		const size_t asyncStageIdx = static_cast<size_t>( EngineRenderStage::AsyncComputePrepass );
		const bool hasAsyncConsumer =
			cfg_.enableAsyncComputePrepass &&
			( static_cast<bool>( stageCallbacks_[asyncStageIdx] ) || frontierHookCounts_[asyncStageIdx] > 0u );
		uint32_t asyncWords = 0u;
		if ( cfg_.enableAsyncComputePrepass && frameInput.externalAsyncBuffer != nil ) {
			const size_t maxWords =
				static_cast<size_t>( frameInput.externalAsyncBuffer.length ) / sizeof( uint32_t );
			if ( maxWords == 0u || static_cast<size_t>( frameInput.externalAsyncWordCount ) > maxWords ) {
				return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
					EngineFrameRendererError::InvalidAsyncBuffer );
			}
			const uint32_t clampedMaxWords =
				static_cast<uint32_t>( std::min<size_t>( maxWords, static_cast<size_t>( UINT32_MAX ) ) );
			asyncWords = ( frameInput.externalAsyncWordCount > 0u ) ? frameInput.externalAsyncWordCount : clampedMaxWords;
		}

		if ( activeStreamer_ != nullptr && !activeStreamer_->isIdleFast() ) {
			(void)activeStreamer_->tick();
		}

		auto frameCtxRes = syncRing_.beginFrame();
		if ( !frameCtxRes ) {
			return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
				EngineFrameRendererError::FrameBeginFailed );
		}
		const FrameContext syncFrame = frameCtxRes.value();

		const uint64_t uploadBefore = syncRing_.stats().totalUploadBytes;
		const uint64_t readbackBefore = syncRing_.stats().totalReadbackBytes;

		const uint64_t compileStartNs = detail::frameRendererSteadyNowNs();

		renderGraph_.setActiveFrameSlot( syncFrame.slotIndex );
		renderGraph_.reset();
		activeTargets_ = detail::declareStandardTargets( renderGraph_, cfg_, depthFormat_ );
		activeTargets_.hOutput = renderGraph_.importTexture( "OutputTexture", outputTexture, true );

		detail::registerStandardPasses( renderGraph_, cfg_, activeTargets_, [this]( EngineRenderStage stage ) {
			return [this, stage]( id<MTLCommandBuffer> cb, const graph::PassResources& res ) {
				this->invokeStage( stage, cb, res );
			};
		} );

		for ( uint32_t i = 0u; i < static_cast<uint32_t>( customPasses_.size() ); ++i ) {
			auto& cp = customPasses_[i];
			if ( !cp.active ) {
				continue;
			}
			(void)renderGraph_.addPass(
				std::string_view( cp.name.data() ),
				[&]( graph::PassBuilder& b ) {
					if ( cp.setup ) {
						cp.setup( b, activeTargets_ );
					}
				},
				[this, i]( id<MTLCommandBuffer> cb, const graph::PassResources& res ) {
					this->invokeCustomPass( i, cb, res );
				} );
		}

		auto compRes = renderGraph_.compile();
		const uint64_t compileEndNs = detail::frameRendererSteadyNowNs();
		if ( !compRes ) {
			syncRing_.abortFrame();
			return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
				EngineFrameRendererError::GraphCompileFailed );
		}
		const graph::CompileReport compileRep = compRes.value();

		const uint64_t encodeStartNs = detail::frameRendererSteadyNowNs();

		id<MTLCommandQueue> gfxQueue = commandQueue != nil ? commandQueue : syncRing_.graphicsQueue();
		id<MTLCommandBuffer> graphicsCmd = gfxQueue != nil ? [gfxQueue commandBuffer] : nil;
		if ( graphicsCmd == nil ) {
			syncRing_.abortFrame();
			return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
				EngineFrameRendererError::CommandBufferUnavailable );
		}

		id<MTLCommandBuffer> computeCmd = nil;
		if ( hasAsyncConsumer ) {
			id<MTLCommandQueue> cmpQueue =
				asyncComputeQueue != nil ? asyncComputeQueue : syncRing_.effectiveComputeQueue();
			computeCmd = cmpQueue != nil ? [cmpQueue commandBuffer] : nil;
			if ( computeCmd == nil ) {
				syncRing_.abortFrame();
				return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
					EngineFrameRendererError::CommandBufferUnavailable );
			}
		}

		if ( !ensureTemporalHistoryTextures() ) {
			syncRing_.abortFrame();
			return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
				EngineFrameRendererError::FrameBeginFailed );
		}

		const FrameSyncAllocation uniformAlloc = syncRing_.allocateUpload( sizeof( EngineFrameUniforms ) );
		const FrameSyncAllocation summaryRbAlloc =
			syncRing_.allocateReadback( sizeof( EngineFrameGpuSummary ) );
		if ( !uniformAlloc.valid() || !summaryRbAlloc.valid() ) {
			syncRing_.abortFrame();
			return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
				EngineFrameRendererError::FrameBeginFailed );
		}

		// Resolve GpuScene.h instances, materials, and lights (direct zero-copy Metal buffers take precedence;
		// otherwise upload CPU spans zero-alloc through FrameSyncRing's lockless UMA arena).
		id<MTLBuffer> resolvedInstBuf = frameInput.gpuInstanceBuffer;
		uint64_t resolvedInstOff = 0ull;
		uint32_t instCount = ( resolvedInstBuf != nil ) ? frameInput.gpuInstanceCount
														: static_cast<uint32_t>( frameInput.gpuInstances.size() );
		if ( resolvedInstBuf == nil && instCount > 0u ) {
			const FrameSyncAllocation a =
				syncRing_.allocateUpload( static_cast<size_t>( instCount ) * sizeof( scene::GpuInstanceRecord ) );
			if ( !a.valid() ) {
				syncRing_.abortFrame();
				return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
					EngineFrameRendererError::FrameBeginFailed );
			}
			std::memcpy( a.cpuPtr, frameInput.gpuInstances.data(),
						 static_cast<size_t>( instCount ) * sizeof( scene::GpuInstanceRecord ) );
			resolvedInstBuf = a.buffer;
			resolvedInstOff = a.offsetBytes;
		}

		id<MTLBuffer> resolvedMatBuf = frameInput.gpuMaterialBuffer;
		uint64_t resolvedMatOff = 0ull;
		uint32_t matCount = ( resolvedMatBuf != nil ) ? frameInput.gpuMaterialCount
													  : static_cast<uint32_t>( frameInput.gpuMaterials.size() );
		if ( resolvedMatBuf == nil && matCount > 0u ) {
			const FrameSyncAllocation a =
				syncRing_.allocateUpload( static_cast<size_t>( matCount ) * sizeof( scene::GpuMaterialSlotRecord ) );
			if ( !a.valid() ) {
				syncRing_.abortFrame();
				return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
					EngineFrameRendererError::FrameBeginFailed );
			}
			std::memcpy( a.cpuPtr, frameInput.gpuMaterials.data(),
						 static_cast<size_t>( matCount ) * sizeof( scene::GpuMaterialSlotRecord ) );
			resolvedMatBuf = a.buffer;
			resolvedMatOff = a.offsetBytes;
		}

		id<MTLBuffer> resolvedLightBuf = frameInput.gpuLightBuffer;
		uint64_t resolvedLightOff = 0ull;
		uint32_t lightCount = ( resolvedLightBuf != nil ) ? frameInput.gpuLightCount
														  : static_cast<uint32_t>( frameInput.gpuLights.size() );
		if ( resolvedLightBuf == nil && lightCount > 0u ) {
			const FrameSyncAllocation a =
				syncRing_.allocateUpload( static_cast<size_t>( lightCount ) * sizeof( scene::GpuLightRecord ) );
			if ( !a.valid() ) {
				syncRing_.abortFrame();
				return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
					EngineFrameRendererError::FrameBeginFailed );
			}
			std::memcpy( a.cpuPtr, frameInput.gpuLights.data(),
						 static_cast<size_t>( lightCount ) * sizeof( scene::GpuLightRecord ) );
			resolvedLightBuf = a.buffer;
			resolvedLightOff = a.offsetBytes;
		}

		id<MTLBuffer> resolvedStdVertBuf = frameInput.standardMeshVertexBuffer;
		uint64_t resolvedStdVertOff = 0ull;
		if ( resolvedStdVertBuf == nil && !frameInput.standardMeshVertices.empty() ) {
			const size_t bytes = frameInput.standardMeshVertices.size() * sizeof( StandardMeshVertex );
			const FrameSyncAllocation a = syncRing_.allocateUpload( bytes );
			if ( !a.valid() ) {
				syncRing_.abortFrame();
				return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
					EngineFrameRendererError::FrameBeginFailed );
			}
			std::memcpy( a.cpuPtr, frameInput.standardMeshVertices.data(), bytes );
			resolvedStdVertBuf = a.buffer;
			resolvedStdVertOff = a.offsetBytes;
		}
		id<MTLBuffer> resolvedStdIdxBuf = frameInput.standardMeshIndexBuffer;
		uint64_t resolvedStdIdxOff = 0ull;
		if ( resolvedStdIdxBuf == nil && !frameInput.standardMeshIndices.empty() ) {
			const size_t bytes = frameInput.standardMeshIndices.size() * sizeof( uint32_t );
			const FrameSyncAllocation a = syncRing_.allocateUpload( bytes );
			if ( !a.valid() ) {
				syncRing_.abortFrame();
				return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
					EngineFrameRendererError::FrameBeginFailed );
			}
			std::memcpy( a.cpuPtr, frameInput.standardMeshIndices.data(), bytes );
			resolvedStdIdxBuf = a.buffer;
			resolvedStdIdxOff = a.offsetBytes;
		}

		const FrameStep step = frameInput.useExplicitTimestamp
								   ? pacer_.advanceAt( frameInput.explicitTimestampNs )
								   : pacer_.advance();

		const bool useExternalAsyncBuf = hasAsyncConsumer && ( frameInput.externalAsyncBuffer != nil );
		id<MTLBuffer> asyncBuf = useExternalAsyncBuf ? frameInput.externalAsyncBuffer : nil;

		// Detect temporal discontinuities (first frame, async GPU failure, explicit cut, FOV shift, or resize).
		const bool prevAsyncGpuFailed = asyncHistoryInvalidated_.exchange( false, std::memory_order_acq_rel );
		const float currFovDeg = frameInput.camera.verticalFov.raw();
		const bool fovChanged = temporalHistoryValid_ && ( std::fabs( currFovDeg - prevFrameFovDeg_ ) > 1e-3f );
		const bool resetHistory = !temporalHistoryValid_ || prevAsyncGpuFailed ||
								  frameInput.invalidateTemporalHistory || frameInput.camera.cameraCut || fovChanged;
		if ( resetHistory && temporalHistoryValid_ ) {
			temporalHistoryResetCount_ += 1ull;
		}
		const bool frameHistoryValid = !resetHistory;

		const simd_float4x4 currVp = frameInput.camera.computeViewProjCm( cfg_.renderWidth, cfg_.renderHeight );
		const simd_float4x4 currInvVp =
			frameInput.camera.useExplicitMatrices ? frameInput.camera.explicitInvViewProj : simd_inverse( currVp );
		const simd_float4x4 prevVp =
			frameInput.camera.useExplicitMatrices ? frameInput.camera.explicitPrevViewProj
												  : ( frameHistoryValid ? prevFrameViewProj_ : currVp );

		const simd_float3 camPosCm = frameInput.camera.positionCm();
		const simd_float3 camFwd = simd_length( frameInput.camera.forward ) > 1e-5f
									   ? simd_normalize( frameInput.camera.forward )
									   : simd_make_float3( 1.0f, 0.0f, 0.0f );
		const simd_float3 sunDir = simd_length( frameInput.camera.sunDirection ) > 1e-5f
									   ? simd_normalize( frameInput.camera.sunDirection )
									   : simd_make_float3( 0.4f, 0.3f, 0.8660254f );

		activeSceneTlas_ = frameInput.sceneTlas;
		activeSceneBlasList_ = frameInput.sceneBlasList;
		activeExternalShadowMap_ = nil;
		activeExternalShadowVp_ = matrix_identity_float4x4;

		const uint32_t frameStageFlags = cfg_.stageFlagMask();
		uint32_t frameSceneFlags = kSceneFlagNone;
		if ( frameInput.albedoTextureArray != nil ) {
			frameSceneFlags |= kSceneFlagHasAlbedoTexArray;
		}
		if ( frameInput.externalUiTexture != nil ) {
			frameSceneFlags |= kSceneFlagHasExternalUiTex;
		}
		if ( resolvedInstBuf != nil && instCount > 0u ) {
			frameSceneFlags |= kSceneFlagHasGpuSceneInstances;
		}
		if ( resolvedMatBuf != nil && matCount > 0u ) {
			frameSceneFlags |= kSceneFlagHasGpuSceneMaterials;
		}
		if ( activeSceneTlas_ != nil ) {
			frameSceneFlags |= kSceneFlagHasSceneTlas;
		}
		if ( frameInput.gpuVisibleRefsBuffer != nil ) {
			frameSceneFlags |= kSceneFlagHasGpuVisibleRefs;
		}
		if ( frameInput.gpuInstanceClusterRemapBuffer != nil ) {
			frameSceneFlags |= kSceneFlagHasClusterRemap;
		}

		activeUniforms_ = EngineFrameUniforms{};
		activeUniforms_.width = cfg_.renderWidth;
		activeUniforms_.height = cfg_.renderHeight;
		activeUniforms_.frameIndex = static_cast<uint32_t>( step.frameIndex );
		activeUniforms_.frameSeed = frameInput.frameSeed;
		activeUniforms_.stageFlags = frameStageFlags;
		activeUniforms_.reservedWorkCount = asyncWords;
		activeUniforms_.lightCount = lightCount;
		activeUniforms_.instanceCount = instCount;
		activeUniforms_.materialCount = matCount;
		activeUniforms_.sceneFlags = frameSceneFlags;
		activeUniforms_.dtSec = static_cast<float>( step.dtSec );
		activeUniforms_.elapsedSec = static_cast<float>( step.elapsedSec );
		activeUniforms_.exposure = frameInput.camera.exposure;
		activeUniforms_.uiAlpha = frameInput.camera.uiAlpha;
		activeUniforms_.taaMinBlend = 0.08f;
		activeUniforms_.taaMaxBlend = 0.50f;
		activeUniforms_.cameraPosNear =
			simd_make_float4( camPosCm.x, camPosCm.y, camPosCm.z, frameInput.camera.nearPlane.raw() * kEngineMetersToCm );
		activeUniforms_.cameraForwardFar =
			simd_make_float4( camFwd.x, camFwd.y, camFwd.z, frameInput.camera.farPlane.raw() * kEngineMetersToCm );
		activeUniforms_.sunDirAndIntensity =
			simd_make_float4( sunDir.x, sunDir.y, sunDir.z, frameInput.camera.sunIntensity );
		activeUniforms_.sunColorAndHistoryValid =
			simd_make_float4( frameInput.camera.sunColor.x, frameInput.camera.sunColor.y,
							  frameInput.camera.sunColor.z, frameHistoryValid ? 1.0f : 0.0f );
		activeUniforms_.jitterCurrPrev =
			simd_make_float4( frameInput.camera.jitterPx.x, frameInput.camera.jitterPx.y,
							  frameHistoryValid ? prevFrameJitterPx_.x : frameInput.camera.jitterPx.x,
							  frameHistoryValid ? prevFrameJitterPx_.y : frameInput.camera.jitterPx.y );
		activeUniforms_.viewProj = currVp;
		activeUniforms_.prevViewProj = prevVp;
		activeUniforms_.invViewProj = currInvVp;
		std::memcpy( uniformAlloc.cpuPtr, &activeUniforms_, sizeof( activeUniforms_ ) );

		const uint32_t histReadIdx = taaHistoryReadIndex_ & 1u;
		const uint32_t histWriteIdx = histReadIdx ^ 1u;
		activeWrittenAttachmentMask_ = 0u;
		activeStageContractFailed_ = false;
		activeStageFailCode_ = EngineFrameRendererError::MissingStageAttachmentWrite;
		activeUsedHwRtShadows_ = false;
		activeShadowBackendUsed_ = ShadowBackendUsed::None;

		activeMaterialIdsScratch_.clear();
		activeMaterialFlagsScratch_.clear();
		if ( compiledMaterialProvider_ != nullptr ) {
			if ( !frameInput.gpuMaterials.empty() ) {
				const size_t n = frameInput.gpuMaterials.size();
				if ( activeMaterialIdsScratch_.capacity() < n ) {
					activeMaterialIdsScratch_.reserve( n );
					activeMaterialFlagsScratch_.reserve( n );
				}
				for ( const auto& mr : frameInput.gpuMaterials ) {
					activeMaterialIdsScratch_.push_back( mr.materialId );
					activeMaterialFlagsScratch_.push_back( mr.flags );
				}
			} else if ( resolvedMatBuf != nil && resolvedMatBuf.storageMode == MTLStorageModeShared &&
						matCount > 0u ) {
				const size_t availBytes =
					( resolvedMatOff < static_cast<uint64_t>( resolvedMatBuf.length ) )
						? static_cast<size_t>( static_cast<uint64_t>( resolvedMatBuf.length ) - resolvedMatOff )
						: 0u;
				const size_t n = std::min<size_t>( matCount, availBytes / sizeof( scene::GpuMaterialSlotRecord ) );
				if ( n > 0u ) {
					if ( activeMaterialIdsScratch_.capacity() < n ) {
						activeMaterialIdsScratch_.reserve( n );
						activeMaterialFlagsScratch_.reserve( n );
					}
					const auto* base = reinterpret_cast<const scene::GpuMaterialSlotRecord*>(
						static_cast<const uint8_t*>( resolvedMatBuf.contents ) + resolvedMatOff );
					for ( size_t i = 0u; i < n; ++i ) {
						activeMaterialIdsScratch_.push_back( base[i].materialId );
						activeMaterialFlagsScratch_.push_back( base[i].flags );
					}
				}
			}
		}

		activeFrameCtx_.frameTicket = syncFrame.frameTicket;
		activeFrameCtx_.sceneFrameIndex =
			( frameInput.sceneFrameIndex != 0ull ) ? frameInput.sceneFrameIndex : syncFrame.frameTicket;
		activeFrameCtx_.slotIndex = syncFrame.slotIndex;
		activeFrameCtx_.dtSec = step.dtSec;
		activeFrameCtx_.elapsedSec = step.elapsedSec;
		activeFrameCtx_.camera = frameInput.camera;
		activeFrameCtx_.frameInput = &frameInput;
		activeFrameCtx_.uniforms = &activeUniforms_;
		activeFrameCtx_.uniformAlloc = uniformAlloc;
		activeFrameCtx_.summaryReadbackAlloc = summaryRbAlloc;
		activeFrameCtx_.gpuInstanceBuffer = resolvedInstBuf;
		activeFrameCtx_.gpuInstanceOffset = resolvedInstOff;
		activeFrameCtx_.gpuInstanceCount = instCount;
		activeFrameCtx_.gpuMaterialBuffer = resolvedMatBuf;
		activeFrameCtx_.gpuMaterialOffset = resolvedMatOff;
		activeFrameCtx_.gpuMaterialCount = matCount;
		activeFrameCtx_.gpuLightBuffer = resolvedLightBuf;
		activeFrameCtx_.gpuLightOffset = resolvedLightOff;
		activeFrameCtx_.gpuLightCount = lightCount;
		activeFrameCtx_.gpuVisibleRefsBuffer = frameInput.gpuVisibleRefsBuffer;
		activeFrameCtx_.gpuComplexVisibleRefsBuffer = frameInput.gpuComplexVisibleRefsBuffer;
		activeFrameCtx_.gpuSimpleIndirectDrawsBuffer = frameInput.gpuSimpleIndirectDrawsBuffer;
		activeFrameCtx_.gpuComplexIndirectDrawsBuffer = frameInput.gpuComplexIndirectDrawsBuffer;
		activeFrameCtx_.gpuSimpleSummaryArgsBuffer = frameInput.gpuSimpleSummaryArgsBuffer;
		activeFrameCtx_.gpuComplexSummaryArgsBuffer = frameInput.gpuComplexSummaryArgsBuffer;
		activeFrameCtx_.gpuSimplePhaseRangeBuffer = frameInput.gpuSimplePhaseRangeBuffer;
		activeFrameCtx_.gpuComplexPhaseRangeBuffer = frameInput.gpuComplexPhaseRangeBuffer;
		activeFrameCtx_.gpuInstanceClusterRemapBuffer = frameInput.gpuInstanceClusterRemapBuffer;
		activeFrameCtx_.gpuRemapDispatchArgsBuffer = frameInput.gpuRemapDispatchArgsBuffer;
		activeFrameCtx_.gpuSceneCountersBuffer = frameInput.gpuSceneCountersBuffer;
		activeFrameCtx_.hasAttachedGpuScene = frameInput.hasAttachedGpuScene;
		activeFrameCtx_.activeSceneTlas = &activeSceneTlas_;
		activeFrameCtx_.activeSceneBlasList = &activeSceneBlasList_;
		activeFrameCtx_.activeDirectionalShadowMap = &activeExternalShadowMap_;
		activeFrameCtx_.activeDirectionalShadowViewProj = &activeExternalShadowVp_;
		activeFrameCtx_.suggestedDirectionalShadowViewProj = computeBaselineShadowViewProj();
		activeFrameCtx_.standardMeshVertexBuffer = resolvedStdVertBuf;
		activeFrameCtx_.standardMeshVertexOffset = resolvedStdVertOff;
		activeFrameCtx_.standardMeshIndexBuffer = resolvedStdIdxBuf;
		activeFrameCtx_.standardMeshIndexOffset = resolvedStdIdxOff;
		activeFrameCtx_.standardMeshDraws = frameInput.standardMeshDraws;
		activeFrameCtx_.asyncComputeBuffer = asyncBuf;
		activeFrameCtx_.asyncComputeWordCount = asyncWords;
		activeFrameCtx_.pendingAsyncComputeTicket = &activeAsyncComputeTicket_;
		activeFrameCtx_.asyncWaitFailed = &activeAsyncWaitFailed_;
		activeFrameCtx_.stageContractFailed = &activeStageContractFailed_;
		activeFrameCtx_.stageFailCode = &activeStageFailCode_;
		activeFrameCtx_.writtenAttachmentMask = &activeWrittenAttachmentMask_;
		activeFrameCtx_.compiledMaterialProvider = compiledMaterialProvider_;
		activeFrameCtx_.activeMaterialIds =
			activeMaterialIdsScratch_.empty() ? nullptr : activeMaterialIdsScratch_.data();
		activeFrameCtx_.activeMaterialFlags =
			activeMaterialFlagsScratch_.empty() ? nullptr : activeMaterialFlagsScratch_.data();
		activeFrameCtx_.activeMaterialCount = static_cast<uint32_t>( activeMaterialIdsScratch_.size() );
		activeFrameCtx_.syncRing = &syncRing_;
		activeFrameCtx_.graphExec = &activeGraphExec_;
		activeFrameCtx_.viewProj = currVp;
		activeFrameCtx_.prevViewProj = prevVp;
		activeFrameCtx_.invViewProj = currInvVp;
		activeFrameCtx_.historyColorTexture = taaHistoryColor_[histReadIdx];
		activeFrameCtx_.prevDepthTexture = taaHistoryDepth_[histReadIdx];
		activeFrameCtx_.nextHistoryColorTexture = taaHistoryColor_[histWriteIdx];
		activeFrameCtx_.nextPrevDepthTexture = taaHistoryDepth_[histWriteIdx];
		activeFrameCtx_.albedoTextureArray = frameInput.albedoTextureArray;
		activeFrameCtx_.externalUiTexture = frameInput.externalUiTexture;
		activeFrameCtx_.historyValid = frameHistoryValid;
		activeFrameCtx_.hDepth = activeTargets_.hDepth;
		activeFrameCtx_.hGBufferA = activeTargets_.hGBufferA;
		activeFrameCtx_.hGBufferB = activeTargets_.hGBufferB;
		activeFrameCtx_.hMotion = activeTargets_.hMotion;
		activeFrameCtx_.hShadowMask = activeTargets_.hShadowMask;
		activeFrameCtx_.hDirectLight = activeTargets_.hDirectLight;
		activeFrameCtx_.hGiRadiance = activeTargets_.hGiRadiance;
		activeFrameCtx_.hReflections = activeTargets_.hReflections;
		activeFrameCtx_.hAtmosphere = activeTargets_.hAtmosphere;
		activeFrameCtx_.hOitVfx = activeTargets_.hOitVfx;
		activeFrameCtx_.hHdrScene = activeTargets_.hHdrScene;
		activeFrameCtx_.hOpticsHdr = activeTargets_.hOpticsHdr;
		activeFrameCtx_.hTaaOutput = activeTargets_.hTaaOutput;
		activeFrameCtx_.hLdrPresent = activeTargets_.hLdrPresent;
		activeFrameCtx_.hUiColor = activeTargets_.hUiColor;
		activeFrameCtx_.hOutput = activeTargets_.hOutput;

		activeFrontierTelemetry_ = FrontierFrameTelemetry{};
		if ( totalFrontierHooks_ > 0u ) {
			activeFrontierTelemetry_.registeredHookCount = totalFrontierHooks_;
			for ( size_t stageIdx = 0u; stageIdx < kEngineRenderStageCount; ++stageIdx ) {
				if ( frontierHookCounts_[stageIdx] == 0u ) {
					continue;
				}
				for ( uint32_t s = 0u; s < kEngineFrameMaxFrontierHooksPerStage; ++s ) {
					frontierHooks_[stageIdx][s].ranLastFrame = false;
				}
			}
		}

		uint64_t asyncComputeTicket = 0ull;
		bool computeCommitted = false;
		if ( hasAsyncConsumer ) {
			if ( useExternalAsyncBuf && prevGraphicsReadyTicket_ > 0ull ) {
				if ( !syncRing_.waitGraphicsOnCompute( computeCmd, prevGraphicsReadyTicket_ ) ) {
					syncRing_.abortFrame();
					return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
						EngineFrameRendererError::AsyncSyncFailed );
				}
			}

			activeGraphExec_.commandBuffer = computeCmd;
			activeGraphExec_.resources = nullptr;
			activeGraphExec_.renderWidth = cfg_.renderWidth;
			activeGraphExec_.renderHeight = cfg_.renderHeight;
			activeGraphExec_.deferEndSync = false;
			if ( stageCallbacks_[asyncStageIdx] ) {
				stageCallbacks_[asyncStageIdx]( activeFrameCtx_ );
			} else {
				(void)runFrontierPreAndReplaceHooks( EngineRenderStage::AsyncComputePrepass );
				runFrontierPostHooks( EngineRenderStage::AsyncComputePrepass );
			}

			// Propagate any TLAS published by AsyncComputePrepass into frame uniforms before graphics runs.
			if ( activeSceneTlas_ != nil && ( activeUniforms_.sceneFlags & kSceneFlagHasSceneTlas ) == 0u ) {
				activeUniforms_.sceneFlags |= kSceneFlagHasSceneTlas;
				std::memcpy( uniformAlloc.cpuPtr, &activeUniforms_, sizeof( activeUniforms_ ) );
			}

			auto sigRes = syncRing_.signalComputeReady( computeCmd );
			if ( !sigRes ) {
				syncRing_.abortFrame();
				return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
					EngineFrameRendererError::AsyncSyncFailed );
			}
			asyncComputeTicket = sigRes.value();
			[computeCmd commit];
			computeCommitted = true;
		}

		// RenderGraph's placement MTLHeap, MTLFences, and cached MTLTextures are ring-buffered
		// across syncFrame.slotIndex (guaranteed GPU-retired by syncRing_.beginFrame()), enabling
		// true multi-frame GPU pipelining with zero inter-frame graphics wait stalls!
		activeAsyncComputeTicket_ = asyncComputeTicket;
		activeAsyncWaitFailed_ = false;
		auto execRes = renderGraph_.execute( graphicsCmd );
		flushActiveComputeEncoder();
		if ( !execRes || activeAsyncWaitFailed_ || activeStageContractFailed_ ) {
			activeAsyncComputeTicket_ = 0ull;
			if ( computeCommitted ) {
				[computeCmd waitUntilCompleted];
			}
			syncRing_.abortFrame();
			const EngineFrameRendererError failCode =
				activeStageContractFailed_ ? activeStageFailCode_
										   : ( activeAsyncWaitFailed_ ? EngineFrameRendererError::AsyncSyncFailed
																	  : EngineFrameRendererError::GraphExecuteFailed );
			return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure( failCode );
		}

		if ( activeAsyncComputeTicket_ > 0ull ) {
			if ( !syncRing_.waitComputeOnGraphics( graphicsCmd, activeAsyncComputeTicket_ ) ) {
				activeAsyncComputeTicket_ = 0ull;
				if ( computeCommitted ) {
					[computeCmd waitUntilCompleted];
				}
				syncRing_.abortFrame();
				return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
					EngineFrameRendererError::AsyncSyncFailed );
			}
			activeAsyncComputeTicket_ = 0ull;
		}

		bool captureBlitEncoded = false;
		if ( frameInput.captureBlitDestination != nil &&
			 frameInput.captureBlitDestination.pixelFormat == outputTexture.pixelFormat ) {
			id<MTLBlitCommandEncoder> capBlit = [graphicsCmd blitCommandEncoder];
			if ( capBlit != nil ) {
				const NSUInteger copyW =
					std::min<NSUInteger>( outputTexture.width, frameInput.captureBlitDestination.width );
				const NSUInteger copyH =
					std::min<NSUInteger>( outputTexture.height, frameInput.captureBlitDestination.height );
				if ( copyW > 0u && copyH > 0u ) {
					[capBlit copyFromTexture:outputTexture
								 sourceSlice:0
								 sourceLevel:0
								sourceOrigin:MTLOriginMake( 0, 0, 0 )
								  sourceSize:MTLSizeMake( copyW, copyH, 1 )
								   toTexture:frameInput.captureBlitDestination
							destinationSlice:0
							destinationLevel:0
						   destinationOrigin:MTLOriginMake( 0, 0, 0 )];
					captureBlitEncoded = true;
				}
				[capBlit endEncoding];
			}
		}

		bool presentedDrawable = false;
		if ( frameInput.presentDrawable != nil ) {
			[graphicsCmd presentDrawable:frameInput.presentDrawable];
			presentedDrawable = true;
		}

		uint64_t nextGraphicsReadyTicket = prevGraphicsReadyTicket_;
		if ( hasAsyncConsumer ) {
			auto gfxSig = syncRing_.signalGraphicsReady( graphicsCmd );
			if ( !gfxSig ) {
				if ( computeCommitted ) {
					[computeCmd waitUntilCompleted];
				}
				syncRing_.abortFrame();
				return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
					EngineFrameRendererError::AsyncSyncFailed );
			}
			nextGraphicsReadyTicket = gfxSig.value();
		}

		auto endRes = syncRing_.endFrame( graphicsCmd );
		if ( !endRes ) {
			if ( computeCommitted ) {
				[computeCmd waitUntilCompleted];
			}
			syncRing_.abortFrame();
			return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
				EngineFrameRendererError::FrameEndFailed );
		}

		{
			// Always observe GPU completion status asynchronously so any failed command buffer
			// invalidates temporal history on the next frame without ever blocking pipelining!
			const FrameGpuCompletedCallbackFn cbFn = frameInput.onGpuCompleted;
			void* const cbCtx = frameInput.onGpuCompletedContext;
			const uint64_t cbTicket = endRes.value();
			const uint32_t cbFrameIdx = activeUniforms_.frameIndex;
			const uint64_t cbSummaryOff = summaryRbAlloc.offsetBytes;
			std::atomic<bool>* const histInvalidFlag = &asyncHistoryInvalidated_;
			[graphicsCmd addCompletedHandler:^( id<MTLCommandBuffer> completedCb ) {
				const bool ok = ( completedCb.status == MTLCommandBufferStatusCompleted );
				if ( !ok ) {
					histInvalidFlag->store( true, std::memory_order_release );
				}
				if ( cbFn != nullptr ) {
					cbFn( cbCtx, cbTicket, cbFrameIdx, cbSummaryOff, ok );
				}
			}];
		}

		const uint64_t encodeEndNs = detail::frameRendererSteadyNowNs();
		[graphicsCmd commit];
		if ( hasAsyncConsumer ) {
			prevGraphicsReadyTicket_ = nextGraphicsReadyTicket;
		}
		// Advance persistent temporal history ping-pong state only after frame commit succeeds.
		prevFrameViewProj_ = currVp;
		prevFrameJitterPx_ = frameInput.camera.jitterPx;
		prevFrameFovDeg_ = currFovDeg;
		taaHistoryReadIndex_ = histWriteIdx;
		temporalHistoryValid_ = true;

		bool deterministicDrained = false;
		if ( pacer_.requiresDeterministicDrain() ) {
			auto drainRes = syncRing_.drainAll();
			if ( !drainRes ) {
				return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
					EngineFrameRendererError::SyncDrainFailed );
			}
			prevGraphicsReadyTicket_ = 0ull;
			deterministicDrained = true;
		} else if ( frameInput.paceToNextFrame ) {
			(void)pacer_.paceToNextFrame();
		}

		const FrameSyncStats sStats = syncRing_.stats();
		EngineFrameStats out{};
		out.frameTicket = endRes.value();
		out.sceneFrameIndex = activeFrameCtx_.sceneFrameIndex;
		out.frameIndex = activeUniforms_.frameIndex;
		out.slotIndex = syncFrame.slotIndex;
		out.livePassCount = compileRep.executedPassCount;
		out.culledPassCount = compileRep.culledPassCount;
		out.liveTransientCount = compileRep.liveTransientCount;
		out.memorylessCount = compileRep.memorylessCount;
		out.unaliasedTransientBytes = compileRep.unaliasedBytes;
		out.transientHeapBytes = compileRep.aliasedHeapBytes;
		out.backingHeapCapacityBytes =
			renderGraph_.transientHeap() != nil ? static_cast<size_t>( renderGraph_.transientHeap().size ) : 0u;
		out.aliasedSavingsRatio = ( compileRep.aliasedHeapBytes > 0u )
									  ? ( static_cast<double>( compileRep.unaliasedBytes ) /
										  static_cast<double>( compileRep.aliasedHeapBytes ) )
									  : 1.0;
		out.peakVramSavedPercent = compileRep.peakVramSavedPercent;
		out.cpuCompileUs = static_cast<double>( compileEndNs - compileStartNs ) * 1e-3;
		out.cpuEncodeUs = static_cast<double>( encodeEndNs - encodeStartNs ) * 1e-3;
		out.uploadBytesUsed = sStats.totalUploadBytes - uploadBefore;
		out.readbackBytesUsed = sStats.totalReadbackBytes - readbackBefore;
		out.summaryReadbackOffset = summaryRbAlloc.offsetBytes;
		out.fenceCount = compileRep.fenceCount;
		out.asyncComputeTicket = asyncComputeTicket;
		out.dtSec = step.dtSec;
		out.elapsedSec = step.elapsedSec;
		out.usedAotMetallib = usedAotMetallib_;
		out.usedBinaryArchive = usedBinaryArchive_;
		out.deterministicDrained = deterministicDrained;
		out.temporalHistoryValid = frameHistoryValid;
		out.temporalHistoryResetCount = temporalHistoryResetCount_;
		out.writtenAttachmentMask = activeWrittenAttachmentMask_;
		out.usedHardwareRtShadows = activeUsedHwRtShadows_;
		out.shadowBackendUsed = activeShadowBackendUsed_;
		out.rtCapability = rtCapability_;
		out.presentedDrawable = presentedDrawable;
		out.captureBlitEncoded = captureBlitEncoded;
		if ( totalFrontierHooks_ > 0u ) {
			uint32_t execStages = 0u;
			for ( size_t stageIdx = 0u; stageIdx < kEngineRenderStageCount; ++stageIdx ) {
				if ( activeFrontierTelemetry_.executedHooksPerStage[stageIdx] > 0u ) {
					execStages += 1u;
				}
			}
			activeFrontierTelemetry_.executedStageCount = execStages;
			activeFrontierTelemetry_.cumulativeHookInvocations = cumulativeFrontierHookInvocations_;
			lastFrontierTelemetry_ = activeFrontierTelemetry_;
		} else {
			lastFrontierTelemetry_ = FrontierFrameTelemetry{};
		}

		out.pacerStats = pacer_.telemetry();
		out.syncStats = sStats;
		out.frontierTelemetry = lastFrontierTelemetry_;
		return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::success( out );
	}
};

// ============================================================================
// Pure Lazy engine::fx::Effect Builder for EngineFrameRenderer Composition
// ============================================================================
struct FrameRenderCap {
	EngineFrameRenderer* renderer = nullptr;
	id<MTLCommandQueue> graphicsQueue = nil;
	id<MTLCommandQueue> computeQueue = nil;
};

[[nodiscard]] inline auto makeRenderFrameEffect( id<MTLTexture> outputTexture, EngineFrameInput frameInput ) {
	return engine::fx::defer<EngineFrameStats, EngineFrameRendererError, engine::fx::Env<FrameRenderCap>>(
		[outputTexture, frameInput = std::move( frameInput )]( const auto& env )
			-> engine::fx::Result<EngineFrameStats, EngineFrameRendererError> {
			const auto& cap = env.template get<FrameRenderCap>();
			if ( cap.renderer == nullptr ) {
				return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
					EngineFrameRendererError::NotInitialized );
			}
			if ( cap.graphicsQueue != nil || cap.computeQueue != nil ) {
				return cap.renderer->renderFrame( cap.graphicsQueue, cap.computeQueue, outputTexture, frameInput );
			}
			return cap.renderer->renderFrame( outputTexture, frameInput );
		} );
}

#endif // __OBJC__

} // namespace engine::render
