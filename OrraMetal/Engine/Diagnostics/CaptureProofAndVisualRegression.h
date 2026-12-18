#pragma once
#ifndef ORRA_ENGINE_DIAGNOSTICS_CAPTURE_PROOF_AND_VISUAL_REGRESSION_H_INCLUDED
#define ORRA_ENGINE_DIAGNOSTICS_CAPTURE_PROOF_AND_VISUAL_REGRESSION_H_INCLUDED

// Pure C++20 ABI constants, enums, trivially-copyable PODs, error types, and
// mirrored schema config for OrraMetal's engine-generic Capture Proof Verifier,
// Deterministic Replay Parity Auditor, and Visual Regression Metrics Engine.
//
// Zero Objective-C, Metal, or project-specific dependencies. Compiles cleanly
// under both pure C++20 (-x c++) and Objective-C++ (-x objective-c++) with
// -std=c++20 -Wall -Wextra -Werror.

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::diagnostics {

// ============================================================================
// Immutable Binary & Cryptographic Format Constants
// ============================================================================

inline constexpr uint32_t kCaptureDiagnosticsSchemaVersion = 1u;
inline constexpr uint32_t kOrtpMagic = 0x5054524Fu; // "ORTP" little-endian
inline constexpr uint8_t kOrtpVersion = 4u;
inline constexpr size_t kOrtpHeaderBytes = 304u;
inline constexpr size_t kOrtpRowBytes = 168u;
inline constexpr size_t kOrtpSealBytes = 32u;
inline constexpr uint64_t kFnv1aOffsetBasis64 = 14695981039346656037ull;
inline constexpr uint64_t kFnv1aPrime64 = 1099511628211ull;
inline constexpr double kPsnrExactMatchDb = 999.0;

// Rec.709 (ITU-R BT.709) & ACEScg (SMPTE ST 2065-1 AP1) photopic luma weights.
inline constexpr std::array<double, 3> kRec709LumaWeights = { 0.2126390059, 0.7151686788, 0.0721923154 };
inline constexpr std::array<double, 3> kAcesCgLumaWeights = { 0.2722287168, 0.6740817658, 0.0536895174 };

// ============================================================================
// Status Codes, Error Model & Result Type
// ============================================================================

enum class DiagnosticStatus : uint8_t {
	Ok = 0u,
	InvalidArgument,
	IoError,
	ParseError,
	DigestMismatch,
	SwappedFrameDetected,
	TruncatedTrackDetected,
	CadenceViolation,
	AvSyncViolation,
	AudioSignalViolation,
	TapeSealInvalid,
	TapeOriginMismatch,
	StateTraceParityMismatch,
	PngCorrupt,
	Mp4BoxInvalid,
	TamperedDuringVerification,
	UnexpectedDirectoryEntry,
	RegressionDetected,
	OutlierDetected,
	EmptyOrBlankRegion,
};

[[nodiscard]] constexpr std::string_view diagnosticStatusName( DiagnosticStatus status ) noexcept {
	switch ( status ) {
		case DiagnosticStatus::Ok:
			return "Ok";
		case DiagnosticStatus::InvalidArgument:
			return "InvalidArgument";
		case DiagnosticStatus::IoError:
			return "IoError";
		case DiagnosticStatus::ParseError:
			return "ParseError";
		case DiagnosticStatus::DigestMismatch:
			return "DigestMismatch";
		case DiagnosticStatus::SwappedFrameDetected:
			return "SwappedFrameDetected";
		case DiagnosticStatus::TruncatedTrackDetected:
			return "TruncatedTrackDetected";
		case DiagnosticStatus::CadenceViolation:
			return "CadenceViolation";
		case DiagnosticStatus::AvSyncViolation:
			return "AvSyncViolation";
		case DiagnosticStatus::AudioSignalViolation:
			return "AudioSignalViolation";
		case DiagnosticStatus::TapeSealInvalid:
			return "TapeSealInvalid";
		case DiagnosticStatus::TapeOriginMismatch:
			return "TapeOriginMismatch";
		case DiagnosticStatus::StateTraceParityMismatch:
			return "StateTraceParityMismatch";
		case DiagnosticStatus::PngCorrupt:
			return "PngCorrupt";
		case DiagnosticStatus::Mp4BoxInvalid:
			return "Mp4BoxInvalid";
		case DiagnosticStatus::TamperedDuringVerification:
			return "TamperedDuringVerification";
		case DiagnosticStatus::UnexpectedDirectoryEntry:
			return "UnexpectedDirectoryEntry";
		case DiagnosticStatus::RegressionDetected:
			return "RegressionDetected";
		case DiagnosticStatus::OutlierDetected:
			return "OutlierDetected";
		case DiagnosticStatus::EmptyOrBlankRegion:
			return "EmptyOrBlankRegion";
	}
	return "Unknown";
}

struct DiagnosticError {
	DiagnosticStatus status = DiagnosticStatus::Ok;
	std::string context{};
	std::string message{};

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << '[' << diagnosticStatusName( status ) << ']';
		if ( !context.empty() )
			oss << ' ' << context << ':';
		if ( !message.empty() )
			oss << ' ' << message;
		return oss.str();
	}
};

template <class T> using DiagnosticResult = engine::fx::Result<T, DiagnosticError>;

template <class T> [[nodiscard]] inline DiagnosticResult<T> diagOk( T value ) {
	return DiagnosticResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline DiagnosticResult<T> diagErr( DiagnosticError error ) {
	return DiagnosticResult<T>::failure( std::move( error ) );
}

template <class T>
[[nodiscard]] inline DiagnosticResult<T> diagErr( DiagnosticStatus status, std::string context,
												  std::string message ) {
	return DiagnosticResult<T>::failure( DiagnosticError{ status, std::move( context ), std::move( message ) } );
}

// ============================================================================
// SHA-256 Digest Value Type (Strict Lowercase Hex)
// ============================================================================

struct Sha256HexDigest {
	std::array<uint8_t, 32> bytes{};

	[[nodiscard]] constexpr bool operator==( const Sha256HexDigest& ) const noexcept = default;
	[[nodiscard]] constexpr auto operator<=>( const Sha256HexDigest& ) const noexcept = default;

	[[nodiscard]] constexpr bool isZero() const noexcept {
		for ( const uint8_t b : bytes ) {
			if ( b != 0u )
				return false;
		}
		return true;
	}

	[[nodiscard]] std::string toHex() const {
		static constexpr char kHex[] = "0123456789abcdef";
		std::string out( 64u, '0' );
		for ( size_t i = 0u; i < bytes.size(); ++i ) {
			out[i * 2u] = kHex[( bytes[i] >> 4u ) & 0x0Fu];
			out[i * 2u + 1u] = kHex[bytes[i] & 0x0Fu];
		}
		return out;
	}

	[[nodiscard]] static bool isLowerHex64( std::string_view hex ) noexcept {
		if ( hex.size() != 64u )
			return false;
		for ( const char ch : hex ) {
			const bool digit = ( ch >= '0' && ch <= '9' );
			const bool lower = ( ch >= 'a' && ch <= 'f' );
			if ( !digit && !lower )
				return false;
		}
		return true;
	}

	[[nodiscard]] static std::optional<Sha256HexDigest> fromLowerHex( std::string_view hex ) noexcept {
		if ( !isLowerHex64( hex ) )
			return std::nullopt;
		auto nibble = []( char ch ) noexcept -> uint8_t {
			return ( ch >= '0' && ch <= '9' ) ? static_cast<uint8_t>( ch - '0' )
											  : static_cast<uint8_t>( 10 + ( ch - 'a' ) );
		};
		Sha256HexDigest out{};
		for ( size_t i = 0u; i < 32u; ++i ) {
			out.bytes[i] =
				static_cast<uint8_t>( ( nibble( hex[i * 2u] ) << 4u ) | nibble( hex[i * 2u + 1u] ) );
		}
		return out;
	}
};
static_assert( std::is_trivially_copyable_v<Sha256HexDigest> );

// ============================================================================
// Color Space, Pixel Format & Geometry PODs
// ============================================================================

enum class ColorSpace : uint8_t {
	Rec709 = 0u,
	AcesCg = 1u,
};

[[nodiscard]] constexpr std::string_view colorSpaceName( ColorSpace cs ) noexcept {
	switch ( cs ) {
		case ColorSpace::Rec709:
			return "rec709";
		case ColorSpace::AcesCg:
			return "acescg";
	}
	return "unknown";
}

enum class PixelFormat : uint8_t {
	Rgb8 = 0u,
	Rgba8 = 1u,
	RgbFloat32 = 2u,
};

struct RectI {
	uint32_t x = 0u;
	uint32_t y = 0u;
	uint32_t width = 0u;
	uint32_t height = 0u;

	[[nodiscard]] constexpr bool empty() const noexcept { return width == 0u || height == 0u; }
	[[nodiscard]] constexpr bool operator==( const RectI& ) const noexcept = default;
};
static_assert( std::is_trivially_copyable_v<RectI> );

// ============================================================================
// Mirrored Engine Config Schema
//   Engine/Diagnostics/CaptureProofAndVisualRegression ->
//   Engine/Config/Diagnostics/capture_proof_and_visual_regression_config.json
// ============================================================================

struct CaptureProofAndVisualRegressionConfig {
	uint32_t schemaVersion = kCaptureDiagnosticsSchemaVersion;
	bool enabled = true;
	std::string receiptProductPrefix = "OrraEngine";
	uint32_t maxRecordBytes = 1048576u;
	uint32_t maxShotRecordBytes = 65536u;
	uint32_t maxTakeRecordBytes = 4096u;
	uint32_t maxPngBytes = 67108864u;
	uint32_t maxPngChunks = 20000u;
	uint32_t maxTapeTicks = 14400u;
	uint32_t tapeSampleRateHz = 120u;
	uint32_t expectedVideoFps = 60u;
	uint32_t referenceFilmFps = 24u;
	uint32_t expectedAudioSampleRateHz = 48000u;
	uint32_t expectedAudioChannels = 2u;
	double maxAvSyncDriftMs = 1.0;
	double minAudioPeak = 1e-6;
	double maxAudioPeak = 0.999999;
	ColorSpace defaultColorSpace = ColorSpace::Rec709;
	uint32_t ssimWindowRadius = 3u;
	double ssimK1 = 0.01;
	double ssimK2 = 0.03;
	double psnrPassDb = 40.0;
	double ssimPassThreshold = 0.985;
	double maxP99DeltaCode = 4.0;
	uint32_t maxPeakDeltaCode = 16u;
	uint32_t outlierMinChannelCode = 160u;
	double outlierMaxNeighborLumaCode = 80.0;
	uint32_t flickerMotionSearchRadius = 2u;
	double maxTemporalFlickerIndex = 2.5;
	double minEdgeEnergyRatio = 0.85;

	[[nodiscard]] bool operator==( const CaptureProofAndVisualRegressionConfig& ) const = default;

	[[nodiscard]] static engine::core::ConfigResult<CaptureProofAndVisualRegressionConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		CaptureProofAndVisualRegressionConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( kCaptureDiagnosticsSchemaVersion );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.receiptProductPrefix = r.requireString( "receipt_product_prefix", false );
		cfg.maxRecordBytes = r.requireUint( "max_record_bytes", 1024u, 256u * 1024u * 1024u );
		cfg.maxShotRecordBytes = r.requireUint( "max_shot_record_bytes", 256u, 64u * 1024u * 1024u );
		cfg.maxTakeRecordBytes = r.requireUint( "max_take_record_bytes", 256u, 16u * 1024u * 1024u );
		cfg.maxPngBytes = r.requireUint( "max_png_bytes", 4096u, 512u * 1024u * 1024u );
		cfg.maxPngChunks = r.requireUint( "max_png_chunks", 4u, 1000000u );
		cfg.maxTapeTicks = r.requireUint( "max_tape_ticks", 1u, 1000000u );
		cfg.tapeSampleRateHz = r.requireUint( "tape_sample_rate_hz", 1u, 1000u );
		cfg.expectedVideoFps = r.requireUint( "expected_video_fps", 1u, 240u );
		cfg.referenceFilmFps = r.requireUint( "reference_film_fps", 1u, 240u );
		cfg.expectedAudioSampleRateHz = r.requireUint( "expected_audio_sample_rate_hz", 8000u, 384000u );
		cfg.expectedAudioChannels = r.requireUint( "expected_audio_channels", 1u, 16u );
		cfg.maxAvSyncDriftMs = r.requireDouble( "max_av_sync_drift_ms", 0.0, 1000.0 );
		cfg.minAudioPeak = r.requireDouble( "min_audio_peak", 0.0, 1.0 );
		cfg.maxAudioPeak = r.requireDouble( "max_audio_peak", 0.0, 1.0 );
		const std::string csStr = r.requireString( "default_color_space", false );
		if ( r.ok() ) {
			if ( csStr == "rec709" )
				cfg.defaultColorSpace = ColorSpace::Rec709;
			else if ( csStr == "acescg" )
				cfg.defaultColorSpace = ColorSpace::AcesCg;
			else
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_color_space",
						"expected 'rec709' or 'acescg'" );
		}
		cfg.ssimWindowRadius = r.requireUint( "ssim_window_radius", 1u, 7u );
		cfg.ssimK1 = r.requireDouble( "ssim_k1", 1e-6, 1.0 );
		cfg.ssimK2 = r.requireDouble( "ssim_k2", 1e-6, 1.0 );
		cfg.psnrPassDb = r.requireDouble( "psnr_pass_db", 0.0, 999.0 );
		cfg.ssimPassThreshold = r.requireDouble( "ssim_pass_threshold", 0.0, 1.0 );
		cfg.maxP99DeltaCode = r.requireDouble( "max_p99_delta_code", 0.0, 255.0 );
		cfg.maxPeakDeltaCode = r.requireUint( "max_peak_delta_code", 0u, 255u );
		cfg.outlierMinChannelCode = r.requireUint( "outlier_min_channel_code", 1u, 255u );
		cfg.outlierMaxNeighborLumaCode = r.requireDouble( "outlier_max_neighbor_luma_code", 0.0, 255.0 );
		cfg.flickerMotionSearchRadius = r.requireUint( "flicker_motion_search_radius", 0u, 16u );
		cfg.maxTemporalFlickerIndex = r.requireDouble( "max_temporal_flicker_index", 0.0, 255.0 );
		cfg.minEdgeEnergyRatio = r.requireDouble( "min_edge_energy_ratio", 0.0, 2.0 );

		if ( r.ok() && cfg.minAudioPeak >= cfg.maxAudioPeak ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_audio_peak",
					"min_audio_peak must be strictly less than max_audio_peak" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<CaptureProofAndVisualRegressionConfig>( std::move( st ).error() );
		return engine::core::configOk<CaptureProofAndVisualRegressionConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CaptureProofAndVisualRegressionConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CaptureProofAndVisualRegressionConfig>(
			"Diagnostics/CaptureProofAndVisualRegression" );
	}
};

// ============================================================================
// Capture Proof, Timeline & Replay Parity Contracts
// ============================================================================

struct CaptureProofReceipt {
	std::string productPrefix{};
	Sha256HexDigest buildDigest{};
	Sha256HexDigest shotDigest{};
	Sha256HexDigest takeDigest{};

	[[nodiscard]] std::string formatLaunchPrefix() const {
		return productPrefix + " build " + buildDigest.toHex() + " shot " + shotDigest.toHex();
	}

	[[nodiscard]] std::string formatNote() const {
		return formatLaunchPrefix() + " take " + takeDigest.toHex();
	}
};

struct FrameManifestEntry {
	uint32_t frameIndex = 0u;
	std::string filename{};
	Sha256HexDigest pngSha256{};
};

struct VerifiedCaptureSummary {
	CaptureProofReceipt receipt{};
	Sha256HexDigest manifestSha256{};
	std::string gpuName{};
	std::string rayMode{};
	std::string viewMode{};
	uint32_t samples = 1u;
	double exposureCompensation = 1.0;
	bool unculled = false;
	bool sparse = false;
	uint32_t width = 0u;
	uint32_t height = 0u;
	uint32_t totalPictures = 0u;
	uint32_t verifiedPngCount = 0u;
	uint64_t startTick = 0u;
	uint32_t inputTicks = 0u;
	uint32_t verifiedBuildProducts = 0u;
	uint32_t verifiedAssets = 0u;
	Sha256HexDigest stampsDigest{};
	std::optional<uint32_t> rejectedSwapFrameIndex{};
	std::vector<FrameManifestEntry> frames{};
};

struct VideoPacketTiming {
	int64_t pts = 0;
	int64_t dts = 0;
	int64_t duration = 0;
	int64_t timeBaseNum = 1;
	int64_t timeBaseDen = 60000;
};
static_assert( std::is_trivially_copyable_v<VideoPacketTiming> );

struct AudioTrackInfo {
	uint32_t sampleRateHz = 48000u;
	uint32_t channels = 2u;
	int64_t startPts = 0;
	int64_t durationTs = 0;
	int64_t timeBaseNum = 1;
	int64_t timeBaseDen = 48000;
};
static_assert( std::is_trivially_copyable_v<AudioTrackInfo> );

struct TimelineAuditReport {
	bool passed = false;
	bool monotonicPts = true;
	bool monotonicDts = true;
	bool cadenceOk = true;
	bool avSyncOk = true;
	bool audioFormatOk = true;
	bool audioSignalOk = true;
	bool truncatedVideo = false;
	bool truncatedAudio = false;
	uint32_t expectedVideoFrames = 0u;
	uint32_t actualVideoFrames = 0u;
	uint32_t targetFps = 60u;
	double videoDurationMs = 0.0;
	double audioDurationMs = 0.0;
	double avDriftMs = 0.0;
	double audioPeak = 0.0;
	uint64_t nonFiniteAudioSamples = 0u;
	uint32_t firstViolationIndex = 0u;
	DiagnosticStatus status = DiagnosticStatus::Ok;
	std::string detail{};
};

// Binary ORTP v4 tick record mirroring the exact 168-byte wire layout.
struct OrtpTickRow {
	uint32_t inputWords[6]{}; // x, y, yaw, pitch, zoom, level (IEEE-754 float bits)
	int8_t flags[6]{};		  // sprint, jump, dash, cut, active, linked
	int32_t answers = 0;
	uint32_t rootWords[4]{}; // IEEE-754 float bits (preserves signed zero)
	uint32_t gaitWords[4]{}; // IEEE-754 float bits
	uint64_t motorHash = 0u;
	uint64_t witnessHash = 0u;
	uint64_t commandStamp = 0u;
	uint64_t poseHash = 0u;
	uint64_t encounterU64[2]{};
	int32_t encounterToken = 0;
	int8_t encounterType = 0;
	int8_t encounterIsolated = 0;
	uint8_t encounterBeat = 0u;
	uint8_t encounterEligible = 0u;
	int32_t encounterVictories = 0;
	uint32_t encounterScalars[9]{};
	uint8_t parryFlag = 0u;
	uint8_t focusFlag = 0u;
	uint32_t actionBits = 0u;

	[[nodiscard]] uint64_t computeCommandStamp( uint64_t absoluteTick ) const noexcept {
		const std::array<uint64_t, 14> fields = {
			absoluteTick,
			static_cast<uint64_t>( inputWords[0] ),
			static_cast<uint64_t>( inputWords[1] ),
			static_cast<uint64_t>( static_cast<int64_t>( flags[0] ) ),
			static_cast<uint64_t>( static_cast<int64_t>( flags[1] ) ),
			static_cast<uint64_t>( static_cast<int64_t>( flags[2] ) ),
			static_cast<uint64_t>( static_cast<int64_t>( answers ) ),
			static_cast<uint64_t>( inputWords[2] ),
			static_cast<uint64_t>( inputWords[3] ),
			static_cast<uint64_t>( inputWords[4] ),
			static_cast<uint64_t>( static_cast<int64_t>( flags[3] ) ),
			static_cast<uint64_t>( parryFlag ),
			static_cast<uint64_t>( focusFlag ),
			static_cast<uint64_t>( actionBits ),
		};
		uint64_t h = kFnv1aOffsetBasis64;
		for ( const uint64_t v : fields ) {
			h = ( h ^ v ) * kFnv1aPrime64;
		}
		return h;
	}
};

struct OrtpInitialEncounterState {
	uint64_t u64Fields[2]{};
	int32_t token = 0;
	int8_t type = 0;
	int8_t isolated = 0;
	uint8_t beat = 0u;
	uint8_t eligible = 0u;
	int32_t victories = 0;
	uint32_t scalars[9]{};
};

struct ParsedOrtpTape {
	uint8_t lane = 0u;
	uint32_t sampleRateHz = 120u;
	uint32_t tickCount = 0u;
	Sha256HexDigest buildDigest{};
	Sha256HexDigest shotDigest{};
	Sha256HexDigest assetsJsonDigest{};
	Sha256HexDigest tapeSha256{};
	uint64_t initialHeaderWords[4]{}; // startTick, initialMotor, initialPose, initialWitness
	OrtpInitialEncounterState initialEncounter{};
	std::vector<OrtpTickRow> rows{};
	Sha256HexDigest computedStateTraceDigest{};
};

struct ReplayParityDescriptor {
	Sha256HexDigest buildDigest{};
	Sha256HexDigest shotDigest{};
	Sha256HexDigest assetsJsonDigest{};
	std::string gpuName{};
	std::string rayMode{};
	std::string lightingMode{};
	std::string viewMode{};
	uint32_t width = 0u;
	uint32_t height = 0u;
	uint32_t samples = 1u;
	double exposureCompensation = 1.0;
	bool unculled = false;
	uint32_t pictures = 0u;
	uint64_t startTick = 0u;
	uint32_t inputTicks = 0u;
	Sha256HexDigest stampsDigest{};
};

struct ReplayParityReport {
	bool passed = false;
	uint32_t verifiedTicks = 0u;
	Sha256HexDigest tapeSha256{};
	Sha256HexDigest stateTraceDigest{};
	bool rejectedForgedOrigin = false;
	DiagnosticStatus status = DiagnosticStatus::Ok;
	std::string detail{};
};

// ============================================================================
// Visual Regression, Flicker, Edge Energy, Outlier & A/B Scorecard PODs
// ============================================================================

struct ImageViewU8 {
	const uint8_t* data = nullptr;
	uint32_t width = 0u;
	uint32_t height = 0u;
	uint32_t strideBytes = 0u;
	PixelFormat format = PixelFormat::Rgb8;

	[[nodiscard]] uint32_t channels() const noexcept { return format == PixelFormat::Rgba8 ? 4u : 3u; }
	[[nodiscard]] bool valid() const noexcept {
		return data != nullptr && width > 0u && height > 0u && strideBytes >= width * channels() &&
			   ( format == PixelFormat::Rgb8 || format == PixelFormat::Rgba8 );
	}
};

struct ImageViewF32 {
	const float* data = nullptr;
	uint32_t width = 0u;
	uint32_t height = 0u;
	uint32_t strideFloats = 0u;

	[[nodiscard]] bool valid() const noexcept {
		return data != nullptr && width > 0u && height > 0u && strideFloats >= width * 3u;
	}
};

struct MotionVector2f {
	float dx = 0.0f;
	float dy = 0.0f;
};
static_assert( std::is_trivially_copyable_v<MotionVector2f> );

struct SpatialOutlierSample {
	double contrastOverNeighbors = 0.0;
	uint32_t frameIndex = 0u;
	uint32_t x = 0u;
	uint32_t y = 0u;
	uint8_t rgb[3]{};
};
static_assert( std::is_trivially_copyable_v<SpatialOutlierSample> );

struct SpatialOutlierReport {
	uint64_t evaluatedPixels = 0u;
	uint64_t outlierCount = 0u;
	uint64_t darkSupportPixels = 0u;
	uint64_t chromaticSupportPixels = 0u;
	bool hasWorst = false;
	SpatialOutlierSample worst{};
	std::vector<uint64_t> perFrameOutliers{};
};

struct TemporalFlickerReport {
	uint32_t frameCount = 0u;
	uint32_t evaluatedTriplets = 0u;
	uint64_t validPixelSamples = 0u;
	double meanAbsSecondDiff = 0.0;
	double normalizedFlickerIndex = 0.0; // mean(|I(t-1) - 2*I(t) + I(t+1)|) / sqrt(6)
	double rmsSecondDiff = 0.0;
	double p99SecondDiff = 0.0;
	double maxSecondDiff = 0.0;
	double meanEdgeEnergyRms = 0.0;
	double meanHorizontalGradAbs = 0.0;
	bool usedExplicitMotionVectors = false;
};

struct VisualMetricsResult {
	uint64_t pixelCount = 0u;
	uint64_t changedPixels = 0u;
	uint64_t pixelsAbove1 = 0u;
	uint64_t pixelsAbove4 = 0u;
	uint64_t pixelsAbove16 = 0u;
	double meanAbsRgbDelta = 0.0;
	double meanSignedRgbDelta = 0.0;
	double meanSignedLumaDelta = 0.0;
	double p95ChannelDelta = 0.0;
	double p99ChannelDelta = 0.0;
	double maxChannelDelta = 0.0;
	uint32_t firstMaxX = 0u;
	uint32_t firstMaxY = 0u;
	double mse = 0.0;
	double rmse = 0.0;
	double psnrDb = kPsnrExactMatchDb;
	double ssim = 1.0;
	double refEdgeEnergyRms = 0.0;
	double candEdgeEnergyRms = 0.0;
	double edgeEnergyRatio = 1.0;
	uint64_t outlierCount = 0u;
	bool passed = true;
};

struct RegionScorecardEntry {
	std::string name{};
	RectI roi{};
	VisualMetricsResult metrics{};
};

struct AbVisualScorecard {
	std::string baselineLabel{};
	std::string candidateLabel{};
	ColorSpace colorSpace = ColorSpace::Rec709;
	VisualMetricsResult globalMetrics{};
	std::vector<RegionScorecardEntry> regions{};
	std::optional<TemporalFlickerReport> baselineTemporal{};
	std::optional<TemporalFlickerReport> candidateTemporal{};
	std::optional<SpatialOutlierReport> candidateOutliers{};
	bool allPassed = true;
	std::vector<std::string> failureReasons{};

	[[nodiscard]] std::string toJson() const;
	[[nodiscard]] std::string toMarkdown() const;
};

} // namespace engine::diagnostics

#endif // ORRA_ENGINE_DIAGNOSTICS_CAPTURE_PROOF_AND_VISUAL_REGRESSION_H_INCLUDED
