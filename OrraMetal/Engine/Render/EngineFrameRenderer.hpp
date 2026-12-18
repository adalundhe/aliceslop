#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Units.hpp"
#include "Engine/Render/FramePacer.hpp"
#include "Engine/Render/FrameSyncRing.h"
#include "Engine/Render/FrameSyncRing.hpp"
#include "Engine/Render/Graph/RenderGraph.hpp"

#include <algorithm>
#include <array>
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
inline constexpr uint32_t kEngineFrameAsyncWordCount = 4096u;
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

struct EngineFrameRendererConfig {
	uint32_t renderWidth = 1920u;
	uint32_t renderHeight = 1080u;
	bool hdrFormatFp16 = true;
	bool enableViewDependentStreaming = true;
	bool enableGpuVisibility = true;
	bool enableAsyncComputePrepass = true;
	bool enableShadows = true;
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
	engine::units::Degrees verticalFov{ 50.0f };
	engine::units::Meters nearPlane{ 0.05f };
	engine::units::Meters farPlane{ 2000.0f };
	float exposure = 1.0f;
	float uiAlpha = 0.25f;
};

// Shared 64-byte POD uploaded per frame into FrameSyncRing's lock-free UMA arena.
struct EngineFrameUniforms {
	uint32_t width = 1920u;
	uint32_t height = 1080u;
	uint32_t frameIndex = 0u;
	uint32_t frameSeed = 0u;
	uint32_t stageFlags = 0u;
	uint32_t asyncWords = 0u;
	float dtSec = 1.0f / 60.0f;
	float elapsedSec = 0.0f;
	float exposure = 1.0f;
	float cameraPosX = 0.0f;
	float cameraPosY = 0.0f;
	float cameraPosZ = 1.7f;
	float sunDirX = 0.4f;
	float sunDirY = 0.3f;
	float sunDirZ = 0.8660254f;
	float uiAlpha = 0.25f;
};
static_assert( sizeof( EngineFrameUniforms ) == 64 );

// Async GPU->CPU readback summary written per frame by Present into FrameSyncRing's readback ring.
struct EngineFrameGpuSummary {
	uint32_t magic = 0u;
	uint32_t frameIndex = 0u;
	uint32_t asyncChecksum = 0u;
	uint32_t pixelDigest = 0u;
	float centerR = 0.0f;
	float centerG = 0.0f;
	float centerB = 0.0f;
	float centerA = 0.0f;
};
static_assert( sizeof( EngineFrameGpuSummary ) == 32 );

struct EngineFrameInput {
	EngineCameraView camera{};
	uint32_t frameSeed = 1u;
	uint64_t explicitTimestampNs = 0ull;
	bool useExplicitTimestamp = false;
	bool paceToNextFrame = false;
#ifdef __OBJC__
	id<MTLBuffer> externalAsyncBuffer = nil;
	uint32_t externalAsyncWordCount = 0u;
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

struct EngineFrameStats {
	uint64_t frameTicket = 0ull;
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
	FramePacerStats pacerStats{};
	FrameSyncStats syncStats{};
	FrontierFrameTelemetry frontierTelemetry{};
};

// Pure-C++20 deterministic helper matching the async compute pre-pass pattern.
[[nodiscard]] constexpr uint32_t engineAsyncPrepassWord( uint32_t frameSeed, uint32_t index ) noexcept {
	return ( frameSeed * 2654435761u ) ^ ( index * 2246822519u ) ^ 0x5A3C96E1u;
}

[[nodiscard]] constexpr uint32_t engineAsyncPrepassChecksum( uint32_t frameSeed, uint32_t wordCount ) noexcept {
	uint32_t h = 2166136261u;
	for ( uint32_t i = 0u; i < wordCount; ++i ) {
		h ^= engineAsyncPrepassWord( frameSeed, i );
		h *= 16777619u;
	}
	return h;
}

namespace detail {

[[nodiscard]] inline uint64_t frameRendererSteadyNowNs() noexcept {
	return static_cast<uint64_t>( std::chrono::duration_cast<std::chrono::nanoseconds>(
									  std::chrono::steady_clock::now().time_since_epoch() )
									  .count() );
}

[[nodiscard]] inline EngineFrameTargets
declareStandardTargets( graph::RenderGraph& g, const EngineFrameRendererConfig& cfg,
						graph::TextureFormat depthFormat = graph::TextureFormat::R16Float ) {
	using namespace graph;
	const uint32_t w = cfg.renderWidth;
	const uint32_t h = cfg.renderHeight;
	const uint32_t hw = std::max<uint32_t>( 1u, w / 2u );
	const uint32_t hh = std::max<uint32_t>( 1u, h / 2u );
	const uint32_t qw = std::max<uint32_t>( 1u, w / 4u );
	const uint32_t qh = std::max<uint32_t>( 1u, h / 4u );
	constexpr uint32_t kRw = kTexUsageShaderRead | kTexUsageShaderWrite;
	const TextureFormat hdrFmt = cfg.hdrFormatFp16 ? TextureFormat::RGBA16Float : TextureFormat::RG11B10Float;

	EngineFrameTargets t{};
	t.hDepth = g.createTexture( "Depth", TextureDesc::tex2D( w, h, depthFormat, kRw ) );
	t.hGBufferA = g.createTexture( "GBufferA", TextureDesc::tex2D( w, h, TextureFormat::RGBA8Unorm, kRw ) );
	t.hGBufferB = g.createTexture( "GBufferB", TextureDesc::tex2D( w, h, TextureFormat::R16Float, kRw ) );
	t.hMotion = g.createTexture( "Motion", TextureDesc::tex2D( qw, qh, TextureFormat::RG16Float, kRw ) );
	t.hShadowMask = g.createTexture( "ShadowMask", TextureDesc::tex2D( hw, hh, TextureFormat::R16Float, kRw ) );
	t.hDirectLight =
		g.createTexture( "DirectLight", TextureDesc::tex2D( w, h, TextureFormat::RG11B10Float, kRw ) );
	t.hGiRadiance =
		g.createTexture( "GiRadiance", TextureDesc::tex2D( qw, qh, TextureFormat::RG11B10Float, kRw ) );
	t.hReflections =
		g.createTexture( "Reflections", TextureDesc::tex2D( qw, qh, TextureFormat::RG11B10Float, kRw ) );
	t.hAtmosphere =
		g.createTexture( "Atmosphere", TextureDesc::tex2D( qw, qh, TextureFormat::RG11B10Float, kRw ) );
	t.hOitVfx = g.createTexture( "OitVfx", TextureDesc::tex2D( qw, qh, TextureFormat::RG11B10Float, kRw ) );
	t.hHdrScene = g.createTexture( "HdrScene", TextureDesc::tex2D( w, h, hdrFmt, kRw ) );
	t.hOpticsHdr = g.createTexture( "OpticsHdr", TextureDesc::tex2D( w, h, TextureFormat::RG11B10Float, kRw ) );
	t.hTaaOutput = g.createTexture( "TaaOutput", TextureDesc::tex2D( w, h, TextureFormat::RG11B10Float, kRw ) );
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
				b.read( t.hMotion );
			} else if ( cfg.enableViewDependentStreaming ) {
				b.dependsOn( pStream );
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
			b.write( t.hShadowMask );
		},
		makeExec( EngineRenderStage::Shadows ) );

	(void)g.addPass(
		"DirectLighting",
		[&]( PassBuilder& b ) {
			b.read( t.hGBufferA );
			b.read( t.hGBufferB );
			if ( cfg.enableShadows ) {
				b.read( t.hShadowMask );
				b.read( t.hDepth );
			}
			b.write( t.hDirectLight );
		},
		makeExec( EngineRenderStage::DirectLighting ) );

	// Concurrent fan-out readers of Depth + GBuffer to enforce all-readers WAR fencing before HdrScene
	// aliasing.
	(void)g.addPass(
		"GiRadiance",
		[&]( PassBuilder& b ) {
			b.read( t.hDepth );
			b.read( t.hGBufferA );
			b.read( t.hGBufferB );
			b.write( t.hGiRadiance );
		},
		makeExec( EngineRenderStage::GiRadiance ) );

	(void)g.addPass(
		"Reflections",
		[&]( PassBuilder& b ) {
			b.read( t.hDepth );
			b.read( t.hGBufferA );
			b.read( t.hGBufferB );
			b.write( t.hReflections );
		},
		makeExec( EngineRenderStage::Reflections ) );

	(void)g.addPass(
		"AtmosphereAndClouds",
		[&]( PassBuilder& b ) {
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
			if ( cfg.enableGpuVisibility ) {
				b.read( t.hMotion );
			}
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
	uint32_t slotIndex = kFrameSyncInvalidSlot;
	double dtSec = 0.0;
	double elapsedSec = 0.0;
	EngineCameraView camera{};
	const EngineFrameInput* frameInput = nullptr;
	const EngineFrameUniforms* uniforms = nullptr;
	FrameSyncAllocation uniformAlloc{};
	FrameSyncAllocation summaryReadbackAlloc{};
	id<MTLBuffer> asyncComputeBuffer = nil;
	uint32_t asyncComputeWordCount = 0u;
	uint64_t* pendingAsyncComputeTicket = nullptr;
	bool* asyncWaitFailed = nullptr;
	FrameSyncRing* syncRing = nullptr;
	RenderGraphExecutionContext* graphExec = nullptr;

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

namespace detail {

inline constexpr const char* kEngineFrameBuiltinMsl = R"MSL(
#include <metal_stdlib>
using namespace metal;

constant uint kFlagGpuVisibility = 1u << 1u;
constant uint kFlagAsyncCompute = 1u << 2u;
constant uint kFlagShadows = 1u << 3u;
constant uint kFlagGiAndReflections = 1u << 4u;
constant uint kFlagAtmosphere = 1u << 5u;
constant uint kFlagCoupledOitVfx = 1u << 6u;
constant uint kFlagUiOverlay = 1u << 10u;
constant uint kSummaryMagic = 0x055A1080u;

struct FrameUniforms {
	uint width;
	uint height;
	uint frameIndex;
	uint frameSeed;
	uint stageFlags;
	uint asyncWords;
	float dtSec;
	float elapsedSec;
	float exposure;
	float cameraPosX;
	float cameraPosY;
	float cameraPosZ;
	float sunDirX;
	float sunDirY;
	float sunDirZ;
	float uiAlpha;
};
static_assert( sizeof( FrameUniforms ) == 64, "FrameUniforms ABI must be 64 bytes" );

struct FrameGpuSummary {
	uint magic;
	uint frameIndex;
	uint asyncChecksum;
	uint pixelDigest;
	float centerR;
	float centerG;
	float centerB;
	float centerA;
};
static_assert( sizeof( FrameGpuSummary ) == 32, "FrameGpuSummary ABI must be 32 bytes" );

static inline uint asyncPatternWord( uint frameSeed, uint index ) {
	return ( frameSeed * 2654435761u ) ^ ( index * 2246822519u ) ^ 0x5A3C96E1u;
}

static inline float4 sampleBilinear2x2( texture2d<float, access::read> tex, float2 uv ) {
	const uint tw = max( tex.get_width(), 1u );
	const uint th = max( tex.get_height(), 1u );
	const float2 fPos =
		clamp( uv, float2( 0.0f ), float2( 1.0f ) ) * float2( float( tw ), float( th ) ) - 0.5f;
	const int2 p0 = int2( floor( fPos ) );
	const float2 frac = clamp( fPos - float2( p0 ), float2( 0.0f ), float2( 1.0f ) );
	const int2 maxC = int2( int( tw ) - 1, int( th ) - 1 );
	const float4 s00 = tex.read( uint2( clamp( p0 + int2( 0, 0 ), int2( 0 ), maxC ) ) );
	const float4 s10 = tex.read( uint2( clamp( p0 + int2( 1, 0 ), int2( 0 ), maxC ) ) );
	const float4 s01 = tex.read( uint2( clamp( p0 + int2( 0, 1 ), int2( 0 ), maxC ) ) );
	const float4 s11 = tex.read( uint2( clamp( p0 + int2( 1, 1 ), int2( 0 ), maxC ) ) );
	return mix( mix( s00, s10, frac.x ), mix( s01, s11, frac.x ), frac.y );
}

kernel void orraAsyncComputePrepass(
	constant FrameUniforms& u [[buffer(0)]],
	device uint* outWords [[buffer(1)]],
	uint gid [[thread_position_in_grid]] )
{
	if ( gid >= u.asyncWords ) {
		return;
	}
	outWords[gid] = asyncPatternWord( u.frameSeed, gid );
}

kernel void orraViewStreamingPass(
	constant FrameUniforms& u [[buffer(0)]],
	device uint* residencyTable [[buffer(1)]],
	uint gid [[thread_position_in_grid]] )
{
	if ( gid >= 256u ) {
		return;
	}
	residencyTable[gid] = ( u.frameSeed * 1664525u + gid * 1013904223u ) ^ u.width;
}

kernel void orraGpuVisibilityPass(
	constant FrameUniforms& u [[buffer(0)]],
	texture2d<float, access::write> motionTex [[texture(0)]],
	uint2 gid [[thread_position_in_grid]] )
{
	if ( gid.x >= motionTex.get_width() || gid.y >= motionTex.get_height() ) {
		return;
	}
	motionTex.write( float4( 0.125f, 0.0625f, float( u.frameSeed & 1u ) * 0.0f, 1.0f ), gid );
}

kernel void orraDepthGBufferPass(
	constant FrameUniforms& u [[buffer(0)]],
	texture2d<float, access::write> depthTex [[texture(0)]],
	texture2d<float, access::write> gbufATex [[texture(1)]],
	texture2d<float, access::write> gbufBTex [[texture(2)]],
	uint2 gid [[thread_position_in_grid]] )
{
	(void)u;
	const uint w = depthTex.get_width();
	const uint h = depthTex.get_height();
	if ( gid.x >= w || gid.y >= h ) {
		return;
	}
	const float fx = ( float( gid.x ) + 0.5f ) / float( w );
	const float fy = ( float( gid.y ) + 0.5f ) / float( h );
	const float qx = floor( fx * 4.0f );
	const float hx = floor( fx * 2.0f );
	const float hy = floor( fy * 2.0f );

	const float depthVal = 0.25f + qx * 0.125f;
	const float3 albedo = float3( 0.40f + 0.20f * hx, 0.30f + 0.20f * hy, 0.25f );
	const float roughness = 0.50f;
	const float normalZ = 0.75f;

	depthTex.write( float4( depthVal, 0.0f, 0.0f, 1.0f ), gid );
	gbufATex.write( float4( albedo, roughness ), gid );
	gbufBTex.write( float4( normalZ, 0.0f, 0.0f, 1.0f ), gid );
}

kernel void orraShadowsPass(
	constant FrameUniforms& u [[buffer(0)]],
	texture2d<float, access::read> depthTex [[texture(0)]],
	texture2d<float, access::write> shadowTex [[texture(1)]],
	uint2 gid [[thread_position_in_grid]] )
{
	(void)u;
	if ( gid.x >= shadowTex.get_width() || gid.y >= shadowTex.get_height() ) {
		return;
	}
	const uint2 fc = min( gid * 2u, uint2( depthTex.get_width() - 1u, depthTex.get_height() - 1u ) );
	const float d = depthTex.read( fc ).x;
	const float shadow = ( d >= 0.50f ) ? 0.50f : 1.00f;
	shadowTex.write( float4( shadow, 0.0f, 0.0f, 1.0f ), gid );
}

kernel void orraDirectLightingPass(
	constant FrameUniforms& u [[buffer(0)]],
	texture2d<float, access::read> gbufATex [[texture(0)]],
	texture2d<float, access::read> gbufBTex [[texture(1)]],
	texture2d<float, access::read> shadowTex [[texture(2)]],
	texture2d<float, access::write> directTex [[texture(3)]],
	texture2d<float, access::read> depthTex [[texture(4)]],
	uint2 gid [[thread_position_in_grid]] )
{
	const uint dw = directTex.get_width();
	const uint dh = directTex.get_height();
	if ( gid.x >= dw || gid.y >= dh ) {
		return;
	}
	const float4 gbA = gbufATex.read( gid );
	const float nz = gbufBTex.read( gid ).x;
	float shadow = 1.0f;
	if ( ( u.stageFlags & kFlagShadows ) != 0u ) {
		const uint sw = max( shadowTex.get_width(), 1u );
		const uint sh = max( shadowTex.get_height(), 1u );
		const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( dw ), float( dh ) );
		const float2 hPos = uv * float2( float( sw ), float( sh ) ) - 0.5f;
		const int2 hp0 = int2( floor( hPos ) );
		const float2 hf = clamp( hPos - float2( hp0 ), float2( 0.0f ), float2( 1.0f ) );
		const int2 hMax = int2( int( sw ) - 1, int( sh ) - 1 );
		const uint2 dMax = uint2( max( depthTex.get_width(), 1u ) - 1u, max( depthTex.get_height(), 1u ) - 1u );
		const float centerD = depthTex.read( min( gid, dMax ) ).x;
		float shSum = 0.0f;
		float wSum = 0.0f;
		for ( int dy = 0; dy <= 1; ++dy ) {
			const float wy = ( dy == 0 ) ? ( 1.0f - hf.y ) : hf.y;
			for ( int dx = 0; dx <= 1; ++dx ) {
				const float wx = ( dx == 0 ) ? ( 1.0f - hf.x ) : hf.x;
				const float bw = wx * wy;
				if ( bw <= 1e-6f ) {
					continue;
				}
				const uint2 hc = uint2( clamp( hp0 + int2( dx, dy ), int2( 0 ), hMax ) );
				const float tapD = depthTex.read( min( hc * 2u, dMax ) ).x;
				const float diff = ( centerD - tapD ) * 50.0f;
				const float w = bw * max( exp( -( diff * diff ) ), 1e-6f );
				shSum += shadowTex.read( hc ).x * w;
				wSum += w;
			}
		}
		shadow = ( wSum > 0.0f ) ? ( shSum / wSum )
								 : shadowTex.read( min( gid / 2u, uint2( sw - 1u, sh - 1u ) ) ).x;
	}
	const float3 direct = gbA.xyz * nz * shadow * 0.80f;
	directTex.write( float4( direct, 1.0f ), gid );
}

kernel void orraGiRadiancePass(
	constant FrameUniforms& u [[buffer(0)]],
	texture2d<float, access::read> depthTex [[texture(0)]],
	texture2d<float, access::read> gbufATex [[texture(1)]],
	texture2d<float, access::read> gbufBTex [[texture(2)]],
	texture2d<float, access::write> giTex [[texture(3)]],
	uint2 gid [[thread_position_in_grid]] )
{
	(void)u;
	if ( gid.x >= giTex.get_width() || gid.y >= giTex.get_height() ) {
		return;
	}
	const uint2 fc = min( gid * 4u, uint2( depthTex.get_width() - 1u, depthTex.get_height() - 1u ) );
	const float d = depthTex.read( fc ).x;
	const float3 albedo = gbufATex.read( fc ).xyz;
	const float nz = gbufBTex.read( fc ).x;
	const float3 gi = albedo * ( 0.125f * nz + 0.0625f * d );
	giTex.write( float4( gi, 1.0f ), gid );
}

kernel void orraReflectionsPass(
	constant FrameUniforms& u [[buffer(0)]],
	texture2d<float, access::read> depthTex [[texture(0)]],
	texture2d<float, access::read> gbufATex [[texture(1)]],
	texture2d<float, access::read> gbufBTex [[texture(2)]],
	texture2d<float, access::write> reflTex [[texture(3)]],
	uint2 gid [[thread_position_in_grid]] )
{
	(void)u;
	if ( gid.x >= reflTex.get_width() || gid.y >= reflTex.get_height() ) {
		return;
	}
	const uint2 fc = min( gid * 4u, uint2( depthTex.get_width() - 1u, depthTex.get_height() - 1u ) );
	const float d = depthTex.read( fc ).x;
	const float roughness = gbufATex.read( fc ).w;
	const float nz = gbufBTex.read( fc ).x;
	const float3 refl = float3( 0.0625f, 0.125f, 0.1875f ) * ( 1.0f - roughness ) * ( 0.50f + d ) * nz;
	reflTex.write( float4( refl, 1.0f ), gid );
}

kernel void orraAtmospherePass(
	constant FrameUniforms& u [[buffer(0)]],
	texture2d<float, access::read> directTex [[texture(0)]],
	texture2d<float, access::write> atmoTex [[texture(1)]],
	uint2 gid [[thread_position_in_grid]] )
{
	(void)u;
	if ( gid.x >= atmoTex.get_width() || gid.y >= atmoTex.get_height() ) {
		return;
	}
	const uint2 fc = min( gid * 4u, uint2( directTex.get_width() - 1u, directTex.get_height() - 1u ) );
	const float3 direct = directTex.read( fc ).xyz;
	const float3 atmo = float3( 0.04f, 0.06f, 0.10f ) + direct * 0.05f;
	atmoTex.write( float4( atmo, 1.0f ), gid );
}

kernel void orraCoupledOitVfxPass(
	constant FrameUniforms& u [[buffer(0)]],
	texture2d<float, access::read> directTex [[texture(0)]],
	texture2d<float, access::write> vfxTex [[texture(1)]],
	uint2 gid [[thread_position_in_grid]] )
{
	(void)u;
	if ( gid.x >= vfxTex.get_width() || gid.y >= vfxTex.get_height() ) {
		return;
	}
	const uint2 fc = min( gid * 4u, uint2( directTex.get_width() - 1u, directTex.get_height() - 1u ) );
	const float3 direct = directTex.read( fc ).xyz;
	const float3 accum = float3( 0.08f, 0.04f, 0.02f ) + direct * 0.02f;
	vfxTex.write( float4( accum, 1.0f ), gid );
}

kernel void orraHdrComposePass(
	constant FrameUniforms& u [[buffer(0)]],
	texture2d<float, access::read> directTex [[texture(0)]],
	texture2d<float, access::read> giTex [[texture(1)]],
	texture2d<float, access::read> reflTex [[texture(2)]],
	texture2d<float, access::read> atmoTex [[texture(3)]],
	texture2d<float, access::read> vfxTex [[texture(4)]],
	texture2d<float, access::write> hdrTex [[texture(5)]],
	uint2 gid [[thread_position_in_grid]] )
{
	const uint hw = hdrTex.get_width();
	const uint hh = hdrTex.get_height();
	if ( gid.x >= hw || gid.y >= hh ) {
		return;
	}
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( hw ), float( hh ) );
	float3 color = directTex.read( gid ).xyz;
	if ( ( u.stageFlags & kFlagGiAndReflections ) != 0u ) {
		color += sampleBilinear2x2( giTex, uv ).xyz + sampleBilinear2x2( reflTex, uv ).xyz;
	}
	if ( ( u.stageFlags & kFlagAtmosphere ) != 0u ) {
		color += sampleBilinear2x2( atmoTex, uv ).xyz;
	}
	if ( ( u.stageFlags & kFlagCoupledOitVfx ) != 0u ) {
		color += sampleBilinear2x2( vfxTex, uv ).xyz;
	}
	hdrTex.write( float4( color * u.exposure, 1.0f ), gid );
}

kernel void orraCinemaOpticsPass(
	constant FrameUniforms& u [[buffer(0)]],
	texture2d<float, access::read> hdrTex [[texture(0)]],
	texture2d<float, access::write> opticsTex [[texture(1)]],
	uint2 gid [[thread_position_in_grid]] )
{
	(void)u;
	if ( gid.x >= opticsTex.get_width() || gid.y >= opticsTex.get_height() ) {
		return;
	}
	const float3 c = hdrTex.read( gid ).xyz;
	opticsTex.write( float4( c * float3( 1.02f, 1.00f, 0.96f ), 1.0f ), gid );
}

kernel void orraTaaUpscalePass(
	constant FrameUniforms& u [[buffer(0)]],
	texture2d<float, access::read> srcTex [[texture(0)]],
	texture2d<float, access::read> motionTex [[texture(1)]],
	texture2d<float, access::write> taaTex [[texture(2)]],
	uint2 gid [[thread_position_in_grid]] )
{
	const uint tw = taaTex.get_width();
	const uint th = taaTex.get_height();
	if ( gid.x >= tw || gid.y >= th ) {
		return;
	}
	const float3 c = srcTex.read( gid ).xyz;
	float mx = 0.0f;
	if ( ( u.stageFlags & kFlagGpuVisibility ) != 0u ) {
		const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( tw ), float( th ) );
		mx = sampleBilinear2x2( motionTex, uv ).x;
	}
	taaTex.write( float4( c * ( 1.0f + 0.04f * mx ), 1.0f ), gid );
}

kernel void orraHdrGradingPass(
	constant FrameUniforms& u [[buffer(0)]],
	texture2d<float, access::read> srcTex [[texture(0)]],
	texture2d<float, access::write> ldrTex [[texture(1)]],
	uint2 gid [[thread_position_in_grid]] )
{
	(void)u;
	if ( gid.x >= ldrTex.get_width() || gid.y >= ldrTex.get_height() ) {
		return;
	}
	const float3 c = max( srcTex.read( gid ).xyz, float3( 0.0f ) );
	const float3 mapped = c / ( float3( 1.0f ) + c );
	ldrTex.write( float4( clamp( mapped, 0.0f, 1.0f ), 1.0f ), gid );
}

kernel void orraUiOverlayPass(
	constant FrameUniforms& u [[buffer(0)]],
	texture2d<float, access::write> uiTex [[texture(0)]],
	uint2 gid [[thread_position_in_grid]] )
{
	if ( gid.x >= uiTex.get_width() || gid.y >= uiTex.get_height() ) {
		return;
	}
	if ( gid.x < 256u && gid.y < 64u ) {
		uiTex.write( float4( 0.90f, 0.75f, 0.25f, clamp( u.uiAlpha, 0.0f, 1.0f ) ), gid );
	} else {
		uiTex.write( float4( 0.0f, 0.0f, 0.0f, 0.0f ), gid );
	}
}

kernel void orraPresentSummaryPass(
	constant FrameUniforms& u [[buffer(0)]],
	device const uint* asyncWords [[buffer(1)]],
	device FrameGpuSummary* outSummary [[buffer(2)]],
	constant uint2& outDims [[buffer(3)]],
	texture2d<float, access::read> srcTex [[texture(0)]],
	texture2d<float, access::read> uiTex [[texture(1)]],
	uint tid [[thread_index_in_threadgroup]] )
{
	threadgroup uint tgPackedSamples[16];
	threadgroup float tgCenterRgb[3];
	threadgroup uint tgAsyncChunk[256];

	const uint outW = max( outDims.x, 1u );
	const uint outH = max( outDims.y, 1u );
	const uint2 srcMax = uint2( max( srcTex.get_width(), 1u ) - 1u, max( srcTex.get_height(), 1u ) - 1u );
	const uint2 uiMax = uint2( max( uiTex.get_width(), 1u ) - 1u, max( uiTex.get_height(), 1u ) - 1u );

	if ( tid < 16u ) {
		const uint sx = ( tid * 119u + 37u ) % outW;
		const uint sy = ( tid * 73u + 19u ) % outH;
		float3 sampleRgb = clamp( srcTex.read( min( uint2( sx, sy ), srcMax ) ).xyz, 0.0f, 1.0f );
		if ( ( u.stageFlags & kFlagUiOverlay ) != 0u ) {
			const float4 ui = uiTex.read( min( uint2( sx, sy ), uiMax ) );
			sampleRgb = mix( sampleRgb, ui.xyz, ui.w );
		}
		const uint r8 = uint( clamp( sampleRgb.x, 0.0f, 1.0f ) * 255.0f + 0.5f );
		const uint g8 = uint( clamp( sampleRgb.y, 0.0f, 1.0f ) * 255.0f + 0.5f );
		const uint b8 = uint( clamp( sampleRgb.z, 0.0f, 1.0f ) * 255.0f + 0.5f );
		tgPackedSamples[tid] = ( r8 << 16u ) | ( g8 << 8u ) | b8;
	} else if ( tid == 16u ) {
		const uint2 center = uint2( outW / 2u, outH / 2u );
		float3 centerRgb = clamp( srcTex.read( min( center, srcMax ) ).xyz, 0.0f, 1.0f );
		if ( ( u.stageFlags & kFlagUiOverlay ) != 0u ) {
			const float4 ui = uiTex.read( min( center, uiMax ) );
			centerRgb = mix( centerRgb, ui.xyz, ui.w );
		}
		tgCenterRgb[0] = centerRgb.x;
		tgCenterRgb[1] = centerRgb.y;
		tgCenterRgb[2] = centerRgb.z;
	}

	uint asyncHash = 0u;
	if ( ( u.stageFlags & kFlagAsyncCompute ) != 0u && u.asyncWords > 0u ) {
		asyncHash = 2166136261u;
		for ( uint base = 0u; base < u.asyncWords; base += 256u ) {
			const uint idx = base + tid;
			if ( idx < u.asyncWords ) {
				tgAsyncChunk[tid] = asyncWords[idx];
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
			if ( tid == 0u ) {
				const uint chunkCount = min( 256u, u.asyncWords - base );
				for ( uint i = 0u; i < chunkCount; ++i ) {
					asyncHash ^= tgAsyncChunk[i];
					asyncHash *= 16777619u;
				}
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
		}
	} else {
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( tid == 0u ) {
		uint digest = 2166136261u;
		for ( uint s = 0u; s < 16u; ++s ) {
			digest ^= tgPackedSamples[s];
			digest *= 16777619u;
		}
		FrameGpuSummary sum;
		sum.magic = kSummaryMagic;
		sum.frameIndex = u.frameIndex;
		sum.asyncChecksum = asyncHash;
		sum.pixelDigest = digest;
		sum.centerR = tgCenterRgb[0];
		sum.centerG = tgCenterRgb[1];
		sum.centerB = tgCenterRgb[2];
		sum.centerA = 1.0f;
		outSummary[0] = sum;
	}
}

kernel void orraPresentPass(
	constant FrameUniforms& u [[buffer(0)]],
	texture2d<float, access::read> srcTex [[texture(0)]],
	texture2d<float, access::read> uiTex [[texture(1)]],
	texture2d<float, access::write> outTex [[texture(2)]],
	uint2 gid [[thread_position_in_grid]] )
{
	const uint outW = outTex.get_width();
	const uint outH = outTex.get_height();
	if ( gid.x >= outW || gid.y >= outH ) {
		return;
	}
	const uint2 sc = min( gid, uint2( srcTex.get_width() - 1u, srcTex.get_height() - 1u ) );
	float3 color = clamp( srcTex.read( sc ).xyz, 0.0f, 1.0f );
	if ( ( u.stageFlags & kFlagUiOverlay ) != 0u ) {
		const uint2 uc = min( gid, uint2( uiTex.get_width() - 1u, uiTex.get_height() - 1u ) );
		const float4 ui = uiTex.read( uc );
		color = mix( color, ui.xyz, ui.w );
	}
	outTex.write( float4( color, 1.0f ), gid );
}
)MSL";

} // namespace detail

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
		AsyncComputePrepass = 0,
		ViewStreaming,
		GpuVisibility,
		DepthGBuffer,
		Shadows,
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

	std::array<id<MTLBuffer>, kFrameSyncMaxSlots> internalAsyncBuffers_{};
	std::array<id<MTLBuffer>, kFrameSyncMaxSlots> streamingTableBuffers_{};
	id<MTLTexture> dummyReadTex_ = nil;

	// Fused builtin compute encoder state (collapses consecutive pure-compute stages into 1 encoder).
	id<MTLComputeCommandEncoder> activeComputeEnc_ = nil;
	std::array<uint64_t, 4> activeEncSignaledFences_{};
	std::array<uint64_t, 4> activeEncPendingBarrierFences_{};
	bool activeEncHasDispatched_ = false;

	uint64_t prevGraphicsReadyTicket_ = 0ull;
	uint64_t activeAsyncComputeTicket_ = 0ull;
	bool activeAsyncWaitFailed_ = false;
	bool usedAotMetallib_ = false;
	bool usedBinaryArchive_ = false;
	bool initialized_ = false;
	graph::TextureFormat depthFormat_ = graph::TextureFormat::R16Float;

	// Active-frame ephemeral state stored inline so RenderGraph pass lambdas stay <= 16 bytes (0 allocs).
	EngineFrameTargets activeTargets_{};
	EngineFrameUniforms activeUniforms_{};
	EngineFrameContext activeFrameCtx_{};
	RenderGraphExecutionContext activeGraphExec_{};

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

	[[nodiscard]] static std::string loadBuiltinShaderSource() {
		const std::array<std::filesystem::path, 3> candidates = {
			std::filesystem::path( __FILE__ ).parent_path() / "EngineFrameRenderer.metal",
			std::filesystem::path( "OrraMetal/Engine/Render/EngineFrameRenderer.metal" ),
			std::filesystem::path( "Engine/Render/EngineFrameRenderer.metal" ),
		};
		for ( const auto& path : candidates ) {
			std::ifstream file( path );
			if ( file ) {
				std::string src( ( std::istreambuf_iterator<char>( file ) ), std::istreambuf_iterator<char>() );
				if ( !src.empty() ) {
					return src;
				}
			}
		}
		return std::string( detail::kEngineFrameBuiltinMsl );
	}

	[[nodiscard]] bool compileBuiltinPipelines( engine::streaming::ShaderPipelineStreamer& streamer ) {
		static constexpr std::array<const char*, kBuiltinKernelCount> kFnNames = {
			"orraAsyncComputePrepass", "orraViewStreamingPass", "orraGpuVisibilityPass",
			"orraDepthGBufferPass",	   "orraShadowsPass",		"orraDirectLightingPass",
			"orraGiRadiancePass",	   "orraReflectionsPass",	"orraAtmospherePass",
			"orraCoupledOitVfxPass",   "orraHdrComposePass",	"orraCinemaOpticsPass",
			"orraTaaUpscalePass",	   "orraHdrGradingPass",	"orraUiOverlayPass",
			"orraPresentSummaryPass",  "orraPresentPass",
		};

		std::string libName = "OrraEngineFrameBuiltin";
		usedAotMetallib_ = false;

		if ( !cfg_.aotMetallibPath.empty() ) {
			NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:cfg_.aotMetallibPath.c_str()]];
			id<MTLLibrary> aotLib = [device_ newLibraryWithURL:url error:nil];
			bool allKernelsPresent = ( aotLib != nil );
			if ( allKernelsPresent ) {
				for ( const char* fnName : kFnNames ) {
					if ( [aotLib newFunctionWithName:[NSString stringWithUTF8String:fnName]] == nil ) {
						allKernelsPresent = false;
						break;
					}
				}
			}
			if ( allKernelsPresent && streamer.registerLibrary( "OrraEngineFrameAot", aotLib ) ) {
				libName = "OrraEngineFrameAot";
				usedAotMetallib_ = true;
			}
		}

		if ( !usedAotMetallib_ ) {
			auto srcRes = streamer.loadLibraryFromSource( libName, loadBuiltinShaderSource() );
			if ( !srcRes ) {
				return false;
			}
		}

		for ( size_t i = 0u; i < kBuiltinKernelCount; ++i ) {
			engine::streaming::ComputePsoDesc desc{};
			desc.libraryName = libName;
			desc.functionName = kFnNames[i];
			auto psoHandle = streamer.compileTier0Compute( desc, false );
			if ( !psoHandle ) {
				return false;
			}
			const auto resolved = streamer.resolveCompute( psoHandle.value() );
			if ( resolved.pipeline == nil ) {
				return false;
			}
			builtinPsos_[i] = resolved.pipeline;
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
			id<MTLComputePipelineState> pso = builtinPsos_[static_cast<size_t>( k )];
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
		switch ( stage ) {
			case EngineRenderStage::ViewDependentStreaming: {
				const uint32_t slot = ( activeFrameCtx_.slotIndex < kFrameSyncMaxSlots )
										  ? activeFrameCtx_.slotIndex
										  : 0u;
				id<MTLBuffer> streamBuf = streamingTableBuffers_[slot];
				encodeCompute( BuiltinKernel::ViewStreaming,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   [enc setBuffer:streamBuf offset:0 atIndex:1];
								   dispatch1D( enc, pso, 256u );
							   } );
				break;
			}
			case EngineRenderStage::GpuVisibility: {
				encodeCompute( BuiltinKernel::GpuVisibility,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> mot = r.texture( t.hMotion );
								   [enc setTexture:mot atIndex:0];
								   dispatch2D( enc, pso, static_cast<uint32_t>( mot.width ),
											   static_cast<uint32_t>( mot.height ) );
							   } );
				break;
			}
			case EngineRenderStage::DepthAndGBuffer: {
				encodeCompute( BuiltinKernel::DepthGBuffer,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> dep = r.texture( t.hDepth );
								   [enc setTexture:dep atIndex:0];
								   [enc setTexture:r.texture( t.hGBufferA ) atIndex:1];
								   [enc setTexture:r.texture( t.hGBufferB ) atIndex:2];
								   dispatch2D( enc, pso, static_cast<uint32_t>( dep.width ),
											   static_cast<uint32_t>( dep.height ) );
							   } );
				break;
			}
			case EngineRenderStage::Shadows: {
				encodeCompute( BuiltinKernel::Shadows,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> sh = r.texture( t.hShadowMask );
								   [enc setTexture:nonNullReadTex( r, t.hDepth ) atIndex:0];
								   [enc setTexture:sh atIndex:1];
								   dispatch2D( enc, pso, static_cast<uint32_t>( sh.width ),
											   static_cast<uint32_t>( sh.height ) );
							   } );
				break;
			}
			case EngineRenderStage::DirectLighting: {
				encodeCompute( BuiltinKernel::DirectLighting,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> dir = r.texture( t.hDirectLight );
								   [enc setTexture:nonNullReadTex( r, t.hGBufferA ) atIndex:0];
								   [enc setTexture:nonNullReadTex( r, t.hGBufferB ) atIndex:1];
								   [enc setTexture:( cfg_.enableShadows ? nonNullReadTex( r, t.hShadowMask )
																		: dummyReadTex_ )
										   atIndex:2];
								   [enc setTexture:dir atIndex:3];
								   [enc setTexture:( cfg_.enableShadows ? nonNullReadTex( r, t.hDepth )
																		: dummyReadTex_ )
										   atIndex:4];
								   dispatch2D( enc, pso, static_cast<uint32_t>( dir.width ),
											   static_cast<uint32_t>( dir.height ) );
							   } );
				break;
			}
			case EngineRenderStage::GiRadiance: {
				encodeCompute( BuiltinKernel::GiRadiance,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> gi = r.texture( t.hGiRadiance );
								   [enc setTexture:nonNullReadTex( r, t.hDepth ) atIndex:0];
								   [enc setTexture:nonNullReadTex( r, t.hGBufferA ) atIndex:1];
								   [enc setTexture:nonNullReadTex( r, t.hGBufferB ) atIndex:2];
								   [enc setTexture:gi atIndex:3];
								   dispatch2D( enc, pso, static_cast<uint32_t>( gi.width ),
											   static_cast<uint32_t>( gi.height ) );
							   } );
				break;
			}
			case EngineRenderStage::Reflections: {
				encodeCompute( BuiltinKernel::Reflections,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> rf = r.texture( t.hReflections );
								   [enc setTexture:nonNullReadTex( r, t.hDepth ) atIndex:0];
								   [enc setTexture:nonNullReadTex( r, t.hGBufferA ) atIndex:1];
								   [enc setTexture:nonNullReadTex( r, t.hGBufferB ) atIndex:2];
								   [enc setTexture:rf atIndex:3];
								   dispatch2D( enc, pso, static_cast<uint32_t>( rf.width ),
											   static_cast<uint32_t>( rf.height ) );
							   } );
				break;
			}
			case EngineRenderStage::AtmosphereAndClouds: {
				encodeCompute( BuiltinKernel::Atmosphere,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> atmo = r.texture( t.hAtmosphere );
								   [enc setTexture:nonNullReadTex( r, t.hDirectLight ) atIndex:0];
								   [enc setTexture:atmo atIndex:1];
								   dispatch2D( enc, pso, static_cast<uint32_t>( atmo.width ),
											   static_cast<uint32_t>( atmo.height ) );
							   } );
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
				break;
			}
			case EngineRenderStage::TaaAndUpscale: {
				encodeCompute( BuiltinKernel::TaaUpscale, [&]( id<MTLComputeCommandEncoder> enc,
															   id<MTLComputePipelineState> pso ) {
					id<MTLTexture> taa = r.texture( t.hTaaOutput );
					const graph::TextureHandle srcH = cfg_.enableCinemaOptics ? t.hOpticsHdr : t.hHdrScene;
					[enc setTexture:nonNullReadTex( r, srcH ) atIndex:0];
					[enc setTexture:nonNullReadTex( r, t.hMotion ) atIndex:1];
					[enc setTexture:taa atIndex:2];
					dispatch2D( enc, pso, static_cast<uint32_t>( taa.width ),
								static_cast<uint32_t>( taa.height ) );
				} );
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
				break;
			}
			case EngineRenderStage::UiOverlay: {
				encodeCompute( BuiltinKernel::UiOverlay,
							   [&]( id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pso ) {
								   id<MTLTexture> ui = r.texture( t.hUiColor );
								   [enc setTexture:ui atIndex:0];
								   dispatch2D( enc, pso, static_cast<uint32_t>( ui.width ),
											   static_cast<uint32_t>( ui.height ) );
							   } );
				break;
			}
			case EngineRenderStage::Present: {
				id<MTLComputePipelineState> sumPso =
					builtinPsos_[static_cast<size_t>( BuiltinKernel::PresentSummary )];
				id<MTLComputePipelineState> presPso =
					builtinPsos_[static_cast<size_t>( BuiltinKernel::Present )];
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

				// 1. Parallel 256-thread TG-SRAM summary reduction (disjoint output buffer -> no barrier).
				[enc setComputePipelineState:sumPso];
				[enc setBuffer:uAlloc.buffer offset:static_cast<NSUInteger>( uAlloc.offsetBytes ) atIndex:0];
				[enc setBuffer:activeFrameCtx_.asyncComputeBuffer offset:0 atIndex:1];
				[enc setBuffer:activeFrameCtx_.summaryReadbackAlloc.buffer
						offset:static_cast<NSUInteger>( activeFrameCtx_.summaryReadbackAlloc.offsetBytes )
					   atIndex:2];
				[enc setBytes:&outDims length:sizeof( outDims ) atIndex:3];
				[enc setTexture:srcTex atIndex:0];
				[enc setTexture:uiTex atIndex:1];
				[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u )
					threadsPerThreadgroup:MTLSizeMake( 256u, 1u, 1u )];

				// 2. Uniform full-screen composite with zero center-wave stalls.
				[enc setComputePipelineState:presPso];
				[enc setBuffer:uAlloc.buffer offset:static_cast<NSUInteger>( uAlloc.offsetBytes ) atIndex:0];
				[enc setTexture:srcTex atIndex:0];
				[enc setTexture:uiTex atIndex:1];
				[enc setTexture:outTex atIndex:2];
				dispatch2D( enc, presPso, outDims.x, outDims.y );

				finishComputeEncoderForBuiltin( enc, r, signalEndSync, allowFuse );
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
		// Wait for AsyncComputePrepass right before Present (its sole consumer) so async compute
		// overlaps earlier graphics stages instead of serializing before Pass 0.
		if ( stage == EngineRenderStage::Present && activeAsyncComputeTicket_ > 0ull ) {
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
			stageCallbacks_[idx]( activeFrameCtx_ );
			return;
		}
		if ( idx >= kEngineRenderStageCount || frontierHookCounts_[idx] == 0u ) {
			executeBuiltinStage( stage, cmd, r, true, true, true );
			return;
		}

		flushActiveComputeEncoder();

		const auto& slots = frontierHooks_[idx];
		bool hasPreHook = false;
		bool hasReplaceHook = false;
		bool hasPostHook = false;
		for ( uint32_t s = 0u; s < kEngineFrameMaxFrontierHooksPerStage; ++s ) {
			if ( slots[s].active && slots[s].callback ) {
				if ( slots[s].mode == FrontierStageHookMode::AugmentBeforeBuiltin ) {
					hasPreHook = true;
				} else if ( slots[s].mode == FrontierStageHookMode::ReplaceBuiltin ) {
					hasReplaceHook = true;
				} else if ( slots[s].mode == FrontierStageHookMode::AugmentAfterBuiltin ) {
					hasPostHook = true;
				}
			}
		}

		// Wait on all incoming pass fences BEFORE any AugmentBeforeBuiltin / ReplaceBuiltin hook
		// touches untracked transient heap textures.
		if ( ( hasPreHook || hasReplaceHook ) && r.waitFenceCount() > 0u && cmd != nil ) {
			id<MTLComputeCommandEncoder> waitEnc = [cmd computeCommandEncoder];
			if ( waitEnc != nil ) {
				r.beginSync( waitEnc );
				[waitEnc endEncoding];
			}
		}

		// Defer signaling pass.endSync until AFTER all AugmentAfterBuiltin hooks complete so
		// downstream consumers and aliased heap writers cannot race with post-hook GPU work.
		activeGraphExec_.deferEndSync = hasPostHook;
		const bool replaced = runFrontierPreAndReplaceHooks( stage );
		if ( !replaced ) {
			executeBuiltinStage( stage, cmd, r, true, !hasPostHook, false );
		}
		runFrontierPostHooks( stage );
		activeGraphExec_.deferEndSync = false;

		if ( hasPostHook && r.hasSignalFence() && !r.wasSignaled() && cmd != nil ) {
			id<MTLComputeCommandEncoder> sigEnc = [cmd computeCommandEncoder];
			if ( sigEnc != nil ) {
				r.endSync( sigEnc );
				[sigEnc endEncoding];
			}
		}
	}

	void invokeCustomPass( uint32_t customIndex, id<MTLCommandBuffer> cmd, const graph::PassResources& r ) {
		flushActiveComputeEncoder();
		if ( customIndex >= customPasses_.size() || !customPasses_[customIndex].active ||
			 !customPasses_[customIndex].exec ) {
			return;
		}
		activeGraphExec_.commandBuffer = cmd;
		activeGraphExec_.resources = &r;
		activeGraphExec_.renderWidth = cfg_.renderWidth;
		activeGraphExec_.renderHeight = cfg_.renderHeight;
		activeGraphExec_.deferEndSync = false;
		customPasses_[customIndex].exec( activeFrameCtx_ );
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
		if ( initialized_ ) {
			shutdown();
		}

		device_ = device;
		cfg_ = cfg;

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

		const uint32_t numSlots =
			std::min<uint32_t>( syncRing_.config().maxFramesInFlight, kFrameSyncMaxSlots );
		for ( uint32_t s = 0u; s < numSlots; ++s ) {
			internalAsyncBuffers_[s] =
				[device_ newBufferWithLength:kEngineFrameAsyncWordCount * sizeof( uint32_t )
									 options:MTLResourceStorageModePrivate];
			streamingTableBuffers_[s] =
				[device_ newBufferWithLength:256u * sizeof( uint32_t ) options:MTLResourceStorageModePrivate];
			if ( internalAsyncBuffers_[s] == nil || streamingTableBuffers_[s] == nil ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, EngineFrameRendererError>::failure(
					EngineFrameRendererError::ShaderInitFailed );
			}
			internalAsyncBuffers_[s].label =
				[NSString stringWithFormat:@"OrraMetal.EngineFrameRenderer.AsyncPrepass.Slot%u", s];
			streamingTableBuffers_[s].label =
				[NSString stringWithFormat:@"OrraMetal.EngineFrameRenderer.StreamingTable.Slot%u", s];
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

		prevGraphicsReadyTicket_ = 0ull;
		activeAsyncComputeTicket_ = 0ull;
		activeAsyncWaitFailed_ = false;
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
		for ( auto& cb : stageCallbacks_ ) {
			cb.reset();
		}
		clearAllFrontierStageHooks();
		activeFrontierTelemetry_ = FrontierFrameTelemetry{};
		lastFrontierTelemetry_ = FrontierFrameTelemetry{};
		cumulativeFrontierHookInvocations_ = 0ull;
		customPasses_.clear();
		for ( auto& buf : internalAsyncBuffers_ ) {
			buf = nil;
		}
		for ( auto& buf : streamingTableBuffers_ ) {
			buf = nil;
		}
		dummyReadTex_ = nil;
		device_ = nil;
		prevGraphicsReadyTicket_ = 0ull;
		activeAsyncComputeTicket_ = 0ull;
		activeAsyncWaitFailed_ = false;
		usedAotMetallib_ = false;
		usedBinaryArchive_ = false;
		initialized_ = false;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] const EngineFrameRendererConfig& config() const noexcept { return cfg_; }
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
	[[nodiscard]] id<MTLBuffer> internalAsyncBuffer() const noexcept { return internalAsyncBuffers_[0]; }
	[[nodiscard]] id<MTLBuffer> internalAsyncBufferForSlot( uint32_t slotIndex ) const noexcept {
		return slotIndex < kFrameSyncMaxSlots ? internalAsyncBuffers_[slotIndex] : nil;
	}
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
		uint32_t asyncWords = 0u;
		if ( cfg_.enableAsyncComputePrepass ) {
			if ( frameInput.externalAsyncBuffer != nil ) {
				const size_t maxWords =
					static_cast<size_t>( frameInput.externalAsyncBuffer.length ) / sizeof( uint32_t );
				if ( maxWords == 0u || static_cast<size_t>( frameInput.externalAsyncWordCount ) > maxWords ) {
					return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
						EngineFrameRendererError::InvalidAsyncBuffer );
				}
				const uint32_t clampedMaxWords =
					static_cast<uint32_t>( std::min<size_t>( maxWords, static_cast<size_t>( UINT32_MAX ) ) );
				asyncWords = ( frameInput.externalAsyncWordCount > 0u )
								 ? frameInput.externalAsyncWordCount
								 : std::min<uint32_t>( kEngineFrameAsyncWordCount, clampedMaxWords );
			} else {
				asyncWords = kEngineFrameAsyncWordCount;
			}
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
		if ( cfg_.enableAsyncComputePrepass ) {
			id<MTLCommandQueue> cmpQueue =
				asyncComputeQueue != nil ? asyncComputeQueue : syncRing_.effectiveComputeQueue();
			computeCmd = cmpQueue != nil ? [cmpQueue commandBuffer] : nil;
			if ( computeCmd == nil ) {
				syncRing_.abortFrame();
				return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
					EngineFrameRendererError::CommandBufferUnavailable );
			}
		}

		const FrameSyncAllocation uniformAlloc = syncRing_.allocateUpload( sizeof( EngineFrameUniforms ) );
		const FrameSyncAllocation summaryRbAlloc =
			syncRing_.allocateReadback( sizeof( EngineFrameGpuSummary ) );
		if ( !uniformAlloc.valid() || !summaryRbAlloc.valid() ) {
			syncRing_.abortFrame();
			return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
				EngineFrameRendererError::FrameBeginFailed );
		}

		const FrameStep step = frameInput.useExplicitTimestamp
								   ? pacer_.advanceAt( frameInput.explicitTimestampNs )
								   : pacer_.advance();

		const bool useExternalAsyncBuf =
			cfg_.enableAsyncComputePrepass && ( frameInput.externalAsyncBuffer != nil );
		id<MTLBuffer> asyncBuf =
			useExternalAsyncBuf ? frameInput.externalAsyncBuffer : internalAsyncBuffers_[syncFrame.slotIndex];

		activeUniforms_ = EngineFrameUniforms{};
		activeUniforms_.width = cfg_.renderWidth;
		activeUniforms_.height = cfg_.renderHeight;
		activeUniforms_.frameIndex = static_cast<uint32_t>( step.frameIndex );
		activeUniforms_.frameSeed = frameInput.frameSeed;
		activeUniforms_.stageFlags = cfg_.stageFlagMask();
		activeUniforms_.asyncWords = asyncWords;
		activeUniforms_.dtSec = static_cast<float>( step.dtSec );
		activeUniforms_.elapsedSec = static_cast<float>( step.elapsedSec );
		activeUniforms_.exposure = frameInput.camera.exposure;
		activeUniforms_.cameraPosX = frameInput.camera.position.x().raw();
		activeUniforms_.cameraPosY = frameInput.camera.position.y().raw();
		activeUniforms_.cameraPosZ = frameInput.camera.position.z().raw();
		activeUniforms_.sunDirX = frameInput.camera.sunDirection.x;
		activeUniforms_.sunDirY = frameInput.camera.sunDirection.y;
		activeUniforms_.sunDirZ = frameInput.camera.sunDirection.z;
		activeUniforms_.uiAlpha = frameInput.camera.uiAlpha;
		std::memcpy( uniformAlloc.cpuPtr, &activeUniforms_, sizeof( activeUniforms_ ) );

		activeFrameCtx_.frameTicket = syncFrame.frameTicket;
		activeFrameCtx_.slotIndex = syncFrame.slotIndex;
		activeFrameCtx_.dtSec = step.dtSec;
		activeFrameCtx_.elapsedSec = step.elapsedSec;
		activeFrameCtx_.camera = frameInput.camera;
		activeFrameCtx_.frameInput = &frameInput;
		activeFrameCtx_.uniforms = &activeUniforms_;
		activeFrameCtx_.uniformAlloc = uniformAlloc;
		activeFrameCtx_.summaryReadbackAlloc = summaryRbAlloc;
		activeFrameCtx_.asyncComputeBuffer = asyncBuf;
		activeFrameCtx_.asyncComputeWordCount = asyncWords;
		activeFrameCtx_.pendingAsyncComputeTicket = &activeAsyncComputeTicket_;
		activeFrameCtx_.asyncWaitFailed = &activeAsyncWaitFailed_;
		activeFrameCtx_.syncRing = &syncRing_;
		activeFrameCtx_.graphExec = &activeGraphExec_;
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
		if ( cfg_.enableAsyncComputePrepass ) {
			// Wait on prior graphics completion ONLY for a caller-shared external async buffer;
			// per-slot internalAsyncBuffers_ overlap Frame N graphics immediately without waiting.
			if ( useExternalAsyncBuf && prevGraphicsReadyTicket_ > 0ull ) {
				if ( !syncRing_.waitGraphicsOnCompute( computeCmd, prevGraphicsReadyTicket_ ) ) {
					syncRing_.abortFrame();
					return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
						EngineFrameRendererError::AsyncSyncFailed );
				}
			}

			const size_t asyncStageIdx = static_cast<size_t>( EngineRenderStage::AsyncComputePrepass );
			auto encodeBuiltinAsyncPrepass = [&]() noexcept {
				id<MTLComputePipelineState> pso =
					builtinPsos_[static_cast<size_t>( BuiltinKernel::AsyncComputePrepass )];
				id<MTLComputeCommandEncoder> enc = [computeCmd computeCommandEncoder];
				if ( enc != nil && pso != nil ) {
					[enc setComputePipelineState:pso];
					[enc setBuffer:uniformAlloc.buffer
							offset:static_cast<NSUInteger>( uniformAlloc.offsetBytes )
						   atIndex:0];
					[enc setBuffer:asyncBuf offset:0 atIndex:1];
					dispatch1D( enc, pso, asyncWords );
					[enc endEncoding];
				}
			};
			if ( stageCallbacks_[asyncStageIdx] ) {
				activeGraphExec_.commandBuffer = computeCmd;
				activeGraphExec_.resources = nullptr;
				activeGraphExec_.renderWidth = cfg_.renderWidth;
				activeGraphExec_.renderHeight = cfg_.renderHeight;
				activeGraphExec_.deferEndSync = false;
				stageCallbacks_[asyncStageIdx]( activeFrameCtx_ );
			} else if ( frontierHookCounts_[asyncStageIdx] == 0u ) {
				encodeBuiltinAsyncPrepass();
			} else {
				activeGraphExec_.commandBuffer = computeCmd;
				activeGraphExec_.resources = nullptr;
				activeGraphExec_.renderWidth = cfg_.renderWidth;
				activeGraphExec_.renderHeight = cfg_.renderHeight;
				activeGraphExec_.deferEndSync = false;
				const bool replaced = runFrontierPreAndReplaceHooks( EngineRenderStage::AsyncComputePrepass );
				if ( !replaced ) {
					encodeBuiltinAsyncPrepass();
				}
				runFrontierPostHooks( EngineRenderStage::AsyncComputePrepass );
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
		if ( !execRes || activeAsyncWaitFailed_ ) {
			activeAsyncComputeTicket_ = 0ull;
			if ( computeCommitted ) {
				[computeCmd waitUntilCompleted];
			}
			syncRing_.abortFrame();
			return engine::fx::Result<EngineFrameStats, EngineFrameRendererError>::failure(
				activeAsyncWaitFailed_ ? EngineFrameRendererError::AsyncSyncFailed
									   : EngineFrameRendererError::GraphExecuteFailed );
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

		uint64_t nextGraphicsReadyTicket = prevGraphicsReadyTicket_;
		if ( cfg_.enableAsyncComputePrepass ) {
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

		const uint64_t encodeEndNs = detail::frameRendererSteadyNowNs();
		[graphicsCmd commit];
		if ( cfg_.enableAsyncComputePrepass ) {
			prevGraphicsReadyTicket_ = nextGraphicsReadyTicket;
		}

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

#endif // __OBJC__

} // namespace engine::render
