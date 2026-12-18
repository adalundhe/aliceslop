#pragma once

#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction.hpp"
#include "Engine/Render/EngineFrameRenderer.hpp"
#include "Engine/Render/FramePacer.hpp"
#include "Engine/Render/FrameSyncRing.hpp"
#include "Engine/Render/Frontier/BindlessResidencyAndVisBuffer.hpp"
#include "Engine/Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas.hpp"
#include "Engine/Render/Graph/AsyncRenderGraphTbdrAndProfiling.hpp"
#include "Engine/Render/Graph/RenderGraph.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/MasterGafferGripAndDiColorFinishing.hpp"
#include "Engine/Render/Modes/Stylized2DPortalXrSensor.hpp"
#include "Engine/Render/Neural/Dynamic4DGSAndNeuralEngineRuntime.hpp"
#include "Engine/Render/Neural/NeuralRadianceCache.hpp"
#include "Engine/Render/Neural/NeuralTextureCompression.hpp"
#include "Engine/Render/Scene/GpuScene.hpp"
#include "Engine/Render/TAA/CheckerboardTAA.hpp"
#include "Engine/Render/VFX/VolumetricBeamsAndFluidDecals.hpp"
#include "Engine/Render/WaveOptics/GlintPolarizedVrs.hpp"
#include "Engine/VFX/Frontier/CoupledOitGpuVfx.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <set>
#include <simd/simd.h>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Availability.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Render/Reflections/HiZPyramid.hpp"
#endif

namespace engine::api {

// ============================================================================
// Engine-Only Config Schema (`Engine/Config/API/frontier_render_studio_config.json`)
// All heavy optional subsystems default `false` for strictly zero-cost startup.
// ============================================================================
struct FrontierRenderStudioConfig {
	uint32_t schemaVersion = 1u;
	uint32_t defaultRenderWidth = 1920u;
	uint32_t defaultRenderHeight = 1080u;
	uint32_t defaultOutputWidth = 1920u;
	uint32_t defaultOutputHeight = 1080u;
	uint32_t defaultMaxGlintSamples = 65536u;
	bool autoWireFrameRenderer = true;
	bool compileMetalShadersStrict = true;

	// Frontier GPU Render Core (5)
	bool enableVisibilityBuffer = false;
	bool enableAsyncRenderGraph = false;
	bool enableMetalFxAndTlas = false;
	bool enableDenoiser = false;
	bool enableDynamic4DGS = false;

	// Core RenderGraph, Sync, Pacing, Neural, Wave-Optics, Modes, Cinema Optics & Coupled VFX (14)
	bool enableRenderGraph = false;
	bool enableFrameSyncRing = false;
	bool enableFramePacer = false;
	bool enableFrameRenderer = false;
	bool enableCheckerboardTaa = false;
	bool enableHiZPyramid = false;
	bool enableNeuralRadianceCache = false;
	bool enableNeuralTextureCompression = false;
	bool enableStylizedAndXrModes = false;
	bool enableGlintPolarizedVrs = false;
	bool enableCoupledOitVfx = false;
	bool enableVolumetricBeams = false;
	bool enableWaveOpticsLenses = false;
	bool enableMasterGafferAndDi = false;

	[[nodiscard]] bool operator==( const FrontierRenderStudioConfig& ) const = default;

	[[nodiscard]] static engine::core::ConfigResult<FrontierRenderStudioConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		FrontierRenderStudioConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.defaultRenderWidth = r.requireUint( "default_render_width", engine::render::kEngineFrameMinDimension,
												engine::render::kEngineFrameMaxDimension );
		cfg.defaultRenderHeight = r.requireUint( "default_render_height", engine::render::kEngineFrameMinDimension,
												 engine::render::kEngineFrameMaxDimension );
		cfg.defaultOutputWidth = r.requireUint( "default_output_width", engine::render::kEngineFrameMinDimension,
												engine::render::kEngineFrameMaxDimension );
		cfg.defaultOutputHeight = r.requireUint( "default_output_height", engine::render::kEngineFrameMinDimension,
												 engine::render::kEngineFrameMaxDimension );
		cfg.defaultMaxGlintSamples = r.requireUint( "default_max_glint_samples", 64u, 4194304u );
		cfg.autoWireFrameRenderer = r.requireBool( "auto_wire_frame_renderer" );
		cfg.compileMetalShadersStrict = r.requireBool( "compile_metal_shaders_strict" );

		cfg.enableVisibilityBuffer = r.requireBool( "enable_visibility_buffer" );
		cfg.enableAsyncRenderGraph = r.requireBool( "enable_async_render_graph" );
		cfg.enableMetalFxAndTlas = r.requireBool( "enable_metalfx_and_tlas" );
		cfg.enableDenoiser = r.requireBool( "enable_denoiser" );
		cfg.enableDynamic4DGS = r.requireBool( "enable_dynamic_4dgs" );

		cfg.enableRenderGraph = r.requireBool( "enable_render_graph" );
		cfg.enableFrameSyncRing = r.requireBool( "enable_frame_sync_ring" );
		cfg.enableFramePacer = r.requireBool( "enable_frame_pacer" );
		cfg.enableFrameRenderer = r.requireBool( "enable_frame_renderer" );
		cfg.enableCheckerboardTaa = r.requireBool( "enable_checkerboard_taa" );
		cfg.enableHiZPyramid = r.requireBool( "enable_hiz_pyramid" );
		cfg.enableNeuralRadianceCache = r.requireBool( "enable_neural_radiance_cache" );
		cfg.enableNeuralTextureCompression = r.requireBool( "enable_neural_texture_compression" );
		cfg.enableStylizedAndXrModes = r.requireBool( "enable_stylized_and_xr_modes" );
		cfg.enableGlintPolarizedVrs = r.requireBool( "enable_glint_polarized_vrs" );
		cfg.enableCoupledOitVfx = r.requireBool( "enable_coupled_oit_vfx" );
		cfg.enableVolumetricBeams = r.requireBool( "enable_volumetric_beams" );
		cfg.enableWaveOpticsLenses = r.requireBool( "enable_wave_optics_lenses" );
		cfg.enableMasterGafferAndDi = r.requireBool( "enable_master_gaffer_and_di" );

		if ( r.ok() && cfg.defaultOutputWidth < cfg.defaultRenderWidth ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_output_width",
					"default_output_width must be >= default_render_width" );
		}
		if ( r.ok() && cfg.defaultOutputHeight < cfg.defaultRenderHeight ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_output_height",
					"default_output_height must be >= default_render_height" );
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<FrontierRenderStudioConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<FrontierRenderStudioConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const FrontierRenderStudioConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<FrontierRenderStudioConfig>( "API/FrontierRenderStudio" );
	}
};

// Explicit per-feature opt-in mask so consumers choose ONLY the Frontier capabilities
// they want (no forced enable-all, no heavyweight dependency, zero cost when false).
struct FrontierFeatureSelection {
	bool visibilityBuffer = false;
	bool asyncRenderGraph = false;
	bool metalFxAndTlas = false;	// Shorthand enabling both metalFxUpscaling & unifiedTlas
	bool metalFxUpscaling = false;	// Independent MetalFX temporal/spatial upscaler opt-in
	bool unifiedTlas = false;		// Independent UnifiedSceneTlasManager opt-in
	bool denoiser = false;
	bool dynamic4DGS = false;
	bool checkerboardTaa = false;
	bool neuralRadianceCache = false;
	bool stylizedAndXrModes = false;
	bool glintPolarizedVrs = false;
	bool coupledOitVfx = false;
	bool volumetricBeams = false;
	bool waveOpticsLenses = false;
	bool masterGafferAndDi = false;

	[[nodiscard]] constexpr bool wantsMetalFx() const noexcept { return metalFxAndTlas || metalFxUpscaling; }
	[[nodiscard]] constexpr bool wantsUnifiedTlas() const noexcept { return metalFxAndTlas || unifiedTlas; }

	[[nodiscard]] static constexpr FrontierFeatureSelection coreBundle() noexcept {
		FrontierFeatureSelection s{};
		s.visibilityBuffer = true;
		s.asyncRenderGraph = true;
		s.metalFxAndTlas = true;
		s.metalFxUpscaling = true;
		s.unifiedTlas = true;
		s.denoiser = true;
		s.dynamic4DGS = true;
		return s;
	}
};

// ============================================================================
// Pure-C++20 Wiring & Live Telemetry Snapshots
// ============================================================================
struct FrontierWiringReport {
	uint32_t registeredHookCount = 0u;
	uint32_t boundStageCount = 0u;
	bool visibilityBufferWired = false;
	bool asyncRenderGraphWired = false;
	bool unifiedTlasWired = false;
	bool metalFxWired = false;
	bool denoiserWired = false;
	bool dynamic4DGSWired = false;
	bool neuralRadianceCacheWired = false;
	bool checkerboardTaaWired = false;
	bool stylizedAndXrWired = false;
	bool glintPolarizedVrsWired = false;
	bool coupledOitVfxWired = false;
	bool volumetricBeamsWired = false;
	bool waveOpticsLensesWired = false;
	bool masterGafferAndDiWired = false;
	std::array<bool, engine::render::kEngineRenderStageCount> stageHasLiveGpuEncoder{};
	std::array<bool, engine::render::kEngineRenderStageCount> stageReplacesBuiltin{};
	engine::render::FrontierStageBindings stageBindings{};
};

struct FrontierLiveTelemetry {
	uint64_t wiredHookInvocations = 0ull;
	uint64_t liveGpuPassDispatches = 0ull;
	uint64_t telemetryOnlyHookInvocations = 0ull;
	uint64_t visBufferAttachmentResolves = 0ull;
	uint64_t metalFxDispatches = 0ull;
	std::array<bool, engine::render::kEngineRenderStageCount> stageExecutedGpu{};
	std::array<bool, engine::render::kEngineRenderStageCount> stageTelemetryOnly{};
	std::array<bool, engine::render::kEngineRenderStageCount> stageReplacedBuiltin{};
	engine::render::frontier::VisBufferDrawRouteCounters lastVisCounters{};
	engine::render::frontier::TlasUpdateAction lastTlasAction = engine::render::frontier::TlasUpdateAction::kNone;
	engine::render::frontier::UpscalerBackendKind lastMetalFxBackend =
		engine::render::frontier::kUpscalerOrraTemporalFallback;
	engine::render::frontier::FrameGenQualityTelemetry lastFrameGenTelemetry{};
	engine::render::frontier::Float2 lastJitterPx{ 0.0f, 0.0f };
	float lastMipLodBias = 0.0f;
	engine::render::graph::DrsControllerState lastDrsState{};
	engine::render::denoising::DenoiserPassCounters lastDenoiserCounters{};
	float last4DGSPlaybackSec = 0.0f;
	uint32_t lastNrcStepIndex = 0u;
	float lastNrcBatchMse = 0.0f;
	engine::vfx::frontier::FrontierSimStats lastCoupledVfxStats{};
	float lastVolumetricVfxTimeSec = 0.0f;
	float lastWaveOpticsExposure = 1.0f;
	uint32_t lastMasterGafferPracticals = 0u;
	uint32_t lastStylizedModesMask = 0u;
	engine::render::taa::DrsTelemetry lastCheckerboardDrs{};

	[[nodiscard]] constexpr bool didStageExecuteGpu( engine::render::EngineRenderStage stage ) const noexcept {
		const size_t idx = static_cast<size_t>( stage );
		return idx < engine::render::kEngineRenderStageCount && stageExecutedGpu[idx];
	}
};

// ============================================================================
// Cohesive Zero-Cost Opt-In Subsystem Bundles (Dual Pure-C++20 / Metal 3.1)
// ============================================================================
struct VisibilityBufferSubsystem {
	engine::render::frontier::BindlessResidencyAndVisBufferConfig config{};
	engine::render::frontier::BindlessResidencyManager residency{};
#ifdef __OBJC__
	engine::render::frontier::VisBufferHybridPipeline gpuPipeline{};
	bool gpuInitialized = false;
#endif
};

struct AsyncRenderGraphSubsystem {
	engine::render::graph::AsyncRenderGraphTbdrAndProfilingConfig config{};
	engine::render::graph::AsyncComputeScheduleCompiler scheduler{};
	engine::render::graph::TbdrSubpassFusionPlanner tbdrPlanner{};
	engine::render::graph::DynamicResolutionGovernor drsGovernor{};
	engine::render::graph::RooflineAndOccupancyGate rooflineGate{};
	engine::render::graph::PerceptualDiffEvaluator perceptualDiff{};
#ifdef __OBJC__
	engine::render::graph::AsyncProfilingAndPerceptualGpuEngine gpuEngine{};
	bool gpuInitialized = false;
#endif
};

struct MetalFxAndTlasSubsystem {
	engine::render::frontier::MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig config{};
	engine::render::frontier::MetalFxAndFrameGenPipeline pipeline{};
	engine::render::frontier::UnifiedSceneTlasManager tlas{};
#ifdef __OBJC__
	id<MTLLibrary> gpuLibrary = nil;
	engine::render::frontier::MetalFxTextureFormats gpuFormats{};
	bool gpuPipelineInitialized = false;
	bool gpuTlasInitialized = false;
	bool enableUpscalerHook = true;
	bool enableTlasHook = true;
#endif
};

struct DenoiserSubsystem {
	engine::render::denoising::SpatiotemporalDenoiserConfig config{};
	engine::render::denoising::SpatiotemporalDenoiserEngine cpuEngine{};
#ifdef __OBJC__
	engine::render::denoising::SpatiotemporalDenoiserGpuEngine gpuEngine{};
	bool gpuInitialized = false;
#endif
};

struct Dynamic4DGSSubsystem {
	engine::render::neural::Dynamic4DGSAndNeuralEngineConfig config{};
	engine::render::neural::Dynamic4DGSAndNeuralEngine cpuEngine{};
#ifdef __OBJC__
	engine::render::neural::Dynamic4DGSGpuEngine gpuEngine{};
	engine::render::neural::MpsGraphNeuralRunner mpsRunner{};
	bool gpuInitialized = false;
	bool mpsInitialized = false;
#endif
};

struct CheckerboardTaaSubsystem {
	engine::render::taa::CheckerboardTaaConfig config{};
	engine::render::taa::DrsController drsController{};
#ifdef __OBJC__
	engine::render::taa::CheckerboardRenderer gpuRenderer{};
	bool gpuInitialized = false;
#endif
};

struct NeuralRadianceCacheSubsystem {
	engine::render::neural::NeuralRadianceCacheConfig config{};
#ifdef __OBJC__
	engine::render::neural::NeuralRadianceCacheEngine gpuEngine{};
	bool gpuInitialized = false;
#endif
};

struct NeuralTextureCompressionSubsystem {
	engine::render::neural::NeuralTextureCompressionConfig config{};
	engine::render::neural::NtcEncoder encoder{};
#ifdef __OBJC__
	engine::render::neural::NtcGpuDecoder gpuDecoder{};
	id<MTLLibrary> shaderLibrary = nil;
	bool gpuDecoderInitialized = false;

	[[nodiscard]] bool initializeDecoderForAsset( id<MTLDevice> dev,
												  const engine::render::neural::NtcCompressedTexture& asset,
												  std::string* errorOut = nullptr ) {
		if ( dev == nil || shaderLibrary == nil ) {
			if ( errorOut != nullptr ) {
				*errorOut = "NtcGpuDecoder requires an attached Metal device and compiled NTC shader library";
			}
			return false;
		}
		gpuDecoderInitialized = gpuDecoder.initialize( dev, shaderLibrary, asset, errorOut );
		return gpuDecoderInitialized;
	}
#endif
};

struct StylizedAndXrModesSubsystem {
	engine::render::modes::Stylized2DPortalXrSensorConfig config{};
	uint32_t enabledModesMask = engine::render::modes::kRenderModeNone;
#ifdef __OBJC__
	engine::render::modes::Stylized2DPortalXrSensorGpuEngine gpuEngine{};
	bool gpuInitialized = false;
#endif
};

struct GlintPolarizedVrsSubsystem {
	engine::render::wave_optics::GlintPolarizedVrsConfig config{};
	engine::render::wave_optics::RtSceneGeometry rtGeometry{};
#ifdef __OBJC__
	engine::render::wave_optics::GlintPolarizedVrsEngine gpuEngine{};
	bool gpuInitialized = false;
#endif
};

struct CoupledOitVfxSubsystem {
	engine::vfx::frontier::CoupledOitGpuVfxConfig config{};
	engine::vfx::frontier::MortonSpatialHashGridCpu cpuSpatialGrid{};
	engine::vfx::frontier::FrontierRtCollisionMesh rtCollisionMesh{};
#ifdef __OBJC__
	engine::vfx::frontier::CoupledOitGpuVfxPipeline gpuPipeline{};
	bool gpuInitialized = false;
#endif
};

struct VolumetricBeamsSubsystem {
	engine::render::vfx::VolumetricBeamsAndFluidDecalsConfig config{};
	engine::render::vfx::VolumetricBeamsAndFluidDecalsSystem cpuSystem{};
#ifdef __OBJC__
	engine::render::vfx::VolumetricBeamsAndFluidDecalsGpu gpuEngine{};
	bool gpuInitialized = false;
#endif
};

struct WaveOpticsLensesSubsystem {
	engine::camera::cinema_frontier::WaveOpticsAndPhotochemConfig config{};
	engine::camera::cinema_frontier::WaveOpticsAndPhotochemEngine cpuEngine{};
#ifdef __OBJC__
	engine::camera::cinema_frontier::WaveOpticsAndPhotochemGpuEngine gpuEngine{};
	bool gpuInitialized = false;
#endif
};

struct MasterGafferAndDiSubsystem {
	engine::render::lighting::cinema_frontier::MasterGafferAndDiConfig config{};
	engine::render::lighting::cinema_frontier::MasterGafferAndDiEngine cpuEngine{};
#if defined( __OBJC__ ) && defined( __APPLE__ )
	engine::render::lighting::cinema_frontier::MasterGafferAndDiGpuEngine gpuEngine{};
	bool gpuInitialized = false;
#endif
};

#ifdef __OBJC__
namespace detail {

[[nodiscard]] inline std::filesystem::path resolveOrraMetalRoot() {
	const std::array<std::filesystem::path, 3> candidates = {
		std::filesystem::path( __FILE__ ).parent_path().parent_path().parent_path(),
		std::filesystem::current_path() / "OrraMetal",
		std::filesystem::current_path(),
	};
	for ( const auto& cand : candidates ) {
		std::error_code ec{};
		if ( std::filesystem::exists( cand / "Engine" / "Render", ec ) ) {
			return cand;
		}
	}
	return candidates[0];
}

[[nodiscard]] inline std::string_view trimLeftWs( std::string_view sv ) noexcept {
	while ( !sv.empty() && ( sv.front() == ' ' || sv.front() == '\t' || sv.front() == '\r' ) ) {
		sv.remove_prefix( 1u );
	}
	return sv;
}

[[nodiscard]] inline bool parseQuotedIncludePath( std::string_view line, std::string& outRelPath ) {
	const std::string_view trimmed = trimLeftWs( line );
	if ( !trimmed.starts_with( "#include" ) ) {
		return false;
	}
	std::string_view rest = trimLeftWs( trimmed.substr( 8u ) );
	if ( rest.empty() || rest.front() != '"' ) {
		return false;
	}
	rest.remove_prefix( 1u );
	const size_t closeQuote = rest.find( '"' );
	if ( closeQuote == std::string_view::npos || closeQuote == 0u ) {
		return false;
	}
	outRelPath.assign( rest.data(), closeQuote );
	return true;
}

[[nodiscard]] inline bool expandMetalSourceFile( const std::filesystem::path& filePath,
												 const std::filesystem::path& orraRoot,
												 std::set<std::string>& visitedCanonical, std::string& outSrc,
												 std::string& outErr, uint32_t depth = 0u ) {
	if ( depth > 16u ) {
		outErr = "Metal #include recursion depth exceeded at: " + filePath.string();
		return false;
	}
	std::error_code ec{};
	const std::filesystem::path canonical = std::filesystem::weakly_canonical( filePath, ec );
	const std::string key = ec ? filePath.lexically_normal().string() : canonical.string();
	if ( !visitedCanonical.insert( key ).second ) {
		return true;
	}

	std::ifstream file( filePath );
	if ( !file ) {
		outErr = "Unable to open Metal shader/header file: " + filePath.string();
		return false;
	}

	std::string line{};
	while ( std::getline( file, line ) ) {
		if ( !line.empty() && line.back() == '\r' ) {
			line.pop_back();
		}
		const std::string_view trimmed = trimLeftWs( line );
		if ( trimmed.starts_with( "#pragma once" ) ) {
			continue;
		}
		std::string incRel{};
		if ( parseQuotedIncludePath( trimmed, incRel ) ) {
			std::filesystem::path resolved = filePath.parent_path() / incRel;
			if ( !std::filesystem::exists( resolved, ec ) ) {
				resolved = orraRoot / incRel;
			}
			if ( !std::filesystem::exists( resolved, ec ) ) {
				outErr = "Unable to resolve Metal #include \"" + incRel + "\" from " + filePath.string();
				return false;
			}
			if ( !expandMetalSourceFile( resolved, orraRoot, visitedCanonical, outSrc, outErr, depth + 1u ) ) {
				return false;
			}
			outSrc.push_back( '\n' );
			continue;
		}
		outSrc.append( line );
		outSrc.push_back( '\n' );
	}
	return true;
}

[[nodiscard]] inline id<MTLLibrary> compileOrraMetalLibraryPair( id<MTLDevice> device,
																 std::string_view relativeMetalPathA,
																 std::string_view relativeMetalPathB,
																 bool strictMath, std::string& outErr ) {
	if ( device == nil ) {
		outErr = "Cannot compile Metal library without an attached MTLDevice";
		return nil;
	}
	const std::filesystem::path orraRoot = resolveOrraMetalRoot();
	std::set<std::string> visited{};
	std::string expandedSource{};
	expandedSource.reserve( 65536u );
	if ( !expandMetalSourceFile( orraRoot / relativeMetalPathA, orraRoot, visited, expandedSource, outErr ) ) {
		return nil;
	}
	if ( !relativeMetalPathB.empty() ) {
		expandedSource += '\n';
		if ( !expandMetalSourceFile( orraRoot / relativeMetalPathB, orraRoot, visited, expandedSource, outErr ) ) {
			return nil;
		}
	}

	MTLCompileOptions* opts = [MTLCompileOptions new];
	if ( @available( macOS 14.0, * ) ) {
		opts.languageVersion = MTLLanguageVersion3_1;
	} else if ( @available( macOS 13.0, * ) ) {
		opts.languageVersion = MTLLanguageVersion3_0;
	}
#if defined( __MAC_15_0 )
	if ( @available( macOS 15.0, * ) ) {
		opts.mathMode = strictMath ? MTLMathModeSafe : MTLMathModeRelaxed;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	}
#else
	(void)strictMath;
#endif

	NSError* nsErr = nil;
	NSString* nsSrc = [NSString stringWithUTF8String:expandedSource.c_str()];
	if ( nsSrc == nil ) {
		outErr = "Failed converting expanded Metal shader source to NSString for " +
				 std::string( relativeMetalPathA );
		return nil;
	}
	id<MTLLibrary> lib = [device newLibraryWithSource:nsSrc options:opts error:&nsErr];
	if ( lib == nil ) {
		outErr = "Metal shader compilation failed for " + std::string( relativeMetalPathA );
		if ( !relativeMetalPathB.empty() ) {
			outErr += " + ";
			outErr += relativeMetalPathB;
		}
		if ( nsErr != nil && nsErr.localizedDescription != nil ) {
			outErr += ": ";
			outErr += nsErr.localizedDescription.UTF8String;
		}
		return nil;
	}
	return lib;
}

[[nodiscard]] inline id<MTLLibrary> compileOrraMetalLibrary( id<MTLDevice> device,
															 std::string_view relativeMetalPath,
															 bool strictMath, std::string& outErr ) {
	return compileOrraMetalLibraryPair( device, relativeMetalPath, {}, strictMath, outErr );
}

} // namespace detail
#endif // __OBJC__

// ============================================================================
// FrontierRenderStudio (Studio #10 of the Unified 10-Studio OrraMetal API):
//   - Strict Engine-only config (`Engine/Config/API/frontier_render_studio_config.json`)
//   - Zero-cost opt-in `std::unique_ptr<T>` slots across all 19 render, neural,
//     wave-optics, cinema-optics, master-gaffer, XR/mode & coupled VFX modules
//   - Compiles cleanly in BOTH pure C++20 (`-x c++`) and Objective-C++ (`-x objective-c++`)
//   - Wires active Frontier GPU modules cleanly into `EngineFrameRenderer`'s
//     16-stage RenderGraph pipeline with live stage telemetry & zero boilerplate
// ============================================================================
class FrontierRenderStudio {
	FrontierRenderStudioConfig studioCfg_{};
	engine::core::ConfigRegistry* registry_ = nullptr;
	bool initialized_ = false;
	FrontierWiringReport lastWiringReport_{};
	FrontierLiveTelemetry liveTelemetry_{};

	// Zero-cost opt-in Frontier GPU Render Core (5)
	std::unique_ptr<VisibilityBufferSubsystem> visibilityBuffer_{};
	std::unique_ptr<AsyncRenderGraphSubsystem> asyncRenderGraph_{};
	std::unique_ptr<MetalFxAndTlasSubsystem> metalFxAndTlas_{};
	std::unique_ptr<DenoiserSubsystem> denoiser_{};
	std::unique_ptr<Dynamic4DGSSubsystem> dynamic4DGS_{};

	// Zero-cost opt-in Core RenderGraph, Pacing, Neural, Wave-Optics, Modes, Cinema & VFX
	std::unique_ptr<engine::render::graph::RenderGraph> renderGraph_{};
	std::unique_ptr<engine::render::FramePacer> framePacer_{};
	std::unique_ptr<CheckerboardTaaSubsystem> checkerboardTaa_{};
	std::unique_ptr<NeuralRadianceCacheSubsystem> neuralRadianceCache_{};
	std::unique_ptr<NeuralTextureCompressionSubsystem> neuralTextureCompression_{};
	std::unique_ptr<StylizedAndXrModesSubsystem> stylizedAndXrModes_{};
	std::unique_ptr<GlintPolarizedVrsSubsystem> glintPolarizedVrs_{};
	std::unique_ptr<CoupledOitVfxSubsystem> coupledOitVfx_{};
	std::unique_ptr<VolumetricBeamsSubsystem> volumetricBeams_{};
	std::unique_ptr<WaveOpticsLensesSubsystem> waveOpticsLenses_{};
	std::unique_ptr<MasterGafferAndDiSubsystem> masterGafferAndDi_{};

#ifdef __OBJC__
	id<MTLDevice> device_ = nil;
	id<MTLCommandQueue> graphicsQueue_ = nil;
	id<MTLCommandQueue> ownedGraphicsQueue_ = nil;
	bool visResidencyAttachedToQueue_ = false;

	std::unique_ptr<engine::render::FrameSyncRing> frameSyncRing_{};
	std::unique_ptr<engine::render::EngineFrameRenderer> frameRenderer_{};
	engine::render::EngineFrameRenderer* externalFrameRenderer_ = nullptr;
	engine::render::scene::GpuScene* attachedGpuScene_ = nullptr;
	std::unique_ptr<engine::render::reflections::HiZPyramid> hiZPyramid_{};

	std::vector<engine::render::FrontierStageHookHandle> ownedStageHooks_{};

	[[nodiscard]] engine::render::EngineFrameRenderer* activeFrameRenderer() noexcept {
		return ( externalFrameRenderer_ != nullptr ) ? externalFrameRenderer_ : frameRenderer_.get();
	}
	[[nodiscard]] const engine::render::EngineFrameRenderer* activeFrameRenderer() const noexcept {
		return ( externalFrameRenderer_ != nullptr ) ? externalFrameRenderer_ : frameRenderer_.get();
	}
#endif

	template <class T>
	[[nodiscard]] StudioResult<T> notInitErr( std::string_view sub ) const {
		return studioErr<T>( StudioError{ StudioErrorCode::NotInitialized, std::string( sub ),
										  "FrontierRenderStudio is not initialized" } );
	}

	template <class T>
	[[nodiscard]] StudioResult<T> renderErr( std::string_view sub, std::string msg ) const {
		return studioErr<T>(
			StudioError{ StudioErrorCode::RenderFailure, std::string( sub ), std::move( msg ) } );
	}

#ifdef __OBJC__
	void recordWiredHookOutcome( engine::render::EngineRenderStage stage, bool dispatchedGpu ) noexcept {
		const size_t idx = static_cast<size_t>( stage );
		liveTelemetry_.wiredHookInvocations += 1ull;
		if ( dispatchedGpu ) {
			liveTelemetry_.liveGpuPassDispatches += 1ull;
			if ( idx < engine::render::kEngineRenderStageCount ) {
				liveTelemetry_.stageExecutedGpu[idx] = true;
				liveTelemetry_.stageTelemetryOnly[idx] = false;
			}
		} else {
			liveTelemetry_.telemetryOnlyHookInvocations += 1ull;
			if ( idx < engine::render::kEngineRenderStageCount && !liveTelemetry_.stageExecutedGpu[idx] ) {
				liveTelemetry_.stageTelemetryOnly[idx] = true;
			}
		}
	}
#endif

public:
	FrontierRenderStudio() = default;
	FrontierRenderStudio( const FrontierRenderStudio& ) = delete;
	FrontierRenderStudio& operator=( const FrontierRenderStudio& ) = delete;
	FrontierRenderStudio( FrontierRenderStudio&& ) = delete;
	FrontierRenderStudio& operator=( FrontierRenderStudio&& ) = delete;

	~FrontierRenderStudio() noexcept { shutdown(); }

	// ========================================================================
	// Pure-C++20 Lifecycle (`initialize` / `shutdown`)
	// ========================================================================
	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( engine::core::ConfigRegistry& registry ) {
		shutdown();

		auto cfgRes = engine::core::loadConfig<FrontierRenderStudioConfig>( registry );
		if ( !cfgRes ) {
			return studioConfigErr<engine::fx::Unit>( "FrontierRenderStudio", std::move( cfgRes ).error() );
		}
		studioCfg_ = cfgRes.value();
		registry_ = &registry;
		initialized_ = true;

		// Respect config-driven eager opt-in flags (all default false -> 0 B startup!).
		if ( studioCfg_.enableVisibilityBuffer ) {
			if ( auto r = enableVisibilityBuffer(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableAsyncRenderGraph ) {
			if ( auto r = enableAsyncRenderGraph(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableMetalFxAndTlas ) {
			if ( auto r = enableMetalFxAndTlas(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableDenoiser ) {
			if ( auto r = enableDenoiser(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableDynamic4DGS ) {
			if ( auto r = enableDynamic4DGS(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableRenderGraph ) {
			if ( auto r = enableRenderGraph(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableFramePacer ) {
			if ( auto r = enableFramePacer(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableCheckerboardTaa ) {
			if ( auto r = enableCheckerboardTaa(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableNeuralRadianceCache ) {
			if ( auto r = enableNeuralRadianceCache(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableNeuralTextureCompression ) {
			if ( auto r = enableNeuralTextureCompression(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableStylizedAndXrModes ) {
			if ( auto r = enableStylizedAndXrModes(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableGlintPolarizedVrs ) {
			if ( auto r = enableGlintPolarizedVrs(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableCoupledOitVfx ) {
			if ( auto r = enableCoupledOitVfx(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableVolumetricBeams ) {
			if ( auto r = enableVolumetricBeams(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableWaveOpticsLenses ) {
			if ( auto r = enableWaveOpticsLenses(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableMasterGafferAndDi ) {
			if ( auto r = enableMasterGafferAndDi(); !r ) {
				shutdown();
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}

		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	void shutdown() noexcept {
#ifdef __OBJC__
		detachMetalDevice();
#endif
		masterGafferAndDi_.reset();
		waveOpticsLenses_.reset();
		volumetricBeams_.reset();
		coupledOitVfx_.reset();
		glintPolarizedVrs_.reset();
		stylizedAndXrModes_.reset();
		neuralTextureCompression_.reset();
		neuralRadianceCache_.reset();
		checkerboardTaa_.reset();
		framePacer_.reset();
		renderGraph_.reset();
		dynamic4DGS_.reset();
		denoiser_.reset();
		metalFxAndTlas_.reset();
		asyncRenderGraph_.reset();
		visibilityBuffer_.reset();

		lastWiringReport_ = FrontierWiringReport{};
		liveTelemetry_ = FrontierLiveTelemetry{};
		registry_ = nullptr;
		initialized_ = false;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] const FrontierRenderStudioConfig& config() const noexcept { return studioCfg_; }
	[[nodiscard]] const FrontierWiringReport& lastWiringReport() const noexcept { return lastWiringReport_; }
	[[nodiscard]] const FrontierLiveTelemetry& liveTelemetry() const noexcept { return liveTelemetry_; }

	// Pure-C++20 offline RenderGraph frame planner (delegates to `engine::render::planEngineFrame`).
	[[nodiscard]] StudioResult<engine::render::EngineFramePlan>
	planFrame( const engine::render::EngineFrameRendererConfig* overrideCfg = nullptr ) const {
		if ( !initialized_ ) {
			return notInitErr<engine::render::EngineFramePlan>( "FrontierRenderStudio.planFrame" );
		}
		engine::render::EngineFrameRendererConfig cfg{};
		if ( overrideCfg != nullptr ) {
			cfg = *overrideCfg;
		} else {
			auto cfgRes = engine::core::loadConfig<engine::render::EngineFrameRendererConfig>( *registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<engine::render::EngineFramePlan>( "FrontierRenderStudio.planFrame",
																		 std::move( cfgRes ).error() );
			}
			cfg = cfgRes.value();
		}
		auto planRes = engine::render::planEngineFrame( cfg );
		if ( !planRes ) {
			return renderErr<engine::render::EngineFramePlan>(
				"FrontierRenderStudio.planFrame",
				std::string( "planEngineFrame failed: " ) +
					std::string( engine::render::engineFrameRendererErrorName( planRes.error() ) ) );
		}
		return studioOk<engine::render::EngineFramePlan>( std::move( planRes ).value() );
	}

#ifdef __OBJC__
	// ========================================================================
	// Metal Device Lifecycle (`#ifdef __OBJC__`)
	// ========================================================================
	[[nodiscard]] StudioResult<engine::fx::Unit>
	attachMetalDevice( id<MTLDevice> device, id<MTLCommandQueue> graphicsQueue = nil ) {
		if ( !initialized_ ) {
			return notInitErr<engine::fx::Unit>( "FrontierRenderStudio.attachMetalDevice" );
		}
		if ( device == nil ) {
			return renderErr<engine::fx::Unit>( "FrontierRenderStudio.attachMetalDevice",
												"Cannot attach nil MTLDevice" );
		}
		if ( graphicsQueue != nil && graphicsQueue.device != device &&
			 ![graphicsQueue.device isEqual:device] ) {
			return studioErr<engine::fx::Unit>(
				StudioError{ StudioErrorCode::InvalidArgument, "FrontierRenderStudio.attachMetalDevice",
							 "Provided MTLCommandQueue does not belong to the given MTLDevice" } );
		}

		// If switching to a different MTLDevice, cleanly tear down all stale-device GPU resources
		// across every subsystem slot first so pipelines/residency sets are never reused cross-device!
		if ( device_ != nil && device_ != device && ![device_ isEqual:device] ) {
			detachMetalDevice();
		} else if ( visibilityBuffer_ != nullptr && visResidencyAttachedToQueue_ && graphicsQueue_ != nil ) {
			visibilityBuffer_->gpuPipeline.detachResidencyFromQueue( graphicsQueue_ );
			visResidencyAttachedToQueue_ = false;
		}

		device_ = device;
		if ( graphicsQueue != nil ) {
			ownedGraphicsQueue_ = nil;
			graphicsQueue_ = graphicsQueue;
		} else {
			ownedGraphicsQueue_ = [device_ newCommandQueue];
			if ( ownedGraphicsQueue_ == nil ) {
				device_ = nil;
				return renderErr<engine::fx::Unit>( "FrontierRenderStudio.attachMetalDevice",
													"Failed creating Metal graphics command queue" );
			}
			ownedGraphicsQueue_.label = @"OrraMetal.FrontierRenderStudio.GraphicsQueue";
			graphicsQueue_ = ownedGraphicsQueue_;
		}

		if ( renderGraph_ != nullptr ) {
			renderGraph_->setDevice( device_ );
		}
		if ( visibilityBuffer_ != nullptr && visibilityBuffer_->gpuInitialized ) {
			visibilityBuffer_->gpuPipeline.attachResidencyToQueue( graphicsQueue_ );
			visResidencyAttachedToQueue_ = true;
		}
		// Honor device-dependent config flags parsed during initialize() when device attaches late.
		if ( studioCfg_.enableFrameSyncRing && frameSyncRing_ == nullptr ) {
			if ( auto r = enableFrameSyncRing(); !r ) {
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableHiZPyramid && hiZPyramid_ == nullptr ) {
			if ( auto r = enableHiZPyramid(); !r ) {
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableFrameRenderer && activeFrameRenderer() == nullptr ) {
			if ( auto r = enableFrameRenderer(); !r ) {
				return studioErr<engine::fx::Unit>( std::move( r ).error() );
			}
		}

		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	void detachMetalDevice() noexcept {
		unwireFromFrameRenderer();
		externalFrameRenderer_ = nullptr;
		attachedGpuScene_ = nullptr;
		if ( visibilityBuffer_ != nullptr && visResidencyAttachedToQueue_ && graphicsQueue_ != nil ) {
			visibilityBuffer_->gpuPipeline.detachResidencyFromQueue( graphicsQueue_ );
		}
		visResidencyAttachedToQueue_ = false;
		if ( frameRenderer_ != nullptr ) {
			frameRenderer_->shutdown();
			frameRenderer_.reset();
		}
		if ( frameSyncRing_ != nullptr ) {
			frameSyncRing_->shutdown();
			frameSyncRing_.reset();
		}
		if ( hiZPyramid_ != nullptr ) {
			hiZPyramid_->resetViews();
			hiZPyramid_.reset();
		}
		if ( renderGraph_ != nullptr ) {
			renderGraph_->setDevice( nil );
		}

		// Cleanly release GPU resources and reset gpuInitialized = false across all 14 subsystem slots
		// so re-attaching a new MTLDevice* never reuses stale-device pipelines, buffers, or residency sets!
		if ( visibilityBuffer_ != nullptr ) {
			std::destroy_at( &visibilityBuffer_->gpuPipeline );
			std::construct_at( &visibilityBuffer_->gpuPipeline );
			visibilityBuffer_->gpuInitialized = false;
		}
		if ( asyncRenderGraph_ != nullptr ) {
			std::destroy_at( &asyncRenderGraph_->gpuEngine );
			std::construct_at( &asyncRenderGraph_->gpuEngine );
			asyncRenderGraph_->gpuInitialized = false;
		}
		if ( metalFxAndTlas_ != nullptr ) {
			const auto savedCfg = metalFxAndTlas_->config;
			const uint32_t inW = metalFxAndTlas_->pipeline.inputWidth();
			const uint32_t inH = metalFxAndTlas_->pipeline.inputHeight();
			const uint32_t outW = metalFxAndTlas_->pipeline.outputWidth();
			const uint32_t outH = metalFxAndTlas_->pipeline.outputHeight();
			std::destroy_at( &metalFxAndTlas_->pipeline );
			std::construct_at( &metalFxAndTlas_->pipeline );
			std::destroy_at( &metalFxAndTlas_->tlas );
			std::construct_at( &metalFxAndTlas_->tlas );
			try {
				(void)metalFxAndTlas_->pipeline.initialize( savedCfg, inW, inH, outW, outH, nullptr );
				(void)metalFxAndTlas_->tlas.initialize( savedCfg );
			} catch ( ... ) {
			}
			metalFxAndTlas_->gpuPipelineInitialized = false;
			metalFxAndTlas_->gpuTlasInitialized = false;
		}
		if ( denoiser_ != nullptr ) {
			std::destroy_at( &denoiser_->gpuEngine );
			std::construct_at( &denoiser_->gpuEngine );
			denoiser_->gpuInitialized = false;
		}
		if ( dynamic4DGS_ != nullptr ) {
			dynamic4DGS_->gpuEngine.shutdown();
			dynamic4DGS_->mpsRunner.shutdown();
			dynamic4DGS_->gpuInitialized = false;
			dynamic4DGS_->mpsInitialized = false;
		}
		if ( checkerboardTaa_ != nullptr ) {
			std::destroy_at( &checkerboardTaa_->gpuRenderer );
			std::construct_at( &checkerboardTaa_->gpuRenderer );
			checkerboardTaa_->gpuInitialized = false;
		}
		if ( neuralRadianceCache_ != nullptr ) {
			std::destroy_at( &neuralRadianceCache_->gpuEngine );
			std::construct_at( &neuralRadianceCache_->gpuEngine );
			neuralRadianceCache_->gpuInitialized = false;
		}
		if ( neuralTextureCompression_ != nullptr ) {
			std::destroy_at( &neuralTextureCompression_->gpuDecoder );
			std::construct_at( &neuralTextureCompression_->gpuDecoder );
			neuralTextureCompression_->shaderLibrary = nil;
			neuralTextureCompression_->gpuDecoderInitialized = false;
		}
		if ( stylizedAndXrModes_ != nullptr ) {
			stylizedAndXrModes_->gpuEngine.shutdown();
			stylizedAndXrModes_->gpuInitialized = false;
		}
		if ( glintPolarizedVrs_ != nullptr ) {
			std::destroy_at( &glintPolarizedVrs_->gpuEngine );
			std::construct_at( &glintPolarizedVrs_->gpuEngine );
			glintPolarizedVrs_->gpuInitialized = false;
		}
		if ( coupledOitVfx_ != nullptr ) {
			std::destroy_at( &coupledOitVfx_->gpuPipeline );
			std::construct_at( &coupledOitVfx_->gpuPipeline );
			coupledOitVfx_->gpuInitialized = false;
		}
		if ( volumetricBeams_ != nullptr ) {
			volumetricBeams_->gpuEngine.shutdown();
			volumetricBeams_->gpuInitialized = false;
		}
		if ( waveOpticsLenses_ != nullptr ) {
			waveOpticsLenses_->gpuEngine.shutdown();
			waveOpticsLenses_->gpuInitialized = false;
		}
#if defined( __APPLE__ )
		if ( masterGafferAndDi_ != nullptr ) {
			std::destroy_at( &masterGafferAndDi_->gpuEngine );
			std::construct_at( &masterGafferAndDi_->gpuEngine );
			masterGafferAndDi_->gpuInitialized = false;
		}
#endif
		graphicsQueue_ = nil;
		ownedGraphicsQueue_ = nil;
		device_ = nil;
	}

	[[nodiscard]] bool hasMetalDevice() const noexcept { return device_ != nil; }
	[[nodiscard]] id<MTLDevice> metalDevice() const noexcept { return device_; }
	[[nodiscard]] id<MTLCommandQueue> graphicsQueue() const noexcept { return graphicsQueue_; }
#endif // __OBJC__

	// ========================================================================
	// 1. Visibility Buffer & Bindless Residency (Frontier Core #1)
	// ========================================================================
	[[nodiscard]] StudioResult<VisibilityBufferSubsystem*>
	enableVisibilityBuffer( const engine::render::frontier::BindlessResidencyAndVisBufferConfig* cfgOverride = nullptr ) {
		if ( !initialized_ ) {
			return notInitErr<VisibilityBufferSubsystem*>( "FrontierRenderStudio.VisibilityBuffer" );
		}
		const bool createdNow = ( visibilityBuffer_ == nullptr );
		if ( createdNow ) {
			auto sub = std::make_unique<VisibilityBufferSubsystem>();
			if ( cfgOverride != nullptr ) {
				sub->config = *cfgOverride;
			} else {
				auto cfgRes =
					engine::core::loadConfig<engine::render::frontier::BindlessResidencyAndVisBufferConfig>(
						*registry_ );
				if ( !cfgRes ) {
					return studioConfigErr<VisibilityBufferSubsystem*>( "FrontierRenderStudio.VisibilityBuffer",
																		std::move( cfgRes ).error() );
				}
				sub->config = cfgRes.value();
			}
			sub->residency.initialize( sub->config );
			visibilityBuffer_ = std::move( sub );
		} else if ( cfgOverride != nullptr ) {
			visibilityBuffer_->config = *cfgOverride;
#ifdef __OBJC__
			visibilityBuffer_->gpuInitialized = false;
#endif
		}
#ifdef __OBJC__
		if ( device_ != nil && !visibilityBuffer_->gpuInitialized ) {
			const std::filesystem::path root = detail::resolveOrraMetalRoot();
			const std::string hdrPath =
				( root / "Engine/Render/Frontier/BindlessResidencyAndVisBuffer.h" ).string();
			const std::string metalPath =
				( root / "Engine/Render/Frontier/BindlessResidencyAndVisBuffer.metal" ).string();
			try {
				visibilityBuffer_->gpuPipeline.initialize( device_, visibilityBuffer_->config, hdrPath.c_str(),
														   metalPath.c_str() );
				if ( graphicsQueue_ != nil ) {
					visibilityBuffer_->gpuPipeline.attachResidencyToQueue( graphicsQueue_ );
					visResidencyAttachedToQueue_ = true;
				}
				visibilityBuffer_->gpuInitialized = true;
			} catch ( const std::exception& ex ) {
				if ( createdNow ) {
					visibilityBuffer_.reset();
				}
				return renderErr<VisibilityBufferSubsystem*>( "FrontierRenderStudio.VisibilityBuffer",
															  ex.what() );
			}
		}
#endif
		return studioOk<VisibilityBufferSubsystem*>( visibilityBuffer_.get() );
	}

	[[nodiscard]] bool hasVisibilityBuffer() const noexcept { return visibilityBuffer_ != nullptr; }
	[[nodiscard]] VisibilityBufferSubsystem* visibilityBuffer() noexcept { return visibilityBuffer_.get(); }
	[[nodiscard]] const VisibilityBufferSubsystem* visibilityBuffer() const noexcept {
		return visibilityBuffer_.get();
	}

	// ========================================================================
	// 2. Async Render Graph, TBDR Subpass Fusion & Profiling (Frontier Core #2)
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<AsyncRenderGraphSubsystem*>
	enableAsyncRenderGraph( id<MTLLibrary> libraryOverride = nil ) {
#else
	[[nodiscard]] StudioResult<AsyncRenderGraphSubsystem*> enableAsyncRenderGraph() {
#endif
		if ( !initialized_ ) {
			return notInitErr<AsyncRenderGraphSubsystem*>( "FrontierRenderStudio.AsyncRenderGraph" );
		}
		const bool createdNow = ( asyncRenderGraph_ == nullptr );
		if ( createdNow ) {
			auto cfgRes =
				engine::core::loadConfig<engine::render::graph::AsyncRenderGraphTbdrAndProfilingConfig>(
					*registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<AsyncRenderGraphSubsystem*>( "FrontierRenderStudio.AsyncRenderGraph",
																	std::move( cfgRes ).error() );
			}
			auto sub = std::make_unique<AsyncRenderGraphSubsystem>();
			sub->config = cfgRes.value();
			sub->scheduler.setConfig( sub->config );
			sub->tbdrPlanner.setConfig( sub->config );
			sub->drsGovernor.configure( sub->config );
			sub->rooflineGate.setConfig( sub->config );
			sub->perceptualDiff.setConfig( sub->config );
			asyncRenderGraph_ = std::move( sub );
		}
#ifdef __OBJC__
		if ( device_ != nil && !asyncRenderGraph_->gpuInitialized ) {
			std::string err{};
			id<MTLLibrary> lib =
				libraryOverride != nil
					? libraryOverride
					: detail::compileOrraMetalLibrary(
						  device_, "Engine/Render/Graph/AsyncRenderGraphTbdrAndProfiling.metal",
						  studioCfg_.compileMetalShadersStrict, err );
			if ( lib == nil ) {
				if ( createdNow ) {
					asyncRenderGraph_.reset();
				}
				return renderErr<AsyncRenderGraphSubsystem*>( "FrontierRenderStudio.AsyncRenderGraph", err );
			}
			if ( !asyncRenderGraph_->gpuEngine.initialize( device_, lib, asyncRenderGraph_->config, &err ) ) {
				if ( createdNow ) {
					asyncRenderGraph_.reset();
				}
				return renderErr<AsyncRenderGraphSubsystem*>(
					"FrontierRenderStudio.AsyncRenderGraph",
					err.empty() ? "AsyncProfilingAndPerceptualGpuEngine::initialize failed" : err );
			}
			asyncRenderGraph_->gpuInitialized = true;
		}
#endif
		return studioOk<AsyncRenderGraphSubsystem*>( asyncRenderGraph_.get() );
	}

	[[nodiscard]] bool hasAsyncRenderGraph() const noexcept { return asyncRenderGraph_ != nullptr; }
	[[nodiscard]] AsyncRenderGraphSubsystem* asyncRenderGraph() noexcept { return asyncRenderGraph_.get(); }
	[[nodiscard]] const AsyncRenderGraphSubsystem* asyncRenderGraph() const noexcept {
		return asyncRenderGraph_.get();
	}

	// ========================================================================
	// 3. MetalFX Upscaling, Optical Flow 120 Hz & Unified TLAS (Frontier Core #3)
	//    Decoupled opt-in: MetalFX upscaling and Hardware-RT Unified TLAS allocate
	//    independently so upscaler-only clients incur ZERO raytracing/TLAS cost
	//    and raytracing-only clients incur ZERO MetalFX/upscaler cost!
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<MetalFxAndTlasSubsystem*>
	enableMetalFxUpscaling( uint32_t inputWidth = 0u, uint32_t inputHeight = 0u, uint32_t outputWidth = 0u,
							uint32_t outputHeight = 0u, id<MTLLibrary> libraryOverride = nil ) {
#else
	[[nodiscard]] StudioResult<MetalFxAndTlasSubsystem*>
	enableMetalFxUpscaling( uint32_t inputWidth = 0u, uint32_t inputHeight = 0u, uint32_t outputWidth = 0u,
							uint32_t outputHeight = 0u ) {
#endif
		if ( !initialized_ ) {
			return notInitErr<MetalFxAndTlasSubsystem*>( "FrontierRenderStudio.MetalFxUpscaling" );
		}
		const bool createdNow = ( metalFxAndTlas_ == nullptr );
		const uint32_t inW = ( inputWidth > 0u )
								 ? inputWidth
								 : ( ( !createdNow && metalFxAndTlas_->pipeline.inputWidth() > 0u )
										 ? metalFxAndTlas_->pipeline.inputWidth()
										 : studioCfg_.defaultRenderWidth );
		const uint32_t inH = ( inputHeight > 0u )
								 ? inputHeight
								 : ( ( !createdNow && metalFxAndTlas_->pipeline.inputHeight() > 0u )
										 ? metalFxAndTlas_->pipeline.inputHeight()
										 : studioCfg_.defaultRenderHeight );
		const uint32_t outW = ( outputWidth > 0u )
								  ? outputWidth
								  : ( ( !createdNow && metalFxAndTlas_->pipeline.outputWidth() > 0u )
										  ? metalFxAndTlas_->pipeline.outputWidth()
										  : studioCfg_.defaultOutputWidth );
		const uint32_t outH = ( outputHeight > 0u )
								  ? outputHeight
								  : ( ( !createdNow && metalFxAndTlas_->pipeline.outputHeight() > 0u )
										  ? metalFxAndTlas_->pipeline.outputHeight()
										  : studioCfg_.defaultOutputHeight );

		if ( createdNow ) {
			auto cfgRes =
				engine::core::loadConfig<engine::render::frontier::MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig>(
					*registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<MetalFxAndTlasSubsystem*>( "FrontierRenderStudio.MetalFxUpscaling",
																  std::move( cfgRes ).error() );
			}
			auto sub = std::make_unique<MetalFxAndTlasSubsystem>();
			sub->config = cfgRes.value();
#ifdef __OBJC__
			sub->enableUpscalerHook = true;
			sub->enableTlasHook = false;
#endif
			metalFxAndTlas_ = std::move( sub );
		}
		if ( metalFxAndTlas_->pipeline.inputWidth() != inW || metalFxAndTlas_->pipeline.inputHeight() != inH ||
			 metalFxAndTlas_->pipeline.outputWidth() != outW || metalFxAndTlas_->pipeline.outputHeight() != outH ) {
			std::string err{};
			if ( !metalFxAndTlas_->pipeline.initialize( metalFxAndTlas_->config, inW, inH, outW, outH, &err ) ) {
				if ( createdNow ) {
					metalFxAndTlas_.reset();
				}
				return renderErr<MetalFxAndTlasSubsystem*>(
					"FrontierRenderStudio.MetalFxUpscaling",
					err.empty() ? "MetalFxAndFrameGenPipeline::initialize failed" : err );
			}
		}
#ifdef __OBJC__
		metalFxAndTlas_->enableUpscalerHook = true;
		if ( device_ != nil && !metalFxAndTlas_->gpuPipelineInitialized ) {
			std::string err{};
			id<MTLLibrary> lib =
				libraryOverride != nil
					? libraryOverride
					: detail::compileOrraMetalLibrary(
						  device_, "Engine/Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas.metal",
						  studioCfg_.compileMetalShadersStrict, err );
			if ( lib == nil ) {
				if ( createdNow ) {
					metalFxAndTlas_.reset();
				}
				return renderErr<MetalFxAndTlasSubsystem*>( "FrontierRenderStudio.MetalFxUpscaling", err );
			}
			engine::render::frontier::MetalFxTextureFormats fmts{};
			fmts.colorFormat = MTLPixelFormatRGBA16Float;
			fmts.depthFormat = MTLPixelFormatR32Float;
			fmts.motionFormat = MTLPixelFormatRG16Float;
			fmts.outputFormat = MTLPixelFormatRGBA16Float;
			if ( !metalFxAndTlas_->pipeline.initializeGpu( device_, lib, inW, inH, outW, outH,
														   metalFxAndTlas_->config, fmts, &err ) ) {
				if ( createdNow ) {
					metalFxAndTlas_.reset();
				}
				return renderErr<MetalFxAndTlasSubsystem*>(
					"FrontierRenderStudio.MetalFxUpscaling",
					err.empty() ? "MetalFxAndFrameGenPipeline::initializeGpu failed" : err );
			}
			metalFxAndTlas_->gpuLibrary = lib;
			metalFxAndTlas_->gpuFormats = fmts;
			metalFxAndTlas_->gpuPipelineInitialized = true;
		}
#endif
		return studioOk<MetalFxAndTlasSubsystem*>( metalFxAndTlas_.get() );
	}

	void disableMetalFxUpscaling() noexcept {
		if ( metalFxAndTlas_ == nullptr ) {
			return;
		}
		std::destroy_at( &metalFxAndTlas_->pipeline );
		std::construct_at( &metalFxAndTlas_->pipeline );
#ifdef __OBJC__
		metalFxAndTlas_->gpuLibrary = nil;
		metalFxAndTlas_->gpuPipelineInitialized = false;
		metalFxAndTlas_->enableUpscalerHook = false;
		if ( !metalFxAndTlas_->enableTlasHook && !metalFxAndTlas_->gpuTlasInitialized ) {
			metalFxAndTlas_.reset();
		}
#endif
	}

	[[nodiscard]] StudioResult<MetalFxAndTlasSubsystem*> enableUnifiedTlas() {
		if ( !initialized_ ) {
			return notInitErr<MetalFxAndTlasSubsystem*>( "FrontierRenderStudio.UnifiedTlas" );
		}
#ifdef __OBJC__
		if ( device_ != nil && ![device_ supportsRaytracing] ) {
			return renderErr<MetalFxAndTlasSubsystem*>(
				"FrontierRenderStudio.UnifiedTlas",
				"Requested UnifiedTlas feature requires Metal raytracing support on this MTLDevice" );
		}
#endif
		const bool createdNow = ( metalFxAndTlas_ == nullptr );
		if ( createdNow ) {
			auto cfgRes =
				engine::core::loadConfig<engine::render::frontier::MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig>(
					*registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<MetalFxAndTlasSubsystem*>( "FrontierRenderStudio.UnifiedTlas",
																  std::move( cfgRes ).error() );
			}
			auto sub = std::make_unique<MetalFxAndTlasSubsystem>();
			sub->config = cfgRes.value();
#ifdef __OBJC__
			sub->enableUpscalerHook = false;
			sub->enableTlasHook = true;
#endif
			metalFxAndTlas_ = std::move( sub );
		}
		if ( !metalFxAndTlas_->tlas.initialize( metalFxAndTlas_->config ) ) {
			if ( createdNow ) {
				metalFxAndTlas_.reset();
			}
			return renderErr<MetalFxAndTlasSubsystem*>( "FrontierRenderStudio.UnifiedTlas",
														"UnifiedSceneTlasManager::initialize failed" );
		}
#ifdef __OBJC__
		metalFxAndTlas_->enableTlasHook = true;
		if ( device_ != nil && !metalFxAndTlas_->gpuTlasInitialized ) {
			std::string err{};
			if ( !metalFxAndTlas_->tlas.initializeGpu( device_, metalFxAndTlas_->config, &err ) ) {
				if ( createdNow ) {
					metalFxAndTlas_.reset();
				}
				return renderErr<MetalFxAndTlasSubsystem*>(
					"FrontierRenderStudio.UnifiedTlas",
					err.empty() ? "UnifiedSceneTlasManager::initializeGpu failed" : err );
			}
			metalFxAndTlas_->gpuTlasInitialized = true;
		}
#endif
		return studioOk<MetalFxAndTlasSubsystem*>( metalFxAndTlas_.get() );
	}

	void disableUnifiedTlas() noexcept {
		if ( metalFxAndTlas_ == nullptr ) {
			return;
		}
		std::destroy_at( &metalFxAndTlas_->tlas );
		std::construct_at( &metalFxAndTlas_->tlas );
#ifdef __OBJC__
		metalFxAndTlas_->gpuTlasInitialized = false;
		metalFxAndTlas_->enableTlasHook = false;
		if ( !metalFxAndTlas_->enableUpscalerHook && !metalFxAndTlas_->gpuPipelineInitialized ) {
			metalFxAndTlas_.reset();
		}
#endif
	}

#ifdef __OBJC__
	[[nodiscard]] StudioResult<MetalFxAndTlasSubsystem*>
	enableMetalFxAndTlas( uint32_t inputWidth = 0u, uint32_t inputHeight = 0u, uint32_t outputWidth = 0u,
						  uint32_t outputHeight = 0u, id<MTLLibrary> libraryOverride = nil ) {
		auto upRes = enableMetalFxUpscaling( inputWidth, inputHeight, outputWidth, outputHeight, libraryOverride );
		if ( !upRes ) {
			return upRes;
		}
		if ( device_ == nil || [device_ supportsRaytracing] ) {
			auto tlRes = enableUnifiedTlas();
			if ( !tlRes ) {
				return tlRes;
			}
		}
		return studioOk<MetalFxAndTlasSubsystem*>( metalFxAndTlas_.get() );
	}
#else
	[[nodiscard]] StudioResult<MetalFxAndTlasSubsystem*>
	enableMetalFxAndTlas( uint32_t inputWidth = 0u, uint32_t inputHeight = 0u, uint32_t outputWidth = 0u,
						  uint32_t outputHeight = 0u ) {
		auto upRes = enableMetalFxUpscaling( inputWidth, inputHeight, outputWidth, outputHeight );
		if ( !upRes ) {
			return upRes;
		}
		return enableUnifiedTlas();
	}
#endif

	[[nodiscard]] bool hasMetalFxAndTlas() const noexcept { return metalFxAndTlas_ != nullptr; }
	[[nodiscard]] MetalFxAndTlasSubsystem* metalFxAndTlas() noexcept { return metalFxAndTlas_.get(); }
	[[nodiscard]] const MetalFxAndTlasSubsystem* metalFxAndTlas() const noexcept {
		return metalFxAndTlas_.get();
	}

	// ========================================================================
	// 4. Spatiotemporal Denoiser & Neural Ray Reconstruction (Frontier Core #4)
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<DenoiserSubsystem*>
	enableDenoiser( uint32_t width = 0u, uint32_t height = 0u, id<MTLLibrary> libraryOverride = nil ) {
#else
	[[nodiscard]] StudioResult<DenoiserSubsystem*> enableDenoiser( uint32_t width = 0u, uint32_t height = 0u ) {
#endif
		if ( !initialized_ ) {
			return notInitErr<DenoiserSubsystem*>( "FrontierRenderStudio.Denoiser" );
		}
		const bool createdNow = ( denoiser_ == nullptr );
		if ( createdNow ) {
			auto cfgRes = engine::core::loadConfig<engine::render::denoising::SpatiotemporalDenoiserConfig>(
				*registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<DenoiserSubsystem*>( "FrontierRenderStudio.Denoiser",
															std::move( cfgRes ).error() );
			}
			auto sub = std::make_unique<DenoiserSubsystem>();
			sub->config = cfgRes.value();
			if ( !sub->cpuEngine.initialize( sub->config, width, height ) ) {
				return renderErr<DenoiserSubsystem*>( "FrontierRenderStudio.Denoiser",
													  "SpatiotemporalDenoiserEngine::initialize failed" );
			}
			denoiser_ = std::move( sub );
		}
#ifdef __OBJC__
		if ( device_ != nil && !denoiser_->gpuInitialized ) {
			const uint32_t gpuW = ( width > 0u ) ? width : denoiser_->cpuEngine.width();
			const uint32_t gpuH = ( height > 0u ) ? height : denoiser_->cpuEngine.height();
			std::string err{};
			id<MTLLibrary> lib =
				libraryOverride != nil
					? libraryOverride
					: detail::compileOrraMetalLibrary(
						  device_, "Engine/Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction.metal",
						  studioCfg_.compileMetalShadersStrict, err );
			if ( lib == nil ) {
				if ( createdNow ) {
					denoiser_.reset();
				}
				return renderErr<DenoiserSubsystem*>( "FrontierRenderStudio.Denoiser", err );
			}
			if ( !denoiser_->gpuEngine.initialize( device_, lib, denoiser_->config, gpuW, gpuH, &err ) ) {
				if ( createdNow ) {
					denoiser_.reset();
				}
				return renderErr<DenoiserSubsystem*>(
					"FrontierRenderStudio.Denoiser",
					err.empty() ? "SpatiotemporalDenoiserGpuEngine::initialize failed" : err );
			}
			denoiser_->gpuInitialized = true;
		}
#endif
		return studioOk<DenoiserSubsystem*>( denoiser_.get() );
	}

	[[nodiscard]] bool hasDenoiser() const noexcept { return denoiser_ != nullptr; }
	[[nodiscard]] DenoiserSubsystem* denoiser() noexcept { return denoiser_.get(); }
	[[nodiscard]] const DenoiserSubsystem* denoiser() const noexcept { return denoiser_.get(); }

	// ========================================================================
	// 5. Dynamic 4DGS & Apple MPSGraph Neural Runtime (Frontier Core #5)
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<Dynamic4DGSSubsystem*>
	enableDynamic4DGS( id<MTLLibrary> libraryOverride = nil ) {
#else
	[[nodiscard]] StudioResult<Dynamic4DGSSubsystem*> enableDynamic4DGS() {
#endif
		if ( !initialized_ ) {
			return notInitErr<Dynamic4DGSSubsystem*>( "FrontierRenderStudio.Dynamic4DGS" );
		}
		const bool createdNow = ( dynamic4DGS_ == nullptr );
		if ( createdNow ) {
			auto cfgRes = engine::core::loadConfig<engine::render::neural::Dynamic4DGSAndNeuralEngineConfig>(
				*registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<Dynamic4DGSSubsystem*>( "FrontierRenderStudio.Dynamic4DGS",
															   std::move( cfgRes ).error() );
			}
			auto sub = std::make_unique<Dynamic4DGSSubsystem>();
			sub->config = cfgRes.value();
			if ( !sub->cpuEngine.initialize( sub->config ) ) {
				return renderErr<Dynamic4DGSSubsystem*>( "FrontierRenderStudio.Dynamic4DGS",
														 "Dynamic4DGSAndNeuralEngine::initialize failed" );
			}
			dynamic4DGS_ = std::move( sub );
		}
#ifdef __OBJC__
		if ( device_ != nil && !dynamic4DGS_->gpuInitialized ) {
			std::string err{};
			id<MTLLibrary> lib =
				libraryOverride != nil
					? libraryOverride
					: detail::compileOrraMetalLibrary(
						  device_, "Engine/Render/Neural/Dynamic4DGSAndNeuralEngineRuntime.metal",
						  studioCfg_.compileMetalShadersStrict, err );
			if ( lib == nil ) {
				if ( createdNow ) {
					dynamic4DGS_.reset();
				}
				return renderErr<Dynamic4DGSSubsystem*>( "FrontierRenderStudio.Dynamic4DGS", err );
			}
			if ( !dynamic4DGS_->gpuEngine.initialize( device_, lib, dynamic4DGS_->config, &err ) ) {
				if ( createdNow ) {
					dynamic4DGS_.reset();
				}
				return renderErr<Dynamic4DGSSubsystem*>(
					"FrontierRenderStudio.Dynamic4DGS",
					err.empty() ? "Dynamic4DGSGpuEngine::initialize failed" : err );
			}
			dynamic4DGS_->gpuInitialized = true;
		}
#endif
		return studioOk<Dynamic4DGSSubsystem*>( dynamic4DGS_.get() );
	}

#ifdef __OBJC__
	// Explicit opt-in for Apple MPSGraph neural inference (templated so plain clients that do not
	// call this never incur a link dependency on MetalPerformanceShadersGraph!).
	template <class = void>
	[[nodiscard]] StudioResult<Dynamic4DGSSubsystem*> enableDynamic4DGSMpsGraph() {
		if ( !initialized_ ) {
			return notInitErr<Dynamic4DGSSubsystem*>( "FrontierRenderStudio.Dynamic4DGS.MpsGraph" );
		}
		if ( dynamic4DGS_ == nullptr ) {
			if ( auto r = enableDynamic4DGS(); !r ) {
				return r;
			}
		}
		if ( device_ == nil ) {
			return renderErr<Dynamic4DGSSubsystem*>( "FrontierRenderStudio.Dynamic4DGS.MpsGraph",
													 "MPSGraph requires an attached MTLDevice" );
		}
		if ( !dynamic4DGS_->mpsInitialized ) {
			std::string mpsErr{};
			if ( !dynamic4DGS_->mpsRunner.initialize( device_, dynamic4DGS_->config, &mpsErr ) ) {
				return renderErr<Dynamic4DGSSubsystem*>(
					"FrontierRenderStudio.Dynamic4DGS.MpsGraph",
					mpsErr.empty() ? "MpsGraphNeuralRunner::initialize failed" : mpsErr );
			}
			dynamic4DGS_->mpsInitialized = true;
		}
		return studioOk<Dynamic4DGSSubsystem*>( dynamic4DGS_.get() );
	}
#endif

	[[nodiscard]] bool hasDynamic4DGS() const noexcept { return dynamic4DGS_ != nullptr; }
	[[nodiscard]] Dynamic4DGSSubsystem* dynamic4DGS() noexcept { return dynamic4DGS_.get(); }
	[[nodiscard]] const Dynamic4DGSSubsystem* dynamic4DGS() const noexcept { return dynamic4DGS_.get(); }

	// ========================================================================
	// 6. Core Declarative RenderGraph
	// ========================================================================
	[[nodiscard]] StudioResult<engine::render::graph::RenderGraph*> enableRenderGraph() {
		if ( !initialized_ ) {
			return notInitErr<engine::render::graph::RenderGraph*>( "FrontierRenderStudio.RenderGraph" );
		}
		if ( renderGraph_ == nullptr ) {
			auto cfgRes = engine::core::loadConfig<engine::render::graph::RenderGraphConfig>( *registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<engine::render::graph::RenderGraph*>( "FrontierRenderStudio.RenderGraph",
																			 std::move( cfgRes ).error() );
			}
			renderGraph_ = std::make_unique<engine::render::graph::RenderGraph>( cfgRes.value() );
		}
#ifdef __OBJC__
		if ( device_ != nil ) {
			renderGraph_->setDevice( device_ );
		}
#endif
		return studioOk<engine::render::graph::RenderGraph*>( renderGraph_.get() );
	}

	[[nodiscard]] bool hasRenderGraph() const noexcept { return renderGraph_ != nullptr; }
	[[nodiscard]] engine::render::graph::RenderGraph* renderGraph() noexcept { return renderGraph_.get(); }
	[[nodiscard]] const engine::render::graph::RenderGraph* renderGraph() const noexcept {
		return renderGraph_.get();
	}

	// ========================================================================
	// 7. FrameSyncRing (`#ifdef __OBJC__`)
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<engine::render::FrameSyncRing*>
	enableFrameSyncRing( const engine::render::FrameSyncRingConfig* overrideCfg = nullptr,
						 id<MTLCommandQueue> externalGraphicsQueue = nil ) {
		if ( !initialized_ ) {
			return notInitErr<engine::render::FrameSyncRing*>( "FrontierRenderStudio.FrameSyncRing" );
		}
		if ( frameSyncRing_ != nullptr ) {
			return studioOk<engine::render::FrameSyncRing*>( frameSyncRing_.get() );
		}
		if ( device_ == nil ) {
			return renderErr<engine::render::FrameSyncRing*>(
				"FrontierRenderStudio.FrameSyncRing",
				"FrameSyncRing requires an attached Metal device (call attachMetalDevice first)" );
		}
		engine::render::FrameSyncRingConfig cfg{};
		if ( overrideCfg != nullptr ) {
			cfg = *overrideCfg;
		} else {
			auto cfgRes = engine::core::loadConfig<engine::render::FrameSyncRingConfig>( *registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<engine::render::FrameSyncRing*>( "FrontierRenderStudio.FrameSyncRing",
																		std::move( cfgRes ).error() );
			}
			cfg = cfgRes.value();
		}
		auto ring = std::make_unique<engine::render::FrameSyncRing>();
		id<MTLCommandQueue> q = externalGraphicsQueue != nil ? externalGraphicsQueue : graphicsQueue_;
		auto initRes = ring->init( device_, cfg, q );
		if ( !initRes ) {
			return renderErr<engine::render::FrameSyncRing*>(
				"FrontierRenderStudio.FrameSyncRing",
				std::string( "FrameSyncRing::init failed: " ) +
					std::string( engine::render::frameSyncErrorName( initRes.error() ) ) );
		}
		frameSyncRing_ = std::move( ring );
		return studioOk<engine::render::FrameSyncRing*>( frameSyncRing_.get() );
	}

	[[nodiscard]] bool hasFrameSyncRing() const noexcept { return frameSyncRing_ != nullptr; }
	[[nodiscard]] engine::render::FrameSyncRing* frameSyncRing() noexcept { return frameSyncRing_.get(); }
	[[nodiscard]] const engine::render::FrameSyncRing* frameSyncRing() const noexcept {
		return frameSyncRing_.get();
	}
#endif

	// ========================================================================
	// 8. FramePacer (Pure C++20)
	// ========================================================================
	[[nodiscard]] StudioResult<engine::render::FramePacer*>
	enableFramePacer( const engine::render::FramePacerConfig* overrideCfg = nullptr ) {
		if ( !initialized_ ) {
			return notInitErr<engine::render::FramePacer*>( "FrontierRenderStudio.FramePacer" );
		}
		if ( framePacer_ != nullptr ) {
			return studioOk<engine::render::FramePacer*>( framePacer_.get() );
		}
		engine::render::FramePacerConfig cfg{};
		if ( overrideCfg != nullptr ) {
			cfg = *overrideCfg;
		} else {
			auto cfgRes = engine::core::loadConfig<engine::render::FramePacerConfig>( *registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<engine::render::FramePacer*>( "FrontierRenderStudio.FramePacer",
																	 std::move( cfgRes ).error() );
			}
			cfg = cfgRes.value();
		}
		auto pacer = std::make_unique<engine::render::FramePacer>();
		if ( !pacer->configure( cfg ) ) {
			return renderErr<engine::render::FramePacer*>( "FrontierRenderStudio.FramePacer",
														   "FramePacer::configure failed (invalid config)" );
		}
		framePacer_ = std::move( pacer );
		return studioOk<engine::render::FramePacer*>( framePacer_.get() );
	}

	[[nodiscard]] bool hasFramePacer() const noexcept { return framePacer_ != nullptr; }
	[[nodiscard]] engine::render::FramePacer* framePacer() noexcept { return framePacer_.get(); }
	[[nodiscard]] const engine::render::FramePacer* framePacer() const noexcept { return framePacer_.get(); }

	// ========================================================================
	// 9. Master 16-Stage EngineFrameRenderer (`#ifdef __OBJC__`)
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<engine::render::EngineFrameRenderer*>
	enableFrameRenderer( const engine::render::EngineFrameRendererConfig* renderCfgOverride = nullptr,
						 const engine::render::FrameSyncRingConfig* syncCfgOverride = nullptr,
						 const engine::render::FramePacerConfig* pacerCfgOverride = nullptr,
						 id<MTLCommandQueue> externalGraphicsQueue = nil,
						 engine::streaming::ShaderPipelineStreamer* externalShaderStreamer = nullptr ) {
		if ( !initialized_ ) {
			return notInitErr<engine::render::EngineFrameRenderer*>( "FrontierRenderStudio.FrameRenderer" );
		}
		if ( activeFrameRenderer() != nullptr ) {
			return studioOk<engine::render::EngineFrameRenderer*>( activeFrameRenderer() );
		}
		if ( device_ == nil ) {
			return renderErr<engine::render::EngineFrameRenderer*>(
				"FrontierRenderStudio.FrameRenderer",
				"EngineFrameRenderer requires an attached Metal device (call attachMetalDevice first)" );
		}

		engine::render::EngineFrameRendererConfig renderCfg{};
		if ( renderCfgOverride != nullptr ) {
			renderCfg = *renderCfgOverride;
		} else {
			auto r = engine::core::loadConfig<engine::render::EngineFrameRendererConfig>( *registry_ );
			if ( !r ) {
				return studioConfigErr<engine::render::EngineFrameRenderer*>(
					"FrontierRenderStudio.FrameRenderer", std::move( r ).error() );
			}
			renderCfg = r.value();
		}

		engine::render::FrameSyncRingConfig syncCfg{};
		if ( syncCfgOverride != nullptr ) {
			syncCfg = *syncCfgOverride;
		} else {
			auto r = engine::core::loadConfig<engine::render::FrameSyncRingConfig>( *registry_ );
			if ( !r ) {
				return studioConfigErr<engine::render::EngineFrameRenderer*>(
					"FrontierRenderStudio.FrameRenderer.Sync", std::move( r ).error() );
			}
			syncCfg = r.value();
		}

		engine::render::FramePacerConfig pacerCfg{};
		if ( pacerCfgOverride != nullptr ) {
			pacerCfg = *pacerCfgOverride;
		} else {
			auto r = engine::core::loadConfig<engine::render::FramePacerConfig>( *registry_ );
			if ( !r ) {
				return studioConfigErr<engine::render::EngineFrameRenderer*>(
					"FrontierRenderStudio.FrameRenderer.Pacer", std::move( r ).error() );
			}
			pacerCfg = r.value();
		}

		auto renderer = std::make_unique<engine::render::EngineFrameRenderer>();
		id<MTLCommandQueue> q = externalGraphicsQueue != nil ? externalGraphicsQueue : graphicsQueue_;
		auto initRes = renderer->init( device_, renderCfg, syncCfg, pacerCfg, q, externalShaderStreamer );
		if ( !initRes ) {
			return renderErr<engine::render::EngineFrameRenderer*>(
				"FrontierRenderStudio.FrameRenderer",
				std::string( "EngineFrameRenderer::init failed: " ) +
					std::string( engine::render::engineFrameRendererErrorName( initRes.error() ) ) );
		}
		frameRenderer_ = std::move( renderer );
		return studioOk<engine::render::EngineFrameRenderer*>( frameRenderer_.get() );
	}

	// Attaches a caller-owned / shared EngineFrameRenderer (so OrraEngine, FrontierRenderStudio,
	// and ApplicationShell all wire and submit through ONE authoritative frame renderer!).
	[[nodiscard]] StudioResult<engine::render::EngineFrameRenderer*>
	attachSharedFrameRenderer( engine::render::EngineFrameRenderer* sharedRenderer ) {
		if ( !initialized_ ) {
			return notInitErr<engine::render::EngineFrameRenderer*>(
				"FrontierRenderStudio.attachSharedFrameRenderer" );
		}
		if ( sharedRenderer == nullptr || !sharedRenderer->isInitialized() ) {
			return renderErr<engine::render::EngineFrameRenderer*>(
				"FrontierRenderStudio.attachSharedFrameRenderer",
				"Shared EngineFrameRenderer must be non-null and initialized" );
		}
		unwireFromFrameRenderer();
		if ( frameRenderer_ != nullptr ) {
			frameRenderer_->shutdown();
			frameRenderer_.reset();
		}
		externalFrameRenderer_ = sharedRenderer;
		return studioOk<engine::render::EngineFrameRenderer*>( externalFrameRenderer_ );
	}

	void detachSharedFrameRenderer() noexcept {
		unwireFromFrameRenderer();
		externalFrameRenderer_ = nullptr;
	}

	// Attaches a live GpuScene producer so Frontier stages and frame inputs read directly
	// from the canonical frozen scene tables, indirect buffers, remap table, and unified TLAS.
	void attachGpuScene( engine::render::scene::GpuScene* scene ) noexcept { attachedGpuScene_ = scene; }
	void detachGpuScene() noexcept { attachedGpuScene_ = nullptr; }
	[[nodiscard]] engine::render::scene::GpuScene* gpuScene() noexcept { return attachedGpuScene_; }
	[[nodiscard]] const engine::render::scene::GpuScene* gpuScene() const noexcept { return attachedGpuScene_; }

	// Zero-copy bridge from an attached GpuScene::frameHandoff() directly into EngineFrameInput.
	// Uses high-water slot bounds for sparse/reusable tables (lights & instances) and forwards ALL
	// GPU-produced indirect count/range/remap buffers so consumers never read capacity as count!
	[[nodiscard]] bool populateFrameInputFromGpuScene( engine::render::EngineFrameInput& input ) const noexcept {
		if ( attachedGpuScene_ == nullptr ) {
			return false;
		}
		const engine::render::scene::GpuSceneFrameHandoff h = attachedGpuScene_->frameHandoff();
		if ( h.instanceBuffer == nil && h.lightBuffer == nil && h.unifiedTlas == nil ) {
			return false;
		}
		input.hasAttachedGpuScene = true;
		input.sceneFrameIndex = ( h.frameRevision != 0ull ) ? h.frameRevision : h.frameIndex;
		if ( h.instanceBuffer != nil ) {
			input.gpuInstanceBuffer = h.instanceBuffer;
			input.gpuInstanceCount = h.instanceHighWater;
		}
		if ( h.materialSlotBuffer != nil ) {
			input.gpuMaterialBuffer = h.materialSlotBuffer;
			input.gpuMaterialCount = static_cast<uint32_t>(
				static_cast<size_t>( h.materialSlotBuffer.length ) /
				sizeof( engine::render::scene::GpuMaterialSlotRecord ) );
		}
		if ( h.lightBuffer != nil ) {
			input.gpuLightBuffer = h.lightBuffer;
			// High-water bound (NOT activeLightCount!) so removing slot 0 never drops live lights at slots 1..N-1!
			input.gpuLightCount =
				( h.lightSlotHighWater > 0u ) ? h.lightSlotHighWater
											  : static_cast<uint32_t>( attachedGpuScene_->lights().size() );
		}
		input.gpuVisibleRefsBuffer = h.simpleVisibleRefsBuffer;
		input.gpuComplexVisibleRefsBuffer = h.complexVisibleRefsBuffer;
		input.gpuSimpleIndirectDrawsBuffer = h.simpleIndirectDrawsBuffer;
		input.gpuComplexIndirectDrawsBuffer = h.complexIndirectDrawsBuffer;
		input.gpuSimpleSummaryArgsBuffer = h.simpleSummaryArgsBuffer;
		input.gpuComplexSummaryArgsBuffer = h.complexSummaryArgsBuffer;
		input.gpuSimplePhaseRangeBuffer = h.simplePhaseRangeBuffer;
		input.gpuComplexPhaseRangeBuffer = h.complexPhaseRangeBuffer;
		input.gpuInstanceClusterRemapBuffer = h.instanceClusterRemapBuffer;
		input.gpuRemapDispatchArgsBuffer = h.remapDispatchArgsBuffer;
		input.gpuSceneCountersBuffer = h.countersBuffer;
		if ( h.unifiedTlas != nil && input.sceneTlas == nil ) {
			input.sceneTlas = h.unifiedTlas;
			input.sceneBlasList = h.blasArray;
		}
		if ( h.cameraCut ) {
			input.camera.cameraCut = true;
		}
		return true;
	}

	[[nodiscard]] bool hasFrameRenderer() const noexcept { return activeFrameRenderer() != nullptr; }
	[[nodiscard]] bool usesSharedFrameRenderer() const noexcept { return externalFrameRenderer_ != nullptr; }
	[[nodiscard]] engine::render::EngineFrameRenderer* frameRenderer() noexcept { return activeFrameRenderer(); }
	[[nodiscard]] const engine::render::EngineFrameRenderer* frameRenderer() const noexcept {
		return activeFrameRenderer();
	}
#endif

	// ========================================================================
	// 10. Checkerboard TAA & Predictive DRS Controller
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<CheckerboardTaaSubsystem*>
	enableCheckerboardTaa( uint32_t displayW = 0u, uint32_t displayH = 0u,
						   id<MTLLibrary> cbLibraryOverride = nil, id<MTLLibrary> hizLibraryOverride = nil ) {
#else
	[[nodiscard]] StudioResult<CheckerboardTaaSubsystem*>
	enableCheckerboardTaa( uint32_t displayW = 0u, uint32_t displayH = 0u ) {
#endif
		if ( !initialized_ ) {
			return notInitErr<CheckerboardTaaSubsystem*>( "FrontierRenderStudio.CheckerboardTaa" );
		}
		const bool createdNow = ( checkerboardTaa_ == nullptr );
		const uint32_t w = ( displayW > 0u )
							   ? displayW
							   : ( !createdNow ? checkerboardTaa_->drsController.displayWidth()
											   : studioCfg_.defaultOutputWidth );
		const uint32_t h = ( displayH > 0u )
							   ? displayH
							   : ( !createdNow ? checkerboardTaa_->drsController.displayHeight()
											   : studioCfg_.defaultOutputHeight );
		if ( createdNow ) {
			auto cfgRes = engine::core::loadConfig<engine::render::taa::CheckerboardTaaConfig>( *registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<CheckerboardTaaSubsystem*>( "FrontierRenderStudio.CheckerboardTaa",
																   std::move( cfgRes ).error() );
			}
			auto sub = std::make_unique<CheckerboardTaaSubsystem>();
			sub->config = cfgRes.value();
			sub->drsController = engine::render::taa::DrsController( w, h, sub->config.drs,
																	 sub->config.adaptiveDownstepLimit );
			checkerboardTaa_ = std::move( sub );
		}
#ifdef __OBJC__
		if ( device_ != nil && !checkerboardTaa_->gpuInitialized ) {
			std::string err{};
			id<MTLLibrary> cbLib =
				cbLibraryOverride != nil
					? cbLibraryOverride
					: detail::compileOrraMetalLibrary( device_, "Engine/Render/TAA/CheckerboardTAA.metal",
													   studioCfg_.compileMetalShadersStrict, err );
			if ( cbLib == nil ) {
				if ( createdNow ) {
					checkerboardTaa_.reset();
				}
				return renderErr<CheckerboardTaaSubsystem*>( "FrontierRenderStudio.CheckerboardTaa", err );
			}
			id<MTLLibrary> hizLib =
				hizLibraryOverride != nil
					? hizLibraryOverride
					: detail::compileOrraMetalLibraryPair(
						  device_, "Engine/Render/Reflections/HiZBuild.metal",
						  "Engine/Render/Reflections/HiZReflections.metal",
						  studioCfg_.compileMetalShadersStrict, err );
			if ( hizLib == nil ) {
				if ( createdNow ) {
					checkerboardTaa_.reset();
				}
				return renderErr<CheckerboardTaaSubsystem*>( "FrontierRenderStudio.CheckerboardTaa.HiZ", err );
			}
			if ( !checkerboardTaa_->gpuRenderer.initialize( device_, cbLib, hizLib, w, h,
															checkerboardTaa_->config, &err ) ) {
				if ( createdNow ) {
					checkerboardTaa_.reset();
				}
				return renderErr<CheckerboardTaaSubsystem*>(
					"FrontierRenderStudio.CheckerboardTaa",
					err.empty() ? "CheckerboardRenderer::initialize failed" : err );
			}
			checkerboardTaa_->gpuInitialized = true;
		}
#endif
		return studioOk<CheckerboardTaaSubsystem*>( checkerboardTaa_.get() );
	}

	[[nodiscard]] bool hasCheckerboardTaa() const noexcept { return checkerboardTaa_ != nullptr; }
	[[nodiscard]] CheckerboardTaaSubsystem* checkerboardTaa() noexcept { return checkerboardTaa_.get(); }
	[[nodiscard]] const CheckerboardTaaSubsystem* checkerboardTaa() const noexcept {
		return checkerboardTaa_.get();
	}

	// ========================================================================
	// 11. Hi-Z Nearest-Surface Depth Pyramid (`#ifdef __OBJC__`)
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<engine::render::reflections::HiZPyramid*>
	enableHiZPyramid( id<MTLLibrary> libraryOverride = nil ) {
		if ( !initialized_ ) {
			return notInitErr<engine::render::reflections::HiZPyramid*>( "FrontierRenderStudio.HiZPyramid" );
		}
		if ( hiZPyramid_ != nullptr ) {
			return studioOk<engine::render::reflections::HiZPyramid*>( hiZPyramid_.get() );
		}
		if ( device_ == nil ) {
			return renderErr<engine::render::reflections::HiZPyramid*>(
				"FrontierRenderStudio.HiZPyramid",
				"HiZPyramid requires an attached Metal device (call attachMetalDevice first)" );
		}
		std::string err{};
		id<MTLLibrary> lib =
			libraryOverride != nil
				? libraryOverride
				: detail::compileOrraMetalLibrary( device_, "Engine/Render/Reflections/HiZBuild.metal",
												   studioCfg_.compileMetalShadersStrict, err );
		if ( lib == nil ) {
			return renderErr<engine::render::reflections::HiZPyramid*>( "FrontierRenderStudio.HiZPyramid", err );
		}

		auto pyr = std::make_unique<engine::render::reflections::HiZPyramid>();
		const bool ok = pyr->initialize(
			lib, [&]( id<MTLLibrary> srcLib, NSString* fnName, __strong id<MTLComputePipelineState>& outPipe ) -> bool {
				id<MTLFunction> fn = [srcLib newFunctionWithName:fnName];
				if ( fn == nil ) {
					err = std::string( "Missing HiZ Metal kernel: " ) + fnName.UTF8String;
					return false;
				}
				NSError* nsErr = nil;
				outPipe = [device_ newComputePipelineStateWithFunction:fn error:&nsErr];
				if ( outPipe == nil ) {
					err = std::string( "Failed creating HiZ PSO for " ) + fnName.UTF8String;
					if ( nsErr != nil && nsErr.localizedDescription != nil ) {
						err += ": ";
						err += nsErr.localizedDescription.UTF8String;
					}
					return false;
				}
				return true;
			} );
		if ( !ok ) {
			return renderErr<engine::render::reflections::HiZPyramid*>(
				"FrontierRenderStudio.HiZPyramid",
				err.empty() ? "HiZPyramid::initialize failed" : err );
		}
		hiZPyramid_ = std::move( pyr );
		return studioOk<engine::render::reflections::HiZPyramid*>( hiZPyramid_.get() );
	}

	[[nodiscard]] bool hasHiZPyramid() const noexcept { return hiZPyramid_ != nullptr; }
	[[nodiscard]] engine::render::reflections::HiZPyramid* hiZPyramid() noexcept { return hiZPyramid_.get(); }
	[[nodiscard]] const engine::render::reflections::HiZPyramid* hiZPyramid() const noexcept {
		return hiZPyramid_.get();
	}
#endif

	// ========================================================================
	// 12. Online Neural Radiance Cache (NRC)
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<NeuralRadianceCacheSubsystem*>
	enableNeuralRadianceCache( id<MTLLibrary> libraryOverride = nil ) {
#else
	[[nodiscard]] StudioResult<NeuralRadianceCacheSubsystem*> enableNeuralRadianceCache() {
#endif
		if ( !initialized_ ) {
			return notInitErr<NeuralRadianceCacheSubsystem*>( "FrontierRenderStudio.NeuralRadianceCache" );
		}
		const bool createdNow = ( neuralRadianceCache_ == nullptr );
		if ( createdNow ) {
			auto cfgRes =
				engine::core::loadConfig<engine::render::neural::NeuralRadianceCacheConfig>( *registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<NeuralRadianceCacheSubsystem*>(
					"FrontierRenderStudio.NeuralRadianceCache", std::move( cfgRes ).error() );
			}
			auto sub = std::make_unique<NeuralRadianceCacheSubsystem>();
			sub->config = cfgRes.value();
			neuralRadianceCache_ = std::move( sub );
		}
#ifdef __OBJC__
		if ( device_ != nil && !neuralRadianceCache_->gpuInitialized ) {
			std::string err{};
			id<MTLLibrary> lib =
				libraryOverride != nil
					? libraryOverride
					: detail::compileOrraMetalLibrary( device_, "Engine/Render/Neural/NeuralRadianceCache.metal",
													   studioCfg_.compileMetalShadersStrict, err );
			if ( lib == nil ) {
				if ( createdNow ) {
					neuralRadianceCache_.reset();
				}
				return renderErr<NeuralRadianceCacheSubsystem*>( "FrontierRenderStudio.NeuralRadianceCache",
																 err );
			}
			if ( !neuralRadianceCache_->gpuEngine.initialize( device_, lib, neuralRadianceCache_->config,
															  &err ) ) {
				if ( createdNow ) {
					neuralRadianceCache_.reset();
				}
				return renderErr<NeuralRadianceCacheSubsystem*>(
					"FrontierRenderStudio.NeuralRadianceCache",
					err.empty() ? "NeuralRadianceCacheEngine::initialize failed" : err );
			}
			neuralRadianceCache_->gpuInitialized = true;
		}
#endif
		return studioOk<NeuralRadianceCacheSubsystem*>( neuralRadianceCache_.get() );
	}

	[[nodiscard]] bool hasNeuralRadianceCache() const noexcept { return neuralRadianceCache_ != nullptr; }
	[[nodiscard]] NeuralRadianceCacheSubsystem* neuralRadianceCache() noexcept {
		return neuralRadianceCache_.get();
	}
	[[nodiscard]] const NeuralRadianceCacheSubsystem* neuralRadianceCache() const noexcept {
		return neuralRadianceCache_.get();
	}

	// ========================================================================
	// 13. Neural Texture Compression (NTC)
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<NeuralTextureCompressionSubsystem*> enableNeuralTextureCompression(
		const engine::render::neural::NtcCompressedTexture* initialAsset = nullptr,
		id<MTLLibrary> libraryOverride = nil ) {
#else
	[[nodiscard]] StudioResult<NeuralTextureCompressionSubsystem*> enableNeuralTextureCompression() {
#endif
		if ( !initialized_ ) {
			return notInitErr<NeuralTextureCompressionSubsystem*>(
				"FrontierRenderStudio.NeuralTextureCompression" );
		}
		const bool createdNow = ( neuralTextureCompression_ == nullptr );
		if ( createdNow ) {
			auto cfgRes =
				engine::core::loadConfig<engine::render::neural::NeuralTextureCompressionConfig>( *registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<NeuralTextureCompressionSubsystem*>(
					"FrontierRenderStudio.NeuralTextureCompression", std::move( cfgRes ).error() );
			}
			auto sub = std::make_unique<NeuralTextureCompressionSubsystem>();
			sub->config = cfgRes.value();
			neuralTextureCompression_ = std::move( sub );
		}
#ifdef __OBJC__
		if ( device_ != nil && neuralTextureCompression_->shaderLibrary == nil ) {
			std::string err{};
			id<MTLLibrary> lib =
				libraryOverride != nil
					? libraryOverride
					: detail::compileOrraMetalLibrary(
						  device_, "Engine/Render/Neural/NeuralTextureCompression.metal",
						  studioCfg_.compileMetalShadersStrict, err );
			if ( lib == nil ) {
				if ( createdNow ) {
					neuralTextureCompression_.reset();
				}
				return renderErr<NeuralTextureCompressionSubsystem*>(
					"FrontierRenderStudio.NeuralTextureCompression", err );
			}
			neuralTextureCompression_->shaderLibrary = lib;
		}
		if ( device_ != nil && initialAsset != nullptr ) {
			std::string err{};
			if ( !neuralTextureCompression_->initializeDecoderForAsset( device_, *initialAsset, &err ) ) {
				if ( createdNow ) {
					neuralTextureCompression_.reset();
				}
				return renderErr<NeuralTextureCompressionSubsystem*>(
					"FrontierRenderStudio.NeuralTextureCompression",
					err.empty() ? "NtcGpuDecoder::initialize failed" : err );
			}
		}
#endif
		return studioOk<NeuralTextureCompressionSubsystem*>( neuralTextureCompression_.get() );
	}

	[[nodiscard]] bool hasNeuralTextureCompression() const noexcept {
		return neuralTextureCompression_ != nullptr;
	}
	[[nodiscard]] NeuralTextureCompressionSubsystem* neuralTextureCompression() noexcept {
		return neuralTextureCompression_.get();
	}
	[[nodiscard]] const NeuralTextureCompressionSubsystem* neuralTextureCompression() const noexcept {
		return neuralTextureCompression_.get();
	}

	// ========================================================================
	// 14. Stylized / 2D / 3DGS / Portal / XR Foveated / Multi-Sensor Modes
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<StylizedAndXrModesSubsystem*>
	enableStylizedAndXrModes( uint32_t enabledModesMask = engine::render::modes::kRenderModeNpr,
							  id<MTLLibrary> libraryOverride = nil ) {
#else
	[[nodiscard]] StudioResult<StylizedAndXrModesSubsystem*>
	enableStylizedAndXrModes( uint32_t enabledModesMask = engine::render::modes::kRenderModeNpr ) {
#endif
		if ( !initialized_ ) {
			return notInitErr<StylizedAndXrModesSubsystem*>( "FrontierRenderStudio.StylizedAndXrModes" );
		}
		const bool createdNow = ( stylizedAndXrModes_ == nullptr );
		const uint32_t masked = enabledModesMask & engine::render::modes::kRenderModeAll;
		if ( createdNow ) {
			auto cfgRes =
				engine::core::loadConfig<engine::render::modes::Stylized2DPortalXrSensorConfig>( *registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<StylizedAndXrModesSubsystem*>(
					"FrontierRenderStudio.StylizedAndXrModes", std::move( cfgRes ).error() );
			}
			auto sub = std::make_unique<StylizedAndXrModesSubsystem>();
			sub->config = cfgRes.value();
			sub->enabledModesMask = masked;
			stylizedAndXrModes_ = std::move( sub );
		} else if ( masked != engine::render::modes::kRenderModeNone ) {
			stylizedAndXrModes_->enabledModesMask |= masked;
		}
#ifdef __OBJC__
		if ( device_ != nil && stylizedAndXrModes_->enabledModesMask != engine::render::modes::kRenderModeNone &&
			 ( !stylizedAndXrModes_->gpuInitialized ||
			   stylizedAndXrModes_->gpuEngine.enabledModesMask() != stylizedAndXrModes_->enabledModesMask ) ) {
			std::string err{};
			id<MTLLibrary> lib =
				libraryOverride != nil
					? libraryOverride
					: detail::compileOrraMetalLibrary(
						  device_, "Engine/Render/Modes/Stylized2DPortalXrSensor.metal",
						  studioCfg_.compileMetalShadersStrict, err );
			if ( lib == nil ) {
				if ( createdNow ) {
					stylizedAndXrModes_.reset();
				}
				return renderErr<StylizedAndXrModesSubsystem*>( "FrontierRenderStudio.StylizedAndXrModes", err );
			}
			if ( !stylizedAndXrModes_->gpuEngine.initialize( device_, lib, stylizedAndXrModes_->config,
															 stylizedAndXrModes_->enabledModesMask, &err ) ) {
				if ( createdNow ) {
					stylizedAndXrModes_.reset();
				}
				return renderErr<StylizedAndXrModesSubsystem*>(
					"FrontierRenderStudio.StylizedAndXrModes",
					err.empty() ? "Stylized2DPortalXrSensorGpuEngine::initialize failed" : err );
			}
			stylizedAndXrModes_->gpuInitialized = true;
		}
#endif
		return studioOk<StylizedAndXrModesSubsystem*>( stylizedAndXrModes_.get() );
	}

	[[nodiscard]] bool hasStylizedAndXrModes() const noexcept { return stylizedAndXrModes_ != nullptr; }
	[[nodiscard]] StylizedAndXrModesSubsystem* stylizedAndXrModes() noexcept {
		return stylizedAndXrModes_.get();
	}
	[[nodiscard]] const StylizedAndXrModesSubsystem* stylizedAndXrModes() const noexcept {
		return stylizedAndXrModes_.get();
	}

	// ========================================================================
	// 15. Wave-Optics Micro-Facet Glint, Polarized Transport & VRS
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<GlintPolarizedVrsSubsystem*>
	enableGlintPolarizedVrs( uint32_t maxGlintSamples = 0u, id<MTLLibrary> libraryOverride = nil ) {
#else
	[[nodiscard]] StudioResult<GlintPolarizedVrsSubsystem*>
	enableGlintPolarizedVrs( uint32_t maxGlintSamples = 0u ) {
#endif
		if ( !initialized_ ) {
			return notInitErr<GlintPolarizedVrsSubsystem*>( "FrontierRenderStudio.GlintPolarizedVrs" );
		}
		const bool createdNow = ( glintPolarizedVrs_ == nullptr );
		const uint32_t glintCap =
			( maxGlintSamples > 0u ) ? maxGlintSamples : studioCfg_.defaultMaxGlintSamples;
		if ( createdNow ) {
			auto cfgRes =
				engine::core::loadConfig<engine::render::wave_optics::GlintPolarizedVrsConfig>( *registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<GlintPolarizedVrsSubsystem*>(
					"FrontierRenderStudio.GlintPolarizedVrs", std::move( cfgRes ).error() );
			}
			auto sub = std::make_unique<GlintPolarizedVrsSubsystem>();
			sub->config = cfgRes.value();
			glintPolarizedVrs_ = std::move( sub );
		}
#ifdef __OBJC__
		if ( device_ != nil && !glintPolarizedVrs_->gpuInitialized ) {
			std::string err{};
			id<MTLLibrary> lib =
				libraryOverride != nil
					? libraryOverride
					: detail::compileOrraMetalLibrary(
						  device_, "Engine/Render/WaveOptics/GlintPolarizedVrs.metal",
						  studioCfg_.compileMetalShadersStrict, err );
			if ( lib == nil ) {
				if ( createdNow ) {
					glintPolarizedVrs_.reset();
				}
				return renderErr<GlintPolarizedVrsSubsystem*>( "FrontierRenderStudio.GlintPolarizedVrs", err );
			}
			if ( !glintPolarizedVrs_->gpuEngine.initialize( device_, lib, glintPolarizedVrs_->config, glintCap,
															&err ) ) {
				if ( createdNow ) {
					glintPolarizedVrs_.reset();
				}
				return renderErr<GlintPolarizedVrsSubsystem*>(
					"FrontierRenderStudio.GlintPolarizedVrs",
					err.empty() ? "GlintPolarizedVrsEngine::initialize failed" : err );
			}
			glintPolarizedVrs_->gpuInitialized = true;
		}
#else
		(void)glintCap;
#endif
		return studioOk<GlintPolarizedVrsSubsystem*>( glintPolarizedVrs_.get() );
	}

	[[nodiscard]] bool hasGlintPolarizedVrs() const noexcept { return glintPolarizedVrs_ != nullptr; }
	[[nodiscard]] GlintPolarizedVrsSubsystem* glintPolarizedVrs() noexcept { return glintPolarizedVrs_.get(); }
	[[nodiscard]] const GlintPolarizedVrsSubsystem* glintPolarizedVrs() const noexcept {
		return glintPolarizedVrs_.get();
	}

	// ========================================================================
	// 16. Coupled OIT GPU VFX Pipeline
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<CoupledOitVfxSubsystem*>
	enableCoupledOitVfx( id<MTLLibrary> libraryOverride = nil ) {
#else
	[[nodiscard]] StudioResult<CoupledOitVfxSubsystem*> enableCoupledOitVfx() {
#endif
		if ( !initialized_ ) {
			return notInitErr<CoupledOitVfxSubsystem*>( "FrontierRenderStudio.CoupledOitVfx" );
		}
		const bool createdNow = ( coupledOitVfx_ == nullptr );
		if ( createdNow ) {
			auto cfgRes = engine::core::loadConfig<engine::vfx::frontier::CoupledOitGpuVfxConfig>( *registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<CoupledOitVfxSubsystem*>( "FrontierRenderStudio.CoupledOitVfx",
																 std::move( cfgRes ).error() );
			}
			auto sub = std::make_unique<CoupledOitVfxSubsystem>();
			sub->config = cfgRes.value();
			coupledOitVfx_ = std::move( sub );
		}
#ifdef __OBJC__
		if ( device_ != nil && !coupledOitVfx_->gpuInitialized ) {
			std::string err{};
			id<MTLLibrary> lib =
				libraryOverride != nil
					? libraryOverride
					: detail::compileOrraMetalLibrary( device_, "Engine/VFX/Frontier/CoupledOitGpuVfx.metal",
													   studioCfg_.compileMetalShadersStrict, err );
			if ( lib == nil ) {
				if ( createdNow ) {
					coupledOitVfx_.reset();
				}
				return renderErr<CoupledOitVfxSubsystem*>( "FrontierRenderStudio.CoupledOitVfx", err );
			}
			if ( !coupledOitVfx_->gpuPipeline.initialize( device_, lib, coupledOitVfx_->config, &err ) ) {
				if ( createdNow ) {
					coupledOitVfx_.reset();
				}
				return renderErr<CoupledOitVfxSubsystem*>(
					"FrontierRenderStudio.CoupledOitVfx",
					err.empty() ? "CoupledOitGpuVfxPipeline::initialize failed" : err );
			}
			coupledOitVfx_->gpuInitialized = true;
		}
#endif
		return studioOk<CoupledOitVfxSubsystem*>( coupledOitVfx_.get() );
	}

	[[nodiscard]] bool hasCoupledOitVfx() const noexcept { return coupledOitVfx_ != nullptr; }
	[[nodiscard]] CoupledOitVfxSubsystem* coupledOitVfx() noexcept { return coupledOitVfx_.get(); }
	[[nodiscard]] const CoupledOitVfxSubsystem* coupledOitVfx() const noexcept { return coupledOitVfx_.get(); }

	// ========================================================================
	// 17. Volumetric Beams, Lightning, Forcefields & Fluid Decals
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<VolumetricBeamsSubsystem*>
	enableVolumetricBeams( id<MTLLibrary> libraryOverride = nil ) {
#else
	[[nodiscard]] StudioResult<VolumetricBeamsSubsystem*> enableVolumetricBeams() {
#endif
		if ( !initialized_ ) {
			return notInitErr<VolumetricBeamsSubsystem*>( "FrontierRenderStudio.VolumetricBeams" );
		}
		const bool createdNow = ( volumetricBeams_ == nullptr );
		if ( createdNow ) {
			auto cfgRes =
				engine::core::loadConfig<engine::render::vfx::VolumetricBeamsAndFluidDecalsConfig>( *registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<VolumetricBeamsSubsystem*>( "FrontierRenderStudio.VolumetricBeams",
																   std::move( cfgRes ).error() );
			}
			auto sub = std::make_unique<VolumetricBeamsSubsystem>();
			sub->config = cfgRes.value();
			sub->cpuSystem.initialize( sub->config );
			volumetricBeams_ = std::move( sub );
		}
#ifdef __OBJC__
		if ( device_ != nil && !volumetricBeams_->gpuInitialized ) {
			std::string err{};
			id<MTLLibrary> lib =
				libraryOverride != nil
					? libraryOverride
					: detail::compileOrraMetalLibrary(
						  device_, "Engine/Render/VFX/VolumetricBeamsAndFluidDecals.metal",
						  studioCfg_.compileMetalShadersStrict, err );
			if ( lib == nil ) {
				if ( createdNow ) {
					volumetricBeams_.reset();
				}
				return renderErr<VolumetricBeamsSubsystem*>( "FrontierRenderStudio.VolumetricBeams", err );
			}
			if ( !volumetricBeams_->gpuEngine.initialize( device_, lib, volumetricBeams_->config, &err ) ) {
				if ( createdNow ) {
					volumetricBeams_.reset();
				}
				return renderErr<VolumetricBeamsSubsystem*>(
					"FrontierRenderStudio.VolumetricBeams",
					err.empty() ? "VolumetricBeamsAndFluidDecalsGpu::initialize failed" : err );
			}
			volumetricBeams_->gpuInitialized = true;
		}
#endif
		return studioOk<VolumetricBeamsSubsystem*>( volumetricBeams_.get() );
	}

	[[nodiscard]] bool hasVolumetricBeams() const noexcept { return volumetricBeams_ != nullptr; }
	[[nodiscard]] VolumetricBeamsSubsystem* volumetricBeams() noexcept { return volumetricBeams_.get(); }
	[[nodiscard]] const VolumetricBeamsSubsystem* volumetricBeams() const noexcept {
		return volumetricBeams_.get();
	}

	// ========================================================================
	// 18. Cinema Frontier: Wave-Optics Lenses & Photochemical Sensor
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<WaveOpticsLensesSubsystem*>
	enableWaveOpticsLenses( id<MTLLibrary> libraryOverride = nil ) {
#else
	[[nodiscard]] StudioResult<WaveOpticsLensesSubsystem*> enableWaveOpticsLenses() {
#endif
		if ( !initialized_ ) {
			return notInitErr<WaveOpticsLensesSubsystem*>( "FrontierRenderStudio.WaveOpticsLenses" );
		}
		const bool createdNow = ( waveOpticsLenses_ == nullptr );
		if ( createdNow ) {
			auto cfgRes =
				engine::core::loadConfig<engine::camera::cinema_frontier::WaveOpticsAndPhotochemConfig>(
					*registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<WaveOpticsLensesSubsystem*>( "FrontierRenderStudio.WaveOpticsLenses",
																	std::move( cfgRes ).error() );
			}
			auto sub = std::make_unique<WaveOpticsLensesSubsystem>();
			sub->config = cfgRes.value();
			sub->cpuEngine.reconfigure( sub->config );
			waveOpticsLenses_ = std::move( sub );
		}
#ifdef __OBJC__
		if ( device_ != nil && graphicsQueue_ != nil && !waveOpticsLenses_->gpuInitialized ) {
			std::string err{};
			id<MTLLibrary> lib =
				libraryOverride != nil
					? libraryOverride
					: detail::compileOrraMetalLibrary(
						  device_, "Engine/Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor.metal",
						  studioCfg_.compileMetalShadersStrict, err );
			if ( lib == nil ) {
				if ( createdNow ) {
					waveOpticsLenses_.reset();
				}
				return renderErr<WaveOpticsLensesSubsystem*>( "FrontierRenderStudio.WaveOpticsLenses", err );
			}
			try {
				waveOpticsLenses_->gpuEngine.init( device_, graphicsQueue_, lib, waveOpticsLenses_->config );
				waveOpticsLenses_->gpuInitialized = true;
			} catch ( const std::exception& ex ) {
				if ( createdNow ) {
					waveOpticsLenses_.reset();
				}
				return renderErr<WaveOpticsLensesSubsystem*>( "FrontierRenderStudio.WaveOpticsLenses",
															  ex.what() );
			}
		}
#endif
		return studioOk<WaveOpticsLensesSubsystem*>( waveOpticsLenses_.get() );
	}

	[[nodiscard]] bool hasWaveOpticsLenses() const noexcept { return waveOpticsLenses_ != nullptr; }
	[[nodiscard]] WaveOpticsLensesSubsystem* waveOpticsLenses() noexcept { return waveOpticsLenses_.get(); }
	[[nodiscard]] const WaveOpticsLensesSubsystem* waveOpticsLenses() const noexcept {
		return waveOpticsLenses_.get();
	}

	// ========================================================================
	// 19. Cinema Frontier: Master Gaffer, Grip & DI Color Finishing
	// ========================================================================
#ifdef __OBJC__
	[[nodiscard]] StudioResult<MasterGafferAndDiSubsystem*>
	enableMasterGafferAndDi( id<MTLLibrary> libraryOverride = nil ) {
#else
	[[nodiscard]] StudioResult<MasterGafferAndDiSubsystem*> enableMasterGafferAndDi() {
#endif
		if ( !initialized_ ) {
			return notInitErr<MasterGafferAndDiSubsystem*>( "FrontierRenderStudio.MasterGafferAndDi" );
		}
		const bool createdNow = ( masterGafferAndDi_ == nullptr );
		if ( createdNow ) {
			auto cfgRes =
				engine::core::loadConfig<engine::render::lighting::cinema_frontier::MasterGafferAndDiConfig>(
					*registry_ );
			if ( !cfgRes ) {
				return studioConfigErr<MasterGafferAndDiSubsystem*>( "FrontierRenderStudio.MasterGafferAndDi",
																	 std::move( cfgRes ).error() );
			}
			auto sub = std::make_unique<MasterGafferAndDiSubsystem>();
			sub->config = cfgRes.value();
			sub->cpuEngine.init( sub->config );
			masterGafferAndDi_ = std::move( sub );
		}
#if defined( __OBJC__ ) && defined( __APPLE__ )
		if ( device_ != nil && graphicsQueue_ != nil && !masterGafferAndDi_->gpuInitialized ) {
			std::string err{};
			id<MTLLibrary> lib =
				libraryOverride != nil
					? libraryOverride
					: detail::compileOrraMetalLibrary(
						  device_,
						  "Engine/Render/Lighting/CinemaFrontier/MasterGafferGripAndDiColorFinishing.metal",
						  studioCfg_.compileMetalShadersStrict, err );
			if ( lib == nil ) {
				if ( createdNow ) {
					masterGafferAndDi_.reset();
				}
				return renderErr<MasterGafferAndDiSubsystem*>( "FrontierRenderStudio.MasterGafferAndDi", err );
			}
			try {
				masterGafferAndDi_->gpuEngine.init( device_, graphicsQueue_, lib, masterGafferAndDi_->config );
				masterGafferAndDi_->gpuInitialized = true;
			} catch ( const std::exception& ex ) {
				if ( createdNow ) {
					masterGafferAndDi_.reset();
				}
				return renderErr<MasterGafferAndDiSubsystem*>( "FrontierRenderStudio.MasterGafferAndDi",
															   ex.what() );
			}
		}
#elif defined( __OBJC__ )
		(void)libraryOverride;
#endif
		return studioOk<MasterGafferAndDiSubsystem*>( masterGafferAndDi_.get() );
	}

	[[nodiscard]] bool hasMasterGafferAndDi() const noexcept { return masterGafferAndDi_ != nullptr; }
	[[nodiscard]] MasterGafferAndDiSubsystem* masterGafferAndDi() noexcept { return masterGafferAndDi_.get(); }
	[[nodiscard]] const MasterGafferAndDiSubsystem* masterGafferAndDi() const noexcept {
		return masterGafferAndDi_.get();
	}

#ifdef __OBJC__
	// ========================================================================
	// Ergonomic Frontier GPU Pipeline Bundle + Automatic 16-Stage Frame Wiring
	// ========================================================================

	// Selective explicit per-feature opt-in entry point (whole-set replacement):
	// checks device support & config strictly before activation, tears down any previously enabled
	// optional features NOT in `selection` (so disabling features frees hooks & allocations cleanly),
	// allocates 0 B for unselected modules, and wires ONLY the selected producers!
	[[nodiscard]] StudioResult<FrontierWiringReport>
	enableSelectedFrontierFeatures( id<MTLDevice> device, const FrontierFeatureSelection& selection,
									id<MTLCommandQueue> graphicsQueue = nil,
									const engine::render::EngineFrameRendererConfig* renderCfgOverride = nullptr,
									engine::render::EngineFrameRenderer* externalSharedRenderer = nullptr ) {
		if ( !initialized_ ) {
			return notInitErr<FrontierWiringReport>( "FrontierRenderStudio.enableSelectedFrontierFeatures" );
		}
		if ( auto devRes = attachMetalDevice( device, graphicsQueue ); !devRes ) {
			return studioErr<FrontierWiringReport>( std::move( devRes ).error() );
		}
		const uint32_t targetW =
			( externalSharedRenderer != nullptr && externalSharedRenderer->isInitialized() )
				? externalSharedRenderer->config().renderWidth
				: ( ( renderCfgOverride != nullptr ) ? renderCfgOverride->renderWidth : studioCfg_.defaultRenderWidth );
		const uint32_t targetH =
			( externalSharedRenderer != nullptr && externalSharedRenderer->isInitialized() )
				? externalSharedRenderer->config().renderHeight
				: ( ( renderCfgOverride != nullptr ) ? renderCfgOverride->renderHeight : studioCfg_.defaultRenderHeight );

		// Validate device support & mutually exclusive stage ownership BEFORE mutating active state!
		if ( selection.wantsUnifiedTlas() && ![device_ supportsRaytracing] ) {
			return renderErr<FrontierWiringReport>(
				"FrontierRenderStudio.UnifiedTlas",
				"Requested UnifiedTlas feature requires Metal raytracing support on this MTLDevice" );
		}
		if ( selection.wantsMetalFx() && selection.checkerboardTaa ) {
			return studioErr<FrontierWiringReport>( StudioError{
				StudioErrorCode::InvalidArgument, "FrontierRenderStudio.enableSelectedFrontierFeatures",
				"MetalFxUpscaling and CheckerboardTaa are mutually exclusive TaaAndUpscale producers" } );
		}

		// Cleanly release previously enabled optional features omitted from this whole-set selection.
		unwireFromFrameRenderer();
		if ( !selection.visibilityBuffer && visibilityBuffer_ != nullptr ) {
			if ( visResidencyAttachedToQueue_ && graphicsQueue_ != nil ) {
				visibilityBuffer_->gpuPipeline.detachResidencyFromQueue( graphicsQueue_ );
				visResidencyAttachedToQueue_ = false;
			}
			visibilityBuffer_.reset();
		}
		if ( !selection.asyncRenderGraph ) {
			asyncRenderGraph_.reset();
		}
		if ( !selection.wantsMetalFx() && !selection.wantsUnifiedTlas() ) {
			metalFxAndTlas_.reset();
		} else {
			if ( !selection.wantsMetalFx() ) {
				disableMetalFxUpscaling();
			}
			if ( !selection.wantsUnifiedTlas() ) {
				disableUnifiedTlas();
			}
		}
		if ( !selection.denoiser ) {
			denoiser_.reset();
		}
		if ( !selection.dynamic4DGS ) {
			dynamic4DGS_.reset();
		}
		if ( !selection.checkerboardTaa ) {
			checkerboardTaa_.reset();
		}
		if ( !selection.neuralRadianceCache ) {
			neuralRadianceCache_.reset();
		}
		if ( !selection.stylizedAndXrModes ) {
			stylizedAndXrModes_.reset();
		}
		if ( !selection.glintPolarizedVrs ) {
			glintPolarizedVrs_.reset();
		}
		if ( !selection.coupledOitVfx ) {
			coupledOitVfx_.reset();
		}
		if ( !selection.volumetricBeams ) {
			volumetricBeams_.reset();
		}
		if ( !selection.waveOpticsLenses ) {
			waveOpticsLenses_.reset();
		}
		if ( !selection.masterGafferAndDi ) {
			masterGafferAndDi_.reset();
		}

		if ( selection.visibilityBuffer ) {
			auto vcRes = engine::core::loadConfig<engine::render::frontier::BindlessResidencyAndVisBufferConfig>(
				*registry_ );
			if ( !vcRes ) {
				return studioConfigErr<FrontierWiringReport>( "FrontierRenderStudio.VisibilityBuffer",
															  std::move( vcRes ).error() );
			}
			engine::render::frontier::BindlessResidencyAndVisBufferConfig visCfg = vcRes.value();
			visCfg.visbufferWidth = targetW;
			visCfg.visbufferHeight = targetH;
			visCfg.enableCheckerboardHalfWidth = false;
			visCfg.hizWidth = std::max<uint32_t>( 1u, targetW / 2u );
			visCfg.hizHeight = std::max<uint32_t>( 1u, targetH / 2u );
			if ( auto r = enableVisibilityBuffer( &visCfg ); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		}
		if ( selection.asyncRenderGraph ) {
			if ( auto r = enableAsyncRenderGraph(); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		}
		if ( selection.wantsMetalFx() ) {
			if ( auto r = enableMetalFxUpscaling( targetW, targetH, targetW, targetH ); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		}
		if ( selection.wantsUnifiedTlas() ) {
			if ( auto r = enableUnifiedTlas(); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		}
		if ( selection.denoiser ) {
			if ( auto r = enableDenoiser(); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		}
		if ( selection.dynamic4DGS ) {
			if ( auto r = enableDynamic4DGS(); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		}
		if ( selection.checkerboardTaa ) {
			if ( auto r = enableCheckerboardTaa( targetW, targetH ); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		}
		if ( selection.neuralRadianceCache ) {
			if ( auto r = enableNeuralRadianceCache(); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		}
		if ( selection.stylizedAndXrModes ) {
			if ( auto r = enableStylizedAndXrModes(); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		}
		if ( selection.glintPolarizedVrs ) {
			if ( auto r = enableGlintPolarizedVrs(); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		}
		if ( selection.coupledOitVfx ) {
			if ( auto r = enableCoupledOitVfx(); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		}
		if ( selection.volumetricBeams ) {
			if ( auto r = enableVolumetricBeams(); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		}
		if ( selection.waveOpticsLenses ) {
			if ( auto r = enableWaveOpticsLenses(); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		}
		if ( selection.masterGafferAndDi ) {
			if ( auto r = enableMasterGafferAndDi(); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		}

		if ( externalSharedRenderer != nullptr ) {
			if ( auto r = attachSharedFrameRenderer( externalSharedRenderer ); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		} else {
			if ( auto r = enableFrameRenderer( renderCfgOverride ); !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
		}
		if ( studioCfg_.autoWireFrameRenderer ) {
			return wireIntoFrameRenderer();
		}
		return studioOk<FrontierWiringReport>( FrontierWiringReport{} );
	}

	// Explicit opt-in convenience preset enabling the 5 Frontier GPU Render Core subsystems.
	[[nodiscard]] StudioResult<FrontierWiringReport>
	enableFrontierGpuPipeline( id<MTLDevice> device, id<MTLCommandQueue> graphicsQueue = nil,
							   const engine::render::EngineFrameRendererConfig* renderCfgOverride = nullptr,
							   engine::render::EngineFrameRenderer* externalSharedRenderer = nullptr ) {
		return enableSelectedFrontierFeatures( device, FrontierFeatureSelection::coreBundle(), graphicsQueue,
											   renderCfgOverride, externalSharedRenderer );
	}

	// Removes only the Frontier stage hooks previously registered by this studio.
	void unwireFromFrameRenderer() noexcept {
		engine::render::EngineFrameRenderer* renderer = activeFrameRenderer();
		if ( renderer != nullptr ) {
			for ( const auto& h : ownedStageHooks_ ) {
				(void)renderer->unregisterFrontierStageHook( h );
			}
		}
		ownedStageHooks_.clear();
		lastWiringReport_ = FrontierWiringReport{};
	}

	// Idempotently binds all currently enabled Frontier render, cinema-optics,
	// master-gaffer, wave-optics, XR/mode, neural & VFX subsystems directly into
	// `EngineFrameRenderer`'s live 16-stage table with zero steady-state allocations!
	[[nodiscard]] StudioResult<FrontierWiringReport> wireIntoFrameRenderer() {
		if ( !initialized_ ) {
			return notInitErr<FrontierWiringReport>( "FrontierRenderStudio.wireIntoFrameRenderer" );
		}
		engine::render::EngineFrameRenderer* renderer = activeFrameRenderer();
		if ( renderer == nullptr || !renderer->isInitialized() ) {
			return renderErr<FrontierWiringReport>(
				"FrontierRenderStudio.wireIntoFrameRenderer",
				"EngineFrameRenderer must be enabled or attached before wiring Frontier stages" );
		}

		unwireFromFrameRenderer();
		liveTelemetry_.stageExecutedGpu.fill( false );
		liveTelemetry_.stageTelemetryOnly.fill( false );
		liveTelemetry_.stageReplacedBuiltin.fill( false );

		FrontierWiringReport report{};
		auto registerHook = [&]( engine::render::EngineRenderStage stage,
								 engine::render::FrontierSubsystemKind kind, std::string_view label,
								 auto&& fn,
								 engine::render::FrontierStageHookMode mode =
									 engine::render::FrontierStageHookMode::AugmentAfterBuiltin )
			-> StudioResult<engine::fx::Unit> {
			auto res = renderer->registerFrontierStageHook( stage, kind, label,
															std::forward<decltype( fn )>( fn ), mode );
			if ( !res ) {
				unwireFromFrameRenderer();
				return renderErr<engine::fx::Unit>(
					"FrontierRenderStudio.wireIntoFrameRenderer",
					std::string( "Failed registering Frontier hook '" ) + std::string( label ) + "': " +
						std::string( engine::render::engineFrameRendererErrorName( res.error() ) ) );
			}
			ownedStageHooks_.push_back( res.value() );
			if ( mode == engine::render::FrontierStageHookMode::ReplaceBuiltin ) {
				report.stageReplacesBuiltin[static_cast<size_t>( stage )] = true;
			}
			return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
		};

		// 1. AsyncComputePrepass -> AsyncRenderGraph DRS/Profiling + UnifiedSceneTlasManager
		if ( asyncRenderGraph_ != nullptr ) {
			auto r = registerHook(
				engine::render::EngineRenderStage::AsyncComputePrepass,
				engine::render::FrontierSubsystemKind::AsyncRenderGraph, "Frontier.AsyncRenderGraph",
				[this]( const engine::render::EngineFrameContext& ctx ) noexcept {
					if ( asyncRenderGraph_ == nullptr ) {
						return;
					}
					const float frameMs =
						( ctx.dtSec > 0.0 ) ? static_cast<float>( ctx.dtSec * 1000.0 ) : 16.6667f;
					liveTelemetry_.lastDrsState = asyncRenderGraph_->drsGovernor.update( frameMs );
					recordWiredHookOutcome( engine::render::EngineRenderStage::AsyncComputePrepass, false );
				} );
			if ( !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
			report.asyncRenderGraphWired = true;
		}

		if ( metalFxAndTlas_ != nullptr && metalFxAndTlas_->enableTlasHook ) {
			auto r = registerHook(
				engine::render::EngineRenderStage::AsyncComputePrepass,
				engine::render::FrontierSubsystemKind::UnifiedTlas, "Frontier.UnifiedTlas",
				[this]( const engine::render::EngineFrameContext& ctx ) {
					if ( metalFxAndTlas_ == nullptr ) {
						return;
					}
					engine::render::frontier::TlasUpdateAction action =
						engine::render::frontier::TlasUpdateAction::kNone;
					bool dispatchedGpu = false;
					// Authoritative TLAS/BLAS precedence: NEVER overwrite an already-bound frozen scene
					// TLAS (e.g. from GpuScene::frameHandoff()). Only publish UnifiedSceneTlasManager's
					// TLAS when it IS the sole TLAS producer for this frame!
					const bool frozenSceneAlreadyProvidedTlas =
						( ctx.activeSceneTlas != nullptr && *ctx.activeSceneTlas != nil );
					if ( !frozenSceneAlreadyProvidedTlas && metalFxAndTlas_->gpuTlasInitialized &&
						 ctx.graphExec != nullptr && ctx.graphExec->commandBuffer != nil ) {
						const bool ok = metalFxAndTlas_->tlas.encodeUpdateTlas( ctx.graphExec->commandBuffer,
																				&action, nullptr );
						dispatchedGpu = ok && ( action != engine::render::frontier::TlasUpdateAction::kNone );
						if ( metalFxAndTlas_->tlas.tlas() != nil && ctx.activeSceneTlas != nullptr ) {
							*ctx.activeSceneTlas = metalFxAndTlas_->tlas.tlas();
							if ( ctx.activeSceneBlasList != nullptr ) {
								*ctx.activeSceneBlasList = metalFxAndTlas_->tlas.blasList();
							}
						}
					} else if ( !frozenSceneAlreadyProvidedTlas ) {
						action = metalFxAndTlas_->tlas.applyCpuUpdate();
					}
					if ( ctx.activeSceneTlas != nullptr && *ctx.activeSceneTlas == nil &&
						 attachedGpuScene_ != nullptr && attachedGpuScene_->tlas() != nil ) {
						*ctx.activeSceneTlas = attachedGpuScene_->tlas();
						if ( ctx.activeSceneBlasList != nullptr ) {
							*ctx.activeSceneBlasList = attachedGpuScene_->blasArray();
						}
					}
					liveTelemetry_.lastTlasAction = action;
					recordWiredHookOutcome( engine::render::EngineRenderStage::AsyncComputePrepass,
											dispatchedGpu );
				} );
			if ( !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
			report.unifiedTlasWired = true;
			{
				auto& hasEnc = report.stageHasLiveGpuEncoder[static_cast<size_t>(
					engine::render::EngineRenderStage::AsyncComputePrepass )];
				hasEnc = hasEnc || metalFxAndTlas_->gpuTlasInitialized;
			}
		}

		// 2. DepthAndGBuffer -> REAL ReplaceBuiltin Hybrid 64-bit VisBuffer Attachment Producer!
		//    Reads real meshlets, per-instance transforms, and cooked albedo texture array, and writes
		//    REAL Depth, GBufferA, GBufferB (world normal + metallic), and per-pixel Motion directly
		//    into EngineFrameRenderer's live RenderGraph targets (replacing builtin DepthAndGBuffer!).
		if ( visibilityBuffer_ != nullptr ) {
			const bool replaceDepthGBuf = visibilityBuffer_->gpuInitialized;
			const auto visStage = replaceDepthGBuf ? engine::render::EngineRenderStage::DepthAndGBuffer
												   : engine::render::EngineRenderStage::GpuVisibility;
			const auto visMode = replaceDepthGBuf ? engine::render::FrontierStageHookMode::ReplaceBuiltin
												  : engine::render::FrontierStageHookMode::AugmentAfterBuiltin;
			auto r = registerHook(
				visStage, engine::render::FrontierSubsystemKind::VisibilityBuffer, "Frontier.VisBuffer",
				[this, replaceDepthGBuf, visStage]( const engine::render::EngineFrameContext& ctx ) noexcept {
					if ( visibilityBuffer_ == nullptr ) {
						return;
					}
					bool dispatchedGpu = false;
					if ( visibilityBuffer_->gpuInitialized ) {
						visibilityBuffer_->gpuPipeline.residency().commitResidency();
						if ( replaceDepthGBuf && ctx.graphExec != nullptr && ctx.graphExec->commandBuffer != nil ) {
							id<MTLTexture> depthTex = ctx.texture( ctx.hDepth );
							id<MTLTexture> gbufATex = ctx.texture( ctx.hGBufferA );
							id<MTLTexture> gbufBTex = ctx.texture( ctx.hGBufferB );
							id<MTLTexture> motionTex = ctx.texture( ctx.hMotion );
							if ( depthTex != nil && gbufATex != nil && gbufBTex != nil && motionTex != nil ) {
								const uint32_t vw = std::min<uint32_t>(
									static_cast<uint32_t>( depthTex.width ),
									std::max<uint32_t>( visibilityBuffer_->gpuPipeline.internalWidth(), 1u ) );
								const uint32_t vh = std::min<uint32_t>(
									static_cast<uint32_t>( depthTex.height ),
									std::max<uint32_t>( visibilityBuffer_->gpuPipeline.internalHeight(), 1u ) );
								engine::render::frontier::VisBufferUniforms u{};
								u.viewProj = ctx.viewProj;
								u.prevViewProj = ctx.prevViewProj;
								u.invViewProj = ctx.invViewProj;
								const simd_float4 r0{ ctx.viewProj.columns[0].x, ctx.viewProj.columns[1].x,
													  ctx.viewProj.columns[2].x, ctx.viewProj.columns[3].x };
								const simd_float4 r1{ ctx.viewProj.columns[0].y, ctx.viewProj.columns[1].y,
													  ctx.viewProj.columns[2].y, ctx.viewProj.columns[3].y };
								const simd_float4 r2{ ctx.viewProj.columns[0].z, ctx.viewProj.columns[1].z,
													  ctx.viewProj.columns[2].z, ctx.viewProj.columns[3].z };
								const simd_float4 r3{ ctx.viewProj.columns[0].w, ctx.viewProj.columns[1].w,
													  ctx.viewProj.columns[2].w, ctx.viewProj.columns[3].w };
								auto normP = []( simd_float4 p ) noexcept -> simd_float4 {
									const float len = simd_length( p.xyz );
									return len > 1e-6f ? ( p / len ) : p;
								};
								u.frustumPlanes[0] = normP( r3 + r0 );
								u.frustumPlanes[1] = normP( r3 - r0 );
								u.frustumPlanes[2] = normP( r3 + r1 );
								u.frustumPlanes[3] = normP( r3 - r1 );
								u.frustumPlanes[4] = normP( r3 - r2 );
								u.frustumPlanes[5] = normP( r2 );
								const simd_float3 camCm = ctx.camera.positionCm();
								u.cameraPos = simd_make_float4(
									camCm.x, camCm.y, camCm.z,
									std::max( ctx.camera.nearPlane.raw() * engine::render::kEngineMetersToCm, 1.0f ) );
								u.viewportDims = simd_make_uint2( vw, vh );
								u.hiZDims = simd_make_uint2( visibilityBuffer_->config.hizWidth,
															 visibilityBuffer_->config.hizHeight );
								u.swRasterMaxTriAreaPx2 = visibilityBuffer_->config.swRasterMaxTriAreaPx2;
								u.subpixelCullThresholdPx = visibilityBuffer_->config.subpixelCullThresholdPx;
								u.hiZDepthBias = visibilityBuffer_->config.hizDepthBias;
								u.clusterCount = visibilityBuffer_->gpuPipeline.uploadedClusterCount();
								u.hizMipCount = visibilityBuffer_->config.effectiveHiZMipCount();
								u.passIndex = 0u;
								u.tileSizePx = visibilityBuffer_->config.tileSizePx;
								u.flags = engine::render::frontier::kVisFlagEnableFrustumCull |
										  ( visibilityBuffer_->config.enableConeCull
												? engine::render::frontier::kVisFlagEnableConeCull
												: 0u ) |
										  ( visibilityBuffer_->config.enableSwRaster
												? engine::render::frontier::kVisFlagEnableSwRaster
												: 0u ) |
										  ( visibilityBuffer_->config.enableHwMeshShader
												? engine::render::frontier::kVisFlagEnableHwMeshShader
												: 0u ) |
										  ( ( ctx.historyValid && visibilityBuffer_->config.enableTwoPassHiZ )
												? ( engine::render::frontier::kVisFlagEnableHiZCull |
													engine::render::frontier::kVisFlagPrevHiZValid )
												: 0u );
								u.maxSwMeshlets = visibilityBuffer_->config.maxMeshlets;
								u.maxHwMeshlets = visibilityBuffer_->config.maxMeshlets;
								u.maxTileBins = visibilityBuffer_->gpuPipeline.effectiveMaxTileBins();
								u.maxMaterialSlots =
									std::max<uint32_t>( visibilityBuffer_->gpuPipeline.uploadedMaterialCount(), 1u );
								const uint32_t ts = std::max<uint32_t>( u.tileSizePx, 8u );
								u.tilesX = ( vw + ts - 1u ) / ts;
								u.tilesY = ( vh + ts - 1u ) / ts;
								u.frameIndex = ( ctx.uniforms != nullptr ) ? ctx.uniforms->frameIndex : 0u;

								if ( ctx.albedoTextureArray != nil ) {
									visibilityBuffer_->gpuPipeline.setAlbedoTextureArray( ctx.albedoTextureArray );
								}
								const bool hasSceneMeshlets = visibilityBuffer_->gpuPipeline.hasUploadedScene();
								const uint32_t expectedInstances =
									( ctx.uniforms != nullptr ) ? ctx.uniforms->instanceCount : 0u;
								if ( !hasSceneMeshlets &&
									 ( expectedInstances > 0u || !ctx.standardMeshDraws.empty() ) ) {
									// Non-empty scene without uploaded VisBuffer meshlets: refuse silent blank output!
									recordWiredHookOutcome( visStage, false );
									return;
								}
								// When a canonical GpuScene is attached, consume its GPU-owned instances,
								// materials, and culled cluster remap directly on the GPU!
								if ( ctx.hasAttachedGpuScene ) {
									visibilityBuffer_->gpuPipeline.encodeBindCanonicalSceneTables(
										ctx.graphExec->commandBuffer, ctx.gpuInstanceBuffer, ctx.gpuInstanceOffset,
										ctx.gpuInstanceCount, ctx.gpuMaterialBuffer, ctx.gpuMaterialOffset,
										ctx.gpuMaterialCount, ctx.gpuInstanceClusterRemapBuffer,
										ctx.gpuSceneCountersBuffer );
								} else {
									visibilityBuffer_->gpuPipeline.clearCanonicalSceneBinding();
								}
								const bool runCompiledMats =
									( ctx.compiledMaterialProvider != nullptr ) && hasSceneMeshlets;
								const bool visSignalEnd = !runCompiledMats && !ctx.graphExec->deferEndSync;
								id<MTLFence> visHandoffFence =
									runCompiledMats ? visibilityBuffer_->gpuPipeline.handoffFence() : nil;
								const bool resolvedOk = visibilityBuffer_->gpuPipeline.encodeResolveToFrameAttachments(
									ctx.graphExec->commandBuffer, u, depthTex, gbufATex, gbufBTex, motionTex,
									ctx.historyValid ? visibilityBuffer_->gpuPipeline.hiZTexture() : nil,
									ctx.graphExec->resources, true, visSignalEnd, visHandoffFence );
								if ( resolvedOk ) {
									if ( runCompiledMats ) {
										const auto uClamped = visibilityBuffer_->gpuPipeline.clampedUniforms( u );
										bool signaledGraphFence = false;
										engine::materials::CompiledMaterialVisShadeDesc vdesc{};
										vdesc.commandBuffer = ctx.graphExec->commandBuffer;
										vdesc.visUniformsBytes = &uClamped;
										vdesc.visUniformsSize = sizeof( uClamped );
										vdesc.visBuffer = visibilityBuffer_->gpuPipeline.visBuffer();
										vdesc.meshletsBuf = visibilityBuffer_->gpuPipeline.meshletsBuf();
										vdesc.verticesBuf = visibilityBuffer_->gpuPipeline.verticesBuf();
										vdesc.localIndicesBuf = visibilityBuffer_->gpuPipeline.localIndicesBuf();
										vdesc.instancesBuf = visibilityBuffer_->gpuPipeline.activeInstancesBuf();
										vdesc.meshletInstIdsBuf =
											visibilityBuffer_->gpuPipeline.activeMeshletInstIdsBuf();
										vdesc.tileBinsBuf = visibilityBuffer_->gpuPipeline.tileBinsBuf();
										vdesc.tileBinCountBuf = visibilityBuffer_->gpuPipeline.tileBinCountBuf();
										vdesc.overflowCountersBuf =
											visibilityBuffer_->gpuPipeline.overflowCountersBuf();
										vdesc.gpuMaterialsBuf = ctx.gpuMaterialBuffer;
										vdesc.gpuMaterialsOffset = ctx.gpuMaterialOffset;
										vdesc.gpuMaterialCount = ctx.gpuMaterialCount;
										vdesc.activeMaterialIds = ctx.activeMaterialIds;
										vdesc.activeMaterialFlags = ctx.activeMaterialFlags;
										vdesc.activeMaterialCount = ctx.activeMaterialCount;
										vdesc.gbufATex = gbufATex;
										vdesc.gbufBTex = gbufBTex;
										vdesc.sunDirAndIntensity =
											( ctx.uniforms != nullptr )
												? ctx.uniforms->sunDirAndIntensity
												: simd_make_float4( 0.4f, 0.3f, 0.8660254f, 3.2f );
										vdesc.timeSec = static_cast<float>( ctx.elapsedSec );
										vdesc.viewportWidth = vw;
										vdesc.viewportHeight = vh;
										vdesc.maxTileBins = uClamped.maxTileBins;
										vdesc.tileSizePx = std::max<uint32_t>( uClamped.tileSizePx, 8u );
										vdesc.frameSlotIndex = ctx.slotIndex;
										vdesc.hasInstanceTable =
											visibilityBuffer_->gpuPipeline.hasActiveInstanceTable();
										vdesc.waitFence = visHandoffFence;
										vdesc.signalFence =
											( !ctx.graphExec->deferEndSync && ctx.graphExec->resources != nullptr )
												? ctx.graphExec->resources->signalFence()
												: nil;
										vdesc.outSignaledFence = &signaledGraphFence;
										if ( !ctx.compiledMaterialProvider->encodeVisGBufferMaterials( vdesc ) ) {
											ctx.failStage( engine::render::EngineFrameRendererError::MissingMaterialBinding );
											recordWiredHookOutcome( visStage, false );
											return;
										}
										if ( signaledGraphFence && ctx.graphExec->resources != nullptr ) {
											ctx.graphExec->resources->markSignaled();
										} else if ( !ctx.graphExec->deferEndSync &&
													ctx.graphExec->resources != nullptr &&
													ctx.graphExec->resources->hasSignalFence() ) {
											ctx.graphExec->resources->encodeEventBarrierAndMarkSignaled(
												ctx.graphExec->commandBuffer );
										}
									}
									ctx.markAttachmentWritten( ctx.hDepth );
									ctx.markAttachmentWritten( ctx.hGBufferA );
									ctx.markAttachmentWritten( ctx.hGBufferB );
									ctx.markAttachmentWritten( ctx.hMotion );
									const auto* curRenderer = activeFrameRenderer();
									if ( hasSceneMeshlets && curRenderer != nullptr &&
										 curRenderer->config().enableShadows &&
										 !curRenderer->config().enableHardwareRayTracing &&
										 ctx.activeDirectionalShadowMap != nullptr ) {
										id<MTLTexture> visShadowMap =
											visibilityBuffer_->gpuPipeline.encodeMeshletDirectionalShadowMap(
												ctx.graphExec->commandBuffer, ctx.suggestedDirectionalShadowViewProj );
										if ( visShadowMap != nil ) {
											*ctx.activeDirectionalShadowMap = visShadowMap;
											if ( ctx.activeDirectionalShadowViewProj != nullptr ) {
												*ctx.activeDirectionalShadowViewProj =
													ctx.suggestedDirectionalShadowViewProj;
											}
										}
									}
									liveTelemetry_.visBufferAttachmentResolves += 1ull;
									liveTelemetry_.stageReplacedBuiltin[static_cast<size_t>(
										engine::render::EngineRenderStage::DepthAndGBuffer )] = true;
									dispatchedGpu = true;
								}
							}
						}
						liveTelemetry_.lastVisCounters = visibilityBuffer_->gpuPipeline.readCounters();
					}
					recordWiredHookOutcome( visStage, dispatchedGpu );
				},
				visMode );
			if ( !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
			report.visibilityBufferWired = true;
			{
				auto& hasEnc = report.stageHasLiveGpuEncoder[static_cast<size_t>( visStage )];
				hasEnc = hasEnc || visibilityBuffer_->gpuInitialized;
			}
		}

		// 3. GiRadiance -> Spatiotemporal Denoiser + Dynamic 4DGS + Neural Radiance Cache (live GPU passes)
		if ( denoiser_ != nullptr ) {
			auto r = registerHook(
				engine::render::EngineRenderStage::GiRadiance,
				engine::render::FrontierSubsystemKind::SpatiotemporalDenoiser, "Frontier.Denoiser",
				[this]( const engine::render::EngineFrameContext& ctx ) noexcept {
					if ( denoiser_ == nullptr ) {
						return;
					}
					bool dispatchedGpu = false;
					if ( denoiser_->gpuInitialized && ctx.graphExec != nullptr &&
						 ctx.graphExec->commandBuffer != nil ) {
						id<MTLTexture> giTex = ctx.texture( ctx.hGiRadiance );
						id<MTLTexture> depthTex = ctx.texture( ctx.hDepth );
						id<MTLTexture> gbufBTex = ctx.texture( ctx.hGBufferB );
						if ( giTex != nil && depthTex != nil && gbufBTex != nil ) {
							engine::render::denoising::DenoiserCameraFrame cam{};
							cam.prevViewProj = ctx.prevViewProj;
							cam.currInvViewProj = ctx.invViewProj;
							cam.cameraPos = ctx.camera.position.raw();
							cam.prevCameraPos = ctx.camera.position.raw();
							dispatchedGpu = denoiser_->gpuEngine.encodeFrameGiDenoise(
								ctx.graphExec->commandBuffer, giTex, depthTex, gbufBTex, cam,
								ctx.graphExec->resources, false, !ctx.graphExec->deferEndSync );
						}
						liveTelemetry_.lastDenoiserCounters = denoiser_->gpuEngine.readCounters();
					}
					recordWiredHookOutcome( engine::render::EngineRenderStage::GiRadiance, dispatchedGpu );
				} );
			if ( !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
			report.denoiserWired = true;
			{
				auto& hasEnc =
					report.stageHasLiveGpuEncoder[static_cast<size_t>( engine::render::EngineRenderStage::GiRadiance )];
				hasEnc = hasEnc || denoiser_->gpuInitialized;
			}
		}

		if ( dynamic4DGS_ != nullptr ) {
			auto r = registerHook(
				engine::render::EngineRenderStage::GiRadiance,
				engine::render::FrontierSubsystemKind::Dynamic4DGS, "Frontier.Dynamic4DGS",
				[this]( const engine::render::EngineFrameContext& ctx ) noexcept {
					if ( dynamic4DGS_ == nullptr ) {
						return;
					}
					dynamic4DGS_->cpuEngine.advancePlayback( static_cast<float>( ctx.dtSec ) );
					liveTelemetry_.last4DGSPlaybackSec = dynamic4DGS_->cpuEngine.playbackTimeSec();
					bool dispatchedGpu = false;
					if ( dynamic4DGS_->gpuInitialized && dynamic4DGS_->gpuEngine.uploadedGaussianCount() > 0u &&
						 ctx.graphExec != nullptr && ctx.graphExec->commandBuffer != nil ) {
						engine::render::neural::Dynamic4DGSUniforms u{};
						u.viewProj = ctx.viewProj;
						const simd_float3 camCm = ctx.camera.positionCm();
						u.cameraPosAndTime =
							simd_make_float4( camCm.x, camCm.y, camCm.z, liveTelemetry_.last4DGSPlaybackSec );
						u.viewportAndDepthEps = simd_make_float4(
							static_cast<float>( ctx.graphExec->renderWidth ),
							static_cast<float>( ctx.graphExec->renderHeight ), 1e-4f, 0.3f );
						const simd_float3 sunDir = simd_length( ctx.camera.sunDirection ) > 1e-4f
													   ? simd_normalize( ctx.camera.sunDirection )
													   : simd_make_float3( 0.4f, 0.3f, 0.8660254f );
						u.lightDirAndMinAlpha = simd_make_float4( sunDir.x, sunDir.y, sunDir.z, 0.004f );
						u.lightColorAndEarlyOut = simd_make_float4( 1.0f, 0.96f, 0.90f, 0.005f );
						u.ambientColorAndMaxAlpha = simd_make_float4( 0.15f, 0.18f, 0.22f, 0.99f );
						u.gaussianCount = dynamic4DGS_->gpuEngine.uploadedGaussianCount();
						dispatchedGpu =
							dynamic4DGS_->gpuEngine.encode4DGSPass( ctx.graphExec->commandBuffer, u );
					}
					recordWiredHookOutcome( engine::render::EngineRenderStage::GiRadiance, dispatchedGpu );
				} );
			if ( !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
			report.dynamic4DGSWired = true;
			{
				auto& hasEnc =
					report.stageHasLiveGpuEncoder[static_cast<size_t>( engine::render::EngineRenderStage::GiRadiance )];
				hasEnc = hasEnc || dynamic4DGS_->gpuInitialized;
			}
		}

		if ( neuralRadianceCache_ != nullptr ) {
			auto r = registerHook(
				engine::render::EngineRenderStage::GiRadiance,
				engine::render::FrontierSubsystemKind::NeuralRadianceCache, "Frontier.NeuralRadianceCache",
				[this]( const engine::render::EngineFrameContext& ctx ) {
					if ( neuralRadianceCache_ == nullptr ) {
						return;
					}
					bool dispatchedGpu = false;
					if ( neuralRadianceCache_->gpuInitialized ) {
						if ( ctx.graphExec != nullptr && ctx.graphExec->commandBuffer != nil ) {
							neuralRadianceCache_->gpuEngine.encodeInference(
								ctx.graphExec->commandBuffer, ctx.graphExec->renderWidth,
								ctx.graphExec->renderHeight, false );
							dispatchedGpu = true;
						}
						liveTelemetry_.lastNrcStepIndex = neuralRadianceCache_->gpuEngine.stepIndex();
						liveTelemetry_.lastNrcBatchMse = neuralRadianceCache_->gpuEngine.lastBatchMse();
					}
					recordWiredHookOutcome( engine::render::EngineRenderStage::GiRadiance, dispatchedGpu );
				} );
			if ( !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
			report.neuralRadianceCacheWired = true;
			{
				auto& hasEnc =
					report.stageHasLiveGpuEncoder[static_cast<size_t>( engine::render::EngineRenderStage::GiRadiance )];
				hasEnc = hasEnc || neuralRadianceCache_->gpuInitialized;
			}
		}

		// 4. CoupledOitVfx -> Coupled OIT GPU VFX + Volumetric Beams & Fluid Decals (live GPU compute when active)
		if ( coupledOitVfx_ != nullptr ) {
			auto r = registerHook(
				engine::render::EngineRenderStage::CoupledOitVfx,
				engine::render::FrontierSubsystemKind::CoupledOitVfx, "Frontier.CoupledOitVfx",
				[this]( const engine::render::EngineFrameContext& ctx ) noexcept {
					if ( coupledOitVfx_ == nullptr ) {
						return;
					}
					bool dispatchedGpu = false;
					if ( coupledOitVfx_->gpuInitialized ) {
						if ( ctx.graphExec != nullptr && ctx.graphExec->commandBuffer != nil ) {
							engine::vfx::frontier::FrontierRenderUniforms u{};
							u.viewProj = ctx.viewProj;
							u.lightViewProj = ctx.viewProj;
							const simd_float3 fwd = simd_length( ctx.camera.forward ) > 1e-4f
														? simd_normalize( ctx.camera.forward )
														: simd_make_float3( 1.0f, 0.0f, 0.0f );
							const simd_float3 upRef = simd_length( ctx.camera.up ) > 1e-4f
														  ? simd_normalize( ctx.camera.up )
														  : simd_make_float3( 0.0f, 0.0f, 1.0f );
							simd_float3 right = simd_cross( fwd, upRef );
							right = simd_length( right ) > 1e-4f ? simd_normalize( right )
																 : simd_make_float3( 0.0f, 1.0f, 0.0f );
							const simd_float3 up = simd_normalize( simd_cross( right, fwd ) );
							const simd_float3 camPos = ctx.camera.position.raw();
							const float halfFovRad =
								ctx.camera.verticalFov.raw() * ( 3.14159265358979323846f / 360.0f );
							const float tanHalfFov = std::tan( std::clamp( halfFovRad, 0.05f, 1.45f ) );
							const float aspect =
								static_cast<float>( std::max<uint32_t>( ctx.graphExec->renderWidth, 1u ) ) /
								static_cast<float>( std::max<uint32_t>( ctx.graphExec->renderHeight, 1u ) );
							u.camRightAndFov = simd_make_float4( right.x, right.y, right.z, tanHalfFov );
							u.camUpAndAspect = simd_make_float4( up.x, up.y, up.z, aspect );
							u.camForwardAndNear = simd_make_float4(
								fwd.x, fwd.y, fwd.z, std::max( ctx.camera.nearPlane.raw(), 0.01f ) );
							u.camPosAndFar = simd_make_float4(
								camPos.x, camPos.y, camPos.z, std::max( ctx.camera.farPlane.raw(), 1.0f ) );
							const simd_float3 sunDir = simd_length( ctx.camera.sunDirection ) > 1e-4f
														   ? simd_normalize( ctx.camera.sunDirection )
														   : simd_make_float3( 0.4f, 0.3f, 0.8660254f );
							const simd_float3 lRef =
								( std::fabs( sunDir.z ) < 0.9f ) ? simd_make_float3( 0.0f, 0.0f, 1.0f )
																 : simd_make_float3( 1.0f, 0.0f, 0.0f );
							const simd_float3 lRight = simd_normalize( simd_cross( lRef, sunDir ) );
							const simd_float3 lUp = simd_normalize( simd_cross( sunDir, lRight ) );
							u.lightRightAndNear = simd_make_float4( lRight.x, lRight.y, lRight.z, 0.1f );
							u.lightUpAndFar = simd_make_float4( lUp.x, lUp.y, lUp.z, 50.0f );
							u.sunColorAndIntensity = simd_make_float4( 1.0f, 0.96f, 0.90f, 1.0f );
							coupledOitVfx_->gpuPipeline.encodeDomAndWboit(
								ctx.graphExec->commandBuffer, u, nil, nil, true );
							dispatchedGpu = true;
						}
						liveTelemetry_.lastCoupledVfxStats = coupledOitVfx_->gpuPipeline.readStats();
					}
					recordWiredHookOutcome( engine::render::EngineRenderStage::CoupledOitVfx, dispatchedGpu );
				} );
			if ( !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
			report.coupledOitVfxWired = true;
			{
				auto& hasEnc = report.stageHasLiveGpuEncoder[static_cast<size_t>(
					engine::render::EngineRenderStage::CoupledOitVfx )];
				hasEnc = hasEnc || coupledOitVfx_->gpuInitialized;
			}
		}

		if ( volumetricBeams_ != nullptr ) {
			auto r = registerHook(
				engine::render::EngineRenderStage::CoupledOitVfx,
				engine::render::FrontierSubsystemKind::VolumetricBeams, "Frontier.VolumetricBeams",
				[this]( const engine::render::EngineFrameContext& ctx ) {
					if ( volumetricBeams_ == nullptr ) {
						return;
					}
					volumetricBeams_->cpuSystem.step( static_cast<float>( ctx.dtSec ) );
					bool dispatchedGpu = false;
					if ( volumetricBeams_->gpuInitialized && volumetricBeams_->gpuEngine.isEnabled() ) {
						volumetricBeams_->gpuEngine.uploadFromSystem( volumetricBeams_->cpuSystem );
						if ( ctx.graphExec != nullptr && ctx.graphExec->commandBuffer != nil ) {
							const uint32_t beamCnt =
								static_cast<uint32_t>( volumetricBeams_->cpuSystem.beams().size() );
							const uint32_t lightCnt =
								static_cast<uint32_t>( volumetricBeams_->cpuSystem.lightningSegments().size() );
							const uint32_t domeCnt =
								static_cast<uint32_t>( volumetricBeams_->cpuSystem.forcefieldDomes().size() );
							const uint32_t rippleCnt =
								static_cast<uint32_t>( volumetricBeams_->cpuSystem.forcefieldRipples().size() );
							const uint32_t decalCnt = static_cast<uint32_t>(
								volumetricBeams_->cpuSystem.decalRing().activeSpan().size() );
							const uint32_t shockCnt =
								static_cast<uint32_t>( volumetricBeams_->cpuSystem.shockwaves().size() );
							const uint32_t hazeCnt =
								static_cast<uint32_t>( volumetricBeams_->cpuSystem.thermalHazeVolumes().size() );
							if ( ( beamCnt + lightCnt + domeCnt + decalCnt + shockCnt + hazeCnt ) > 0u ) {
								const uint32_t w = std::max<uint32_t>(
									1u, std::min( ctx.graphExec->renderWidth, volumetricBeams_->gpuEngine.width() ) );
								const uint32_t h = std::max<uint32_t>(
									1u, std::min( ctx.graphExec->renderHeight, volumetricBeams_->gpuEngine.height() ) );
								const simd_float3 fwd = simd_length( ctx.camera.forward ) > 1.0e-4f
															? simd_normalize( ctx.camera.forward )
															: simd_make_float3( 1.0f, 0.0f, 0.0f );
								const simd_float3 upRef = simd_length( ctx.camera.up ) > 1.0e-4f
															  ? simd_normalize( ctx.camera.up )
															  : simd_make_float3( 0.0f, 0.0f, 1.0f );
								simd_float3 right = simd_cross( fwd, upRef );
								right = simd_length( right ) > 1.0e-4f ? simd_normalize( right )
																	   : simd_make_float3( 0.0f, 1.0f, 0.0f );
								const simd_float3 up = simd_normalize( simd_cross( right, fwd ) );
								const float halfFovRad =
									ctx.camera.verticalFov.raw() * ( 3.14159265358979323846f / 360.0f );
								const float tanHalfFov = std::tan( std::clamp( halfFovRad, 0.05f, 1.45f ) );
								const uint32_t frameIdx =
									( ctx.uniforms != nullptr ) ? ctx.uniforms->frameIndex : 0u;
								engine::render::vfx::VfxFrameUniforms u{};
								u.dimsAndFlags = simd_make_uint4(
									w, h, 0u,
									static_cast<uint32_t>( volumetricBeams_->cpuSystem.speciesTable().size() ) );
								u.countsA = simd_make_uint4( beamCnt, lightCnt, domeCnt, rippleCnt );
								u.countsB = simd_make_uint4( decalCnt, shockCnt, hazeCnt, frameIdx );
								const simd_float3 camPos = ctx.camera.position.raw();
								u.camPosAndTanFov = simd_make_float4( camPos.x, camPos.y, camPos.z, tanHalfFov );
								u.camForwardAsp =
									simd_make_float4( fwd.x, fwd.y, fwd.z, float( w ) / float( h ) );
								u.camRightTime = simd_make_float4(
									right.x, right.y, right.z, volumetricBeams_->cpuSystem.simTimeSec() );
								u.camUpMaxDist =
									simd_make_float4( up.x, up.y, up.z, std::max( 1.0f, ctx.camera.farPlane.raw() ) );
								if ( beamCnt > 0u || lightCnt > 0u ) {
									volumetricBeams_->gpuEngine.encodeBeamsAndLightning(
										ctx.graphExec->commandBuffer, u );
									dispatchedGpu = true;
								}
								if ( domeCnt > 0u ) {
									volumetricBeams_->gpuEngine.encodeForcefields(
										ctx.graphExec->commandBuffer, u );
									dispatchedGpu = true;
								}
								if ( decalCnt > 0u ) {
									volumetricBeams_->gpuEngine.encodeFluidDecals(
										ctx.graphExec->commandBuffer, u );
									dispatchedGpu = true;
								}
								if ( shockCnt > 0u || hazeCnt > 0u ) {
									volumetricBeams_->gpuEngine.encodeShockwavesAndHeatHaze(
										ctx.graphExec->commandBuffer, u );
									dispatchedGpu = true;
								}
							}
						}
					}
					liveTelemetry_.lastVolumetricVfxTimeSec = volumetricBeams_->cpuSystem.simTimeSec();
					recordWiredHookOutcome( engine::render::EngineRenderStage::CoupledOitVfx, dispatchedGpu );
				} );
			if ( !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
			report.volumetricBeamsWired = true;
			{
				auto& hasEnc = report.stageHasLiveGpuEncoder[static_cast<size_t>(
					engine::render::EngineRenderStage::CoupledOitVfx )];
				hasEnc = hasEnc || ( volumetricBeams_->gpuInitialized && volumetricBeams_->gpuEngine.isEnabled() );
			}
		}

		// 5. CinemaOptics -> REAL ReplaceBuiltin Wave-Optics Lenses & Photochemical Sensor + Glint/VRS
		if ( waveOpticsLenses_ != nullptr ) {
			const bool replaceOptics = waveOpticsLenses_->gpuInitialized;
			const auto optMode = replaceOptics ? engine::render::FrontierStageHookMode::ReplaceBuiltin
											   : engine::render::FrontierStageHookMode::AugmentAfterBuiltin;
			auto r = registerHook(
				engine::render::EngineRenderStage::CinemaOptics,
				engine::render::FrontierSubsystemKind::WaveOpticsLenses, "Frontier.WaveOpticsLenses",
				[this, replaceOptics]( const engine::render::EngineFrameContext& ctx ) noexcept {
					if ( waveOpticsLenses_ == nullptr ) {
						return;
					}
					liveTelemetry_.lastWaveOpticsExposure = ctx.camera.exposure;
					bool dispatchedGpu = false;
					if ( replaceOptics && waveOpticsLenses_->gpuInitialized && ctx.graphExec != nullptr &&
						 ctx.graphExec->commandBuffer != nil ) {
						id<MTLTexture> hdrIn = ctx.texture( ctx.hHdrScene );
						id<MTLTexture> opticsOut = ctx.texture( ctx.hOpticsHdr );
						if ( hdrIn != nil && opticsOut != nil ) {
							auto u = engine::camera::cinema_frontier::makeDefaultDarkroomPhotochemUniforms(
								waveOpticsLenses_->config );
							u.timeSec = static_cast<float>( ctx.elapsedSec );
							u.frameIndex = ( ctx.uniforms != nullptr ) ? ctx.uniforms->frameIndex : 0u;
							u.exposureGain = std::max( ctx.camera.exposure, 1e-3f );
							u.frameDurationMs =
								( ctx.dtSec > 0.0 ) ? static_cast<float>( ctx.dtSec * 1000.0 ) : 16.6667f;
							if ( waveOpticsLenses_->gpuEngine.encodeFrameTextureOptics(
									 ctx.graphExec->commandBuffer, hdrIn, opticsOut, u, ctx.graphExec->resources, true,
									 !ctx.graphExec->deferEndSync ) ) {
								ctx.markAttachmentWritten( ctx.hOpticsHdr );
								liveTelemetry_.stageReplacedBuiltin[static_cast<size_t>(
									engine::render::EngineRenderStage::CinemaOptics )] = true;
								dispatchedGpu = true;
							}
						}
					}
					recordWiredHookOutcome( engine::render::EngineRenderStage::CinemaOptics, dispatchedGpu );
				},
				optMode );
			if ( !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
			report.waveOpticsLensesWired = true;
			{
				auto& hasEnc = report.stageHasLiveGpuEncoder[static_cast<size_t>(
					engine::render::EngineRenderStage::CinemaOptics )];
				hasEnc = hasEnc || waveOpticsLenses_->gpuInitialized;
			}
		}

		if ( glintPolarizedVrs_ != nullptr ) {
			auto r = registerHook(
				engine::render::EngineRenderStage::CinemaOptics,
				engine::render::FrontierSubsystemKind::GlintPolarizedVrs, "Frontier.GlintPolarizedVrs",
				[this]( const engine::render::EngineFrameContext& ctx ) {
					if ( glintPolarizedVrs_ == nullptr ) {
						return;
					}
					bool dispatchedGpu = false;
					if ( glintPolarizedVrs_->gpuInitialized && ctx.graphExec != nullptr &&
						 ctx.graphExec->commandBuffer != nil ) {
						glintPolarizedVrs_->gpuEngine.encodeVrsClassify( ctx.graphExec->commandBuffer );
						dispatchedGpu = true;
					}
					recordWiredHookOutcome( engine::render::EngineRenderStage::CinemaOptics, dispatchedGpu );
				} );
			if ( !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
			report.glintPolarizedVrsWired = true;
			{
				auto& hasEnc = report.stageHasLiveGpuEncoder[static_cast<size_t>(
					engine::render::EngineRenderStage::CinemaOptics )];
				hasEnc = hasEnc || glintPolarizedVrs_->gpuInitialized;
			}
		}

		// 6. TaaAndUpscale -> REAL ReplaceBuiltin MetalFX Temporal / Spatial / Compute Upscaler!
		//    Consumes live OptHdr/HdrScene + Depth + Motion attachments and writes directly into
		//    hTaaOutput (handling cut/FOV/resize invalidation and odd dimensions cleanly!).
		if ( metalFxAndTlas_ != nullptr && metalFxAndTlas_->enableUpscalerHook ) {
			const bool replaceTaa = metalFxAndTlas_->gpuPipelineInitialized;
			const auto mfxMode = replaceTaa ? engine::render::FrontierStageHookMode::ReplaceBuiltin
											: engine::render::FrontierStageHookMode::AugmentAfterBuiltin;
			auto r = registerHook(
				engine::render::EngineRenderStage::TaaAndUpscale,
				engine::render::FrontierSubsystemKind::MetalFxUpscaling, "Frontier.MetalFxUpscaling",
				[this, replaceTaa]( const engine::render::EngineFrameContext& ctx ) noexcept {
					if ( metalFxAndTlas_ == nullptr ) {
						return;
					}
					const uint32_t frameIdx = ( ctx.uniforms != nullptr ) ? ctx.uniforms->frameIndex : 0u;
					liveTelemetry_.lastJitterPx = metalFxAndTlas_->pipeline.jitterPxForFrame( frameIdx );
					liveTelemetry_.lastMipLodBias = metalFxAndTlas_->pipeline.currentMipLodBias();
					bool dispatchedGpu = false;
					if ( replaceTaa && metalFxAndTlas_->gpuPipelineInitialized && ctx.graphExec != nullptr &&
						 ctx.graphExec->commandBuffer != nil ) {
						const auto* curRenderer = activeFrameRenderer();
						const auto srcH =
							( curRenderer != nullptr && curRenderer->config().enableCinemaOptics )
								? ctx.hOpticsHdr
								: ctx.hHdrScene;
						id<MTLTexture> srcTex = ctx.texture( srcH );
						id<MTLTexture> depthTex = ctx.texture( ctx.hDepth );
						id<MTLTexture> motionTex = ctx.texture( ctx.hMotion );
						id<MTLTexture> outTex = ctx.texture( ctx.hTaaOutput );
						if ( srcTex != nil && depthTex != nil && motionTex != nil && outTex != nil ) {
							const uint32_t inW = static_cast<uint32_t>( srcTex.width );
							const uint32_t inH = static_cast<uint32_t>( srcTex.height );
							const uint32_t outW = static_cast<uint32_t>( outTex.width );
							const uint32_t outH = static_cast<uint32_t>( outTex.height );
							const bool dimsOrFmtMismatch =
								( metalFxAndTlas_->pipeline.inputWidth() != inW ) ||
								( metalFxAndTlas_->pipeline.inputHeight() != inH ) ||
								( metalFxAndTlas_->pipeline.outputWidth() != outW ) ||
								( metalFxAndTlas_->pipeline.outputHeight() != outH ) ||
								( metalFxAndTlas_->gpuFormats.colorFormat != srcTex.pixelFormat ) ||
								( metalFxAndTlas_->gpuFormats.depthFormat != depthTex.pixelFormat ) ||
								( metalFxAndTlas_->gpuFormats.motionFormat != motionTex.pixelFormat ) ||
								( metalFxAndTlas_->gpuFormats.outputFormat != outTex.pixelFormat );
							if ( dimsOrFmtMismatch && device_ != nil && metalFxAndTlas_->gpuLibrary != nil ) {
								engine::render::frontier::MetalFxTextureFormats newFmts = metalFxAndTlas_->gpuFormats;
								newFmts.colorFormat = srcTex.pixelFormat;
								newFmts.depthFormat = depthTex.pixelFormat;
								newFmts.motionFormat = motionTex.pixelFormat;
								newFmts.outputFormat = outTex.pixelFormat;
								std::string reinitErr{};
								if ( metalFxAndTlas_->pipeline.initializeGpu(
										 device_, metalFxAndTlas_->gpuLibrary, inW, inH, outW, outH,
										 metalFxAndTlas_->config, newFmts, &reinitErr ) ) {
									metalFxAndTlas_->gpuFormats = newFmts;
								}
							}
							engine::render::frontier::MetalFxAndFrameGenPipeline::UpscaleEncodeParams up{};
							up.colorTexture = srcTex;
							up.depthTexture = depthTex;
							up.motionTexture = motionTex;
							up.outputTexture = outTex;
							up.jitterPx = ctx.camera.jitterPx;
							// Convert UV motion (currUv - prevUv) to MetalFX pixel motion (prevPx - currPx).
							up.motionVectorScale =
								simd_make_float2( -static_cast<float>( inW ), -static_cast<float>( inH ) );
							up.preExposure = std::max( ctx.camera.exposure, 1e-3f );
							up.resetHistory = !ctx.historyValid;
							std::string mfxErr{};
							if ( metalFxAndTlas_->pipeline.encodeUpscale( ctx.graphExec->commandBuffer, up, &mfxErr ) ) {
								if ( !ctx.graphExec->deferEndSync && ctx.graphExec->resources != nullptr ) {
									ctx.graphExec->resources->encodeEventBarrierAndMarkSignaled(
										ctx.graphExec->commandBuffer );
								}
								ctx.markAttachmentWritten( ctx.hTaaOutput );
								liveTelemetry_.lastMetalFxBackend = metalFxAndTlas_->pipeline.lastUsedBackend();
								liveTelemetry_.metalFxDispatches += 1ull;
								liveTelemetry_.stageReplacedBuiltin[static_cast<size_t>(
									engine::render::EngineRenderStage::TaaAndUpscale )] = true;
								dispatchedGpu = true;
							}
						}
					}
					if ( metalFxAndTlas_->gpuPipelineInitialized ) {
						liveTelemetry_.lastFrameGenTelemetry =
							metalFxAndTlas_->pipeline.readQualityTelemetry( &metalFxAndTlas_->tlas );
					}
					recordWiredHookOutcome( engine::render::EngineRenderStage::TaaAndUpscale, dispatchedGpu );
				},
				mfxMode );
			if ( !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
			report.metalFxWired = true;
			{
				auto& hasEnc = report.stageHasLiveGpuEncoder[static_cast<size_t>(
					engine::render::EngineRenderStage::TaaAndUpscale )];
				hasEnc = hasEnc || metalFxAndTlas_->gpuPipelineInitialized;
			}
		}

		if ( checkerboardTaa_ != nullptr ) {
			const bool metalFxOwnsTaa = ( metalFxAndTlas_ != nullptr && metalFxAndTlas_->enableUpscalerHook &&
										  metalFxAndTlas_->gpuPipelineInitialized );
			const bool replaceTaa = checkerboardTaa_->gpuInitialized && !metalFxOwnsTaa;
			const auto cbMode = replaceTaa ? engine::render::FrontierStageHookMode::ReplaceBuiltin
										   : engine::render::FrontierStageHookMode::AugmentAfterBuiltin;
			auto r = registerHook(
				engine::render::EngineRenderStage::TaaAndUpscale,
				engine::render::FrontierSubsystemKind::CheckerboardTaa, "Frontier.CheckerboardTaa",
				[this, replaceTaa]( const engine::render::EngineFrameContext& ctx ) noexcept {
					if ( checkerboardTaa_ == nullptr ) {
						return;
					}
					const float frameMs =
						( ctx.dtSec > 0.0 ) ? static_cast<float>( ctx.dtSec * 1000.0 ) : 16.6667f;
					liveTelemetry_.lastCheckerboardDrs = checkerboardTaa_->drsController.update( frameMs );
					bool dispatchedGpu = false;
					if ( replaceTaa && checkerboardTaa_->gpuInitialized && ctx.graphExec != nullptr &&
						 ctx.graphExec->commandBuffer != nil ) {
						const auto* curRenderer = activeFrameRenderer();
						const auto srcH =
							( curRenderer != nullptr && curRenderer->config().enableCinemaOptics )
								? ctx.hOpticsHdr
								: ctx.hHdrScene;
						id<MTLTexture> srcTex = ctx.texture( srcH );
						id<MTLTexture> depthTex = ctx.texture( ctx.hDepth );
						id<MTLTexture> motionTex = ctx.texture( ctx.hMotion );
						id<MTLTexture> outTex = ctx.texture( ctx.hTaaOutput );
						if ( srcTex != nil && depthTex != nil && motionTex != nil && outTex != nil &&
							 ctx.nextHistoryColorTexture != nil && ctx.nextPrevDepthTexture != nil ) {
							const uint32_t tw = static_cast<uint32_t>( outTex.width );
							const uint32_t th = static_cast<uint32_t>( outTex.height );
							const uint32_t frameIdx = ( ctx.uniforms != nullptr ) ? ctx.uniforms->frameIndex : 0u;
							const auto cb = engine::render::taa::buildCheckerboardUniforms(
								checkerboardTaa_->config, tw, th, tw, th, tw, th, frameIdx & 1u, frameIdx,
								ctx.historyValid );
							if ( checkerboardTaa_->gpuRenderer.encodeFrameResolveToTarget(
									 ctx.graphExec->commandBuffer, cb, srcTex, depthTex, motionTex,
									 ctx.historyColorTexture, ctx.prevDepthTexture, outTex,
									 ctx.nextHistoryColorTexture, ctx.nextPrevDepthTexture, ctx.graphExec->resources,
									 true, !ctx.graphExec->deferEndSync ) ) {
								ctx.markAttachmentWritten( ctx.hTaaOutput );
								liveTelemetry_.stageReplacedBuiltin[static_cast<size_t>(
									engine::render::EngineRenderStage::TaaAndUpscale )] = true;
								dispatchedGpu = true;
							}
						}
					}
					recordWiredHookOutcome( engine::render::EngineRenderStage::TaaAndUpscale, dispatchedGpu );
				},
				cbMode );
			if ( !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
			report.checkerboardTaaWired = true;
			{
				auto& hasEnc = report.stageHasLiveGpuEncoder[static_cast<size_t>(
					engine::render::EngineRenderStage::TaaAndUpscale )];
				hasEnc = hasEnc || checkerboardTaa_->gpuInitialized;
			}
		}

		// 7. HdrGradingAndScopes -> REAL ReplaceBuiltin Master Gaffer/DI Color Finishing + Stylized/XR Modes
		if ( masterGafferAndDi_ != nullptr ) {
#if defined( __APPLE__ )
			const bool replaceGrading = masterGafferAndDi_->gpuInitialized;
#else
			const bool replaceGrading = false;
#endif
			const auto diMode = replaceGrading ? engine::render::FrontierStageHookMode::ReplaceBuiltin
											   : engine::render::FrontierStageHookMode::AugmentAfterBuiltin;
			auto r = registerHook(
				engine::render::EngineRenderStage::HdrGradingAndScopes,
				engine::render::FrontierSubsystemKind::MasterGafferAndDi, "Frontier.MasterGafferAndDi",
				[this, replaceGrading]( const engine::render::EngineFrameContext& ctx ) noexcept {
					if ( masterGafferAndDi_ == nullptr ) {
						return;
					}
					masterGafferAndDi_->cpuEngine.stepMovingHeads( static_cast<float>( ctx.dtSec ) );
					bool dispatchedGpu = false;
#if defined( __APPLE__ )
					if ( masterGafferAndDi_->gpuInitialized ) {
						masterGafferAndDi_->gpuEngine.uploadFromHost( masterGafferAndDi_->cpuEngine );
						if ( replaceGrading && ctx.graphExec != nullptr && ctx.graphExec->commandBuffer != nil ) {
							const auto* curRenderer = activeFrameRenderer();
							const auto srcH =
								( curRenderer != nullptr && curRenderer->config().enableTaaAndUpscale )
									? ctx.hTaaOutput
									: ( ( curRenderer != nullptr && curRenderer->config().enableCinemaOptics )
											? ctx.hOpticsHdr
											: ctx.hHdrScene );
							id<MTLTexture> hdrIn = ctx.texture( srcH );
							id<MTLTexture> ldrOut = ctx.texture( ctx.hLdrPresent );
							if ( hdrIn != nil && ldrOut != nil ) {
								auto u = engine::render::lighting::cinema_frontier::makeNeutralDiGradeUniforms(
									masterGafferAndDi_->config, static_cast<uint32_t>( ldrOut.width ),
									static_cast<uint32_t>( ldrOut.height ) );
								u.globalExposureEv = std::log2( std::max( ctx.camera.exposure, 1e-4f ) );
								u.windowCount = static_cast<uint32_t>(
									masterGafferAndDi_->cpuEngine.powerWindows().size() );
								u.qualifierCount = static_cast<uint32_t>(
									masterGafferAndDi_->cpuEngine.chromaQualifiers().size() );
								if ( masterGafferAndDi_->gpuEngine.encodeDiGradeFrameTexture(
										 ctx.graphExec->commandBuffer, hdrIn, ldrOut, u, ctx.graphExec->resources, true,
										 !ctx.graphExec->deferEndSync ) ) {
									ctx.markAttachmentWritten( ctx.hLdrPresent );
									liveTelemetry_.stageReplacedBuiltin[static_cast<size_t>(
										engine::render::EngineRenderStage::HdrGradingAndScopes )] = true;
									dispatchedGpu = true;
								}
							}
						}
					}
#endif
					liveTelemetry_.lastMasterGafferPracticals =
						static_cast<uint32_t>( masterGafferAndDi_->cpuEngine.practicals().size() );
					recordWiredHookOutcome( engine::render::EngineRenderStage::HdrGradingAndScopes,
											dispatchedGpu );
				},
				diMode );
			if ( !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
			report.masterGafferAndDiWired = true;
#if defined( __APPLE__ )
			{
				auto& hasEnc = report.stageHasLiveGpuEncoder[static_cast<size_t>(
					engine::render::EngineRenderStage::HdrGradingAndScopes )];
				hasEnc = hasEnc || masterGafferAndDi_->gpuInitialized;
			}
#endif
		}

		if ( stylizedAndXrModes_ != nullptr ) {
			auto r = registerHook(
				engine::render::EngineRenderStage::HdrGradingAndScopes,
				engine::render::FrontierSubsystemKind::StylizedAndXrModes, "Frontier.StylizedAndXrModes",
				[this]( const engine::render::EngineFrameContext& ctx ) noexcept {
					if ( stylizedAndXrModes_ == nullptr ) {
						return;
					}
					liveTelemetry_.lastStylizedModesMask = stylizedAndXrModes_->enabledModesMask;
					bool dispatchedGpu = false;
					if ( stylizedAndXrModes_->gpuInitialized && ctx.graphExec != nullptr &&
						 ctx.graphExec->commandBuffer != nil &&
						 ( stylizedAndXrModes_->enabledModesMask & engine::render::modes::kRenderModeNpr ) != 0u ) {
						engine::render::modes::NprParamsGpu npr{};
						const uint32_t w = std::max<uint32_t>(
							1u, std::min( ctx.graphExec->renderWidth, stylizedAndXrModes_->config.renderWidth ) );
						const uint32_t h = std::max<uint32_t>(
							1u, std::min( ctx.graphExec->renderHeight, stylizedAndXrModes_->config.renderHeight ) );
						npr.dimsAndFlags = simd_make_uint4( w, h, 0u, 0u );
						const simd_float3 sunDir = simd_length( ctx.camera.sunDirection ) > 1.0e-4f
													   ? simd_normalize( ctx.camera.sunDirection )
													   : simd_make_float3( 0.4f, 0.3f, 0.8660254f );
						npr.lightDirAndRimThresh = simd_make_float4( sunDir.x, sunDir.y, sunDir.z, 0.5f );
						dispatchedGpu = stylizedAndXrModes_->gpuEngine.encodeNprPass(
							ctx.graphExec->commandBuffer, npr );
					}
					recordWiredHookOutcome( engine::render::EngineRenderStage::HdrGradingAndScopes,
											dispatchedGpu );
				} );
			if ( !r ) {
				return studioErr<FrontierWiringReport>( std::move( r ).error() );
			}
			report.stylizedAndXrWired = true;
			{
				auto& hasEnc = report.stageHasLiveGpuEncoder[static_cast<size_t>(
					engine::render::EngineRenderStage::HdrGradingAndScopes )];
				hasEnc = hasEnc ||
						 ( stylizedAndXrModes_->gpuInitialized &&
						   ( stylizedAndXrModes_->enabledModesMask & engine::render::modes::kRenderModeNpr ) != 0u );
			}
		}

		report.stageBindings = renderer->frontierStageBindings();
		report.registeredHookCount = static_cast<uint32_t>( ownedStageHooks_.size() );
		report.boundStageCount = report.stageBindings.boundStageCount;
		lastWiringReport_ = report;
		return studioOk<FrontierWiringReport>( report );
	}
#endif // __OBJC__
};

} // namespace engine::api
