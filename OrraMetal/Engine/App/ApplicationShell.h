#pragma once
#ifndef ORRA_ENGINE_APP_APPLICATION_SHELL_H_INCLUDED
#define ORRA_ENGINE_APP_APPLICATION_SHELL_H_INCLUDED

// Pure C++20 PODs, enums, and bounded typed capture sink contracts for OrraMetal's
// Engine-owned ApplicationShell.
// Zero Objective-C, AppKit, growing host frame vectors, PPM-only substitutes, or
// project-specific dependencies.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#ifdef __OBJC__
#import <Metal/Metal.h>
#endif

namespace engine::app {

inline constexpr uint32_t kMaxCaptureRingSlots = 8u;

enum class PresentationSurfaceMode : uint8_t {
	HeadlessOffscreen = 0u,
	MetalLayer = 1u,
};

enum class AppLifecycleState : uint8_t {
	Uninitialized = 0u,
	Running = 1u,
	Suspended = 2u,
	Shutdown = 3u,
};

enum class CapturePixelFormat : uint8_t {
	Bgra8Unorm = 0u,
	Rgba8Unorm = 1u,
	Rgba16Float = 2u,
};

enum class CaptureColorTransfer : uint8_t {
	Linear = 0u,
	Srgb = 1u,
	Rec709 = 2u,
	HdrPq = 3u,
};

enum class AppShellError : uint8_t {
	None = 0u,
	DisabledByConfig,
	InvalidConfig,
	DeviceUnavailable,
	RendererInitFailed,
	FrontierInitFailed,
	SurfaceAllocationFailed,
	DrawableUnavailable,
	RenderFailed,
	CaptureBackpressured,
	CaptureFailed,
	EventPublishFailed,
	InvalidDimensions,
	NotInitialized,
};

[[nodiscard]] constexpr std::string_view appShellErrorName( AppShellError err ) noexcept {
	switch ( err ) {
		case AppShellError::None:
			return "None";
		case AppShellError::DisabledByConfig:
			return "DisabledByConfig";
		case AppShellError::InvalidConfig:
			return "InvalidConfig";
		case AppShellError::DeviceUnavailable:
			return "DeviceUnavailable";
		case AppShellError::RendererInitFailed:
			return "RendererInitFailed";
		case AppShellError::FrontierInitFailed:
			return "FrontierInitFailed";
		case AppShellError::SurfaceAllocationFailed:
			return "SurfaceAllocationFailed";
		case AppShellError::DrawableUnavailable:
			return "DrawableUnavailable";
		case AppShellError::RenderFailed:
			return "RenderFailed";
		case AppShellError::CaptureBackpressured:
			return "CaptureBackpressured";
		case AppShellError::CaptureFailed:
			return "CaptureFailed";
		case AppShellError::EventPublishFailed:
			return "EventPublishFailed";
		case AppShellError::InvalidDimensions:
			return "InvalidDimensions";
		case AppShellError::NotInitialized:
			return "NotInitialized";
	}
	return "Unknown";
}

// Deterministic FNV-1a digest over raw pixel bytes (stateless verification utility).
[[nodiscard]] inline uint32_t computePixelBufferDigest( std::span<const uint8_t> bytes ) noexcept {
	uint32_t h = 2166136261u;
	for ( uint8_t b : bytes ) {
		h ^= static_cast<uint32_t>( b );
		h *= 16777619u;
	}
	return h;
}

// Typed per-frame capture timing, colorimetry, and audio sync metadata delivered
// asynchronously on GPU completion to an engine-generic ICaptureFrameSink (directly
// compatible with AVAssetWriter / ProRes / H.264 / CVPixelBuffer movie encoders).
struct CaptureFrameDescriptor {
	uint64_t frameTicket = 0ull;
	uint64_t sceneFrameIndex = 0ull;
	uint64_t frameIndex = 0ull;
	uint64_t presentationTimeNs = 0ull;
	uint64_t frameDurationNs = 0ull;
	uint32_t width = 0u;
	uint32_t height = 0u;
	uint32_t bytesPerRow = 0u;
	CapturePixelFormat pixelFormat = CapturePixelFormat::Bgra8Unorm;
	CaptureColorTransfer colorTransfer = CaptureColorTransfer::Rec709;
	uint64_t audioStartSampleIndex = 0ull;
	uint32_t audioSampleRateHz = 48000u;
	uint32_t audioChannels = 2u;
	uint32_t pixelDigest = 0u;
	float centerRgb[3]{ 0.0f, 0.0f, 0.0f };
	bool gpuCompletedOk = false;
};

struct CaptureFramePayload {
	CaptureFrameDescriptor desc{};
	const uint8_t* pixelBytes = nullptr;
	size_t pixelByteSize = 0u;
#ifdef __OBJC__
	id<MTLTexture> completedTexture = nil;
#endif
};

// Engine-generic bounded async capture sink interface with explicit backpressure.
// Ownership of pixelBytes / completedTexture lasts strictly for the duration of
// onFrameCompleted(); sinks must copy or encode immediately without retaining the slot.
class ICaptureFrameSink {
public:
	virtual ~ICaptureFrameSink() = default;

	// Called before scheduling a capture blit so encoders (e.g. AVAssetWriter
	// readyForMoreMediaData) apply backpressure instead of growing unbounded RAM.
	[[nodiscard]] virtual bool isReadyForFrame() const noexcept = 0;

	// Invoked on host drain after Metal asynchronously finishes rendering + blitting.
	[[nodiscard]] virtual bool onFrameCompleted( const CaptureFramePayload& payload ) noexcept = 0;

	// Notifies the sink when a frame was dropped due to sink or ring backpressure.
	virtual void onCaptureDroppedBackpressure( uint64_t frameTicket, uint64_t presentationTimeNs ) noexcept {
		(void)frameTicket;
		(void)presentationTimeNs;
	}

	// Invoked cleanly when capture stops or the shell shuts down after draining in-flight slots.
	virtual void onCaptureEndOfStream() noexcept {}
};

struct AppShellTelemetry {
	uint64_t framesSubmitted = 0ull;
	uint64_t framesPresented = 0ull;
	uint64_t framesPresentedToDisplay = 0ull;
	double lastDrawablePresentedTimeSec = 0.0;
	uint64_t framesCapturedDelivered = 0ull;
	uint64_t framesCaptureEnqueued = 0ull;
	uint64_t framesCaptureDroppedBackpressure = 0ull;
	uint64_t framesSkippedSuspended = 0ull;
	uint64_t framesSkippedIdle = 0ull;
	uint64_t inputTicksExecuted = 0ull;
	uint64_t resizeCount = 0ull;
	uint64_t suspendCount = 0ull;
	uint64_t resumeCount = 0ull;
	uint64_t lostDrawableCount = 0ull;
	uint64_t lostDrawableRecoveries = 0ull;
	uint64_t lastPresentedFrameTicket = 0ull;
	uint64_t lastSceneFrameIndex = 0ull;
	uint64_t lastPresentationTimeNs = 0ull;
	uint32_t activeWidth = 0u;
	uint32_t activeHeight = 0u;
	uint32_t captureRingCapacity = 0u;
	uint32_t captureRingInFlight = 0u;
	PresentationSurfaceMode surfaceMode = PresentationSurfaceMode::HeadlessOffscreen;
	AppLifecycleState lifecycleState = AppLifecycleState::Uninitialized;
};

} // namespace engine::app

#endif // ORRA_ENGINE_APP_APPLICATION_SHELL_H_INCLUDED
