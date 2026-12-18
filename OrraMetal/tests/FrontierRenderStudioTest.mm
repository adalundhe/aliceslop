// Live Verification Suite for Studio #10 (`FrontierRenderStudio`) &
// `EngineFrameRenderer` Frontier 16-Stage Pipeline Hookups:
//   - OrraMetal/Engine/API/FrontierRenderStudio.hpp
//   - OrraMetal/Engine/Config/API/frontier_render_studio_config.json
//   - OrraMetal/Engine/Render/EngineFrameRenderer.hpp
//
// Suites:
//   1. Strict Engine-only config load (`API/FrontierRenderStudio`), overrides & negative controls
//   2. `StudioErrorCode::NotInitialized` & `RenderFailure` negative controls
//   3. Zero-cost opt-in startup, offline `planFrame()`, & pure-CPU lazy `enable*()`
//   4. Live Metal device proof: `EngineFrameRenderer` Frontier hook API + full
//      `enableFrontierGpuPipeline()` + WaveOptics/MasterGaffer/VFX/Neural/Modes wiring +
//      live rendered frames + live `FrontierFrameTelemetry` + 0 steady-state allocs + teardown

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/API/FrontierRenderStudio.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <new>
#include <pthread.h>
#include <string>
#include <string_view>

namespace {

std::atomic<pthread_t> gTrackThread{ nullptr };
std::atomic<uint64_t> gAllocCount{ 0u };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	const pthread_t target = gTrackThread.load( std::memory_order_relaxed );
	if ( target != nullptr && pthread_equal( pthread_self(), target ) != 0 ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0u, std::memory_order_relaxed );
		gTrackThread.store( pthread_self(), std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackThread.store( nullptr, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

id<MTLTexture> makeOutputTex2D( id<MTLDevice> dev, uint32_t width, uint32_t height ) {
	MTLTextureDescriptor* desc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
														   width:width
														  height:height
													   mipmapped:NO];
	desc.storageMode = MTLStorageModeShared;
	desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
	return [dev newTextureWithDescriptor:desc];
}

// ============================================================================
// Suite 1: Strict Engine-Only Config Load, Positive Overrides & Negative Controls
// ============================================================================
void testStrictConfigAndNegativeControls() {
	using namespace engine::api;
	using namespace engine::core;

	ConfigRegistry reg;
	auto cfgRes = loadConfig<FrontierRenderStudioConfig>( reg );
	CHECK( static_cast<bool>( cfgRes ) );
	if ( cfgRes ) {
		const FrontierRenderStudioConfig& cfg = cfgRes.value();
		CHECK( cfg.schemaVersion == 1u );
		CHECK( cfg.defaultRenderWidth == 1920u );
		CHECK( cfg.defaultRenderHeight == 1080u );
		CHECK( cfg.defaultOutputWidth == 1920u );
		CHECK( cfg.defaultOutputHeight == 1080u );
		CHECK( cfg.defaultMaxGlintSamples == 65536u );
		CHECK( cfg.autoWireFrameRenderer );
		CHECK( cfg.compileMetalShadersStrict );

		// Strictly zero-cost startup defaults: every heavy optional slot defaults false.
		CHECK( !cfg.enableVisibilityBuffer );
		CHECK( !cfg.enableAsyncRenderGraph );
		CHECK( !cfg.enableMetalFxAndTlas );
		CHECK( !cfg.enableDenoiser );
		CHECK( !cfg.enableDynamic4DGS );
		CHECK( !cfg.enableRenderGraph );
		CHECK( !cfg.enableFrameSyncRing );
		CHECK( !cfg.enableFramePacer );
		CHECK( !cfg.enableFrameRenderer );
		CHECK( !cfg.enableCheckerboardTaa );
		CHECK( !cfg.enableHiZPyramid );
		CHECK( !cfg.enableNeuralRadianceCache );
		CHECK( !cfg.enableNeuralTextureCompression );
		CHECK( !cfg.enableStylizedAndXrModes );
		CHECK( !cfg.enableGlintPolarizedVrs );
		CHECK( !cfg.enableCoupledOitVfx );
		CHECK( !cfg.enableVolumetricBeams );
		CHECK( !cfg.enableWaveOpticsLenses );
		CHECK( !cfg.enableMasterGafferAndDi );
	}

	// Positive overrides
	{
		ConfigRegistry ovReg;
		ovReg.setEngineOverrideJson(
			"API/FrontierRenderStudio",
			R"({"default_render_width": 1280, "default_render_height": 720, "default_output_width": 2560, "default_output_height": 1440, "auto_wire_frame_renderer": false})" );
		auto ovRes = loadConfig<FrontierRenderStudioConfig>( ovReg );
		CHECK( static_cast<bool>( ovRes ) );
		if ( ovRes ) {
			CHECK( ovRes.value().defaultRenderWidth == 1280u );
			CHECK( ovRes.value().defaultRenderHeight == 720u );
			CHECK( ovRes.value().defaultOutputWidth == 2560u );
			CHECK( ovRes.value().defaultOutputHeight == 1440u );
			CHECK( !ovRes.value().autoWireFrameRenderer );
		}
	}

	// Negative controls: UnknownKey, RangeViolation (bounds & cross-field), SchemaVersionMismatch, ParseError
	{
		ConfigRegistry negReg;
		negReg.setEngineOverrideJson( "API/FrontierRenderStudio", R"({"unknown_render_flag": true})" );
		auto rUnknown = loadConfig<FrontierRenderStudioConfig>( negReg );
		CHECK( !static_cast<bool>( rUnknown ) );
		CHECK( rUnknown.error().code == ConfigErrorCode::UnknownKey );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/FrontierRenderStudio", R"({"default_render_width": 16})" );
		auto rLowBound = loadConfig<FrontierRenderStudioConfig>( negReg );
		CHECK( !static_cast<bool>( rLowBound ) );
		CHECK( rLowBound.error().code == ConfigErrorCode::RangeViolation );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson(
			"API/FrontierRenderStudio",
			R"({"default_render_width": 1920, "default_output_width": 1280})" );
		auto rOutLessThanIn = loadConfig<FrontierRenderStudioConfig>( negReg );
		CHECK( !static_cast<bool>( rOutLessThanIn ) );
		CHECK( rOutLessThanIn.error().code == ConfigErrorCode::RangeViolation );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/FrontierRenderStudio", R"({"schema_version": 99})" );
		auto rSchema = loadConfig<FrontierRenderStudioConfig>( negReg );
		CHECK( !static_cast<bool>( rSchema ) );
		CHECK( rSchema.error().code == ConfigErrorCode::SchemaVersionMismatch );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/FrontierRenderStudio", R"({"default_render_width": NaN})" );
		auto rParse = loadConfig<FrontierRenderStudioConfig>( negReg );
		CHECK( !static_cast<bool>( rParse ) );
		CHECK( rParse.error().code == ConfigErrorCode::ParseError );

		// FrontierRenderStudio::initialize() must surface ConfigFailure cleanly.
		FrontierRenderStudio badStudio;
		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/FrontierRenderStudio", R"({"default_max_glint_samples": 1})" );
		auto initRes = badStudio.initialize( negReg );
		CHECK( !static_cast<bool>( initRes ) );
		CHECK( initRes.error().code == StudioErrorCode::ConfigFailure );
		CHECK( !badStudio.isInitialized() );
	}

	std::cout << "[PASS] 1. Strict Engine-only FrontierRenderStudio config & negative controls\n";
}

// ============================================================================
// Suite 2: `NotInitialized` & `RenderFailure` Error-Path Verification
// ============================================================================
void testErrorCodesAndPreconditions() {
	using namespace engine::api;
	using namespace engine::core;

	FrontierRenderStudio uninit;
	CHECK( !uninit.isInitialized() );
	CHECK( uninit.enableVisibilityBuffer().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableAsyncRenderGraph().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableMetalFxAndTlas().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableDenoiser().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableDynamic4DGS().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableRenderGraph().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableFrameSyncRing().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableFramePacer().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableFrameRenderer().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableCheckerboardTaa().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableHiZPyramid().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableNeuralRadianceCache().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableNeuralTextureCompression().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableStylizedAndXrModes().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableGlintPolarizedVrs().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableCoupledOitVfx().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableVolumetricBeams().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableWaveOpticsLenses().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableMasterGafferAndDi().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.planFrame().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.attachMetalDevice( nil ).error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.wireIntoFrameRenderer().error().code == StudioErrorCode::NotInitialized );
	CHECK( uninit.enableFrontierGpuPipeline( nil ).error().code == StudioErrorCode::NotInitialized );

	// After CPU-only initialize(), Metal-requiring operations must return RenderFailure cleanly.
	ConfigRegistry reg;
	FrontierRenderStudio studio;
	CHECK( static_cast<bool>( studio.initialize( reg ) ) );
	CHECK( studio.attachMetalDevice( nil ).error().code == StudioErrorCode::RenderFailure );
	CHECK( studio.enableFrameRenderer().error().code == StudioErrorCode::RenderFailure );
	CHECK( studio.enableFrameSyncRing().error().code == StudioErrorCode::RenderFailure );
	CHECK( studio.enableHiZPyramid().error().code == StudioErrorCode::RenderFailure );
	CHECK( studio.wireIntoFrameRenderer().error().code == StudioErrorCode::RenderFailure );
	CHECK( studio.enableFrontierGpuPipeline( nil ).error().code == StudioErrorCode::RenderFailure );

	// Invalid upscale ratio (output < input) must return RenderFailure without populating slot.
	auto badRatio = studio.enableMetalFxAndTlas( 1920u, 1080u, 640u, 360u );
	CHECK( !static_cast<bool>( badRatio ) );
	CHECK( badRatio.error().code == StudioErrorCode::RenderFailure );
	CHECK( !studio.hasMetalFxAndTlas() );

	studio.shutdown();
	CHECK( !studio.isInitialized() );

	std::cout << "[PASS] 2. NotInitialized & RenderFailure precondition error controls\n";
}

// ============================================================================
// Suite 3: Zero-Cost Opt-In Startup & Pure-CPU Lazy `enable*()`
// ============================================================================
void testZeroCostOptInAndPureCpuLazyEnable() {
	using namespace engine::api;
	using namespace engine::core;

	ConfigRegistry reg;
	FrontierRenderStudio studio;
	CHECK( static_cast<bool>( studio.initialize( reg ) ) );
	CHECK( studio.isInitialized() );
	CHECK( !studio.hasMetalDevice() );

	// Proof of zero-cost opt-in startup: every single slot starts nullptr.
	CHECK( !studio.hasVisibilityBuffer() );
	CHECK( !studio.hasAsyncRenderGraph() );
	CHECK( !studio.hasMetalFxAndTlas() );
	CHECK( !studio.hasDenoiser() );
	CHECK( !studio.hasDynamic4DGS() );
	CHECK( !studio.hasRenderGraph() );
	CHECK( !studio.hasFrameSyncRing() );
	CHECK( !studio.hasFramePacer() );
	CHECK( !studio.hasFrameRenderer() );
	CHECK( !studio.hasCheckerboardTaa() );
	CHECK( !studio.hasHiZPyramid() );
	CHECK( !studio.hasNeuralRadianceCache() );
	CHECK( !studio.hasNeuralTextureCompression() );
	CHECK( !studio.hasStylizedAndXrModes() );
	CHECK( !studio.hasGlintPolarizedVrs() );
	CHECK( !studio.hasCoupledOitVfx() );
	CHECK( !studio.hasVolumetricBeams() );
	CHECK( !studio.hasWaveOpticsLenses() );
	CHECK( !studio.hasMasterGafferAndDi() );

	// Pure-C++20 offline RenderGraph frame plan works without a Metal device.
	auto planRes = studio.planFrame();
	CHECK( static_cast<bool>( planRes ) );
	if ( planRes ) {
		CHECK( planRes.value().compileReport.executedPassCount >= 10u );
		CHECK( planRes.value().aliasedSavingsRatio >= 1.0 );
	}

	// Lazy enable one slot at a time and prove sibling slots stay untouched!
	auto pacerRes = studio.enableFramePacer();
	CHECK( static_cast<bool>( pacerRes ) && studio.hasFramePacer() );
	CHECK( !studio.hasRenderGraph() && !studio.hasVisibilityBuffer() );

	CHECK( static_cast<bool>( studio.enableRenderGraph() ) && studio.hasRenderGraph() );
	CHECK( static_cast<bool>( studio.enableVisibilityBuffer() ) && studio.hasVisibilityBuffer() );
	CHECK( studio.visibilityBuffer()->residency.totalCapacity() > 0u );
	CHECK( !studio.visibilityBuffer()->gpuInitialized );

	CHECK( static_cast<bool>( studio.enableAsyncRenderGraph() ) && studio.hasAsyncRenderGraph() );
	CHECK( static_cast<bool>( studio.enableMetalFxAndTlas( 640u, 360u, 1280u, 720u ) ) &&
		   studio.hasMetalFxAndTlas() );
	CHECK( studio.metalFxAndTlas()->pipeline.inputWidth() == 640u );
	CHECK( studio.metalFxAndTlas()->pipeline.outputWidth() == 1280u );

	CHECK( static_cast<bool>( studio.enableDenoiser( 128u, 72u ) ) && studio.hasDenoiser() );
	CHECK( studio.denoiser()->cpuEngine.width() == 128u );
	CHECK( static_cast<bool>( studio.enableDynamic4DGS() ) && studio.hasDynamic4DGS() );
	CHECK( studio.dynamic4DGS()->cpuEngine.isEnabled() );

	CHECK( static_cast<bool>( studio.enableCheckerboardTaa( 1280u, 720u ) ) && studio.hasCheckerboardTaa() );
	CHECK( static_cast<bool>( studio.enableNeuralRadianceCache() ) && studio.hasNeuralRadianceCache() );
	CHECK( static_cast<bool>( studio.enableNeuralTextureCompression() ) &&
		   studio.hasNeuralTextureCompression() );
	CHECK( static_cast<bool>( studio.enableStylizedAndXrModes() ) && studio.hasStylizedAndXrModes() );
	CHECK( static_cast<bool>( studio.enableGlintPolarizedVrs() ) && studio.hasGlintPolarizedVrs() );
	CHECK( static_cast<bool>( studio.enableCoupledOitVfx() ) && studio.hasCoupledOitVfx() );
	CHECK( static_cast<bool>( studio.enableVolumetricBeams() ) && studio.hasVolumetricBeams() );
	CHECK( static_cast<bool>( studio.enableWaveOpticsLenses() ) && studio.hasWaveOpticsLenses() );
	CHECK( static_cast<bool>( studio.enableMasterGafferAndDi() ) && studio.hasMasterGafferAndDi() );

	// Clean teardown must reset every single slot to nullptr.
	studio.shutdown();
	CHECK( !studio.isInitialized() );
	CHECK( !studio.hasVisibilityBuffer() );
	CHECK( !studio.hasAsyncRenderGraph() );
	CHECK( !studio.hasMetalFxAndTlas() );
	CHECK( !studio.hasDenoiser() );
	CHECK( !studio.hasDynamic4DGS() );
	CHECK( !studio.hasRenderGraph() );
	CHECK( !studio.hasFramePacer() );
	CHECK( !studio.hasCheckerboardTaa() );
	CHECK( !studio.hasNeuralRadianceCache() );
	CHECK( !studio.hasNeuralTextureCompression() );
	CHECK( !studio.hasStylizedAndXrModes() );
	CHECK( !studio.hasGlintPolarizedVrs() );
	CHECK( !studio.hasCoupledOitVfx() );
	CHECK( !studio.hasVolumetricBeams() );
	CHECK( !studio.hasWaveOpticsLenses() );
	CHECK( !studio.hasMasterGafferAndDi() );

	std::cout << "[PASS] 3. Zero-cost opt-in startup & pure-CPU lazy enable*() + teardown\n";
}

// ============================================================================
// Suite 4: Live Metal Device — Full Frontier GPU Pipeline + 16-Stage Hook Wiring
// ============================================================================
void testLiveMetalPipelineAndFrameRendererWiring() {
	using namespace engine::api;
	using namespace engine::core;
	using namespace engine::render;

	id<MTLDevice> device = MTLCreateSystemDefaultDevice();
	if ( device == nil ) {
		std::cout << "[SKIP] 4. No live Metal device available on this host\n";
		return;
	}

	// 4A. Direct `EngineFrameRenderer` Frontier Hook Slot & Error Controls
	{
		EngineFrameRendererConfig smallCfg{};
		smallCfg.renderWidth = 256u;
		smallCfg.renderHeight = 144u;

		EngineFrameRenderer renderer;
		CHECK( static_cast<bool>( renderer.init( device, smallCfg ) ) );
		CHECK( renderer.totalFrontierStageHooks() == 0u );

		auto badStage = renderer.registerFrontierStageHook(
			EngineRenderStage::Count, FrontierSubsystemKind::Custom, "Invalid",
			[]( const EngineFrameContext& ) {} );
		CHECK( !static_cast<bool>( badStage ) );
		CHECK( badStage.error() == EngineFrameRendererError::InvalidStage );

		std::array<FrontierStageHookHandle, kEngineFrameMaxFrontierHooksPerStage> handles{};
		for ( uint32_t i = 0u; i < kEngineFrameMaxFrontierHooksPerStage; ++i ) {
			auto h = renderer.registerFrontierStageHook(
				EngineRenderStage::GpuVisibility, FrontierSubsystemKind::VisibilityBuffer, "HookSlot",
				[]( const EngineFrameContext& ) {} );
			CHECK( static_cast<bool>( h ) );
			if ( h ) {
				handles[i] = h.value();
			}
		}
		CHECK( renderer.frontierStageHookCount( EngineRenderStage::GpuVisibility ) ==
			   kEngineFrameMaxFrontierHooksPerStage );

		auto overflow = renderer.registerFrontierStageHook(
			EngineRenderStage::GpuVisibility, FrontierSubsystemKind::Custom, "Overflow",
			[]( const EngineFrameContext& ) {} );
		CHECK( !static_cast<bool>( overflow ) );
		CHECK( overflow.error() == EngineFrameRendererError::FrontierHookLimitExceeded );

		CHECK( renderer.unregisterFrontierStageHook( handles[1] ) );
		CHECK( !renderer.unregisterFrontierStageHook( handles[1] ) );
		CHECK( !renderer.hasFrontierStageHook( handles[1] ) );
		CHECK( renderer.frontierStageHookCount( EngineRenderStage::GpuVisibility ) ==
			   kEngineFrameMaxFrontierHooksPerStage - 1u );

		// Prove Frontier stage hook registration, inspection, bindings & unregistration
		// perform strictly 0 C++ heap allocations (inline fixed-size stage hook table).
		{
			ScopedZeroAllocProbe hookProbe;
			auto hProbe = renderer.registerFrontierStageHook(
				EngineRenderStage::GpuVisibility, FrontierSubsystemKind::VisibilityBuffer, "ZeroAllocHook",
				[]( const EngineFrameContext& ) {} );
			const FrontierStageBindings bSnap = renderer.frontierStageBindings();
			const FrontierFrameTelemetry tSnap = renderer.frontierTelemetry();
			FrontierStageHookInfo hInfo{};
			const bool inspected = hProbe ? renderer.inspectFrontierStageHook( hProbe.value(), hInfo ) : false;
			const bool removed = hProbe ? renderer.unregisterFrontierStageHook( hProbe.value() ) : false;
			const uint64_t hookAllocs = hookProbe.allocations();
			CHECK( hookAllocs == 0u );
			CHECK( static_cast<bool>( hProbe ) );
			CHECK( bSnap.totalRegisteredHooks == kEngineFrameMaxFrontierHooksPerStage );
			CHECK( tSnap.executedHookCount == 0u );
			CHECK( inspected && hInfo.active );
			CHECK( removed );
		}

		FrontierStageHookInfo info{};
		CHECK( renderer.inspectFrontierStageHook( handles[0], info ) );
		CHECK( info.active && info.stage == EngineRenderStage::GpuVisibility &&
			   info.subsystem == FrontierSubsystemKind::VisibilityBuffer );
		CHECK( std::string_view( info.label.data() ) == "HookSlot" );

		renderer.clearAllFrontierStageHooks();
		CHECK( renderer.totalFrontierStageHooks() == 0u );
		renderer.shutdown();
	}

	// 4B. Full `FrontierRenderStudio` Live Metal GPU Pipeline + Auto-Wiring + Frame Execution
	{
		ConfigRegistry reg;
		FrontierRenderStudio studio;
		CHECK( static_cast<bool>( studio.initialize( reg ) ) );

		EngineFrameRendererConfig compactRenderCfg{};
		compactRenderCfg.renderWidth = 256u;
		compactRenderCfg.renderHeight = 144u;

		auto bundleRes = studio.enableFrontierGpuPipeline( device, nil, &compactRenderCfg );
		if ( !bundleRes ) {
			std::cerr << "[ERROR] enableFrontierGpuPipeline failed: " << bundleRes.error().format() << "\n";
		}
		CHECK( static_cast<bool>( bundleRes ) );
		if ( !bundleRes ) {
			return;
		}

		CHECK( studio.hasMetalDevice() );
		CHECK( studio.hasVisibilityBuffer() && studio.visibilityBuffer()->gpuInitialized );
		CHECK( studio.hasAsyncRenderGraph() && studio.asyncRenderGraph()->gpuInitialized );
		CHECK( studio.hasMetalFxAndTlas() && studio.metalFxAndTlas()->gpuPipelineInitialized );
		CHECK( studio.hasDenoiser() && studio.denoiser()->gpuInitialized );
		CHECK( studio.hasDynamic4DGS() && studio.dynamic4DGS()->gpuInitialized );
		CHECK( studio.hasFrameRenderer() && studio.frameRenderer()->isInitialized() );

		// Verify the 5 core Frontier modules auto-wired onto their exact EngineRenderStage slots!
		const FrontierWiringReport& coreWire = bundleRes.value();
		CHECK( coreWire.asyncRenderGraphWired );
		CHECK( coreWire.unifiedTlasWired );
		CHECK( coreWire.visibilityBufferWired );
		CHECK( coreWire.denoiserWired );
		CHECK( coreWire.dynamic4DGSWired );
		CHECK( coreWire.metalFxWired );
		CHECK( coreWire.registeredHookCount == 6u );
		CHECK( coreWire.boundStageCount == 4u );
		CHECK( coreWire.stageBindings.hasSubsystem( EngineRenderStage::AsyncComputePrepass,
													FrontierSubsystemKind::AsyncRenderGraph ) );
		CHECK( coreWire.stageBindings.hasSubsystem( EngineRenderStage::AsyncComputePrepass,
													FrontierSubsystemKind::UnifiedTlas ) );
		CHECK( coreWire.stageBindings.hasSubsystem( EngineRenderStage::DepthAndGBuffer,
													FrontierSubsystemKind::VisibilityBuffer ) );
		CHECK( coreWire.stageBindings.hasSubsystem( EngineRenderStage::GiRadiance,
													FrontierSubsystemKind::SpatiotemporalDenoiser ) );
		CHECK( coreWire.stageBindings.hasSubsystem( EngineRenderStage::GiRadiance,
													FrontierSubsystemKind::Dynamic4DGS ) );
		CHECK( coreWire.stageBindings.hasSubsystem( EngineRenderStage::TaaAndUpscale,
													FrontierSubsystemKind::MetalFxUpscaling ) );

		// Enable Cinema Frontier (WaveOptics + MasterGaffer), WaveOptics VRS, Coupled OIT VFX,
		// Volumetric Beams, Stylized/XR Modes, Neural Radiance Cache, NTC, Checkerboard TAA,
		// Hi-Z Pyramid & FrameSyncRing on the live Metal device, then re-wire!
		auto rWave = studio.enableWaveOpticsLenses();
		CHECK( static_cast<bool>( rWave ) && studio.waveOpticsLenses()->gpuInitialized );
		auto rGaffer = studio.enableMasterGafferAndDi();
		CHECK( static_cast<bool>( rGaffer ) && studio.masterGafferAndDi()->gpuInitialized );
		auto rGlint = studio.enableGlintPolarizedVrs( 1024u );
		CHECK( static_cast<bool>( rGlint ) && studio.glintPolarizedVrs()->gpuInitialized );
		auto rOit = studio.enableCoupledOitVfx();
		CHECK( static_cast<bool>( rOit ) && studio.coupledOitVfx()->gpuInitialized );
		auto rBeams = studio.enableVolumetricBeams();
		CHECK( static_cast<bool>( rBeams ) && studio.volumetricBeams()->gpuInitialized );
		auto rModes = studio.enableStylizedAndXrModes( engine::render::modes::kRenderModeNpr );
		CHECK( static_cast<bool>( rModes ) && studio.stylizedAndXrModes()->gpuInitialized );
		auto rNrc = studio.enableNeuralRadianceCache();
		CHECK( static_cast<bool>( rNrc ) && studio.neuralRadianceCache()->gpuInitialized );
		auto rNtc = studio.enableNeuralTextureCompression();
		CHECK( static_cast<bool>( rNtc ) && studio.neuralTextureCompression()->shaderLibrary != nil );
		auto rCb = studio.enableCheckerboardTaa( 256u, 144u );
		CHECK( static_cast<bool>( rCb ) && studio.checkerboardTaa()->gpuInitialized );
		auto rHiZ = studio.enableHiZPyramid();
		CHECK( static_cast<bool>( rHiZ ) && studio.hasHiZPyramid() );
		auto rSync = studio.enableFrameSyncRing();
		CHECK( static_cast<bool>( rSync ) && studio.hasFrameSyncRing() );

		auto fullWireRes = studio.wireIntoFrameRenderer();
		CHECK( static_cast<bool>( fullWireRes ) );
		if ( !fullWireRes ) {
			return;
		}
		const FrontierWiringReport fullWire = fullWireRes.value();
		CHECK( fullWire.registeredHookCount == 14u );
		CHECK( fullWire.boundStageCount == 7u );
		CHECK( fullWire.stageBindings.hasSubsystem( EngineRenderStage::DepthAndGBuffer,
													FrontierSubsystemKind::VisibilityBuffer ) );
		CHECK( fullWire.stageReplacesBuiltin[static_cast<size_t>( EngineRenderStage::DepthAndGBuffer )] );
		CHECK( fullWire.stageReplacesBuiltin[static_cast<size_t>( EngineRenderStage::TaaAndUpscale )] );
		CHECK( fullWire.stageBindings.hasSubsystem( EngineRenderStage::GiRadiance,
													FrontierSubsystemKind::NeuralRadianceCache ) );
		CHECK( fullWire.stageBindings.hasSubsystem( EngineRenderStage::CoupledOitVfx,
													FrontierSubsystemKind::CoupledOitVfx ) );
		CHECK( fullWire.stageBindings.hasSubsystem( EngineRenderStage::CoupledOitVfx,
													FrontierSubsystemKind::VolumetricBeams ) );
		CHECK( fullWire.stageBindings.hasSubsystem( EngineRenderStage::CinemaOptics,
													FrontierSubsystemKind::WaveOpticsLenses ) );
		CHECK( fullWire.stageBindings.hasSubsystem( EngineRenderStage::CinemaOptics,
													FrontierSubsystemKind::GlintPolarizedVrs ) );
		CHECK( fullWire.stageBindings.hasSubsystem( EngineRenderStage::TaaAndUpscale,
													FrontierSubsystemKind::CheckerboardTaa ) );
		CHECK( fullWire.stageBindings.hasSubsystem( EngineRenderStage::HdrGradingAndScopes,
													FrontierSubsystemKind::MasterGafferAndDi ) );
		CHECK( fullWire.stageBindings.hasSubsystem( EngineRenderStage::HdrGradingAndScopes,
													FrontierSubsystemKind::StylizedAndXrModes ) );

		// Idempotent re-wire must keep exact hook count without duplicating entries.
		auto rewireRes = studio.wireIntoFrameRenderer();
		CHECK( static_cast<bool>( rewireRes ) );
		CHECK( studio.frameRenderer()->totalFrontierStageHooks() == 14u );

		// Render 3 live frames into a real Metal output texture & verify live stage telemetry,
		// flat transient MTLHeap bytes, and 0 FrameSyncRing overflows!
		id<MTLTexture> outTex =
			makeOutputTex2D( device, compactRenderCfg.renderWidth, compactRenderCfg.renderHeight );
		CHECK( outTex != nil );

		constexpr uint64_t kStepNs = 16666667ull;
		size_t firstHeapBytes = 0u;
		for ( uint32_t f = 0u; f < 3u; ++f ) {
			@autoreleasepool {
				EngineFrameInput in{};
				in.frameSeed = 0xF5001000u + f;
				in.useExplicitTimestamp = true;
				in.explicitTimestampNs = ( static_cast<uint64_t>( f ) + 1ull ) * kStepNs;
				in.camera.exposure = 1.25f;

				auto res = studio.frameRenderer()->renderFrame( outTex, in );
				CHECK( static_cast<bool>( res ) );
				if ( res ) {
					const auto& st = res.value();
					if ( f == 0u ) {
						firstHeapBytes = st.transientHeapBytes;
					} else {
						CHECK( st.transientHeapBytes == firstHeapBytes );
					}
					const auto& ft = st.frontierTelemetry;
					CHECK( ft.registeredHookCount == 14u );
					CHECK( ft.executedHookCount == 14u );
					CHECK( ft.executedStageCount == 7u );
					// Real ReplaceBuiltin GPU stage producers: Frontier.VisBuffer (DepthAndGBuffer),
					// Frontier.WaveOpticsLenses (CinemaOptics), Frontier.MetalFxUpscaling (TaaAndUpscale),
					// and Frontier.MasterGafferAndDi (HdrGradingAndScopes)!
					CHECK( ft.replacedBuiltinStageCount == 4u );
					CHECK( ft.cumulativeHookInvocations == static_cast<uint64_t>( f + 1u ) * 14ull );
					CHECK( std::isfinite( ft.totalHookCpuEncodeUs ) && ft.totalHookCpuEncodeUs >= 0.0 );
				}
			}
		}

		CHECK( static_cast<bool>( studio.frameRenderer()->drainAll() ) );
		CHECK( studio.frameRenderer()->syncRing().stats().overflowCount == 0ull );
		const FrontierLiveTelemetry& live = studio.liveTelemetry();
		CHECK( live.wiredHookInvocations == 42ull );
		CHECK( live.visBufferAttachmentResolves == 3ull );
		CHECK( live.metalFxDispatches == 3ull );
		CHECK( live.liveGpuPassDispatches >= 6ull );
		CHECK( live.stageReplacedBuiltin[static_cast<size_t>( EngineRenderStage::DepthAndGBuffer )] );
		CHECK( live.stageReplacedBuiltin[static_cast<size_t>( EngineRenderStage::TaaAndUpscale )] );
		CHECK( live.last4DGSPlaybackSec > 0.0f );
		CHECK( live.lastVolumetricVfxTimeSec > 0.0f );
		CHECK( std::fabs( live.lastWaveOpticsExposure - 1.25f ) < 1e-4f );
		CHECK( live.lastStylizedModesMask == engine::render::modes::kRenderModeNpr );

		// Prove pure-CPU Frontier per-frame subsystem stepping allocates strictly 0 bytes!
		{
			ScopedZeroAllocProbe stepProbe;
			(void)studio.asyncRenderGraph()->drsGovernor.update( 16.0f );
			studio.dynamic4DGS()->cpuEngine.advancePlayback( 1.0f / 60.0f );
			studio.volumetricBeams()->cpuSystem.step( 1.0f / 60.0f );
			studio.masterGafferAndDi()->cpuEngine.stepMovingHeads( 1.0f / 60.0f );
			(void)studio.metalFxAndTlas()->pipeline.jitterPxForFrame( 4u );
			if ( studio.checkerboardTaa() != nullptr ) {
				(void)studio.checkerboardTaa()->drsController.update( 14.0f );
			}
			const uint64_t stepAllocs = stepProbe.allocations();
			CHECK( stepAllocs == 0u );
		}

		// Unwiring removes all Frontier hooks cleanly without breaking EngineFrameRenderer!
		studio.unwireFromFrameRenderer();
		CHECK( studio.frameRenderer()->totalFrontierStageHooks() == 0u );
		{
			@autoreleasepool {
				EngineFrameInput in{};
				in.frameSeed = 0xF5009999u;
				auto res = studio.frameRenderer()->renderFrame( outTex, in );
				CHECK( static_cast<bool>( res ) );
				if ( res ) {
					CHECK( res.value().frontierTelemetry.registeredHookCount == 0u );
					CHECK( res.value().frontierTelemetry.executedHookCount == 0u );
				}
			}
		}
		CHECK( static_cast<bool>( studio.frameRenderer()->drainAll() ) );

		// Full teardown resets all GPU & CPU slots cleanly.
		studio.shutdown();
		CHECK( !studio.isInitialized() );
		CHECK( !studio.hasMetalDevice() );
		CHECK( !studio.hasFrameRenderer() );
		CHECK( !studio.hasVisibilityBuffer() );
		CHECK( !studio.hasAsyncRenderGraph() );
		CHECK( !studio.hasMetalFxAndTlas() );
		CHECK( !studio.hasDenoiser() );
		CHECK( !studio.hasDynamic4DGS() );
		CHECK( !studio.hasWaveOpticsLenses() );
		CHECK( !studio.hasMasterGafferAndDi() );
		CHECK( !studio.hasHiZPyramid() );
		CHECK( !studio.hasFrameSyncRing() );
	}

	std::cout << "[PASS] 4. Live Metal Frontier GPU pipeline + 16-stage EngineFrameRenderer wiring, "
				 "telemetry, 0 steady-state allocs & teardown\n";
}

} // namespace

int main() {
	@autoreleasepool {
		testStrictConfigAndNegativeControls();
		testErrorCodesAndPreconditions();
		testZeroCostOptInAndPureCpuLazyEnable();
		testLiveMetalPipelineAndFrameRendererWiring();
	}

	if ( gFailures != 0 ) {
		std::cerr << "\nFrontierRenderStudioTest FAILED with " << gFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "\nALL FrontierRenderStudioTest suites PASSED!\n";
	return 0;
}
