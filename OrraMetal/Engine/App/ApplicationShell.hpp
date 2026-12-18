#pragma once
#ifndef ORRA_ENGINE_APP_APPLICATION_SHELL_HPP_INCLUDED
#define ORRA_ENGINE_APP_APPLICATION_SHELL_HPP_INCLUDED

// ============================================================================
// OrraMetal Engine-Owned Event- & Effect-Driven Application Shell
//
// Architectural invariants:
//   - Zero duplicate clock: simulation and presentation timestamps come solely
//     from `engine::tick::SystemScheduler` (`TickClockView::simTimeNs`) or the
//     caller's authoritative monotonic `SimTimeNs`.
//   - Separated domain rates:
//       * `Domain::InputControl` (FixedRate) polls `PlatformInputHub` on sim time.
//       * `Domain::PresentationRender` (VariableFrame) sleeps when idle/suspended
//         and wakes on `SceneFrameFrozenEvent`, `HostSurfaceStateEvent`, or
//         `MaterialPipelineReadyEvent`.
//   - Real lazy `engine::fx::Effect` + `fx::bracket` resource-safe frame
//     submission: acquires target drawable & bounded capture ring slot, encodes
//     render + capture blit + `[cmd presentDrawable:]` on ONE command buffer,
//     releases/rolls back slot cleanly on error, and emits checked
//     `FrameSubmissionOutcomeEvent`.
//   - Shared single `EngineFrameRenderer` ownership: accepts an externally
//     registered renderer/Frontier studio (so `OrraEngine`, `FrontierRenderStudio`,
//     and `ApplicationShell` share ONE live renderer without duplicating state).
//   - Bounded async GPU-completion capture ring (`ICaptureFrameSink`) with real
//     backpressure, exact video PTS/duration, Rec709/sRGB/HDR transfer metadata,
//     and audio sample timestamps — ZERO growing frame vectors, ZERO per-frame
//     `drainAll()` stalls, ZERO PPM-only substitute.
//
// Strictly Engine-generic: zero Game/, AliceSlop/, or character references.
// ============================================================================

#include "Engine/API/FrontierRenderStudio.hpp"
#include "Engine/App/ApplicationShell.h"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Input/PlatformInputHub.hpp"
#include "Engine/Render/EngineFrameRenderer.hpp"
#include "Engine/Render/Scene/GpuScene.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#endif

namespace engine::app {

// Strict mirrored JSON configuration (`Engine/Config/App/application_shell_config.json`).
struct ApplicationShellConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	uint32_t initialWidth = 1280u;
	uint32_t initialHeight = 720u;
	uint32_t minWidth = 64u;
	uint32_t minHeight = 64u;
	uint32_t maxWidth = 7680u;
	uint32_t maxHeight = 7680u;
	uint32_t targetFps = 60u;
	bool enableFrontierPipeline = false;
	bool enableInputHub = true;
	bool enableCapturePipeline = false;
	uint32_t captureRingCapacity = 3u;
	uint32_t audioSampleRateHz = 48000u;
	uint32_t audioChannels = 2u;
	bool allowHeadlessFallback = true;
	uint32_t maxConsecutiveLostDrawables = 8u;
	bool drainOnResize = true;
	bool drainOnSuspend = true;
	bool drainOnShutdown = true;

	[[nodiscard]] constexpr bool isValid() const noexcept {
		return schemaVersion == 1u && minWidth >= engine::render::kEngineFrameMinDimension &&
			   minHeight >= engine::render::kEngineFrameMinDimension && maxWidth >= minWidth &&
			   maxHeight >= minHeight && maxWidth <= engine::render::kEngineFrameMaxDimension &&
			   maxHeight <= engine::render::kEngineFrameMaxDimension && initialWidth >= minWidth &&
			   initialWidth <= maxWidth && initialHeight >= minHeight && initialHeight <= maxHeight &&
			   targetFps >= 1u && captureRingCapacity >= 1u && captureRingCapacity <= kMaxCaptureRingSlots &&
			   audioSampleRateHz >= 8000u && audioChannels >= 1u && audioChannels <= 16u &&
			   maxConsecutiveLostDrawables >= 1u;
	}

	[[nodiscard]] static engine::core::ConfigResult<ApplicationShellConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		ApplicationShellConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.initialWidth = r.requireUint( "initial_width", engine::render::kEngineFrameMinDimension,
										  engine::render::kEngineFrameMaxDimension );
		cfg.initialHeight = r.requireUint( "initial_height", engine::render::kEngineFrameMinDimension,
										   engine::render::kEngineFrameMaxDimension );
		cfg.minWidth = r.requireUint( "min_width", engine::render::kEngineFrameMinDimension,
									  engine::render::kEngineFrameMaxDimension );
		cfg.minHeight = r.requireUint( "min_height", engine::render::kEngineFrameMinDimension,
									   engine::render::kEngineFrameMaxDimension );
		cfg.maxWidth = r.requireUint( "max_width", engine::render::kEngineFrameMinDimension,
									  engine::render::kEngineFrameMaxDimension );
		cfg.maxHeight = r.requireUint( "max_height", engine::render::kEngineFrameMinDimension,
									   engine::render::kEngineFrameMaxDimension );
		cfg.targetFps = r.requireUint( "target_fps", 1u, 480u );
		cfg.enableFrontierPipeline = r.requireBool( "enable_frontier_pipeline" );
		cfg.enableInputHub = r.requireBool( "enable_input_hub" );
		cfg.enableCapturePipeline = r.requireBool( "enable_capture_pipeline" );
		cfg.captureRingCapacity = r.requireUint( "capture_ring_capacity", 1u, kMaxCaptureRingSlots );
		cfg.audioSampleRateHz = r.requireUint( "audio_sample_rate_hz", 8000u, 384000u );
		cfg.audioChannels = r.requireUint( "audio_channels", 1u, 16u );
		cfg.allowHeadlessFallback = r.requireBool( "allow_headless_fallback" );
		cfg.maxConsecutiveLostDrawables = r.requireUint( "max_consecutive_lost_drawables", 1u, 1024u );
		cfg.drainOnResize = r.requireBool( "drain_on_resize" );
		cfg.drainOnSuspend = r.requireBool( "drain_on_suspend" );
		cfg.drainOnShutdown = r.requireBool( "drain_on_shutdown" );

		if ( r.ok() ) {
			if ( cfg.maxWidth < cfg.minWidth || cfg.initialWidth < cfg.minWidth ||
				 cfg.initialWidth > cfg.maxWidth ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "initial_width",
						"initial_width must be within [min_width, max_width]" );
			}
			if ( cfg.maxHeight < cfg.minHeight || cfg.initialHeight < cfg.minHeight ||
				 cfg.initialHeight > cfg.maxHeight ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "initial_height",
						"initial_height must be within [min_height, max_height]" );
			}
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<ApplicationShellConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<ApplicationShellConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ApplicationShellConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ApplicationShellConfig>( "App/ApplicationShell" );
	}
};

#ifdef __OBJC__

struct AppShellFrameReport {
	uint64_t frameTicket = 0ull;
	uint64_t sceneFrameIndex = 0ull;
	uint64_t frameIndex = 0ull;
	uint64_t presentationTimeNs = 0ull;
	uint32_t width = 0u;
	uint32_t height = 0u;
	bool presented = false;
	bool captureEnqueued = false;
	bool captureBackpressured = false;
	bool skippedSuspended = false;
	bool skippedIdle = false;
	bool lostDrawableRecovered = false;
	bool temporalHistoryValid = false;
	uint64_t temporalHistoryResetCount = 0ull;
	engine::render::EngineFrameStats frameStats{};
};

class ApplicationShell {
public:
	// Optional injectable drawable provider for CAMetalLayer or deterministic lost-drawable simulation.
	using DrawableProviderFn = std::function<id<CAMetalDrawable>()>;
	// Optional scene-frame provider queried by the event-driven PresentationRender tick when woken.
	using FrameInputProviderFn = std::function<engine::render::EngineFrameInput( uint64_t simTimeNs,
																				 uint64_t sceneFrameIndex )>;

	using PresentationContract = engine::tick::DomainContract<
		engine::tick::Emits<engine::render::FrameSubmissionOutcomeEvent>,
		engine::tick::Consumes<engine::render::HostSurfaceStateEvent, engine::render::scene::SceneFrameFrozenEvent,
							   engine::render::MaterialPipelineReadyEvent>>;

private:
	enum class CaptureSlotState : uint8_t {
		Free = 0u,
		InFlightGpu = 1u,
		CompletedReady = 2u,
	};

	struct CaptureStagingSlot {
		ApplicationShell* owner = nullptr;
		std::atomic<uint8_t> state{ static_cast<uint8_t>( CaptureSlotState::Free ) };
		id<MTLTexture> stagingTex = nil;
		CaptureFrameDescriptor desc{};
		uint32_t syncRingSlot = 0u;
		uint64_t summaryReadbackOffset = 0ull;
		uint64_t sequenceOrder = 0ull;
		engine::render::FrameGpuCompletedCallbackFn userOnGpuCompleted = nullptr;
		void* userOnGpuCompletedContext = nullptr;
		std::vector<uint8_t> linearScratch{};
	};

	struct AcquiredPresentationFrame {
		id<CAMetalDrawable> drawable = nil;
		id<MTLTexture> targetTex = nil;
		int32_t captureSlotIndex = -1;
		bool lostDrawableRecovered = false;
		bool captureBackpressured = false;
		bool skipNoTarget = false;
		bool submittedSuccessfully = false;
	};

	struct ShellBracketEnv {
		ApplicationShell* shell = nullptr;
		uint64_t presentationTimeNs = 0ull;
		uint64_t frameDurationNs = 0ull;
		const engine::render::EngineFrameInput* baseInput = nullptr;
		bool requestCapture = false;
	};

	ApplicationShellConfig cfg_{};
	engine::core::ConfigRegistry* registry_ = nullptr;
	std::unique_ptr<engine::core::ConfigRegistry> ownedRegistry_{};

	id<MTLDevice> device_ = nil;
	id<MTLCommandQueue> graphicsQueue_ = nil;
	id<MTLCommandQueue> computeQueue_ = nil;
	CAMetalLayer* metalLayer_ = nil;
	DrawableProviderFn customDrawableProvider_{};
	FrameInputProviderFn frameInputProvider_{};

	id<MTLTexture> offscreenColorTex_ = nil;
	engine::render::EngineFrameRendererConfig renderCfg_{};

	// Single shared renderer ownership: external pointers are NEVER shut down by ApplicationShell.
	std::unique_ptr<engine::render::EngineFrameRenderer> ownedRenderer_{};
	std::unique_ptr<engine::api::FrontierRenderStudio> ownedFrontierStudio_{};
	engine::render::EngineFrameRenderer* externalRenderer_ = nullptr;
	engine::api::FrontierRenderStudio* externalFrontierStudio_ = nullptr;
	engine::render::scene::GpuScene* attachedGpuScene_ = nullptr;
	engine::materials::ICompiledMaterialProvider* compiledMaterialProvider_ = nullptr;
	std::unique_ptr<engine::input::PlatformInputHub> inputHub_{};
	std::unique_ptr<engine::input::PlatformInputHost> inputHost_{};

	PresentationSurfaceMode surfaceMode_ = PresentationSurfaceMode::HeadlessOffscreen;
	AppLifecycleState lifecycleState_ = AppLifecycleState::Uninitialized;
	AppShellTelemetry telemetry_{};

	// Lazily-allocated bounded capture staging ring (0 B allocated while capture is OFF!).
	std::array<CaptureStagingSlot, kMaxCaptureRingSlots> captureRing_{};
	uint32_t captureRingCapacity_ = 3u;
	uint32_t captureRingNextCursor_ = 0u;
	uint64_t captureSequenceCounter_ = 0ull;
	uint64_t captureDeliveredFrameCount_ = 0ull;
	std::atomic<uint32_t> captureInFlightCount_{ 0u };
	std::atomic<uint32_t> captureCompletedPending_{ 0u };
	std::atomic<uint64_t> displayPresentedCount_{ 0ull };
	std::atomic<double> lastDrawablePresentedSec_{ 0.0 };
	ICaptureFrameSink* captureSink_ = nullptr;
	CaptureColorTransfer captureTransfer_ = CaptureColorTransfer::Rec709;
	bool captureActive_ = false;
	bool captureRingAllocated_ = false;
	uint32_t captureRingWidth_ = 0u;
	uint32_t captureRingHeight_ = 0u;
	MTLPixelFormat captureRingFormat_ = MTLPixelFormatInvalid;

	// Event-driven presentation wake / freeze state (sole clock comes from SystemScheduler/caller).
	engine::events::EventCursor<engine::render::HostSurfaceStateEvent> hostSurfaceCursor_{};
	engine::events::EventCursor<engine::render::scene::SceneFrameFrozenEvent> sceneFrozenCursor_{};
	engine::events::EventCursor<engine::render::MaterialPipelineReadyEvent> materialReadyCursor_{};
	uint64_t latestFrozenSceneIndex_ = 0ull;
	uint64_t lastSubmittedSceneIndex_ = 0ull;
	uint32_t hostSurfaceGeneration_ = 0u;
	uint32_t consecutiveLostDrawables_ = 0u;
	engine::render::EngineFrameRendererError lastRenderError_ =
		engine::render::EngineFrameRendererError::DeviceUnavailable;
	bool hasLastRenderError_ = false;
	bool presentationDirty_ = false;
	bool pendingCameraCut_ = false;
	AppShellFrameReport lastFrameReport_{};

	[[nodiscard]] static CapturePixelFormat mapMetalPixelFormat( MTLPixelFormat fmt ) noexcept {
		switch ( fmt ) {
			case MTLPixelFormatRGBA8Unorm:
			case MTLPixelFormatRGBA8Unorm_sRGB:
				return CapturePixelFormat::Rgba8Unorm;
			case MTLPixelFormatRGBA16Float:
				return CapturePixelFormat::Rgba16Float;
			case MTLPixelFormatBGRA8Unorm:
			case MTLPixelFormatBGRA8Unorm_sRGB:
			default:
				return CapturePixelFormat::Bgra8Unorm;
		}
	}

	[[nodiscard]] static uint32_t bytesPerPixelFor( CapturePixelFormat fmt ) noexcept {
		return ( fmt == CapturePixelFormat::Rgba16Float ) ? 8u : 4u;
	}

	[[nodiscard]] MTLPixelFormat activeSurfacePixelFormat() const noexcept {
		return ( metalLayer_ != nil ) ? metalLayer_.pixelFormat : MTLPixelFormatBGRA8Unorm;
	}

	[[nodiscard]] bool allocateOffscreenSurface( uint32_t w, uint32_t h ) noexcept {
		if ( device_ == nil || w == 0u || h == 0u ) {
			return false;
		}
		const MTLPixelFormat fmt = activeSurfacePixelFormat();
		MTLTextureDescriptor* td =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];
		td.storageMode = MTLStorageModePrivate;
		td.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		id<MTLTexture> tex = [device_ newTextureWithDescriptor:td];
		if ( tex == nil ) {
			return false;
		}
		tex.label = @"OrraMetal.ApplicationShell.OffscreenColor";
		offscreenColorTex_ = tex;
		return true;
	}

	void releaseCaptureStagingRing() noexcept {
		for ( auto& slot : captureRing_ ) {
			slot.stagingTex = nil;
			slot.linearScratch.clear();
			slot.linearScratch.shrink_to_fit();
			slot.state.store( static_cast<uint8_t>( CaptureSlotState::Free ), std::memory_order_relaxed );
		}
		captureInFlightCount_.store( 0u, std::memory_order_relaxed );
		captureCompletedPending_.store( 0u, std::memory_order_relaxed );
		captureRingAllocated_ = false;
		captureRingWidth_ = 0u;
		captureRingHeight_ = 0u;
		captureRingFormat_ = MTLPixelFormatInvalid;
		telemetry_.captureRingCapacity = 0u;
		telemetry_.captureRingInFlight = 0u;
	}

	[[nodiscard]] bool ensureCaptureStagingRingAllocated( uint32_t w, uint32_t h, MTLPixelFormat fmt ) noexcept {
		if ( device_ == nil || w == 0u || h == 0u ) {
			return false;
		}
		if ( captureRingAllocated_ && captureRingWidth_ == w && captureRingHeight_ == h &&
			 captureRingFormat_ == fmt ) {
			return true;
		}
		const CapturePixelFormat capFmt = mapMetalPixelFormat( fmt );
		const uint32_t bpp = bytesPerPixelFor( capFmt );
		const size_t frameBytes = static_cast<size_t>( w ) * static_cast<size_t>( h ) * bpp;
		for ( uint32_t i = 0u; i < kMaxCaptureRingSlots; ++i ) {
			captureRing_[i].owner = this;
			captureRing_[i].state.store( static_cast<uint8_t>( CaptureSlotState::Free ),
										 std::memory_order_relaxed );
			if ( i < captureRingCapacity_ ) {
				MTLTextureDescriptor* sd =
					[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];
				sd.storageMode = MTLStorageModeShared;
				sd.usage = MTLTextureUsageShaderRead;
				id<MTLTexture> stex = [device_ newTextureWithDescriptor:sd];
				if ( stex == nil ) {
					releaseCaptureStagingRing();
					return false;
				}
				stex.label = [NSString stringWithFormat:@"OrraMetal.ApplicationShell.CaptureStaging.%u", i];
				captureRing_[i].stagingTex = stex;
				captureRing_[i].linearScratch.resize( frameBytes );
			} else {
				captureRing_[i].stagingTex = nil;
				captureRing_[i].linearScratch.clear();
			}
		}
		captureInFlightCount_.store( 0u, std::memory_order_relaxed );
		captureCompletedPending_.store( 0u, std::memory_order_relaxed );
		captureRingAllocated_ = true;
		captureRingWidth_ = w;
		captureRingHeight_ = h;
		captureRingFormat_ = fmt;
		telemetry_.captureRingCapacity = captureRingCapacity_;
		telemetry_.captureRingInFlight = 0u;
		return true;
	}

	[[nodiscard]] static uint64_t nsToAudioSampleIndex( uint64_t presentationTimeNs,
														uint32_t audioSampleRateHz ) noexcept {
		return static_cast<uint64_t>( ( static_cast<unsigned __int128>( presentationTimeNs ) *
										static_cast<unsigned __int128>( audioSampleRateHz ) ) /
									  static_cast<unsigned __int128>( 1'000'000'000ull ) );
	}

	[[nodiscard]] static bool populateFrameInputFromAttachedScene( const engine::render::scene::GpuScene& scene,
																   engine::render::EngineFrameInput& input ) noexcept {
		const engine::render::scene::GpuSceneFrameHandoff h = scene.frameHandoff();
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
			if ( input.gpuMaterials.empty() && !scene.materialSlots().empty() ) {
				input.gpuMaterials = scene.materialSlots();
			}
		}
		if ( h.lightBuffer != nil ) {
			input.gpuLightBuffer = h.lightBuffer;
			input.gpuLightCount =
				( h.lightSlotHighWater > 0u ) ? h.lightSlotHighWater : static_cast<uint32_t>( scene.lights().size() );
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

	static void onCaptureGpuCompletedTrampoline( void* userCtx, uint64_t frameTicket, uint32_t frameIndex,
												 uint64_t summaryReadbackOffset, bool gpuCompletedOk ) noexcept {
		auto* slot = static_cast<CaptureStagingSlot*>( userCtx );
		if ( slot == nullptr || slot->owner == nullptr ) {
			return;
		}
		// Preserve caller callback fan-out BEFORE publishing CompletedReady / slot retirement!
		const auto userCb = slot->userOnGpuCompleted;
		void* const userCbCtx = slot->userOnGpuCompletedContext;
		if ( userCb != nullptr ) {
			userCb( userCbCtx, frameTicket, frameIndex, summaryReadbackOffset, gpuCompletedOk );
		}
		slot->desc.frameTicket = frameTicket;
		slot->desc.frameIndex = frameIndex;
		slot->desc.gpuCompletedOk = gpuCompletedOk;
		slot->summaryReadbackOffset = summaryReadbackOffset;
		slot->state.store( static_cast<uint8_t>( CaptureSlotState::CompletedReady ), std::memory_order_release );
		slot->owner->captureCompletedPending_.fetch_add( 1u, std::memory_order_release );
	}

	[[nodiscard]] int32_t tryClaimCaptureSlot() noexcept {
		for ( uint32_t attempt = 0u; attempt < captureRingCapacity_; ++attempt ) {
			const uint32_t idx = ( captureRingNextCursor_ + attempt ) % captureRingCapacity_;
			uint8_t expected = static_cast<uint8_t>( CaptureSlotState::Free );
			if ( captureRing_[idx].state.compare_exchange_strong(
					 expected, static_cast<uint8_t>( CaptureSlotState::InFlightGpu ),
					 std::memory_order_acq_rel, std::memory_order_acquire ) ) {
				captureRingNextCursor_ = ( idx + 1u ) % captureRingCapacity_;
				const uint32_t inflight = captureInFlightCount_.fetch_add( 1u, std::memory_order_relaxed ) + 1u;
				telemetry_.captureRingInFlight = inflight;
				return static_cast<int32_t>( idx );
			}
		}
		return -1;
	}

	void releaseUncommittedCaptureSlot( int32_t slotIdx ) noexcept {
		if ( slotIdx < 0 || static_cast<uint32_t>( slotIdx ) >= captureRingCapacity_ ) {
			return;
		}
		auto& slot = captureRing_[static_cast<uint32_t>( slotIdx )];
		slot.userOnGpuCompleted = nullptr;
		slot.userOnGpuCompletedContext = nullptr;
		slot.state.store( static_cast<uint8_t>( CaptureSlotState::Free ), std::memory_order_release );
		const uint32_t prev = captureInFlightCount_.fetch_sub( 1u, std::memory_order_relaxed );
		telemetry_.captureRingInFlight = ( prev > 0u ) ? ( prev - 1u ) : 0u;
	}

	// Builds the real lazy `engine::fx::Effect` + `fx::bracket` frame submission pipeline.
	[[nodiscard]] static auto buildPresentationBracketEffect() {
		auto acquireEff = engine::fx::defer<AcquiredPresentationFrame, AppShellError, ShellBracketEnv>(
			[]( const ShellBracketEnv& env ) -> engine::fx::Result<AcquiredPresentationFrame, AppShellError> {
				ApplicationShell* self = env.shell;
				if ( self == nullptr || self->lifecycleState_ == AppLifecycleState::Uninitialized ||
					 self->lifecycleState_ == AppLifecycleState::Shutdown ) {
					return engine::fx::Result<AcquiredPresentationFrame, AppShellError>::failure(
						AppShellError::NotInitialized );
				}
				if ( self->offscreenColorTex_ == nil || self->frameRenderer() == nullptr ) {
					return engine::fx::Result<AcquiredPresentationFrame, AppShellError>::failure(
						AppShellError::NotInitialized );
				}

				AcquiredPresentationFrame acq{};
				acq.targetTex = self->offscreenColorTex_;

				if ( self->surfaceMode_ == PresentationSurfaceMode::MetalLayer ) {
					if ( self->customDrawableProvider_ ) {
						acq.drawable = self->customDrawableProvider_();
					} else if ( self->metalLayer_ != nil ) {
						acq.drawable = [self->metalLayer_ nextDrawable];
					}
					if ( acq.drawable == nil || acq.drawable.texture == nil ) {
						self->telemetry_.lostDrawableCount += 1ull;
						self->consecutiveLostDrawables_ += 1u;
						if ( self->consecutiveLostDrawables_ > self->cfg_.maxConsecutiveLostDrawables ) {
							return engine::fx::Result<AcquiredPresentationFrame, AppShellError>::failure(
								AppShellError::DrawableUnavailable );
						}
						self->telemetry_.lostDrawableRecoveries += 1ull;
						acq.lostDrawableRecovered = true;
						if ( !self->cfg_.allowHeadlessFallback ) {
							acq.skipNoTarget = true;
							return engine::fx::Result<AcquiredPresentationFrame, AppShellError>::success( acq );
						}
						acq.targetTex = self->offscreenColorTex_;
					} else {
						self->consecutiveLostDrawables_ = 0u;
						acq.targetTex = acq.drawable.texture;
					}
				}

				const bool wantCapture =
					( self->captureActive_ || env.requestCapture ) && ( self->captureSink_ != nullptr );
				if ( wantCapture ) {
					const uint32_t tw = static_cast<uint32_t>( acq.targetTex.width );
					const uint32_t th = static_cast<uint32_t>( acq.targetTex.height );
					if ( !self->ensureCaptureStagingRingAllocated( tw, th, acq.targetTex.pixelFormat ) ) {
						return engine::fx::Result<AcquiredPresentationFrame, AppShellError>::failure(
							AppShellError::SurfaceAllocationFailed );
					}
					if ( !self->captureSink_->isReadyForFrame() ) {
						acq.captureBackpressured = true;
						self->telemetry_.framesCaptureDroppedBackpressure += 1ull;
						self->captureSink_->onCaptureDroppedBackpressure(
							self->telemetry_.lastPresentedFrameTicket + 1ull, env.presentationTimeNs );
					} else {
						const int32_t slotIdx = self->tryClaimCaptureSlot();
						if ( slotIdx < 0 ) {
							acq.captureBackpressured = true;
							self->telemetry_.framesCaptureDroppedBackpressure += 1ull;
							self->captureSink_->onCaptureDroppedBackpressure(
								self->telemetry_.lastPresentedFrameTicket + 1ull, env.presentationTimeNs );
						} else {
							acq.captureSlotIndex = slotIdx;
						}
					}
				}
				return engine::fx::Result<AcquiredPresentationFrame, AppShellError>::success( acq );
			} );

		auto useFn = []( const AcquiredPresentationFrame& acq ) {
			return engine::fx::defer<AppShellFrameReport, AppShellError, ShellBracketEnv>(
				[acq]( const ShellBracketEnv& env ) -> engine::fx::Result<AppShellFrameReport, AppShellError> {
					ApplicationShell* self = env.shell;
					AppShellFrameReport rep{};
					rep.presentationTimeNs = env.presentationTimeNs;
					rep.width = self->telemetry_.activeWidth;
					rep.height = self->telemetry_.activeHeight;
					rep.lostDrawableRecovered = acq.lostDrawableRecovered;
					rep.captureBackpressured = acq.captureBackpressured;

					if ( acq.skipNoTarget ) {
						rep.presented = false;
						return engine::fx::Result<AppShellFrameReport, AppShellError>::success( rep );
					}

					engine::render::EngineFrameInput submitInput =
						( env.baseInput != nullptr ) ? *env.baseInput : engine::render::EngineFrameInput{};
					if ( self->attachedGpuScene_ != nullptr ) {
						(void)populateFrameInputFromAttachedScene( *self->attachedGpuScene_, submitInput );
					} else if ( auto* fs = self->frontierStudio(); fs != nullptr && fs->gpuScene() != nullptr ) {
						(void)fs->populateFrameInputFromGpuScene( submitInput );
					}
					if ( self->pendingCameraCut_ ) {
						submitInput.camera.cameraCut = true;
						self->pendingCameraCut_ = false;
					}
					if ( submitInput.sceneFrameIndex == 0ull && self->latestFrozenSceneIndex_ != 0ull ) {
						submitInput.sceneFrameIndex = self->latestFrozenSceneIndex_;
					}
					if ( env.presentationTimeNs > 0ull && !submitInput.useExplicitTimestamp ) {
						submitInput.useExplicitTimestamp = true;
						submitInput.explicitTimestampNs = env.presentationTimeNs;
					}
					if ( acq.drawable != nil ) {
						std::atomic<uint64_t>* presCounter = &self->displayPresentedCount_;
						std::atomic<double>* presTimeSec = &self->lastDrawablePresentedSec_;
						[acq.drawable addPresentedHandler:^( id<MTLDrawable> presentedDrw ) {
							presCounter->fetch_add( 1ull, std::memory_order_release );
							presTimeSec->store( static_cast<double>( presentedDrw.presentedTime ),
												std::memory_order_release );
						}];
					}
					submitInput.presentDrawable = acq.drawable;

					if ( acq.captureSlotIndex >= 0 ) {
						auto& slot = self->captureRing_[static_cast<uint32_t>( acq.captureSlotIndex )];
						const uint32_t w = static_cast<uint32_t>( acq.targetTex.width );
						const uint32_t h = static_cast<uint32_t>( acq.targetTex.height );
						const CapturePixelFormat capFmt = mapMetalPixelFormat( acq.targetTex.pixelFormat );
						const uint32_t bpp = bytesPerPixelFor( capFmt );
						slot.sequenceOrder = ++self->captureSequenceCounter_;
						slot.desc = CaptureFrameDescriptor{};
						slot.desc.sceneFrameIndex = submitInput.sceneFrameIndex;
						slot.desc.presentationTimeNs = env.presentationTimeNs;
						slot.desc.frameDurationNs = env.frameDurationNs;
						slot.desc.width = w;
						slot.desc.height = h;
						slot.desc.bytesPerRow = w * bpp;
						slot.desc.pixelFormat = capFmt;
						slot.desc.colorTransfer = self->captureTransfer_;
						slot.desc.audioSampleRateHz = self->cfg_.audioSampleRateHz;
						slot.desc.audioChannels = self->cfg_.audioChannels;
						slot.desc.audioStartSampleIndex =
							nsToAudioSampleIndex( env.presentationTimeNs, self->cfg_.audioSampleRateHz );
						slot.userOnGpuCompleted = submitInput.onGpuCompleted;
						slot.userOnGpuCompletedContext = submitInput.onGpuCompletedContext;

						submitInput.captureBlitDestination = slot.stagingTex;
						submitInput.onGpuCompleted = &ApplicationShell::onCaptureGpuCompletedTrampoline;
						submitInput.onGpuCompletedContext = &slot;
					}

					engine::render::FrameRenderCap renderCap{ self->frameRenderer(), self->graphicsQueue_,
															  self->computeQueue_ };
					auto renderEff = engine::render::makeRenderFrameEffect( acq.targetTex, std::move( submitInput ) );
					auto renderRes = renderEff.run( engine::fx::Env<engine::render::FrameRenderCap>{ renderCap } );
					if ( !renderRes ) {
						self->lastRenderError_ = renderRes.error();
						self->hasLastRenderError_ = true;
						return engine::fx::Result<AppShellFrameReport, AppShellError>::failure(
							AppShellError::RenderFailed );
					}
					self->hasLastRenderError_ = false;
					const engine::render::EngineFrameStats stats = renderRes.value();

					if ( acq.captureSlotIndex >= 0 ) {
						auto& slot = self->captureRing_[static_cast<uint32_t>( acq.captureSlotIndex )];
						slot.syncRingSlot = stats.slotIndex;
						slot.desc.frameTicket = stats.frameTicket;
						slot.desc.sceneFrameIndex = stats.sceneFrameIndex;
						slot.desc.frameIndex = stats.frameIndex;
						self->telemetry_.framesCaptureEnqueued += 1ull;
					}

					self->telemetry_.framesSubmitted += 1ull;
					if ( acq.drawable != nil ) {
						self->telemetry_.framesPresented += 1ull;
					} else if ( self->surfaceMode_ == PresentationSurfaceMode::HeadlessOffscreen ) {
						self->telemetry_.framesPresented += 1ull;
					}
					self->telemetry_.framesPresentedToDisplay =
						self->displayPresentedCount_.load( std::memory_order_acquire );
					self->telemetry_.lastDrawablePresentedTimeSec =
						self->lastDrawablePresentedSec_.load( std::memory_order_acquire );
					self->telemetry_.lastPresentedFrameTicket = stats.frameTicket;
					self->telemetry_.lastSceneFrameIndex = stats.sceneFrameIndex;
					self->telemetry_.lastPresentationTimeNs = env.presentationTimeNs;
					self->lastSubmittedSceneIndex_ = stats.sceneFrameIndex;

					rep.frameTicket = stats.frameTicket;
					rep.sceneFrameIndex = stats.sceneFrameIndex;
					rep.frameIndex = stats.frameIndex;
					rep.width = static_cast<uint32_t>( acq.targetTex.width );
					rep.height = static_cast<uint32_t>( acq.targetTex.height );
					rep.presented = ( acq.drawable != nil ) ||
									( self->surfaceMode_ == PresentationSurfaceMode::HeadlessOffscreen ) ||
									acq.lostDrawableRecovered;
					rep.captureEnqueued = ( acq.captureSlotIndex >= 0 && stats.captureBlitEncoded );
					rep.temporalHistoryValid = stats.temporalHistoryValid;
					rep.temporalHistoryResetCount = stats.temporalHistoryResetCount;
					rep.frameStats = stats;
					return engine::fx::Result<AppShellFrameReport, AppShellError>::success( rep );
				} );
		};

		auto releaseFn = []( const AcquiredPresentationFrame& acq, const ShellBracketEnv& env ) noexcept {
			// If a capture slot was claimed but render submission failed BEFORE Metal committed
			// the command buffer (so completion handler will never fire), release the slot now!
			if ( env.shell != nullptr && acq.captureSlotIndex >= 0 ) {
				const auto& slot = env.shell->captureRing_[static_cast<uint32_t>( acq.captureSlotIndex )];
				if ( slot.desc.frameTicket == 0ull &&
					 slot.state.load( std::memory_order_acquire ) ==
						 static_cast<uint8_t>( CaptureSlotState::InFlightGpu ) ) {
					env.shell->releaseUncommittedCaptureSlot( acq.captureSlotIndex );
				}
			}
		};

		return engine::fx::bracket( std::move( acquireEff ), std::move( useFn ), std::move( releaseFn ) );
	}

public:
	ApplicationShell() = default;
	ApplicationShell( const ApplicationShell& ) = delete;
	ApplicationShell& operator=( const ApplicationShell& ) = delete;
	~ApplicationShell() noexcept { shutdown(); }

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, AppShellError>
	initialize( engine::core::ConfigRegistry* externalRegistry = nullptr, id<MTLDevice> externalDevice = nil,
				const ApplicationShellConfig* cfgOverride = nullptr,
				const engine::render::EngineFrameRendererConfig* renderCfgOverride = nullptr,
				CAMetalLayer* externalMetalLayer = nil,
				engine::render::EngineFrameRenderer* externalSharedRenderer = nullptr,
				engine::api::FrontierRenderStudio* externalFrontierStudio = nullptr,
				const engine::api::FrontierFeatureSelection* frontierSelectionOverride = nullptr ) {
		shutdown();

		if ( externalRegistry != nullptr ) {
			registry_ = externalRegistry;
		} else {
			ownedRegistry_ = std::make_unique<engine::core::ConfigRegistry>();
			registry_ = ownedRegistry_.get();
		}

		if ( cfgOverride != nullptr ) {
			cfg_ = *cfgOverride;
		} else {
			auto cfgRes = ApplicationShellConfig::loadDefaultConfig( *registry_ );
			if ( !cfgRes ) {
				return engine::fx::Result<engine::fx::Unit, AppShellError>::failure( AppShellError::InvalidConfig );
			}
			cfg_ = *cfgRes.value();
		}

		if ( !cfg_.enabled ) {
			return engine::fx::Result<engine::fx::Unit, AppShellError>::failure( AppShellError::DisabledByConfig );
		}
		if ( !cfg_.isValid() ) {
			return engine::fx::Result<engine::fx::Unit, AppShellError>::failure( AppShellError::InvalidConfig );
		}

		captureRingCapacity_ = std::clamp( cfg_.captureRingCapacity, 1u, kMaxCaptureRingSlots );

		if ( externalDevice != nil ) {
			device_ = externalDevice;
		} else if ( externalFrontierStudio != nullptr && externalFrontierStudio->metalDevice() != nil ) {
			device_ = externalFrontierStudio->metalDevice();
		} else {
			device_ = MTLCreateSystemDefaultDevice();
		}
		if ( device_ == nil ) {
			return engine::fx::Result<engine::fx::Unit, AppShellError>::failure( AppShellError::DeviceUnavailable );
		}

		if ( externalSharedRenderer != nullptr && externalSharedRenderer->isInitialized() &&
			 externalSharedRenderer->syncRing().graphicsQueue() != nil ) {
			graphicsQueue_ = externalSharedRenderer->syncRing().graphicsQueue();
			computeQueue_ = externalSharedRenderer->syncRing().effectiveComputeQueue();
		} else if ( externalFrontierStudio != nullptr && externalFrontierStudio->graphicsQueue() != nil ) {
			graphicsQueue_ = externalFrontierStudio->graphicsQueue();
			computeQueue_ = [device_ newCommandQueue];
		} else {
			graphicsQueue_ = [device_ newCommandQueue];
			computeQueue_ = [device_ newCommandQueue];
		}
		if ( graphicsQueue_ == nil || computeQueue_ == nil ) {
			shutdown();
			return engine::fx::Result<engine::fx::Unit, AppShellError>::failure( AppShellError::DeviceUnavailable );
		}

		if ( renderCfgOverride != nullptr ) {
			renderCfg_ = *renderCfgOverride;
		} else if ( externalSharedRenderer != nullptr && externalSharedRenderer->isInitialized() ) {
			renderCfg_ = externalSharedRenderer->config();
		} else {
			auto rcRes = engine::render::EngineFrameRendererConfig::loadDefaultConfig( *registry_ );
			if ( !rcRes ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, AppShellError>::failure( AppShellError::InvalidConfig );
			}
			renderCfg_ = *rcRes.value();
		}
		if ( !renderCfg_.isValid() ) {
			shutdown();
			return engine::fx::Result<engine::fx::Unit, AppShellError>::failure( AppShellError::InvalidConfig );
		}
		renderCfg_.renderWidth = cfg_.initialWidth;
		renderCfg_.renderHeight = cfg_.initialHeight;

		externalRenderer_ = externalSharedRenderer;
		externalFrontierStudio_ = externalFrontierStudio;

		if ( externalFrontierStudio_ != nullptr ) {
			if ( externalRenderer_ != nullptr && externalFrontierStudio_->frameRenderer() != externalRenderer_ ) {
				if ( auto attRes = externalFrontierStudio_->attachSharedFrameRenderer( externalRenderer_ ); !attRes ) {
					shutdown();
					return engine::fx::Result<engine::fx::Unit, AppShellError>::failure(
						AppShellError::FrontierInitFailed );
				}
			}
		} else if ( cfg_.enableFrontierPipeline || frontierSelectionOverride != nullptr ) {
			ownedFrontierStudio_ = std::make_unique<engine::api::FrontierRenderStudio>();
			auto initSt = ownedFrontierStudio_->initialize( *registry_ );
			if ( !initSt ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, AppShellError>::failure(
					AppShellError::FrontierInitFailed );
			}
			const engine::api::FrontierFeatureSelection sel =
				( frontierSelectionOverride != nullptr ) ? *frontierSelectionOverride
														 : engine::api::FrontierFeatureSelection::coreBundle();
			auto wireRes = ownedFrontierStudio_->enableSelectedFrontierFeatures( device_, sel, graphicsQueue_,
																				 &renderCfg_, externalRenderer_ );
			if ( !wireRes ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, AppShellError>::failure(
					AppShellError::FrontierInitFailed );
			}
		} else if ( externalRenderer_ == nullptr ) {
			ownedRenderer_ = std::make_unique<engine::render::EngineFrameRenderer>();
			engine::render::FrameSyncRingConfig syncCfg{};
			engine::render::FramePacerConfig pacerCfg{};
			pacerCfg.targetFps = cfg_.targetFps;
			auto initR = ownedRenderer_->init( device_, renderCfg_, syncCfg, pacerCfg, graphicsQueue_ );
			if ( !initR ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, AppShellError>::failure(
					AppShellError::RendererInitFailed );
			}
		}

		if ( frameRenderer() == nullptr || !frameRenderer()->isInitialized() ) {
			shutdown();
			return engine::fx::Result<engine::fx::Unit, AppShellError>::failure( AppShellError::RendererInitFailed );
		}
		if ( compiledMaterialProvider_ != nullptr ) {
			frameRenderer()->setCompiledMaterialProvider( compiledMaterialProvider_ );
		}

		// Sync external shared renderer viewport dimensions if needed.
		if ( frameRenderer()->config().renderWidth != cfg_.initialWidth ||
			 frameRenderer()->config().renderHeight != cfg_.initialHeight ) {
			auto scRes = frameRenderer()->setConfig( renderCfg_ );
			if ( !scRes ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, AppShellError>::failure(
					AppShellError::RendererInitFailed );
			}
		}

		if ( cfg_.enableInputHub ) {
			auto icRes = engine::input::PlatformInputHubConfig::loadDefaultConfig( *registry_ );
			if ( !icRes ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, AppShellError>::failure( AppShellError::InvalidConfig );
			}
			inputHub_ = std::make_unique<engine::input::PlatformInputHub>( *icRes.value() );
			inputHost_ = std::make_unique<engine::input::PlatformInputHost>();
			if ( !inputHost_->attach( *inputHub_ ) ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, AppShellError>::failure( AppShellError::DeviceUnavailable );
			}
		}

		metalLayer_ = externalMetalLayer;
		if ( metalLayer_ != nil ) {
			metalLayer_.device = device_;
			metalLayer_.pixelFormat = MTLPixelFormatBGRA8Unorm;
			metalLayer_.framebufferOnly = NO;
			metalLayer_.drawableSize = CGSizeMake( cfg_.initialWidth, cfg_.initialHeight );
			surfaceMode_ = PresentationSurfaceMode::MetalLayer;
		} else {
			surfaceMode_ = PresentationSurfaceMode::HeadlessOffscreen;
		}

		if ( !allocateOffscreenSurface( cfg_.initialWidth, cfg_.initialHeight ) ) {
			shutdown();
			return engine::fx::Result<engine::fx::Unit, AppShellError>::failure(
				AppShellError::SurfaceAllocationFailed );
		}

		releaseCaptureStagingRing();
		captureActive_ = cfg_.enableCapturePipeline && ( captureSink_ != nullptr );
		if ( captureActive_ ) {
			if ( !ensureCaptureStagingRingAllocated( cfg_.initialWidth, cfg_.initialHeight,
													 activeSurfacePixelFormat() ) ) {
				shutdown();
				return engine::fx::Result<engine::fx::Unit, AppShellError>::failure(
					AppShellError::SurfaceAllocationFailed );
			}
		}
		captureRingNextCursor_ = 0u;
		captureSequenceCounter_ = 0ull;
		captureDeliveredFrameCount_ = 0ull;
		latestFrozenSceneIndex_ = 0ull;
		lastSubmittedSceneIndex_ = 0ull;
		hostSurfaceGeneration_ = 0u;
		consecutiveLostDrawables_ = 0u;
		presentationDirty_ = false;
		pendingCameraCut_ = false;
		lifecycleState_ = AppLifecycleState::Running;

		telemetry_ = AppShellTelemetry{};
		displayPresentedCount_.store( 0ull, std::memory_order_relaxed );
		lastDrawablePresentedSec_.store( 0.0, std::memory_order_relaxed );
		telemetry_.activeWidth = cfg_.initialWidth;
		telemetry_.activeHeight = cfg_.initialHeight;
		telemetry_.captureRingCapacity = captureRingAllocated_ ? captureRingCapacity_ : 0u;
		telemetry_.surfaceMode = surfaceMode_;
		telemetry_.lifecycleState = lifecycleState_;

		return engine::fx::Result<engine::fx::Unit, AppShellError>::success( engine::fx::Unit{} );
	}

	// Harvests all asynchronously GPU-completed capture ring slots in strict submission order
	// and delivers them to the bounded ICaptureFrameSink WITHOUT stalling in-flight GPU work!
	uint32_t drainCompletedCaptures() noexcept {
		if ( captureCompletedPending_.load( std::memory_order_acquire ) == 0u ) {
			return 0u;
		}
		// Collect ready indices sorted by submission sequenceOrder (fixed stack array, 0 allocs).
		std::array<uint32_t, kMaxCaptureRingSlots> readyIdx{};
		uint32_t readyCount = 0u;
		for ( uint32_t i = 0u; i < captureRingCapacity_; ++i ) {
			if ( captureRing_[i].state.load( std::memory_order_acquire ) ==
				 static_cast<uint8_t>( CaptureSlotState::CompletedReady ) ) {
				readyIdx[readyCount++] = i;
			}
		}
		std::sort( readyIdx.begin(), readyIdx.begin() + readyCount, [this]( uint32_t a, uint32_t b ) noexcept {
			return captureRing_[a].sequenceOrder < captureRing_[b].sequenceOrder;
		} );

		uint32_t delivered = 0u;
		engine::render::EngineFrameRenderer* renderer = frameRenderer();
		for ( uint32_t k = 0u; k < readyCount; ++k ) {
			auto& slot = captureRing_[readyIdx[k]];
			if ( renderer != nullptr ) {
				const auto readback =
					renderer->syncRing().tryReadCompletedReadbackForTicket( slot.desc.frameTicket );
				if ( readback.valid() && readback.slotIndex == slot.syncRingSlot &&
					 slot.summaryReadbackOffset <= readback.usedBytes &&
					 sizeof( engine::render::EngineFrameGpuSummary ) <=
						 readback.usedBytes - slot.summaryReadbackOffset ) {
					const auto* rbBase = static_cast<const uint8_t*>( readback.cpuPtr );
					engine::render::EngineFrameGpuSummary summary{};
					std::memcpy( &summary, rbBase + slot.summaryReadbackOffset, sizeof( summary ) );
					if ( summary.magic == engine::render::kEngineFrameSummaryMagic ) {
						slot.desc.pixelDigest = summary.pixelDigest;
						slot.desc.centerRgb[0] = summary.centerR;
						slot.desc.centerRgb[1] = summary.centerG;
						slot.desc.centerRgb[2] = summary.centerB;
					}
				}
			}

			if ( captureSink_ != nullptr && slot.stagingTex != nil && slot.desc.width > 0u &&
				 slot.desc.height > 0u ) {
				const size_t expectedBytes =
					static_cast<size_t>( slot.desc.bytesPerRow ) * static_cast<size_t>( slot.desc.height );
				if ( slot.linearScratch.size() >= expectedBytes ) {
					[slot.stagingTex getBytes:slot.linearScratch.data()
								  bytesPerRow:static_cast<NSUInteger>( slot.desc.bytesPerRow )
								   fromRegion:MTLRegionMake2D( 0, 0, slot.desc.width, slot.desc.height )
								  mipmapLevel:0];
					CaptureFramePayload payload{};
					payload.desc = slot.desc;
					payload.pixelBytes = slot.linearScratch.data();
					payload.pixelByteSize = expectedBytes;
					payload.completedTexture = slot.stagingTex;
					if ( captureSink_->onFrameCompleted( payload ) ) {
						telemetry_.framesCapturedDelivered += 1ull;
						captureDeliveredFrameCount_ += 1ull;
						delivered += 1u;
					}
				}
			}

			slot.desc.frameTicket = 0ull;
			slot.userOnGpuCompleted = nullptr;
			slot.userOnGpuCompletedContext = nullptr;
			slot.state.store( static_cast<uint8_t>( CaptureSlotState::Free ), std::memory_order_release );
			captureCompletedPending_.fetch_sub( 1u, std::memory_order_acq_rel );
			const uint32_t prev = captureInFlightCount_.fetch_sub( 1u, std::memory_order_acq_rel );
			telemetry_.captureRingInFlight = ( prev > 0u ) ? ( prev - 1u ) : 0u;
		}
		return delivered;
	}

	// Waits for all in-flight GPU work to finish, then delivers every completed capture slot.
	void flushAllCaptures() noexcept {
		if ( auto* renderer = frameRenderer(); renderer != nullptr ) {
			(void)renderer->drainAll();
		}
		// Metal invokes addCompletedHandler asynchronously right around/after waitUntilCompleted;
		// wait briefly if any slot is still transitioning from InFlightGpu -> CompletedReady.
		for ( uint32_t spin = 0u; spin < 200u && captureInFlightCount_.load( std::memory_order_acquire ) > 0u; ++spin ) {
			(void)drainCompletedCaptures();
			if ( captureInFlightCount_.load( std::memory_order_acquire ) == 0u ) {
				break;
			}
			[NSThread sleepForTimeInterval:0.0005];
		}
		(void)drainCompletedCaptures();
	}

	void shutdown() noexcept {
		if ( lifecycleState_ == AppLifecycleState::Uninitialized || lifecycleState_ == AppLifecycleState::Shutdown ) {
			return;
		}
		if ( cfg_.drainOnShutdown ) {
			flushAllCaptures();
		}
		if ( captureActive_ && captureSink_ != nullptr ) {
			captureSink_->onCaptureEndOfStream();
		}
		captureActive_ = false;
		captureSink_ = nullptr;

		if ( ownedFrontierStudio_ != nullptr ) {
			ownedFrontierStudio_->shutdown();
			ownedFrontierStudio_.reset();
		}
		if ( ownedRenderer_ != nullptr ) {
			ownedRenderer_->shutdown();
			ownedRenderer_.reset();
		}
		externalFrontierStudio_ = nullptr;
		externalRenderer_ = nullptr;
		attachedGpuScene_ = nullptr;
		compiledMaterialProvider_ = nullptr;
		if ( inputHost_ != nullptr ) {
			inputHost_->detach();
			inputHost_.reset();
		}
		inputHub_.reset();

		releaseCaptureStagingRing();
		offscreenColorTex_ = nil;
		metalLayer_ = nil;
		customDrawableProvider_ = {};
		frameInputProvider_ = {};
		computeQueue_ = nil;
		graphicsQueue_ = nil;
		device_ = nil;
		ownedRegistry_.reset();
		registry_ = nullptr;
		lifecycleState_ = AppLifecycleState::Shutdown;
		telemetry_.lifecycleState = lifecycleState_;
	}

	// Typed underlying EngineFrameRendererError from the last failed render/resize call (zero opaque failure hiding!).
	[[nodiscard]] bool hasLastRenderError() const noexcept { return hasLastRenderError_; }
	[[nodiscard]] engine::render::EngineFrameRendererError lastRenderError() const noexcept {
		return lastRenderError_;
	}
	[[nodiscard]] std::string_view lastRenderErrorName() const noexcept {
		return hasLastRenderError_ ? engine::render::engineFrameRendererErrorName( lastRenderError_ ) : "None";
	}

	// Attach a GpuScene directly to ApplicationShell (works cleanly even when Frontier is OFF!).
	void attachGpuScene( engine::render::scene::GpuScene* scene ) noexcept { attachedGpuScene_ = scene; }
	void detachGpuScene() noexcept { attachedGpuScene_ = nullptr; }
	[[nodiscard]] engine::render::scene::GpuScene* gpuScene() noexcept { return attachedGpuScene_; }
	[[nodiscard]] const engine::render::scene::GpuScene* gpuScene() const noexcept { return attachedGpuScene_; }

	// Opt-in compiled MaterialPipelineRegistry binding (zero overhead / zero dependency on ordinary clients!).
	void attachMaterialPipelineRegistry( engine::materials::ICompiledMaterialProvider* provider ) noexcept {
		compiledMaterialProvider_ = provider;
		if ( auto* r = frameRenderer(); r != nullptr ) {
			r->setCompiledMaterialProvider( provider );
		}
	}
	void detachMaterialPipelineRegistry() noexcept { attachMaterialPipelineRegistry( nullptr ); }
	[[nodiscard]] engine::materials::ICompiledMaterialProvider* compiledMaterialProvider() const noexcept {
		return compiledMaterialProvider_;
	}

	// Typed bounded capture sink attachment (e.g. AVAssetWriter / ProRes / H.264 encoder).
	void setCaptureSink( ICaptureFrameSink* sink, CaptureColorTransfer transfer = CaptureColorTransfer::Rec709 ) noexcept {
		if ( captureSink_ != nullptr && captureSink_ != sink && captureActive_ ) {
			flushAllCaptures();
			captureSink_->onCaptureEndOfStream();
		}
		captureSink_ = sink;
		captureTransfer_ = transfer;
		captureActive_ = ( sink != nullptr ) && cfg_.enableCapturePipeline;
		if ( captureActive_ && lifecycleState_ == AppLifecycleState::Running ) {
			(void)ensureCaptureStagingRingAllocated( telemetry_.activeWidth, telemetry_.activeHeight,
													 activeSurfacePixelFormat() );
		}
	}

	void beginCapture() noexcept {
		if ( captureSink_ != nullptr ) {
			captureActive_ = true;
			if ( lifecycleState_ == AppLifecycleState::Running || lifecycleState_ == AppLifecycleState::Suspended ) {
				(void)ensureCaptureStagingRingAllocated( telemetry_.activeWidth, telemetry_.activeHeight,
														 activeSurfacePixelFormat() );
			}
		}
	}

	void endCapture() noexcept {
		if ( !captureActive_ ) {
			return;
		}
		flushAllCaptures();
		captureActive_ = false;
		releaseCaptureStagingRing();
		if ( captureSink_ != nullptr ) {
			captureSink_->onCaptureEndOfStream();
		}
	}

	void setDrawableProvider( DrawableProviderFn provider, bool activateMetalLayerMode = true ) {
		customDrawableProvider_ = std::move( provider );
		if ( activateMetalLayerMode ) {
			surfaceMode_ = PresentationSurfaceMode::MetalLayer;
			telemetry_.surfaceMode = surfaceMode_;
		}
	}

	void clearDrawableProvider() noexcept {
		customDrawableProvider_ = {};
		surfaceMode_ =
			( metalLayer_ != nil ) ? PresentationSurfaceMode::MetalLayer : PresentationSurfaceMode::HeadlessOffscreen;
		telemetry_.surfaceMode = surfaceMode_;
	}

	void setFrameInputProvider( FrameInputProviderFn provider ) { frameInputProvider_ = std::move( provider ); }

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, AppShellError> resize( uint32_t newWidth,
																			  uint32_t newHeight ) {
		if ( lifecycleState_ != AppLifecycleState::Running && lifecycleState_ != AppLifecycleState::Suspended ) {
			return engine::fx::Result<engine::fx::Unit, AppShellError>::failure( AppShellError::NotInitialized );
		}
		if ( newWidth < cfg_.minWidth || newWidth > cfg_.maxWidth || newHeight < cfg_.minHeight ||
			 newHeight > cfg_.maxHeight ) {
			return engine::fx::Result<engine::fx::Unit, AppShellError>::failure( AppShellError::InvalidDimensions );
		}
		if ( newWidth == telemetry_.activeWidth && newHeight == telemetry_.activeHeight ) {
			return engine::fx::Result<engine::fx::Unit, AppShellError>::success( engine::fx::Unit{} );
		}

		engine::render::EngineFrameRenderer* renderer = frameRenderer();
		if ( renderer == nullptr ) {
			return engine::fx::Result<engine::fx::Unit, AppShellError>::failure( AppShellError::NotInitialized );
		}
		if ( cfg_.drainOnResize ) {
			flushAllCaptures();
		}

		renderCfg_.renderWidth = newWidth;
		renderCfg_.renderHeight = newHeight;
		auto scRes = renderer->setConfig( renderCfg_ );
		if ( !scRes ) {
			lastRenderError_ = scRes.error();
			hasLastRenderError_ = true;
			return engine::fx::Result<engine::fx::Unit, AppShellError>::failure( AppShellError::RenderFailed );
		}

		if ( auto* fs = frontierStudio(); fs != nullptr && fs->hasVisibilityBuffer() ) {
			auto* vb = fs->visibilityBuffer();
			if ( newWidth > vb->gpuPipeline.internalWidth() || newHeight > vb->gpuPipeline.internalHeight() ) {
				auto visCfg = vb->config;
				visCfg.visbufferWidth = std::max( visCfg.visbufferWidth, newWidth );
				visCfg.visbufferHeight = std::max( visCfg.visbufferHeight, newHeight );
				visCfg.enableCheckerboardHalfWidth = false;
				visCfg.hizWidth = std::max<uint32_t>( 1u, visCfg.visbufferWidth / 2u );
				visCfg.hizHeight = std::max<uint32_t>( 1u, visCfg.visbufferHeight / 2u );
				(void)fs->enableVisibilityBuffer( &visCfg );
			}
		}

		if ( !allocateOffscreenSurface( newWidth, newHeight ) ) {
			return engine::fx::Result<engine::fx::Unit, AppShellError>::failure(
				AppShellError::SurfaceAllocationFailed );
		}
		if ( captureRingAllocated_ ) {
			if ( !ensureCaptureStagingRingAllocated( newWidth, newHeight, activeSurfacePixelFormat() ) ) {
				return engine::fx::Result<engine::fx::Unit, AppShellError>::failure(
					AppShellError::SurfaceAllocationFailed );
			}
		}
		if ( metalLayer_ != nil ) {
			metalLayer_.drawableSize = CGSizeMake( newWidth, newHeight );
		}

		telemetry_.activeWidth = newWidth;
		telemetry_.activeHeight = newHeight;
		telemetry_.resizeCount += 1ull;
		hostSurfaceGeneration_ += 1u;
		presentationDirty_ = true;
		return engine::fx::Result<engine::fx::Unit, AppShellError>::success( engine::fx::Unit{} );
	}

	void suspend() noexcept {
		if ( lifecycleState_ != AppLifecycleState::Running ) {
			return;
		}
		if ( cfg_.drainOnSuspend ) {
			flushAllCaptures();
		}
		lifecycleState_ = AppLifecycleState::Suspended;
		presentationDirty_ = false;
		telemetry_.suspendCount += 1ull;
		telemetry_.lifecycleState = lifecycleState_;
	}

	void resume() noexcept {
		if ( lifecycleState_ != AppLifecycleState::Suspended ) {
			return;
		}
		if ( auto* renderer = frameRenderer(); renderer != nullptr ) {
			renderer->invalidateTemporalHistory();
		}
		lifecycleState_ = AppLifecycleState::Running;
		presentationDirty_ = true;
		telemetry_.resumeCount += 1ull;
		telemetry_.lifecycleState = lifecycleState_;
	}

	// ========================================================================
	// Checked EventBus Ingress Helpers (NEVER discard tryPublish failures!)
	// ========================================================================
	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<engine::render::HostSurfaceStateEvent>();
		bus.registerEvent<engine::render::scene::SceneFrameFrozenEvent>();
		bus.registerEvent<engine::render::MaterialPipelineReadyEvent>();
		bus.registerEvent<engine::render::FrameSubmissionOutcomeEvent>();
	}

	[[nodiscard]] static engine::fx::Result<engine::fx::Unit, engine::events::EventError>
	publishHostSurfaceState( engine::events::EventBus& bus, engine::events::SimTimeNs atNs,
							 const engine::render::HostSurfaceStateEvent& ev ) noexcept {
		return bus.tryPublish<engine::render::HostSurfaceStateEvent>(
			atNs, engine::events::kGlobalDomain, ev );
	}

	[[nodiscard]] static engine::fx::Result<engine::fx::Unit, engine::events::EventError>
	publishSceneFrozen( engine::events::EventBus& bus, engine::events::SimTimeNs atNs,
						const engine::render::scene::SceneFrameFrozenEvent& ev ) noexcept {
		return bus.tryPublish<engine::render::scene::SceneFrameFrozenEvent>(
			atNs, engine::events::kGlobalDomain, ev );
	}

	// ========================================================================
	// Real SystemScheduler Domain Integration:
	//   1. InputControl (FixedRate, sim-clock input ingestion)
	//   2. PresentationRender (VariableFrame, event-driven sleep/wake + fx::bracket)
	// ========================================================================
	[[nodiscard]] engine::tick::TickEffect makeInputControlTickEffect() noexcept {
		return engine::tick::TickEffect(
			[this]( const engine::tick::TickEnv& env )
				-> engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError> {
				const auto& clk = env.template get<engine::tick::TickClockView>();
				if ( inputHub_ != nullptr ) {
					const double simSec = static_cast<double>( clk.simTimeNs ) * 1e-9;
					if ( inputHost_ != nullptr ) {
						inputHost_->poll( simSec );
					}
					(void)inputHub_->pump( simSec );
				}
				telemetry_.inputTicksExecuted += 1ull;
				return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::success(
					engine::tick::TickOutcome::keepRunning() );
			} );
	}

	[[nodiscard]] engine::tick::TickEffect makePresentationRenderTickEffect() noexcept {
		return engine::tick::TickEffect(
			[this]( const engine::tick::TickEnv& env )
				-> engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError> {
				const auto& clk = env.template get<engine::tick::TickClockView>();
				const auto& evRt = env.template get<engine::events::EventRuntime>();

				// 1. Harvest any completed async capture slots without blocking GPU.
				(void)drainCompletedCaptures();

				// 2. Drain typed host surface, frozen-scene, and material pipeline events.
				if ( evRt.bus != nullptr ) {
					(void)evRt.bus->drainEach( hostSurfaceCursor_,
											   [this]( const engine::events::EventEnvelope<
													   engine::render::HostSurfaceStateEvent>& e ) noexcept {
												   const auto& p = e.payload;
												   if ( p.suspended != 0u ) {
													   suspend();
												   } else if ( lifecycleState_ == AppLifecycleState::Suspended ) {
													   resume();
												   }
												   if ( p.resized != 0u && p.width > 0u && p.height > 0u ) {
													   (void)resize( p.width, p.height );
												   }
												   if ( p.cameraCut != 0u || p.fovChanged != 0u ) {
													   pendingCameraCut_ = true;
													   if ( auto* r = frameRenderer(); r != nullptr ) {
														   r->invalidateTemporalHistory();
													   }
													   presentationDirty_ = true;
												   }
											   } );

					(void)evRt.bus->drainEach( sceneFrozenCursor_,
											   [this]( const engine::events::EventEnvelope<
													   engine::render::scene::SceneFrameFrozenEvent>& e ) noexcept {
												   const uint64_t rev = ( e.payload.frameRevision != 0ull )
																			? e.payload.frameRevision
																			: e.payload.frameIndex;
												   latestFrozenSceneIndex_ = rev;
												   if ( e.payload.cameraCut != 0u ) {
													   pendingCameraCut_ = true;
												   }
												   presentationDirty_ = true;
											   } );

					(void)evRt.bus->drainEach( materialReadyCursor_,
											   [this]( const engine::events::EventEnvelope<
													   engine::render::MaterialPipelineReadyEvent>& ) noexcept {
												   presentationDirty_ = true;
											   } );
				}

				// 3. Sleep cleanly when suspended or idle (ZERO display-rate polling!).
				if ( lifecycleState_ == AppLifecycleState::Suspended ) {
					telemetry_.framesSkippedSuspended += 1ull;
					return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::success(
						engine::tick::TickOutcome::sleepUntilEvent() );
				}
				if ( !presentationDirty_ ) {
					telemetry_.framesSkippedIdle += 1ull;
					return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::success(
						engine::tick::TickOutcome::sleepUntilEvent() );
				}

				// 4. Submit one variable-rate frame through lazy fx::bracket effect.
				presentationDirty_ = false;
				engine::render::EngineFrameInput frameIn =
					frameInputProvider_ ? frameInputProvider_( clk.simTimeNs, latestFrozenSceneIndex_ )
										: engine::render::EngineFrameInput{};
				if ( frameIn.sceneFrameIndex == 0ull ) {
					frameIn.sceneFrameIndex = latestFrozenSceneIndex_;
				}
				const uint64_t frameDurNs =
					( clk.dtNs > 0ull )
						? clk.dtNs
						: ( 1'000'000'000ull / static_cast<uint64_t>( std::max<uint32_t>( cfg_.targetFps, 1u ) ) );

				auto submitRes = submitPresentationFrame( frameIn, clk.simTimeNs, frameDurNs, false );
				engine::render::FrameSubmissionOutcomeEvent outEv{};
				if ( submitRes ) {
					const auto& rep = submitRes.value();
					lastFrameReport_ = rep;
					outEv.frameTicket = rep.frameTicket;
					outEv.sceneFrameIndex = rep.sceneFrameIndex;
					outEv.frameIndex = static_cast<uint32_t>( rep.frameIndex );
					outEv.succeeded = rep.presented ? 1u : 0u;
					outEv.errorCode = 0u;
					outEv.gpuSubmitted = rep.presented ? 1u : 0u;
					outEv.captured = rep.captureEnqueued ? 1u : 0u;
				} else {
					outEv.sceneFrameIndex = latestFrozenSceneIndex_;
					outEv.succeeded = 0u;
					outEv.errorCode = static_cast<uint8_t>( submitRes.error() );
					outEv.gpuSubmitted = 0u;
					outEv.captured = 0u;
				}

				auto emitRes = engine::tick::inTick(
								   engine::events::emit<engine::render::FrameSubmissionOutcomeEvent>( outEv ) )
								   .run( env );
				if ( !emitRes ) {
					return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
						emitRes.error() );
				}
				if ( !submitRes ) {
					return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
						engine::tick::TickError::domainFault( clk.domain,
															  static_cast<uint32_t>( submitRes.error() ) ) );
				}
				return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::success(
					engine::tick::TickOutcome::sleepUntilEvent() );
			} );
	}

	// Registers both separated domains (InputControl FixedRate + PresentationRender VariableFrame)
	// on an existing engine SystemScheduler + EventBus with full event wakeup routing.
	void registerSchedulerDomains( engine::tick::SystemScheduler& sched, engine::events::EventBus& bus,
								   engine::tick::TickRate inputRate = engine::tick::TickRate::hz( 120u ) ) {
		registerEvents( bus );
		hostSurfaceCursor_ = bus.subscribe<engine::render::HostSurfaceStateEvent>();
		sceneFrozenCursor_ = bus.subscribe<engine::render::scene::SceneFrameFrozenEvent>();
		materialReadyCursor_ = bus.subscribe<engine::render::MaterialPipelineReadyEvent>();

		if ( cfg_.enableInputHub ) {
			engine::tick::DomainConfig inCfg{};
			inCfg.id = engine::tick::domainId( engine::tick::Domain::InputControl );
			inCfg.name = "ApplicationShell.InputControl";
			inCfg.mode = engine::tick::TickMode::FixedRate;
			inCfg.rate = inputRate;
			inCfg.priority = 10u;
			inCfg.parallelSafe = false;
			sched.registerEffectDomain( inCfg, makeInputControlTickEffect() );
		}

		engine::tick::DomainConfig presCfg{};
		presCfg.id = engine::tick::domainId( engine::tick::Domain::PresentationRender );
		presCfg.name = "ApplicationShell.PresentationRender";
		presCfg.mode = engine::tick::TickMode::VariableFrame;
		presCfg.rate = engine::tick::TickRate::hz( std::max<uint32_t>( cfg_.targetFps, 1u ) );
		presCfg.priority = 900u;
		presCfg.startAsleep = true;
		presCfg.parallelSafe = false;
		sched.registerContractDomain<PresentationContract>( presCfg.id, presCfg, makePresentationRenderTickEffect() );
	}

	// Direct variable-frame submission using the EXACT SAME lazy `fx::bracket` effect as
	// `Domain::PresentationRender` (caller supplies authoritative monotonic presentationTimeNs).
	[[nodiscard]] engine::fx::Result<AppShellFrameReport, AppShellError>
	submitPresentationFrame( const engine::render::EngineFrameInput& input, uint64_t presentationTimeNs,
							 uint64_t frameDurationNs = 0ull, bool captureThisFrame = false ) {
		if ( lifecycleState_ == AppLifecycleState::Uninitialized || lifecycleState_ == AppLifecycleState::Shutdown ) {
			return engine::fx::Result<AppShellFrameReport, AppShellError>::failure( AppShellError::NotInitialized );
		}
		(void)drainCompletedCaptures();
		if ( lifecycleState_ == AppLifecycleState::Suspended ) {
			telemetry_.framesSkippedSuspended += 1ull;
			AppShellFrameReport rep{};
			rep.presentationTimeNs = presentationTimeNs;
			rep.width = telemetry_.activeWidth;
			rep.height = telemetry_.activeHeight;
			rep.skippedSuspended = true;
			return engine::fx::Result<AppShellFrameReport, AppShellError>::success( rep );
		}

		const uint64_t durNs =
			( frameDurationNs > 0ull )
				? frameDurationNs
				: ( 1'000'000'000ull / static_cast<uint64_t>( std::max<uint32_t>( cfg_.targetFps, 1u ) ) );

		ShellBracketEnv bracketEnv{};
		bracketEnv.shell = this;
		bracketEnv.presentationTimeNs = presentationTimeNs;
		bracketEnv.frameDurationNs = durNs;
		bracketEnv.baseInput = &input;
		bracketEnv.requestCapture = captureThisFrame;

		auto eff = buildPresentationBracketEffect();
		auto res = eff.run( bracketEnv );
		if ( res ) {
			lastFrameReport_ = res.value();
		}
		return res;
	}

	[[nodiscard]] engine::render::EngineFrameRenderer* frameRenderer() noexcept {
		if ( externalRenderer_ != nullptr ) {
			return externalRenderer_;
		}
		if ( auto* fs = frontierStudio(); fs != nullptr && fs->hasFrameRenderer() ) {
			return fs->frameRenderer();
		}
		return ownedRenderer_.get();
	}
	[[nodiscard]] const engine::render::EngineFrameRenderer* frameRenderer() const noexcept {
		if ( externalRenderer_ != nullptr ) {
			return externalRenderer_;
		}
		if ( const auto* fs = frontierStudio(); fs != nullptr && fs->hasFrameRenderer() ) {
			return fs->frameRenderer();
		}
		return ownedRenderer_.get();
	}
	[[nodiscard]] engine::api::FrontierRenderStudio* frontierStudio() noexcept {
		return ( externalFrontierStudio_ != nullptr ) ? externalFrontierStudio_ : ownedFrontierStudio_.get();
	}
	[[nodiscard]] const engine::api::FrontierRenderStudio* frontierStudio() const noexcept {
		return ( externalFrontierStudio_ != nullptr ) ? externalFrontierStudio_ : ownedFrontierStudio_.get();
	}
	[[nodiscard]] engine::input::PlatformInputHub* inputHub() noexcept { return inputHub_.get(); }
	[[nodiscard]] id<MTLDevice> metalDevice() const noexcept { return device_; }
	[[nodiscard]] id<MTLCommandQueue> graphicsQueue() const noexcept { return graphicsQueue_; }
	[[nodiscard]] id<MTLCommandQueue> computeQueue() const noexcept { return computeQueue_; }
	[[nodiscard]] id<MTLTexture> offscreenColorTexture() const noexcept { return offscreenColorTex_; }
	[[nodiscard]] const ApplicationShellConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] AppLifecycleState lifecycleState() const noexcept { return lifecycleState_; }
	[[nodiscard]] AppShellTelemetry telemetry() const noexcept {
		AppShellTelemetry out = telemetry_;
		out.framesPresentedToDisplay = displayPresentedCount_.load( std::memory_order_acquire );
		out.lastDrawablePresentedTimeSec = lastDrawablePresentedSec_.load( std::memory_order_acquire );
		out.captureRingInFlight = captureInFlightCount_.load( std::memory_order_acquire );
		return out;
	}
	[[nodiscard]] const AppShellFrameReport& lastFrameReport() const noexcept { return lastFrameReport_; }
	[[nodiscard]] bool usesSharedFrameRenderer() const noexcept { return externalRenderer_ != nullptr; }
	[[nodiscard]] uint32_t captureRingInFlightCount() const noexcept {
		return captureInFlightCount_.load( std::memory_order_acquire );
	}
};

#endif // __OBJC__

} // namespace engine::app

#endif // ORRA_ENGINE_APP_APPLICATION_SHELL_HPP_INCLUDED
