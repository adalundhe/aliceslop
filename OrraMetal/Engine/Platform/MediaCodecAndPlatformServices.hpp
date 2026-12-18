#pragma once

// ============================================================================
// Cutting-Edge Pillar 10: MediaCodecAndPlatformServices
//
// Pure C++20 Host Platform Services + Live Apple Silicon Objective-C++ Bindings:
//   1. Strict Mirrored JSON Configuration (`media_codec_and_platform_services_config.json`)
//      via `engine::core::ConfigRegistry` / `ConfigReader` (zero hardcoded policy limits,
//      upward overrides, strict negative-control validation, zero-cost disabled path).
//   2. `ThermalAndProMotionGovernor`: Hysteresis-guarded state machine reacting to
//      macOS `NSProcessInfo.processInfo.thermalState`, battery mode, and frame-time
//      pressure to step ProMotion Hz (`120 -> 60 -> 40 -> 30`) and render-scale/VFX
//      tiers cleanly without flapping (zero steady-state heap allocations).
//   3. `UnifiedGamepadRouter`: Hot-plug connect/disconnect tracking, radial deadzone +
//      response-curve shaping, DualSense adaptive trigger resistance envelopes, and
//      complementary gyro/IMU aim fusion (zero steady-state heap allocations).
//   4. `CloudSaveConflictResolver`: Fixed 8-peer vector-clock causal ordering +
//      deterministic 3-way conflict resolution (`PreferNewerCausal`,
//      `KeepHigherProgress`, `ManualConflictFork`) with hardware-accelerated ARM64
//      FIPS 180-4 SHA-256 payload integrity (zero steady-state heap allocations).
//   5. `PlatformAchievementQueue`: Deduplicated idempotent achievement & rich-presence
//      fixed-capacity event ring (zero steady-state heap allocations).
//   6. `#ifdef __OBJC__` `VideoToolboxHardwareCodec`: Live Apple Silicon hardware
//      `VTCompressionSession` + `VTDecompressionSession` + `CVMetalTextureCache`
//      zero-copy NV12 <-> Metal 3.1 compute round-trip (H.264 / HEVC / ProRes 422,
//      exact 60 fps `CMTime` PTS, AVCC + Annex-B bitstream extraction).
//
// 100% engine-generic. Zero Game/ or project-specific references.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Persistence/Frontier/Sha256.hpp"
#include "Engine/Platform/MediaCodecAndPlatformServices.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <VideoToolbox/VideoToolbox.h>
#endif

namespace engine::platform {

inline constexpr float kPlatformTwoPi = 6.28318530717958647692f;
inline constexpr float kPlatformMsPerSec = 1000.0f;

// ============================================================================
// 1. Strict Mirrored Configuration Schema (Zero Hardcoded Policy Limits)
// ============================================================================

enum class CloudConflictPolicy : uint32_t {
	PreferNewerCausal = 0u,
	KeepHigherProgress = 1u,
	ManualConflictFork = 2u,
};

struct VideoCodecConfig {
	bool enabled = true;
	VideoCodecKind codecKind = kVideoH264;
	VideoColorMatrix colorMatrix = kMatrixRec709Limited;
	VideoTransferKind transferKind = kTransferRec709;
	uint32_t width = 1920u;
	uint32_t height = 1080u;
	uint32_t fps = 60u;
	int64_t bitrateBps = 12000000ll;
	uint32_t keyframeIntervalFrames = 60u;
	uint32_t maxFrameDelayCount = 0u;
	bool allowFrameReordering = false;
	bool realtimeEncode = true;
	float sdrReferenceNits = 100.0f;
	float pqPeakNits = 10000.0f;
	float exposureScale = 1.0f;
	uint32_t gpuThreadgroupWidth = 8u;
	uint32_t gpuThreadgroupHeight = 8u;
	float minRoundtripPsnrDb = 28.0f;
	uint32_t maxPacketQueueCapacity = 64u;

	[[nodiscard]] bool operator==( const VideoCodecConfig& ) const noexcept = default;
};

struct ThermalQualityTierConfig {
	uint32_t targetRefreshHz = 60u;
	float renderScaleFactor = 1.0f;
	uint32_t shadowTier = 3u;
	uint32_t giTier = 3u;
	float particleBudgetScale = 1.0f;

	[[nodiscard]] bool operator==( const ThermalQualityTierConfig& ) const noexcept = default;
};

struct ThermalGovernorConfig {
	bool enabled = true;
	uint32_t promotionMaxHz = 120u;
	uint32_t batteryMaxHz = 60u;
	float stepDownCooldownSec = 1.5f;
	float recoveryHysteresisSec = 6.0f;
	float frameTimePressureRatio = 1.1f;
	float frameTimeRecoveryRatio = 0.85f;
	float frameTimeEmaAlpha = 0.2f;
	float batteryRenderScaleMultiplier = 0.9f;
	float batteryParticleScaleMultiplier = 0.75f;
	std::array<ThermalQualityTierConfig, kThermalStateCount> tiers{};

	[[nodiscard]] bool operator==( const ThermalGovernorConfig& ) const noexcept = default;
};

struct GamepadRouterConfig {
	bool enabled = true;
	uint32_t maxConnectedControllers = 8u;
	uint32_t hotplugEventCapacity = 32u;
	float stickInnerDeadzone = 0.12f;
	float stickOuterDeadzone = 0.96f;
	float stickResponseExponent = 1.6f;
	float triggerDeadzone = 0.04f;
	float gyroSensitivityRadPerSec = 1.0f;
	float gyroSmoothingAlpha = 0.35f;
	float gyroBiasClampRps = 0.03f;
	float accelGravityBlendAlpha = 0.04f;
	float adaptiveTriggerMaxResistance = 1.0f;

	[[nodiscard]] bool operator==( const GamepadRouterConfig& ) const noexcept = default;
};

struct CloudSaveConfig {
	bool enabled = true;
	uint32_t maxVectorClockPeers = kCloudVectorClockMaxPeers;
	CloudConflictPolicy defaultConflictPolicy = CloudConflictPolicy::PreferNewerCausal;
	bool requireSha256Integrity = true;
	uint32_t maxSaveSlots = 32u;
	uint64_t maxPayloadBytes = 16777216ull;

	[[nodiscard]] bool operator==( const CloudSaveConfig& ) const noexcept = default;
};

struct AchievementsAndPresenceConfig {
	bool enabled = true;
	uint32_t achievementQueueCapacity = 128u;
	uint32_t dedupTableCapacity = 256u;
	uint32_t presenceQueueCapacity = 32u;
	uint32_t maxPresenceTextBytes = 128u;

	[[nodiscard]] bool operator==( const AchievementsAndPresenceConfig& ) const noexcept = default;
};

namespace detail {

[[nodiscard]] inline bool parseVideoCodecKind( std::string_view s, VideoCodecKind& out ) noexcept {
	if ( s == "h264" ) {
		out = kVideoH264;
		return true;
	}
	if ( s == "hevc" ) {
		out = kVideoHevc;
		return true;
	}
	if ( s == "prores422" ) {
		out = kVideoProRes422;
		return true;
	}
	return false;
}

[[nodiscard]] inline bool parseVideoColorMatrix( std::string_view s, VideoColorMatrix& out ) noexcept {
	if ( s == "rec709_limited" ) {
		out = kMatrixRec709Limited;
		return true;
	}
	if ( s == "rec709_full" ) {
		out = kMatrixRec709Full;
		return true;
	}
	if ( s == "rec2020_pq" ) {
		out = kMatrixRec2020Pq;
		return true;
	}
	return false;
}

[[nodiscard]] inline bool parseVideoTransferKind( std::string_view s, VideoTransferKind& out ) noexcept {
	if ( s == "rec709" ) {
		out = kTransferRec709;
		return true;
	}
	if ( s == "srgb" ) {
		out = kTransferSrgb;
		return true;
	}
	if ( s == "st2084_pq" ) {
		out = kTransferSt2084Pq;
		return true;
	}
	if ( s == "linear" ) {
		out = kTransferLinear;
		return true;
	}
	return false;
}

[[nodiscard]] inline bool parseCloudConflictPolicy( std::string_view s, CloudConflictPolicy& out ) noexcept {
	if ( s == "prefer_newer_causal" ) {
		out = CloudConflictPolicy::PreferNewerCausal;
		return true;
	}
	if ( s == "keep_higher_progress" ) {
		out = CloudConflictPolicy::KeepHigherProgress;
		return true;
	}
	if ( s == "manual_conflict_fork" ) {
		out = CloudConflictPolicy::ManualConflictFork;
		return true;
	}
	return false;
}

[[nodiscard]] inline uint64_t fnv1aHash64( std::string_view text, uint64_t seed = 14695981039346656037ull ) noexcept {
	uint64_t h = seed;
	for ( const unsigned char ch : text ) {
		h ^= static_cast<uint64_t>( ch );
		h *= 1099511628211ull;
	}
	return h;
}

[[nodiscard]] inline uint32_t nextPowerOfTwoU32( uint32_t v ) noexcept {
	if ( v <= 1u ) {
		return 1u;
	}
	--v;
	v |= v >> 1u;
	v |= v >> 2u;
	v |= v >> 4u;
	v |= v >> 8u;
	v |= v >> 16u;
	return v + 1u;
}

} // namespace detail

struct MediaCodecAndPlatformServicesConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	VideoCodecConfig videoCodec{};
	ThermalGovernorConfig thermalGovernor{};
	GamepadRouterConfig gamepadRouter{};
	CloudSaveConfig cloudSave{};
	AchievementsAndPresenceConfig achievementsAndPresence{};

	[[nodiscard]] bool operator==( const MediaCodecAndPlatformServicesConfig& ) const noexcept = default;

	[[nodiscard]] VideoColorConvertUniforms buildVideoUniforms( bool applyEotf = true,
																bool clampGamut = true,
																bool centerCosited = true ) const noexcept {
		VideoColorConvertUniforms u{};
		u.width = videoCodec.width;
		u.height = videoCodec.height;
		u.colorMatrix = static_cast<uint32_t>( videoCodec.colorMatrix );
		u.transferKind = static_cast<uint32_t>( videoCodec.transferKind );
		u.exposureScale = videoCodec.exposureScale;
		u.sdrReferenceNits = videoCodec.sdrReferenceNits;
		u.pqPeakNits = videoCodec.pqPeakNits;
		uint32_t flags = ( enabled && videoCodec.enabled ) ? kVideoFlagEnabled : kVideoFlagNone;
		if ( applyEotf ) {
			flags |= kVideoFlagApplyEotf;
		}
		if ( clampGamut ) {
			flags |= kVideoFlagClampGamut;
		}
		if ( centerCosited ) {
			flags |= kVideoFlagChromaCenterCosited;
		}
		u.flags = flags;
		return u;
	}

	[[nodiscard]] static engine::core::ConfigResult<MediaCodecAndPlatformServicesConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		MediaCodecAndPlatformServicesConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );

		r.requireObject( "video_codec", [&]( engine::core::ConfigReader& vc ) {
			cfg.videoCodec.enabled = vc.requireBool( "enabled" );
			const std::string codecStr = vc.requireString( "codec_kind", false );
			const std::string matrixStr = vc.requireString( "color_matrix", false );
			const std::string transferStr = vc.requireString( "transfer_kind", false );
			cfg.videoCodec.width = vc.requireUintAtLeast( "width", 16u );
			cfg.videoCodec.height = vc.requireUintAtLeast( "height", 16u );
			cfg.videoCodec.fps = vc.requireUintAtLeast( "fps", 1u );
			cfg.videoCodec.bitrateBps = vc.requireInt64AtLeast( "bitrate_bps", 100000ll );
			cfg.videoCodec.keyframeIntervalFrames = vc.requireUintAtLeast( "keyframe_interval_frames", 1u );
			cfg.videoCodec.maxFrameDelayCount = vc.requireUintAtLeast( "max_frame_delay_count", 0u );
			cfg.videoCodec.allowFrameReordering = vc.requireBool( "allow_frame_reordering" );
			cfg.videoCodec.realtimeEncode = vc.requireBool( "realtime_encode" );
			cfg.videoCodec.sdrReferenceNits = vc.requireFloatAtLeast( "sdr_reference_nits", 1.0f );
			cfg.videoCodec.pqPeakNits = vc.requireFloatAtLeast( "pq_peak_nits", 100.0f );
			cfg.videoCodec.exposureScale = vc.requireFloatAtLeast( "exposure_scale", 1.0e-4f );
			cfg.videoCodec.gpuThreadgroupWidth = vc.requireUintAtLeast( "gpu_threadgroup_width", 1u );
			cfg.videoCodec.gpuThreadgroupHeight = vc.requireUintAtLeast( "gpu_threadgroup_height", 1u );
			cfg.videoCodec.minRoundtripPsnrDb = vc.requireFloatAtLeast( "min_roundtrip_psnr_db", 1.0f );
			cfg.videoCodec.maxPacketQueueCapacity = vc.requireUintAtLeast( "max_packet_queue_capacity", 1u );

			if ( vc.ok() && !detail::parseVideoCodecKind( codecStr, cfg.videoCodec.codecKind ) ) {
				vc.fail( engine::core::ConfigErrorCode::RangeViolation, "codec_kind",
						 "expected one of: h264, hevc, prores422" );
			}
			if ( vc.ok() && !detail::parseVideoColorMatrix( matrixStr, cfg.videoCodec.colorMatrix ) ) {
				vc.fail( engine::core::ConfigErrorCode::RangeViolation, "color_matrix",
						 "expected one of: rec709_limited, rec709_full, rec2020_pq" );
			}
			if ( vc.ok() && !detail::parseVideoTransferKind( transferStr, cfg.videoCodec.transferKind ) ) {
				vc.fail( engine::core::ConfigErrorCode::RangeViolation, "transfer_kind",
						 "expected one of: rec709, srgb, st2084_pq, linear" );
			}
			if ( vc.ok() && ( ( cfg.videoCodec.width % 2u ) != 0u ) ) {
				vc.fail( engine::core::ConfigErrorCode::RangeViolation, "width",
						 "video width must be an even integer for 4:2:0 NV12 subsampling" );
			}
			if ( vc.ok() && ( ( cfg.videoCodec.height % 2u ) != 0u ) ) {
				vc.fail( engine::core::ConfigErrorCode::RangeViolation, "height",
						 "video height must be an even integer for 4:2:0 NV12 subsampling" );
			}
			if ( vc.ok() && cfg.videoCodec.pqPeakNits <= cfg.videoCodec.sdrReferenceNits ) {
				vc.fail( engine::core::ConfigErrorCode::RangeViolation, "pq_peak_nits",
						 "pq_peak_nits must exceed sdr_reference_nits" );
			}
		} );

		r.requireObject( "thermal_governor", [&]( engine::core::ConfigReader& tg ) {
			cfg.thermalGovernor.enabled = tg.requireBool( "enabled" );
			cfg.thermalGovernor.promotionMaxHz = tg.requireUintAtLeast( "promotion_max_hz", 30u );
			cfg.thermalGovernor.batteryMaxHz = tg.requireUintAtLeast( "battery_max_hz", 15u );
			cfg.thermalGovernor.stepDownCooldownSec = tg.requireFloatAtLeast( "step_down_cooldown_sec", 0.0f );
			cfg.thermalGovernor.recoveryHysteresisSec =
				tg.requireFloatAtLeast( "recovery_hysteresis_sec", 0.0f );
			cfg.thermalGovernor.frameTimePressureRatio =
				tg.requireFloatAtLeast( "frame_time_pressure_ratio", 0.5f );
			cfg.thermalGovernor.frameTimeRecoveryRatio =
				tg.requireFloat( "frame_time_recovery_ratio", 0.1f, 1.0f );
			cfg.thermalGovernor.frameTimeEmaAlpha = tg.requireFloat( "frame_time_ema_alpha", 0.01f, 1.0f );
			cfg.thermalGovernor.batteryRenderScaleMultiplier =
				tg.requireFloat( "battery_render_scale_multiplier", 0.25f, 1.0f );
			cfg.thermalGovernor.batteryParticleScaleMultiplier =
				tg.requireFloat( "battery_particle_scale_multiplier", 0.1f, 1.0f );

			tg.requireObjectArray(
				"tiers", kThermalStateCount, kThermalStateCount,
				[&]( size_t idx, engine::core::ConfigReader& item ) {
					ThermalQualityTierConfig tier{};
					tier.targetRefreshHz = item.requireUintAtLeast( "target_refresh_hz", 15u );
					tier.renderScaleFactor = item.requireFloat( "render_scale_factor", 0.25f, 2.0f );
					tier.shadowTier = item.requireUint( "shadow_tier", 0u, 4u );
					tier.giTier = item.requireUint( "gi_tier", 0u, 4u );
					tier.particleBudgetScale = item.requireFloat( "particle_budget_scale", 0.05f, 2.0f );
					cfg.thermalGovernor.tiers[idx] = tier;
				} );

			if ( tg.ok() && cfg.thermalGovernor.batteryMaxHz > cfg.thermalGovernor.promotionMaxHz ) {
				tg.fail( engine::core::ConfigErrorCode::RangeViolation, "battery_max_hz",
						 "battery_max_hz must not exceed promotion_max_hz" );
			}
			if ( tg.ok() &&
				 cfg.thermalGovernor.frameTimeRecoveryRatio >= cfg.thermalGovernor.frameTimePressureRatio ) {
				tg.fail( engine::core::ConfigErrorCode::RangeViolation, "frame_time_recovery_ratio",
						 "frame_time_recovery_ratio must be strictly less than frame_time_pressure_ratio" );
			}
			if ( tg.ok() ) {
				for ( size_t i = 1u; i < kThermalStateCount; ++i ) {
					if ( cfg.thermalGovernor.tiers[i].targetRefreshHz >
						 cfg.thermalGovernor.tiers[i - 1u].targetRefreshHz ) {
						tg.fail( engine::core::ConfigErrorCode::RangeViolation, "tiers",
								 "thermal quality tiers must be monotonically non-increasing in target_refresh_hz" );
						break;
					}
					if ( cfg.thermalGovernor.tiers[i].renderScaleFactor >
						 cfg.thermalGovernor.tiers[i - 1u].renderScaleFactor ) {
						tg.fail( engine::core::ConfigErrorCode::RangeViolation, "tiers",
								 "thermal quality tiers must be monotonically non-increasing in render_scale_factor" );
						break;
					}
				}
			}
		} );

		r.requireObject( "gamepad_router", [&]( engine::core::ConfigReader& gp ) {
			cfg.gamepadRouter.enabled = gp.requireBool( "enabled" );
			cfg.gamepadRouter.maxConnectedControllers =
				gp.requireUintAtLeast( "max_connected_controllers", 1u );
			cfg.gamepadRouter.hotplugEventCapacity = gp.requireUintAtLeast( "hotplug_event_capacity", 1u );
			cfg.gamepadRouter.stickInnerDeadzone = gp.requireFloat( "stick_inner_deadzone", 0.0f, 0.9f );
			cfg.gamepadRouter.stickOuterDeadzone = gp.requireFloat( "stick_outer_deadzone", 0.1f, 1.0f );
			cfg.gamepadRouter.stickResponseExponent = gp.requireFloatAtLeast( "stick_response_exponent", 0.25f );
			cfg.gamepadRouter.triggerDeadzone = gp.requireFloat( "trigger_deadzone", 0.0f, 0.5f );
			cfg.gamepadRouter.gyroSensitivityRadPerSec =
				gp.requireFloatAtLeast( "gyro_sensitivity_rad_per_sec", 0.0f );
			cfg.gamepadRouter.gyroSmoothingAlpha = gp.requireFloat( "gyro_smoothing_alpha", 0.01f, 1.0f );
			cfg.gamepadRouter.gyroBiasClampRps = gp.requireFloatAtLeast( "gyro_bias_clamp_rps", 0.0f );
			cfg.gamepadRouter.accelGravityBlendAlpha =
				gp.requireFloat( "accel_gravity_blend_alpha", 0.0f, 1.0f );
			cfg.gamepadRouter.adaptiveTriggerMaxResistance =
				gp.requireFloat( "adaptive_trigger_max_resistance", 0.0f, 1.0f );

			if ( gp.ok() && cfg.gamepadRouter.stickOuterDeadzone <= cfg.gamepadRouter.stickInnerDeadzone ) {
				gp.fail( engine::core::ConfigErrorCode::RangeViolation, "stick_outer_deadzone",
						 "stick_outer_deadzone must be strictly greater than stick_inner_deadzone" );
			}
		} );

		r.requireObject( "cloud_save", [&]( engine::core::ConfigReader& cs ) {
			cfg.cloudSave.enabled = cs.requireBool( "enabled" );
			// Fixed 64-byte CloudSaveVectorClock hardware POD ABI holds up to 8 peers.
			cfg.cloudSave.maxVectorClockPeers =
				cs.requireUint( "max_vector_clock_peers", 1u, kCloudVectorClockMaxPeers );
			const std::string policyStr = cs.requireString( "default_conflict_policy", false );
			cfg.cloudSave.requireSha256Integrity = cs.requireBool( "require_sha256_integrity" );
			cfg.cloudSave.maxSaveSlots = cs.requireUintAtLeast( "max_save_slots", 1u );
			cfg.cloudSave.maxPayloadBytes =
				static_cast<uint64_t>( cs.requireInt64AtLeast( "max_payload_bytes", 64ll ) );

			if ( cs.ok() && !detail::parseCloudConflictPolicy( policyStr, cfg.cloudSave.defaultConflictPolicy ) ) {
				cs.fail( engine::core::ConfigErrorCode::RangeViolation, "default_conflict_policy",
						 "expected one of: prefer_newer_causal, keep_higher_progress, manual_conflict_fork" );
			}
		} );

		r.requireObject( "achievements_and_presence", [&]( engine::core::ConfigReader& ap ) {
			cfg.achievementsAndPresence.enabled = ap.requireBool( "enabled" );
			cfg.achievementsAndPresence.achievementQueueCapacity =
				ap.requireUintAtLeast( "achievement_queue_capacity", 1u );
			cfg.achievementsAndPresence.dedupTableCapacity =
				ap.requireUintAtLeast( "dedup_table_capacity", 1u );
			cfg.achievementsAndPresence.presenceQueueCapacity =
				ap.requireUintAtLeast( "presence_queue_capacity", 1u );
			cfg.achievementsAndPresence.maxPresenceTextBytes =
				ap.requireUintAtLeast( "max_presence_text_bytes", 16u );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<MediaCodecAndPlatformServicesConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<MediaCodecAndPlatformServicesConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const MediaCodecAndPlatformServicesConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<MediaCodecAndPlatformServicesConfig>(
			"Platform/MediaCodecAndPlatformServices" );
	}
};

// ============================================================================
// 2. Apple Silicon Thermal / Battery / ProMotion Governor
//    Hysteresis-guarded, zero steady-state allocations.
// ============================================================================

#ifdef __OBJC__
[[nodiscard]] inline ThermalStateLevel queryLiveMacOsThermalState() noexcept {
	const NSProcessInfoThermalState st = [[NSProcessInfo processInfo] thermalState];
	switch ( st ) {
		case NSProcessInfoThermalStateNominal:
			return kThermalNominal;
		case NSProcessInfoThermalStateFair:
			return kThermalFair;
		case NSProcessInfoThermalStateSerious:
			return kThermalSerious;
		case NSProcessInfoThermalStateCritical:
			return kThermalCritical;
	}
	return kThermalNominal;
}

[[nodiscard]] inline bool queryLiveMacOsLowPowerMode() noexcept {
	return [[NSProcessInfo processInfo] isLowPowerModeEnabled] ? true : false;
}
#endif

class ThermalAndProMotionGovernor {
	ThermalGovernorConfig cfg_{};
	bool globallyEnabled_ = true;
	ThermalStateLevel activeTier_ = kThermalNominal;
	ThermalStateLevel lastThermalInput_ = kThermalNominal;
	bool lastOnBattery_ = false;
	float emaFrameTimeMs_ = 0.0f;
	bool emaInitialized_ = false;
	double timeSinceLastStepDownSec_ = 0.0;
	double stableRecoveryAccumSec_ = 0.0;
	uint64_t stepDownCount_ = 0u;
	uint64_t stepUpCount_ = 0u;
	PlatformQualityBudget currentBudget_{};

	[[nodiscard]] PlatformQualityBudget buildBudgetForTier( ThermalStateLevel tier, bool onBattery,
															bool frameTimePressure,
															bool hysteresisHolding ) const noexcept {
		const uint32_t idx =
			static_cast<uint32_t>( tier ) < kThermalStateCount ? static_cast<uint32_t>( tier ) : 0u;
		const ThermalQualityTierConfig& t = cfg_.tiers[idx];
		const uint32_t maxHz = onBattery ? cfg_.batteryMaxHz : cfg_.promotionMaxHz;
		const uint32_t hz = std::min( t.targetRefreshHz, maxHz );
		const float renderScale =
			t.renderScaleFactor * ( onBattery ? cfg_.batteryRenderScaleMultiplier : 1.0f );
		const float particleScale =
			t.particleBudgetScale * ( onBattery ? cfg_.batteryParticleScaleMultiplier : 1.0f );

		PlatformQualityBudget b{};
		b.targetRefreshHz = hz;
		b.renderScaleFactor = renderScale;
		b.shadowTier = t.shadowTier;
		b.giTier = t.giTier;
		b.particleBudgetScale = particleScale;
		b.thermalState = static_cast<uint32_t>( lastThermalInput_ );
		b.onBattery = onBattery ? 1u : 0u;

		uint32_t flags = kQualityFlagEnabled;
		if ( hz > 60u ) {
			flags |= kQualityFlagProMotionActive;
		}
		if ( tier > kThermalNominal ) {
			flags |= kQualityFlagThermalThrottled;
		}
		if ( onBattery ) {
			flags |= kQualityFlagBatterySaver;
		}
		if ( frameTimePressure ) {
			flags |= kQualityFlagFrameTimePressure;
		}
		if ( hysteresisHolding ) {
			flags |= kQualityFlagHysteresisHolding;
		}
		b.flags = flags;
		return b;
	}

public:
	ThermalAndProMotionGovernor() = default;
	explicit ThermalAndProMotionGovernor( const MediaCodecAndPlatformServicesConfig& cfg ) noexcept {
		configure( cfg );
	}

	void configure( const MediaCodecAndPlatformServicesConfig& cfg ) noexcept {
		globallyEnabled_ = cfg.enabled;
		cfg_ = cfg.thermalGovernor;
		reset();
	}

	void reset() noexcept {
		activeTier_ = kThermalNominal;
		lastThermalInput_ = kThermalNominal;
		lastOnBattery_ = false;
		emaFrameTimeMs_ = 0.0f;
		emaInitialized_ = false;
		timeSinceLastStepDownSec_ = static_cast<double>( cfg_.stepDownCooldownSec );
		stableRecoveryAccumSec_ = 0.0;
		stepDownCount_ = 0u;
		stepUpCount_ = 0u;
		if ( globallyEnabled_ && cfg_.enabled ) {
			currentBudget_ = buildBudgetForTier( kThermalNominal, false, false, false );
		} else {
			currentBudget_ = PlatformQualityBudget{};
			currentBudget_.targetRefreshHz = cfg_.tiers[0].targetRefreshHz > 0u ? cfg_.tiers[0].targetRefreshHz : 60u;
			currentBudget_.renderScaleFactor = 1.0f;
			currentBudget_.shadowTier = cfg_.tiers[0].shadowTier;
			currentBudget_.giTier = cfg_.tiers[0].giTier;
			currentBudget_.particleBudgetScale = 1.0f;
			currentBudget_.thermalState = kThermalNominal;
			currentBudget_.onBattery = 0u;
			currentBudget_.flags = kQualityFlagNone;
		}
	}

	// Steady-state tick (zero heap allocations).
	[[nodiscard]] PlatformQualityBudget update( ThermalStateLevel thermalState, bool onBattery,
												float measuredFrameTimeMs, double dtSec ) noexcept {
		if ( !globallyEnabled_ || !cfg_.enabled ) {
			return currentBudget_;
		}

		const double safeDt = ( std::isfinite( dtSec ) && dtSec > 0.0 ) ? dtSec : 0.0;
		const uint32_t clampedThermal =
			std::min<uint32_t>( static_cast<uint32_t>( thermalState ), kThermalCritical );
		const ThermalStateLevel observedThermal = static_cast<ThermalStateLevel>( clampedThermal );

		lastThermalInput_ = observedThermal;
		lastOnBattery_ = onBattery;
		timeSinceLastStepDownSec_ += safeDt;

		if ( std::isfinite( measuredFrameTimeMs ) && measuredFrameTimeMs > 0.0f ) {
			if ( !emaInitialized_ ) {
				emaFrameTimeMs_ = measuredFrameTimeMs;
				emaInitialized_ = true;
			} else {
				emaFrameTimeMs_ = cfg_.frameTimeEmaAlpha * measuredFrameTimeMs +
								  ( 1.0f - cfg_.frameTimeEmaAlpha ) * emaFrameTimeMs_;
			}
		}

		const uint32_t activeIdx =
			static_cast<uint32_t>( activeTier_ ) < kThermalStateCount ? static_cast<uint32_t>( activeTier_ ) : 0u;
		const uint32_t maxHz = onBattery ? cfg_.batteryMaxHz : cfg_.promotionMaxHz;
		const uint32_t curHz =
			std::max<uint32_t>( std::min( cfg_.tiers[activeIdx].targetRefreshHz, maxHz ), 1u );
		const float curBudgetMs = kPlatformMsPerSec / static_cast<float>( curHz );
		const bool frameTimePressure =
			emaInitialized_ && ( emaFrameTimeMs_ > curBudgetMs * cfg_.frameTimePressureRatio );

		// Judge recovery headroom against the promoted target tier's frame budget (not the current lower
		// tier's budget) so a steady frame load between two refresh tiers never flaps up and back down.
		const ThermalStateLevel promotedTier =
			( activeTier_ > kThermalNominal )
				? static_cast<ThermalStateLevel>( static_cast<uint32_t>( activeTier_ ) - 1u )
				: activeTier_;
		const uint32_t promotedIdx = static_cast<uint32_t>( promotedTier );
		const uint32_t promotedHz =
			std::max<uint32_t>( std::min( cfg_.tiers[promotedIdx].targetRefreshHz, maxHz ), 1u );
		const float promotedBudgetMs = kPlatformMsPerSec / static_cast<float>( promotedHz );
		const bool frameTimeComfortable =
			!emaInitialized_ || ( emaFrameTimeMs_ <= promotedBudgetMs * cfg_.frameTimeRecoveryRatio );

		bool hysteresisHolding = false;

		if ( observedThermal > activeTier_ ) {
			// Thermal escalation steps down immediately to protect Apple Silicon thermals.
			activeTier_ = observedThermal;
			timeSinceLastStepDownSec_ = 0.0;
			stableRecoveryAccumSec_ = 0.0;
			++stepDownCount_;
		} else if ( frameTimePressure && activeTier_ < kThermalCritical ) {
			stableRecoveryAccumSec_ = 0.0;
			if ( timeSinceLastStepDownSec_ >= static_cast<double>( cfg_.stepDownCooldownSec ) ) {
				activeTier_ = static_cast<ThermalStateLevel>( static_cast<uint32_t>( activeTier_ ) + 1u );
				timeSinceLastStepDownSec_ = 0.0;
				++stepDownCount_;
			}
		} else if ( observedThermal < activeTier_ && frameTimeComfortable ) {
			// Hysteresis-guarded single-tier recovery prevents refresh-rate flapping.
			stableRecoveryAccumSec_ += safeDt;
			if ( stableRecoveryAccumSec_ >= static_cast<double>( cfg_.recoveryHysteresisSec ) ) {
				activeTier_ = static_cast<ThermalStateLevel>( static_cast<uint32_t>( activeTier_ ) - 1u );
				stableRecoveryAccumSec_ = 0.0;
				++stepUpCount_;
			} else {
				hysteresisHolding = true;
			}
		} else {
			stableRecoveryAccumSec_ = 0.0;
		}

		currentBudget_ = buildBudgetForTier( activeTier_, onBattery, frameTimePressure, hysteresisHolding );
		return currentBudget_;
	}

#ifdef __OBJC__
	[[nodiscard]] PlatformQualityBudget updateFromLiveSystem( float measuredFrameTimeMs,
															  double dtSec ) noexcept {
		return update( queryLiveMacOsThermalState(), queryLiveMacOsLowPowerMode(), measuredFrameTimeMs,
					   dtSec );
	}
#endif

	[[nodiscard]] const PlatformQualityBudget& currentBudget() const noexcept { return currentBudget_; }
	[[nodiscard]] ThermalStateLevel activeQualityTier() const noexcept { return activeTier_; }
	[[nodiscard]] bool isOnBattery() const noexcept { return lastOnBattery_; }
	[[nodiscard]] float filteredFrameTimeMs() const noexcept { return emaFrameTimeMs_; }
	[[nodiscard]] double recoveryAccumulatedSec() const noexcept { return stableRecoveryAccumSec_; }
	[[nodiscard]] uint64_t stepDownCount() const noexcept { return stepDownCount_; }
	[[nodiscard]] uint64_t stepUpCount() const noexcept { return stepUpCount_; }
};

// ============================================================================
// 3. Unified Gamepad Router: Hot-Plug, Deadzone/Curve, DualSense Adaptive
//    Trigger Resistance Envelopes & Complementary Gyro/IMU Aim Fusion
//    Zero steady-state heap allocations.
// ============================================================================

enum class TriggerEnvelopeKind : uint8_t {
	Off = 0u,
	Continuous = 1u,
	BowTension = 2u,
	WeaponDetent = 3u,
	Vibration = 4u,
};

struct PlatformTriggerEnvelope {
	TriggerEnvelopeKind kind = TriggerEnvelopeKind::Off;
	float startPos01 = 0.10f;
	float endPos01 = 1.00f;
	float baseResistance01 = 0.0f;
	float peakResistance01 = 0.85f;
	float detentPos01 = 0.55f;
	float detentWidth01 = 0.12f;
	float postDetentResistance01 = 0.15f;
	float curveExponent = 2.0f;
	float vibrationFreqHz = 28.0f;
	float vibrationAmp01 = 0.40f;
};

struct GamepadRawInput {
	float sticks[4] = {};	// raw [LX, LY, RX, RY] in [-1, 1]
	float triggers[2] = {}; // raw [L2, R2] in [0, 1]
	float gyroRps[3] = {};	// raw [pitch, yaw, roll] rad/s
	float accelG[3] = { 0.0f, 1.0f, 0.0f };
	uint32_t buttonsMask = 0u;
	float dtSec = 1.0f / 60.0f;
	double timeSec = 0.0;
};

struct GyroAimFusionState {
	float aimDeltaPitchRad = 0.0f;
	float aimDeltaYawRad = 0.0f;
	float filteredGyroRps[3] = {};
	float estimatedPitchRad = 0.0f;
	float estimatedRollRad = 0.0f;
	bool initialized = false;
};

struct GamepadHotPlugEvent {
	uint16_t deviceId = 0u;
	uint8_t deviceKind = kPadGeneric;
	uint8_t connected = 0u;
	uint64_t sequence = 0u;
};

class UnifiedGamepadRouter {
	struct Slot {
		GamepadDeviceState state{};
		PlatformTriggerEnvelope leftEnvelope{};
		PlatformTriggerEnvelope rightEnvelope{};
		GyroAimFusionState gyro{};
		bool occupied = false;
	};

	GamepadRouterConfig cfg_{};
	bool globallyEnabled_ = true;
	std::vector<Slot> slots_{};
	std::vector<GamepadHotPlugEvent> hotPlugRing_{};
	size_t hotPlugHead_ = 0u;
	size_t hotPlugCount_ = 0u;
	uint64_t hotPlugSeq_ = 0u;
	uint16_t activeDeviceId_ = 0u;

	static float clamp01( float x ) noexcept {
		if ( !std::isfinite( x ) ) {
			return 0.0f;
		}
		return std::clamp( x, 0.0f, 1.0f );
	}

	static float clampNeg1To1( float x ) noexcept {
		if ( !std::isfinite( x ) ) {
			return 0.0f;
		}
		return std::clamp( x, -1.0f, 1.0f );
	}

	[[nodiscard]] int findSlotIndex( uint16_t deviceId ) const noexcept {
		for ( size_t i = 0u; i < slots_.size(); ++i ) {
			if ( slots_[i].occupied && slots_[i].state.deviceId == deviceId ) {
				return static_cast<int>( i );
			}
		}
		return -1;
	}

	void pushHotPlugEvent( uint16_t deviceId, GamepadDeviceKind kind, bool connected ) noexcept {
		if ( hotPlugRing_.empty() ) {
			return;
		}
		const size_t cap = hotPlugRing_.size();
		const size_t writeIdx = ( hotPlugHead_ + hotPlugCount_ ) % cap;
		if ( hotPlugCount_ == cap ) {
			hotPlugHead_ = ( hotPlugHead_ + 1u ) % cap;
		} else {
			++hotPlugCount_;
		}
		hotPlugRing_[writeIdx] = GamepadHotPlugEvent{
			deviceId,
			static_cast<uint8_t>( kind ),
			static_cast<uint8_t>( connected ? 1u : 0u ),
			++hotPlugSeq_,
		};
	}

	void shapeStickPair( float rawX, float rawY, float& outX, float& outY ) const noexcept {
		const float x = clampNeg1To1( rawX );
		const float y = clampNeg1To1( rawY );
		const float mag = std::sqrt( x * x + y * y );
		if ( mag <= cfg_.stickInnerDeadzone || mag <= 1.0e-6f ) {
			outX = 0.0f;
			outY = 0.0f;
			return;
		}
		const float span = std::max( 1.0e-4f, cfg_.stickOuterDeadzone - cfg_.stickInnerDeadzone );
		const float norm = std::clamp( ( mag - cfg_.stickInnerDeadzone ) / span, 0.0f, 1.0f );
		const float shaped = std::pow( norm, cfg_.stickResponseExponent );
		const float scale = shaped / mag;
		outX = std::clamp( x * scale, -1.0f, 1.0f );
		outY = std::clamp( y * scale, -1.0f, 1.0f );
	}

	[[nodiscard]] float shapeTrigger( float rawVal ) const noexcept {
		const float v = clamp01( rawVal );
		if ( v <= cfg_.triggerDeadzone ) {
			return 0.0f;
		}
		const float span = std::max( 1.0e-4f, 1.0f - cfg_.triggerDeadzone );
		return std::clamp( ( v - cfg_.triggerDeadzone ) / span, 0.0f, 1.0f );
	}

	static float rateIndependentAlpha( float nominalAlpha, float dtSec, float nominalHz = 120.0f ) noexcept {
		const float a = clamp01( nominalAlpha );
		if ( a <= 0.0f || dtSec <= 0.0f || !std::isfinite( dtSec ) ) {
			return 0.0f;
		}
		if ( a >= 1.0f ) {
			return 1.0f;
		}
		const double rateExp = std::log1p( -static_cast<double>( a ) ) * static_cast<double>( dtSec ) *
							   static_cast<double>( nominalHz );
		return clamp01( static_cast<float>( -std::expm1( rateExp ) ) );
	}

	static float wrapAnglePi( float rad ) noexcept {
		if ( !std::isfinite( rad ) ) {
			return 0.0f;
		}
		const float wrapped = std::remainder( rad, kPlatformTwoPi );
		return ( wrapped == 0.0f ) ? 0.0f : wrapped;
	}

	void updateGyroFusion( Slot& slot, const GamepadRawInput& raw ) const noexcept {
		const float dt = ( std::isfinite( raw.dtSec ) && raw.dtSec > 0.0f ) ? std::min( raw.dtSec, 0.25f ) : 0.0f;
		const float alpha = rateIndependentAlpha( cfg_.gyroSmoothingAlpha, dt );
		const float bias = cfg_.gyroBiasClampRps;

		for ( uint32_t axis = 0u; axis < 3u; ++axis ) {
			float g = std::isfinite( raw.gyroRps[axis] ) ? raw.gyroRps[axis] : 0.0f;
			if ( std::fabs( g ) <= bias ) {
				g = 0.0f;
			}
			slot.gyro.filteredGyroRps[axis] =
				slot.gyro.initialized ? ( alpha * g + ( 1.0f - alpha ) * slot.gyro.filteredGyroRps[axis] ) : g;
			slot.state.gyroRps[axis] = slot.gyro.filteredGyroRps[axis];
			slot.state.accelG[axis] = std::isfinite( raw.accelG[axis] ) ? raw.accelG[axis] : 0.0f;
		}

		slot.gyro.aimDeltaPitchRad = slot.gyro.filteredGyroRps[0] * cfg_.gyroSensitivityRadPerSec * dt;
		slot.gyro.aimDeltaYawRad = slot.gyro.filteredGyroRps[1] * cfg_.gyroSensitivityRadPerSec * dt;

		// Complementary IMU horizon fusion using accelerometer gravity vector when near 1g.
		const float ax = slot.state.accelG[0];
		const float ay = slot.state.accelG[1];
		const float az = slot.state.accelG[2];
		const float aMag = std::sqrt( ax * ax + ay * ay + az * az );

		float nextPitch = slot.gyro.estimatedPitchRad + slot.gyro.filteredGyroRps[0] * dt;
		float nextRoll = wrapAnglePi( slot.gyro.estimatedRollRad + slot.gyro.filteredGyroRps[2] * dt );
		if ( aMag >= 0.5f && aMag <= 1.8f ) {
			const float accelPitch = std::atan2( az, std::sqrt( ax * ax + ay * ay ) );
			const float accelRoll = std::atan2( -ax, ay );
			if ( !slot.gyro.initialized ) {
				nextPitch = accelPitch;
				nextRoll = accelRoll;
			} else {
				const float gAlpha = rateIndependentAlpha( cfg_.accelGravityBlendAlpha, dt );
				nextPitch = nextPitch + gAlpha * wrapAnglePi( accelPitch - nextPitch );
				nextRoll = wrapAnglePi( nextRoll + gAlpha * wrapAnglePi( accelRoll - nextRoll ) );
			}
		}
		slot.gyro.estimatedPitchRad = std::isfinite( nextPitch ) ? nextPitch : 0.0f;
		slot.gyro.estimatedRollRad = std::isfinite( nextRoll ) ? nextRoll : 0.0f;
		slot.gyro.initialized = true;
	}

public:
	UnifiedGamepadRouter() = default;
	explicit UnifiedGamepadRouter( const MediaCodecAndPlatformServicesConfig& cfg ) { configure( cfg ); }

	void configure( const MediaCodecAndPlatformServicesConfig& cfg ) {
		globallyEnabled_ = cfg.enabled;
		cfg_ = cfg.gamepadRouter;
		slots_.clear();
		hotPlugRing_.clear();
		hotPlugHead_ = 0u;
		hotPlugCount_ = 0u;
		hotPlugSeq_ = 0u;
		activeDeviceId_ = 0u;
		if ( globallyEnabled_ && cfg_.enabled ) {
			slots_.resize( cfg_.maxConnectedControllers );
			hotPlugRing_.resize( cfg_.hotplugEventCapacity );
		}
	}

	[[nodiscard]] float evaluateTriggerEnvelope( const PlatformTriggerEnvelope& env, float travel01,
												 double timeSec = 0.0 ) const noexcept {
		if ( !globallyEnabled_ || !cfg_.enabled ) {
			return 0.0f;
		}
		const float x = clamp01( travel01 );
		float rawRes = 0.0f;
		switch ( env.kind ) {
			case TriggerEnvelopeKind::Off:
				rawRes = 0.0f;
				break;
			case TriggerEnvelopeKind::Continuous: {
				if ( x >= env.startPos01 && x <= env.endPos01 ) {
					const float span = std::max( 1.0e-4f, env.endPos01 - env.startPos01 );
					const float t = clamp01( ( x - env.startPos01 ) / span );
					rawRes = env.baseResistance01 + ( env.peakResistance01 - env.baseResistance01 ) * t;
				}
				break;
			}
			case TriggerEnvelopeKind::BowTension: {
				if ( x <= env.startPos01 ) {
					rawRes = env.baseResistance01;
				} else {
					const float span = std::max( 1.0e-4f, env.endPos01 - env.startPos01 );
					const float t = clamp01( ( x - env.startPos01 ) / span );
					const float expVal = std::max( 0.25f, env.curveExponent );
					rawRes = env.baseResistance01 +
							 ( env.peakResistance01 - env.baseResistance01 ) * std::pow( t, expVal );
				}
				break;
			}
			case TriggerEnvelopeKind::WeaponDetent: {
				const float wallLo = clamp01( env.detentPos01 - 0.5f * env.detentWidth01 );
				const float wallHi = clamp01( env.detentPos01 + 0.5f * env.detentWidth01 );
				if ( x < env.startPos01 ) {
					rawRes = 0.0f;
				} else if ( x < wallLo ) {
					const float span = std::max( 1.0e-4f, wallLo - env.startPos01 );
					const float t = clamp01( ( x - env.startPos01 ) / span );
					rawRes = env.baseResistance01 + ( 0.45f * env.peakResistance01 - env.baseResistance01 ) * t;
				} else if ( x <= wallHi ) {
					const float halfW = std::max( 1.0e-4f, 0.5f * ( wallHi - wallLo ) );
					const float d = clamp01( std::fabs( x - env.detentPos01 ) / halfW );
					rawRes = 0.55f * env.peakResistance01 + 0.45f * env.peakResistance01 * ( 1.0f - d * d );
				} else {
					rawRes = env.postDetentResistance01;
				}
				break;
			}
			case TriggerEnvelopeKind::Vibration: {
				if ( x >= env.startPos01 && x <= env.endPos01 ) {
					const float phase =
						static_cast<float>( std::fmod( std::max( 0.0, timeSec ) * env.vibrationFreqHz, 1.0 ) );
					const float osc = 0.5f + 0.5f * std::sin( kPlatformTwoPi * phase );
					rawRes = env.baseResistance01 + env.vibrationAmp01 * osc;
				}
				break;
			}
		}
		return std::clamp( clamp01( rawRes ) * cfg_.adaptiveTriggerMaxResistance, 0.0f, 1.0f );
	}

	[[nodiscard]] bool connectDevice( uint16_t deviceId, GamepadDeviceKind kind ) noexcept {
		if ( !globallyEnabled_ || !cfg_.enabled || deviceId == 0u ) {
			return false;
		}
		const int existing = findSlotIndex( deviceId );
		if ( existing >= 0 ) {
			slots_[static_cast<size_t>( existing )].state.deviceKind = static_cast<uint8_t>( kind );
			slots_[static_cast<size_t>( existing )].state.connected = 1u;
			return true;
		}
		for ( Slot& slot : slots_ ) {
			if ( !slot.occupied ) {
				slot = Slot{};
				slot.occupied = true;
				slot.state.deviceId = deviceId;
				slot.state.deviceKind = static_cast<uint8_t>( kind );
				slot.state.connected = 1u;
				if ( activeDeviceId_ == 0u ) {
					activeDeviceId_ = deviceId;
				}
				pushHotPlugEvent( deviceId, kind, true );
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] bool disconnectDevice( uint16_t deviceId ) noexcept {
		if ( !globallyEnabled_ || !cfg_.enabled || deviceId == 0u ) {
			return false;
		}
		const int idx = findSlotIndex( deviceId );
		if ( idx < 0 ) {
			return false;
		}
		Slot& slot = slots_[static_cast<size_t>( idx )];
		const GamepadDeviceKind kind = static_cast<GamepadDeviceKind>( slot.state.deviceKind );
		slot = Slot{};
		pushHotPlugEvent( deviceId, kind, false );
		if ( activeDeviceId_ == deviceId ) {
			activeDeviceId_ = 0u;
			for ( const Slot& s : slots_ ) {
				if ( s.occupied && s.state.connected != 0u ) {
					activeDeviceId_ = s.state.deviceId;
					break;
				}
			}
		}
		return true;
	}

	[[nodiscard]] bool setAdaptiveTriggerEnvelope( uint16_t deviceId, bool rightTrigger,
												   const PlatformTriggerEnvelope& env ) noexcept {
		if ( !globallyEnabled_ || !cfg_.enabled ) {
			return false;
		}
		const int idx = findSlotIndex( deviceId );
		if ( idx < 0 ) {
			return false;
		}
		Slot& slot = slots_[static_cast<size_t>( idx )];
		if ( rightTrigger ) {
			slot.rightEnvelope = env;
		} else {
			slot.leftEnvelope = env;
		}
		return true;
	}

	[[nodiscard]] bool submitRawInput( uint16_t deviceId, const GamepadRawInput& raw ) noexcept {
		if ( !globallyEnabled_ || !cfg_.enabled ) {
			return false;
		}
		const int idx = findSlotIndex( deviceId );
		if ( idx < 0 ) {
			return false;
		}
		Slot& slot = slots_[static_cast<size_t>( idx )];
		shapeStickPair( raw.sticks[0], raw.sticks[1], slot.state.sticks[0], slot.state.sticks[1] );
		shapeStickPair( raw.sticks[2], raw.sticks[3], slot.state.sticks[2], slot.state.sticks[3] );
		slot.state.triggers[0] = shapeTrigger( raw.triggers[0] );
		slot.state.triggers[1] = shapeTrigger( raw.triggers[1] );
		slot.state.buttonsMask = raw.buttonsMask;

		updateGyroFusion( slot, raw );

		if ( slot.state.deviceKind == kPadDualSense ) {
			slot.state.leftTriggerResistance01 =
				evaluateTriggerEnvelope( slot.leftEnvelope, slot.state.triggers[0], raw.timeSec );
			slot.state.rightTriggerResistance01 =
				evaluateTriggerEnvelope( slot.rightEnvelope, slot.state.triggers[1], raw.timeSec );
		} else {
			slot.state.leftTriggerResistance01 = 0.0f;
			slot.state.rightTriggerResistance01 = 0.0f;
		}
		activeDeviceId_ = deviceId;
		return true;
	}

	[[nodiscard]] const GamepadDeviceState* deviceState( uint16_t deviceId ) const noexcept {
		const int idx = findSlotIndex( deviceId );
		return idx >= 0 ? &slots_[static_cast<size_t>( idx )].state : nullptr;
	}

	[[nodiscard]] const GyroAimFusionState* gyroAimState( uint16_t deviceId ) const noexcept {
		const int idx = findSlotIndex( deviceId );
		return idx >= 0 ? &slots_[static_cast<size_t>( idx )].gyro : nullptr;
	}

	[[nodiscard]] bool pollHotPlugEvent( GamepadHotPlugEvent& out ) noexcept {
		if ( hotPlugCount_ == 0u || hotPlugRing_.empty() ) {
			return false;
		}
		out = hotPlugRing_[hotPlugHead_];
		hotPlugHead_ = ( hotPlugHead_ + 1u ) % hotPlugRing_.size();
		--hotPlugCount_;
		return true;
	}

	[[nodiscard]] uint16_t activeDeviceId() const noexcept { return activeDeviceId_; }
	[[nodiscard]] size_t connectedCount() const noexcept {
		size_t n = 0u;
		for ( const Slot& s : slots_ ) {
			if ( s.occupied && s.state.connected != 0u ) {
				++n;
			}
		}
		return n;
	}
	[[nodiscard]] size_t maxControllerCapacity() const noexcept { return slots_.size(); }
};

// ============================================================================
// 4. Cloud-Save Vector-Clock 3-Way Conflict Resolver (SHA-256 Authenticated)
//    Zero steady-state heap allocations.
// ============================================================================

enum class CloudSaveResolutionStatus : uint32_t {
	ResolvedLocal = 0u,
	ResolvedRemote = 1u,
	ResolvedIdentical = 2u,
	MergedForkRequired = 3u,
	RejectedCorruptLocal = 4u,
	RejectedCorruptRemote = 5u,
	RejectedCorruptBase = 6u,
	RejectedPayloadTooLarge = 7u,
	RejectedInvalidSlot = 8u,
	RejectedClockOverflow = 9u,
	Disabled = 10u,
};

struct CloudSaveRecordView {
	uint32_t slotId = 0u;
	uint32_t authorPeerId = 0u;
	uint64_t timestampUnixSec = 0u;
	uint64_t progressScore = 0u;
	CloudSaveVectorClock clock{};
	std::span<const uint8_t> payload{};
	engine::persistence::frontier::Sha256Digest sha256{};

	[[nodiscard]] static engine::persistence::frontier::Sha256Digest
	computeSha256( std::span<const uint8_t> bytes ) noexcept {
		return engine::persistence::frontier::Sha256::hash( bytes );
	}

	void sealIntegrity() noexcept { sha256 = computeSha256( payload ); }

	[[nodiscard]] bool verifyIntegrity() const noexcept { return computeSha256( payload ) == sha256; }
};

struct CloudSaveResolutionResult {
	CloudSaveResolutionStatus status = CloudSaveResolutionStatus::Disabled;
	CloudCausalOrder causalOrder = CloudCausalOrder::Equal;
	CloudSaveVectorClock mergedClock{};
	uint32_t winningPeerId = 0u;
	uint64_t winningProgressScore = 0u;
	bool localIntegrityOk = false;
	bool remoteIntegrityOk = false;
	bool baseIntegrityOk = true;
	bool hadBaseAncestor = false;
	bool forkCreated = false;
};

class CloudSaveConflictResolver {
	CloudSaveConfig cfg_{};
	bool globallyEnabled_ = true;

	[[nodiscard]] static bool preferLocalDeterministicTieBreak(
		const CloudSaveRecordView& local, const CloudSaveRecordView& remote,
		const engine::persistence::frontier::Sha256Digest& localHash,
		const engine::persistence::frontier::Sha256Digest& remoteHash, bool progressFirst ) noexcept {
		if ( progressFirst ) {
			if ( local.progressScore != remote.progressScore ) {
				return local.progressScore > remote.progressScore;
			}
			if ( local.timestampUnixSec != remote.timestampUnixSec ) {
				return local.timestampUnixSec > remote.timestampUnixSec;
			}
		} else {
			if ( local.timestampUnixSec != remote.timestampUnixSec ) {
				return local.timestampUnixSec > remote.timestampUnixSec;
			}
			if ( local.progressScore != remote.progressScore ) {
				return local.progressScore > remote.progressScore;
			}
		}
		if ( local.authorPeerId != remote.authorPeerId ) {
			return local.authorPeerId > remote.authorPeerId;
		}
		return localHash >= remoteHash;
	}

public:
	CloudSaveConflictResolver() = default;
	explicit CloudSaveConflictResolver( const MediaCodecAndPlatformServicesConfig& cfg ) noexcept {
		configure( cfg );
	}

	void configure( const MediaCodecAndPlatformServicesConfig& cfg ) noexcept {
		globallyEnabled_ = cfg.enabled;
		cfg_ = cfg.cloudSave;
	}

	// Deterministic 3-way conflict resolution (base optional, zero heap allocations).
	[[nodiscard]] CloudSaveResolutionResult
	resolve3Way( const CloudSaveRecordView* baseAncestor, const CloudSaveRecordView& local,
				 const CloudSaveRecordView& remote,
				 std::optional<CloudConflictPolicy> policyOverride = std::nullopt ) const noexcept {
		CloudSaveResolutionResult out{};
		if ( !globallyEnabled_ || !cfg_.enabled ) {
			out.status = CloudSaveResolutionStatus::Disabled;
			return out;
		}

		if ( local.slotId >= cfg_.maxSaveSlots || remote.slotId >= cfg_.maxSaveSlots ||
			 local.slotId != remote.slotId ) {
			out.status = CloudSaveResolutionStatus::RejectedInvalidSlot;
			return out;
		}

		if ( local.payload.size() > cfg_.maxPayloadBytes || remote.payload.size() > cfg_.maxPayloadBytes ||
			 ( baseAncestor != nullptr && baseAncestor->payload.size() > cfg_.maxPayloadBytes ) ) {
			out.status = CloudSaveResolutionStatus::RejectedPayloadTooLarge;
			return out;
		}

		if ( !vectorClockIsWellFormed( local.clock ) || !vectorClockIsWellFormed( remote.clock ) ||
			 ( baseAncestor != nullptr && !vectorClockIsWellFormed( baseAncestor->clock ) ) ||
			 vectorClockActivePeerCount( local.clock ) > cfg_.maxVectorClockPeers ||
			 vectorClockActivePeerCount( remote.clock ) > cfg_.maxVectorClockPeers ||
			 ( baseAncestor != nullptr &&
			   vectorClockActivePeerCount( baseAncestor->clock ) > cfg_.maxVectorClockPeers ) ) {
			out.status = CloudSaveResolutionStatus::RejectedClockOverflow;
			return out;
		}

		out.localIntegrityOk = !cfg_.requireSha256Integrity || local.verifyIntegrity();
		out.remoteIntegrityOk = !cfg_.requireSha256Integrity || remote.verifyIntegrity();
		out.hadBaseAncestor = ( baseAncestor != nullptr );
		out.baseIntegrityOk =
			( baseAncestor == nullptr ) || !cfg_.requireSha256Integrity || baseAncestor->verifyIntegrity();

		if ( !out.baseIntegrityOk ) {
			out.status = CloudSaveResolutionStatus::RejectedCorruptBase;
			return out;
		}
		if ( !out.localIntegrityOk ) {
			out.status = CloudSaveResolutionStatus::RejectedCorruptLocal;
			return out;
		}
		if ( !out.remoteIntegrityOk ) {
			out.status = CloudSaveResolutionStatus::RejectedCorruptRemote;
			return out;
		}

		out.causalOrder = compareVectorClocks( local.clock, remote.clock );
		if ( !mergeVectorClocks( local.clock, remote.clock, out.mergedClock, cfg_.maxVectorClockPeers ) ) {
			out.status = CloudSaveResolutionStatus::RejectedClockOverflow;
			return out;
		}

		// Always derive actual content hashes when comparing payloads (even if optional pre-sealed
		// SHA-256 verification is disabled), so divergent payloads with default empty digests NEVER
		// falsely resolve as ResolvedIdentical!
		const auto effectiveLocalHash =
			cfg_.requireSha256Integrity ? local.sha256 : CloudSaveRecordView::computeSha256( local.payload );
		const auto effectiveRemoteHash =
			cfg_.requireSha256Integrity ? remote.sha256 : CloudSaveRecordView::computeSha256( remote.payload );
		const auto effectiveBaseHash =
			( baseAncestor != nullptr )
				? ( cfg_.requireSha256Integrity ? baseAncestor->sha256
												: CloudSaveRecordView::computeSha256( baseAncestor->payload ) )
				: engine::persistence::frontier::Sha256Digest{};

		// 3-way fast-forward check against common base ancestor when clocks appear equal.
		if ( out.causalOrder == CloudCausalOrder::Equal ) {
			const bool sameLocalRemote =
				( local.payload.size() == remote.payload.size() ) && ( effectiveLocalHash == effectiveRemoteHash );
			if ( sameLocalRemote ) {
				out.status = CloudSaveResolutionStatus::ResolvedIdentical;
				out.winningPeerId = local.authorPeerId;
				out.winningProgressScore = local.progressScore;
				return out;
			}
			// Equal clock but divergent content: check if one matches base ancestor cleanly.
			if ( baseAncestor != nullptr ) {
				if ( local.payload.size() == baseAncestor->payload.size() &&
					 effectiveLocalHash == effectiveBaseHash ) {
					out.status = CloudSaveResolutionStatus::ResolvedRemote;
					out.winningPeerId = remote.authorPeerId;
					out.winningProgressScore = remote.progressScore;
					return out;
				}
				if ( remote.payload.size() == baseAncestor->payload.size() &&
					 effectiveRemoteHash == effectiveBaseHash ) {
					out.status = CloudSaveResolutionStatus::ResolvedLocal;
					out.winningPeerId = local.authorPeerId;
					out.winningProgressScore = local.progressScore;
					return out;
				}
			}
			out.causalOrder = CloudCausalOrder::ConcurrentConflict;
		}

		if ( out.causalOrder == CloudCausalOrder::After ) {
			out.status = CloudSaveResolutionStatus::ResolvedLocal;
			out.winningPeerId = local.authorPeerId;
			out.winningProgressScore = local.progressScore;
			return out;
		}

		if ( out.causalOrder == CloudCausalOrder::Before ) {
			out.status = CloudSaveResolutionStatus::ResolvedRemote;
			out.winningPeerId = remote.authorPeerId;
			out.winningProgressScore = remote.progressScore;
			return out;
		}

		// ConcurrentConflict: apply configured or overridden 3-way resolution policy.
		const CloudConflictPolicy policy = policyOverride.value_or( cfg_.defaultConflictPolicy );
		switch ( policy ) {
			case CloudConflictPolicy::ManualConflictFork: {
				out.status = CloudSaveResolutionStatus::MergedForkRequired;
				out.forkCreated = true;
				out.winningPeerId = 0u;
				out.winningProgressScore = std::max( local.progressScore, remote.progressScore );
				return out;
			}
			case CloudConflictPolicy::KeepHigherProgress: {
				const bool pickLocal = preferLocalDeterministicTieBreak(
					local, remote, effectiveLocalHash, effectiveRemoteHash, true );
				out.status = pickLocal ? CloudSaveResolutionStatus::ResolvedLocal
									   : CloudSaveResolutionStatus::ResolvedRemote;
				out.winningPeerId = pickLocal ? local.authorPeerId : remote.authorPeerId;
				out.winningProgressScore = pickLocal ? local.progressScore : remote.progressScore;
				return out;
			}
			case CloudConflictPolicy::PreferNewerCausal: {
				const bool pickLocal = preferLocalDeterministicTieBreak(
					local, remote, effectiveLocalHash, effectiveRemoteHash, false );
				out.status = pickLocal ? CloudSaveResolutionStatus::ResolvedLocal
									   : CloudSaveResolutionStatus::ResolvedRemote;
				out.winningPeerId = pickLocal ? local.authorPeerId : remote.authorPeerId;
				out.winningProgressScore = pickLocal ? local.progressScore : remote.progressScore;
				return out;
			}
		}
		out.status = CloudSaveResolutionStatus::MergedForkRequired;
		out.forkCreated = true;
		return out;
	}
};

// ============================================================================
// 5. Deduplicated Idempotent Achievement & Rich-Presence Event Ring
//    Zero steady-state heap allocations.
// ============================================================================

enum class AchievementEnqueueStatus : uint8_t {
	Enqueued = 0u,
	Deduplicated = 1u,
	QueueFull = 2u,
	DedupTableFull = 3u,
	InvalidId = 4u,
	Disabled = 5u,
};

struct AchievementEvent {
	uint64_t achievementHash = 0u;
	char achievementId[48] = {};
	float progress01 = 0.0f;
	uint64_t timestampNs = 0u;
	uint32_t sequence = 0u;
	uint8_t unlocked = 0u;
	uint8_t pad[3] = {};
};

struct RichPresenceEvent {
	uint64_t stateHash = 0u;
	char activityKey[48] = {};
	char detailText[128] = {};
	uint32_t partySize = 1u;
	uint32_t partyMax = 1u;
	uint64_t timestampNs = 0u;
	uint32_t sequence = 0u;
	uint32_t flags = 0u;
};

class PlatformAchievementQueue {
	struct DedupEntry {
		uint64_t hash = 0u;
		float bestProgress01 = -1.0f;
		uint8_t occupied = 0u;
		uint8_t unlocked = 0u;
		uint8_t pad[2] = {};
	};

	AchievementsAndPresenceConfig cfg_{};
	bool globallyEnabled_ = true;
	std::vector<AchievementEvent> achRing_{};
	std::vector<DedupEntry> dedupTable_{};
	std::vector<RichPresenceEvent> presenceRing_{};
	size_t achHead_ = 0u;
	size_t achCount_ = 0u;
	size_t presenceHead_ = 0u;
	size_t presenceCount_ = 0u;
	uint32_t achSeq_ = 0u;
	uint32_t presenceSeq_ = 0u;
	uint64_t lastPresenceHash_ = 0u;
	bool hasLastPresence_ = false;
	uint64_t deduplicatedAchCount_ = 0u;
	uint64_t deduplicatedPresenceCount_ = 0u;
	uint64_t droppedAchCount_ = 0u;

	static void copyBoundedStr( char* dst, size_t dstCap, std::string_view src ) noexcept {
		if ( dstCap == 0u ) {
			return;
		}
		const size_t n = std::min( src.size(), dstCap - 1u );
		if ( n > 0u ) {
			std::memcpy( dst, src.data(), n );
		}
		dst[n] = '\0';
	}

	[[nodiscard]] size_t findOrReserveDedupSlot( uint64_t hash, bool& outFound ) const noexcept {
		outFound = false;
		if ( dedupTable_.empty() ) {
			return std::numeric_limits<size_t>::max();
		}
		const size_t mask = dedupTable_.size() - 1u;
		size_t idx = static_cast<size_t>( hash ) & mask;
		for ( size_t probe = 0u; probe < dedupTable_.size(); ++probe ) {
			const DedupEntry& e = dedupTable_[idx];
			if ( e.occupied == 0u ) {
				return idx;
			}
			if ( e.hash == hash ) {
				outFound = true;
				return idx;
			}
			idx = ( idx + 1u ) & mask;
		}
		return std::numeric_limits<size_t>::max();
	}

public:
	PlatformAchievementQueue() = default;
	explicit PlatformAchievementQueue( const MediaCodecAndPlatformServicesConfig& cfg ) { configure( cfg ); }

	void configure( const MediaCodecAndPlatformServicesConfig& cfg ) {
		globallyEnabled_ = cfg.enabled;
		cfg_ = cfg.achievementsAndPresence;
		achRing_.clear();
		dedupTable_.clear();
		presenceRing_.clear();
		achHead_ = 0u;
		achCount_ = 0u;
		presenceHead_ = 0u;
		presenceCount_ = 0u;
		achSeq_ = 0u;
		presenceSeq_ = 0u;
		lastPresenceHash_ = 0u;
		hasLastPresence_ = false;
		deduplicatedAchCount_ = 0u;
		deduplicatedPresenceCount_ = 0u;
		droppedAchCount_ = 0u;

		if ( globallyEnabled_ && cfg_.enabled ) {
			achRing_.resize( cfg_.achievementQueueCapacity );
			const uint32_t dedupCap = detail::nextPowerOfTwoU32(
				std::max( cfg_.dedupTableCapacity, cfg_.achievementQueueCapacity * 2u ) );
			dedupTable_.resize( dedupCap );
			presenceRing_.resize( cfg_.presenceQueueCapacity );
		}
	}

	[[nodiscard]] AchievementEnqueueStatus reportAchievementProgress( std::string_view achievementId,
																	  float progress01,
																	  uint64_t timestampNs ) noexcept {
		if ( !globallyEnabled_ || !cfg_.enabled ) {
			return AchievementEnqueueStatus::Disabled;
		}
		if ( achievementId.empty() ) {
			return AchievementEnqueueStatus::InvalidId;
		}
		const float clamped = std::isfinite( progress01 ) ? std::clamp( progress01, 0.0f, 1.0f ) : 0.0f;
		const bool isUnlock = ( clamped >= 1.0f );
		const uint64_t hash = detail::fnv1aHash64( achievementId );

		bool found = false;
		const size_t slotIdx = findOrReserveDedupSlot( hash, found );
		if ( slotIdx == std::numeric_limits<size_t>::max() ) {
			return AchievementEnqueueStatus::DedupTableFull;
		}

		if ( found ) {
			const DedupEntry& existing = dedupTable_[slotIdx];
			if ( existing.unlocked != 0u || clamped <= existing.bestProgress01 + 1.0e-6f ) {
				++deduplicatedAchCount_;
				return AchievementEnqueueStatus::Deduplicated;
			}
		}

		if ( achCount_ >= achRing_.size() ) {
			++droppedAchCount_;
			return AchievementEnqueueStatus::QueueFull;
		}

		DedupEntry& slot = dedupTable_[slotIdx];
		slot.occupied = 1u;
		slot.hash = hash;
		slot.bestProgress01 = clamped;
		slot.unlocked = isUnlock ? 1u : 0u;

		const size_t writeIdx = ( achHead_ + achCount_ ) % achRing_.size();
		AchievementEvent& ev = achRing_[writeIdx];
		ev = AchievementEvent{};
		ev.achievementHash = hash;
		copyBoundedStr( ev.achievementId, sizeof( ev.achievementId ), achievementId );
		ev.progress01 = clamped;
		ev.timestampNs = timestampNs;
		ev.sequence = ++achSeq_;
		ev.unlocked = isUnlock ? 1u : 0u;
		++achCount_;
		return AchievementEnqueueStatus::Enqueued;
	}

	[[nodiscard]] AchievementEnqueueStatus unlockAchievement( std::string_view achievementId,
															  uint64_t timestampNs ) noexcept {
		return reportAchievementProgress( achievementId, 1.0f, timestampNs );
	}

	[[nodiscard]] bool popAchievement( AchievementEvent& out ) noexcept {
		if ( achCount_ == 0u || achRing_.empty() ) {
			return false;
		}
		out = achRing_[achHead_];
		achHead_ = ( achHead_ + 1u ) % achRing_.size();
		--achCount_;
		return true;
	}

	[[nodiscard]] bool setRichPresence( std::string_view activityKey, std::string_view detailText,
										uint32_t partySize, uint32_t partyMax,
										uint64_t timestampNs ) noexcept {
		if ( !globallyEnabled_ || !cfg_.enabled || presenceRing_.empty() ) {
			return false;
		}
		uint64_t h = detail::fnv1aHash64( activityKey );
		h = detail::fnv1aHash64( "|", h );
		h = detail::fnv1aHash64( detailText, h );
		h ^= static_cast<uint64_t>( partySize ) * 0x9e3779b97f4a7c15ull;
		h ^= static_cast<uint64_t>( partyMax ) * 0xbf58476d1ce4e5b9ull;
		if ( hasLastPresence_ && h == lastPresenceHash_ ) {
			++deduplicatedPresenceCount_;
			return false;
		}

		lastPresenceHash_ = h;
		hasLastPresence_ = true;

		const size_t cap = presenceRing_.size();
		const size_t writeIdx = ( presenceHead_ + presenceCount_ ) % cap;
		if ( presenceCount_ == cap ) {
			presenceHead_ = ( presenceHead_ + 1u ) % cap;
		} else {
			++presenceCount_;
		}

		RichPresenceEvent& ev = presenceRing_[writeIdx];
		ev = RichPresenceEvent{};
		ev.stateHash = h;
		copyBoundedStr( ev.activityKey, sizeof( ev.activityKey ), activityKey );
		const size_t maxDetail =
			std::min<size_t>( sizeof( ev.detailText ), static_cast<size_t>( cfg_.maxPresenceTextBytes ) );
		copyBoundedStr( ev.detailText, maxDetail, detailText );
		ev.partySize = partySize;
		ev.partyMax = partyMax;
		ev.timestampNs = timestampNs;
		ev.sequence = ++presenceSeq_;
		return true;
	}

	[[nodiscard]] bool popRichPresence( RichPresenceEvent& out ) noexcept {
		if ( presenceCount_ == 0u || presenceRing_.empty() ) {
			return false;
		}
		out = presenceRing_[presenceHead_];
		presenceHead_ = ( presenceHead_ + 1u ) % presenceRing_.size();
		--presenceCount_;
		return true;
	}

	[[nodiscard]] size_t pendingAchievementCount() const noexcept { return achCount_; }
	[[nodiscard]] size_t pendingPresenceCount() const noexcept { return presenceCount_; }
	[[nodiscard]] size_t achievementQueueCapacity() const noexcept { return achRing_.size(); }
	[[nodiscard]] uint64_t deduplicatedAchievementCount() const noexcept { return deduplicatedAchCount_; }
	[[nodiscard]] uint64_t deduplicatedPresenceCount() const noexcept { return deduplicatedPresenceCount_; }
	[[nodiscard]] uint64_t droppedAchievementCount() const noexcept { return droppedAchCount_; }
};

// ============================================================================
// 6. Pure C++20 Bitstream Packet Container (Shared Across Pure C++ & ObjC++)
// ============================================================================

struct EncodedVideoPacketData {
	uint64_t frameIndex = 0u;
	int64_t ptsValue = 0;
	int32_t ptsTimescale = 60;
	int64_t durationValue = 1;
	int32_t durationTimescale = 60;
	VideoCodecKind codecKind = kVideoH264;
	uint32_t width = 0u;
	uint32_t height = 0u;
	int32_t naluLengthSize = 4;
	bool isKeyframe = false;
	std::vector<uint8_t> avccBytes{};
	std::vector<uint8_t> annexBBytes{};
	std::vector<std::vector<uint8_t>> parameterSets{};
};

// ============================================================================
// 7. Native Apple Silicon VideoToolbox + CVMetalTextureCache Hardware Codec
//    Strictly guarded under `#ifdef __OBJC__` so pure C++20 TUs compile with
//    zero Objective-C or Apple framework dependencies!
// ============================================================================

#ifdef __OBJC__

#if __has_feature( objc_arc )
#define ORRA_PLAT_BRIDGE_ID( x ) ( ( __bridge id )( x ) )
#define ORRA_PLAT_BRIDGE_CFDICT( x ) ( ( __bridge CFDictionaryRef )( x ) )
#else
#define ORRA_PLAT_BRIDGE_ID( x ) ( (id)( x ) )
#define ORRA_PLAT_BRIDGE_CFDICT( x ) ( (CFDictionaryRef)( x ) )
#endif

// RAII move-only zero-copy CVMetalTextureCache wrapper for bi-planar NV12 Y + CbCr planes.
struct ZeroCopyMetalVideoFrame {
	CVPixelBufferRef pixelBuffer = nullptr;
	CVMetalTextureRef yCvTexture = nullptr;
	CVMetalTextureRef cbCrCvTexture = nullptr;
	id<MTLTexture> yTexture = nil;
	id<MTLTexture> cbCrTexture = nil;
	uint32_t width = 0u;
	uint32_t height = 0u;
	int64_t ptsValue = 0;
	int32_t ptsTimescale = 60;
	int64_t durationValue = 1;
	int32_t durationTimescale = 60;

	ZeroCopyMetalVideoFrame() = default;
	ZeroCopyMetalVideoFrame( const ZeroCopyMetalVideoFrame& ) = delete;
	ZeroCopyMetalVideoFrame& operator=( const ZeroCopyMetalVideoFrame& ) = delete;

	ZeroCopyMetalVideoFrame( ZeroCopyMetalVideoFrame&& other ) noexcept
		: pixelBuffer( std::exchange( other.pixelBuffer, nullptr ) ),
		  yCvTexture( std::exchange( other.yCvTexture, nullptr ) ),
		  cbCrCvTexture( std::exchange( other.cbCrCvTexture, nullptr ) ),
		  yTexture( other.yTexture ),
		  cbCrTexture( other.cbCrTexture ),
		  width( other.width ),
		  height( other.height ),
		  ptsValue( other.ptsValue ),
		  ptsTimescale( other.ptsTimescale ),
		  durationValue( other.durationValue ),
		  durationTimescale( other.durationTimescale ) {
		other.yTexture = nil;
		other.cbCrTexture = nil;
	}

	ZeroCopyMetalVideoFrame& operator=( ZeroCopyMetalVideoFrame&& other ) noexcept {
		if ( this != &other ) {
			reset();
			pixelBuffer = std::exchange( other.pixelBuffer, nullptr );
			yCvTexture = std::exchange( other.yCvTexture, nullptr );
			cbCrCvTexture = std::exchange( other.cbCrCvTexture, nullptr );
			yTexture = other.yTexture;
			cbCrTexture = other.cbCrTexture;
			other.yTexture = nil;
			other.cbCrTexture = nil;
			width = other.width;
			height = other.height;
			ptsValue = other.ptsValue;
			ptsTimescale = other.ptsTimescale;
			durationValue = other.durationValue;
			durationTimescale = other.durationTimescale;
		}
		return *this;
	}

	~ZeroCopyMetalVideoFrame() noexcept { reset(); }

	void reset() noexcept {
		yTexture = nil;
		cbCrTexture = nil;
		if ( yCvTexture != nullptr ) {
			CFRelease( yCvTexture );
			yCvTexture = nullptr;
		}
		if ( cbCrCvTexture != nullptr ) {
			CFRelease( cbCrCvTexture );
			cbCrCvTexture = nullptr;
		}
		if ( pixelBuffer != nullptr ) {
			CVPixelBufferRelease( pixelBuffer );
			pixelBuffer = nullptr;
		}
	}

	[[nodiscard]] bool valid() const noexcept {
		return pixelBuffer != nullptr && yCvTexture != nullptr && cbCrCvTexture != nullptr &&
			   yTexture != nil && cbCrTexture != nil;
	}
};

// RAII move-only encoded packet holding both raw bitstream bytes and CMFormatDescriptionRef.
struct VideoToolboxEncodedPacket {
	EncodedVideoPacketData data{};
	CMFormatDescriptionRef formatDesc = nullptr;

	VideoToolboxEncodedPacket() = default;
	VideoToolboxEncodedPacket( const VideoToolboxEncodedPacket& ) = delete;
	VideoToolboxEncodedPacket& operator=( const VideoToolboxEncodedPacket& ) = delete;

	VideoToolboxEncodedPacket( VideoToolboxEncodedPacket&& other ) noexcept
		: data( std::move( other.data ) ), formatDesc( std::exchange( other.formatDesc, nullptr ) ) {}

	VideoToolboxEncodedPacket& operator=( VideoToolboxEncodedPacket&& other ) noexcept {
		if ( this != &other ) {
			reset();
			data = std::move( other.data );
			formatDesc = std::exchange( other.formatDesc, nullptr );
		}
		return *this;
	}

	~VideoToolboxEncodedPacket() noexcept { reset(); }

	void reset() noexcept {
		if ( formatDesc != nullptr ) {
			CFRelease( formatDesc );
			formatDesc = nullptr;
		}
		data = EncodedVideoPacketData{};
	}
};

struct VideoToolboxDecodedFrame {
	CVPixelBufferRef pixelBuffer = nullptr;
	uint32_t width = 0u;
	uint32_t height = 0u;
	int64_t ptsValue = 0;
	int32_t ptsTimescale = 60;
	int64_t durationValue = 1;
	int32_t durationTimescale = 60;

	VideoToolboxDecodedFrame() = default;
	VideoToolboxDecodedFrame( const VideoToolboxDecodedFrame& ) = delete;
	VideoToolboxDecodedFrame& operator=( const VideoToolboxDecodedFrame& ) = delete;

	VideoToolboxDecodedFrame( VideoToolboxDecodedFrame&& other ) noexcept
		: pixelBuffer( std::exchange( other.pixelBuffer, nullptr ) ),
		  width( other.width ),
		  height( other.height ),
		  ptsValue( other.ptsValue ),
		  ptsTimescale( other.ptsTimescale ),
		  durationValue( other.durationValue ),
		  durationTimescale( other.durationTimescale ) {}

	VideoToolboxDecodedFrame& operator=( VideoToolboxDecodedFrame&& other ) noexcept {
		if ( this != &other ) {
			reset();
			pixelBuffer = std::exchange( other.pixelBuffer, nullptr );
			width = other.width;
			height = other.height;
			ptsValue = other.ptsValue;
			ptsTimescale = other.ptsTimescale;
			durationValue = other.durationValue;
			durationTimescale = other.durationTimescale;
		}
		return *this;
	}

	~VideoToolboxDecodedFrame() noexcept { reset(); }

	void reset() noexcept {
		if ( pixelBuffer != nullptr ) {
			CVPixelBufferRelease( pixelBuffer );
			pixelBuffer = nullptr;
		}
	}
};

class VideoToolboxHardwareCodec {
	VideoCodecConfig cfg_{};
	bool globallyEnabled_ = true;
	id<MTLDevice> device_ = nil;
	CVMetalTextureCacheRef textureCache_ = nullptr;
	VTCompressionSessionRef encSession_ = nullptr;
	VTDecompressionSessionRef decSession_ = nullptr;
	CMFormatDescriptionRef activeDecFormatDesc_ = nullptr;
	bool usingHwEncoder_ = false;
	bool usingHwDecoder_ = false;
	uint64_t nextEncodedFrameIndex_ = 0u;

	mutable std::mutex mutex_{};
	std::vector<VideoToolboxEncodedPacket> encodedPackets_{};
	std::vector<VideoToolboxDecodedFrame> decodedFrames_{};
	OSStatus lastCallbackStatus_ = noErr;
	uint64_t droppedEncodedPackets_ = 0u;
	uint64_t droppedDecodedFrames_ = 0u;
	bool forceNextKeyframe_ = false;

	[[nodiscard]] static CMVideoCodecType toCmCodecType( VideoCodecKind kind ) noexcept {
		switch ( kind ) {
			case kVideoH264:
				return kCMVideoCodecType_H264;
			case kVideoHevc:
				return kCMVideoCodecType_HEVC;
			case kVideoProRes422:
				return kCMVideoCodecType_AppleProRes422;
			default:
				return kCMVideoCodecType_H264;
		}
	}

	[[nodiscard]] OSType nv12PixelFormat() const noexcept {
		return ( cfg_.colorMatrix == kMatrixRec709Full ) ? kCVPixelFormatType_420YpCbCr8BiPlanarFullRange
														 : kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange;
	}

	[[nodiscard]] CFStringRef cvTransferFunctionKey() const noexcept {
		switch ( cfg_.transferKind ) {
			case kTransferSrgb:
				return kCVImageBufferTransferFunction_sRGB;
			case kTransferSt2084Pq:
				return kCVImageBufferTransferFunction_SMPTE_ST_2084_PQ;
			case kTransferLinear:
				return kCVImageBufferTransferFunction_Linear;
			case kTransferRec709:
			default:
				return kCVImageBufferTransferFunction_ITU_R_709_2;
		}
	}

	void attachColorProperties( CVPixelBufferRef pb ) const noexcept {
		if ( pb == nullptr ) {
			return;
		}
		CVBufferSetAttachment( pb, kCVImageBufferChromaLocationTopFieldKey,
							   kCVImageBufferChromaLocation_Center, kCVAttachmentMode_ShouldPropagate );
		if ( cfg_.colorMatrix == kMatrixRec2020Pq ) {
			CVBufferSetAttachment( pb, kCVImageBufferColorPrimariesKey, kCVImageBufferColorPrimaries_ITU_R_2020,
								   kCVAttachmentMode_ShouldPropagate );
			CVBufferSetAttachment( pb, kCVImageBufferYCbCrMatrixKey, kCVImageBufferYCbCrMatrix_ITU_R_2020,
								   kCVAttachmentMode_ShouldPropagate );
		} else {
			CVBufferSetAttachment( pb, kCVImageBufferColorPrimariesKey, kCVImageBufferColorPrimaries_ITU_R_709_2,
								   kCVAttachmentMode_ShouldPropagate );
			CVBufferSetAttachment( pb, kCVImageBufferYCbCrMatrixKey, kCVImageBufferYCbCrMatrix_ITU_R_709_2,
								   kCVAttachmentMode_ShouldPropagate );
		}
		CVBufferSetAttachment( pb, kCVImageBufferTransferFunctionKey, cvTransferFunctionKey(),
							   kCVAttachmentMode_ShouldPropagate );
	}

	static void appendAnnexBStartCode( std::vector<uint8_t>& out ) {
		out.push_back( 0x00u );
		out.push_back( 0x00u );
		out.push_back( 0x00u );
		out.push_back( 0x01u );
	}

	static void buildAnnexBFromAvcc( const std::vector<uint8_t>& avcc,
									 const std::vector<std::vector<uint8_t>>& paramSets, bool isKeyframe,
									 int32_t naluLengthSize, std::vector<uint8_t>& outAnnexB ) {
		outAnnexB.clear();
		if ( isKeyframe ) {
			for ( const auto& ps : paramSets ) {
				if ( !ps.empty() ) {
					appendAnnexBStartCode( outAnnexB );
					outAnnexB.insert( outAnnexB.end(), ps.begin(), ps.end() );
				}
			}
		}
		const size_t lenBytes =
			( naluLengthSize >= 1 && naluLengthSize <= 4 ) ? static_cast<size_t>( naluLengthSize ) : 4u;
		size_t offset = 0u;
		while ( offset + lenBytes <= avcc.size() ) {
			uint32_t naluLen = 0u;
			for ( size_t b = 0u; b < lenBytes; ++b ) {
				naluLen = ( naluLen << 8u ) | static_cast<uint32_t>( avcc[offset + b] );
			}
			offset += lenBytes;
			if ( naluLen == 0u || offset + static_cast<size_t>( naluLen ) > avcc.size() ) {
				break;
			}
			appendAnnexBStartCode( outAnnexB );
			outAnnexB.insert( outAnnexB.end(), avcc.begin() + static_cast<std::ptrdiff_t>( offset ),
							  avcc.begin() + static_cast<std::ptrdiff_t>( offset + naluLen ) );
			offset += static_cast<size_t>( naluLen );
		}
	}

	static void compressionOutputCallback( void* outputCallbackRefCon, void* sourceFrameRefCon,
										   OSStatus status, VTEncodeInfoFlags infoFlags,
										   CMSampleBufferRef sampleBuffer ) {
		(void)sourceFrameRefCon;
		(void)infoFlags;
		auto* self = static_cast<VideoToolboxHardwareCodec*>( outputCallbackRefCon );
		if ( self == nullptr ) {
			return;
		}
		if ( status != noErr || sampleBuffer == nullptr || !CMSampleBufferDataIsReady( sampleBuffer ) ) {
			std::lock_guard<std::mutex> lock( self->mutex_ );
			self->lastCallbackStatus_ = ( status != noErr ) ? status : kVTParameterErr;
			return;
		}

		bool isKeyframe = true;
		CFArrayRef attachments = CMSampleBufferGetSampleAttachmentsArray( sampleBuffer, false );
		if ( attachments != nullptr && CFArrayGetCount( attachments ) > 0 ) {
			CFDictionaryRef dict =
				static_cast<CFDictionaryRef>( CFArrayGetValueAtIndex( attachments, 0 ) );
			if ( dict != nullptr && CFDictionaryContainsKey( dict, kCMSampleAttachmentKey_NotSync ) ) {
				CFBooleanRef notSync = static_cast<CFBooleanRef>(
					CFDictionaryGetValue( dict, kCMSampleAttachmentKey_NotSync ) );
				if ( notSync != nullptr && CFBooleanGetValue( notSync ) ) {
					isKeyframe = false;
				}
			}
		}

		VideoToolboxEncodedPacket pkt{};
		pkt.data.codecKind = self->cfg_.codecKind;
		pkt.data.width = self->cfg_.width;
		pkt.data.height = self->cfg_.height;
		pkt.data.isKeyframe = isKeyframe;

		const CMTime pts = CMSampleBufferGetPresentationTimeStamp( sampleBuffer );
		const CMTime dur = CMSampleBufferGetDuration( sampleBuffer );
		if ( CMTIME_IS_VALID( pts ) ) {
			pkt.data.ptsValue = pts.value;
			pkt.data.ptsTimescale = pts.timescale;
		}
		if ( CMTIME_IS_VALID( dur ) ) {
			pkt.data.durationValue = dur.value;
			pkt.data.durationTimescale = dur.timescale;
		}

		CMFormatDescriptionRef fmt = CMSampleBufferGetFormatDescription( sampleBuffer );
		if ( fmt != nullptr ) {
			CFRetain( fmt );
			pkt.formatDesc = fmt;

			if ( self->cfg_.codecKind == kVideoH264 ) {
				size_t psCount = 0u;
				int naluHeaderLen = 4;
				if ( CMVideoFormatDescriptionGetH264ParameterSetAtIndex(
						 fmt, 0u, nullptr, nullptr, &psCount, &naluHeaderLen ) == noErr ) {
					pkt.data.naluLengthSize = naluHeaderLen > 0 ? naluHeaderLen : 4;
					for ( size_t i = 0u; i < psCount; ++i ) {
						const uint8_t* psPtr = nullptr;
						size_t psSize = 0u;
						if ( CMVideoFormatDescriptionGetH264ParameterSetAtIndex(
								 fmt, i, &psPtr, &psSize, nullptr, nullptr ) == noErr &&
							 psPtr != nullptr && psSize > 0u ) {
							pkt.data.parameterSets.emplace_back( psPtr, psPtr + psSize );
						}
					}
				}
			} else if ( self->cfg_.codecKind == kVideoHevc ) {
				size_t psCount = 0u;
				int naluHeaderLen = 4;
				if ( CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(
						 fmt, 0u, nullptr, nullptr, &psCount, &naluHeaderLen ) == noErr ) {
					pkt.data.naluLengthSize = naluHeaderLen > 0 ? naluHeaderLen : 4;
					for ( size_t i = 0u; i < psCount; ++i ) {
						const uint8_t* psPtr = nullptr;
						size_t psSize = 0u;
						if ( CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(
								 fmt, i, &psPtr, &psSize, nullptr, nullptr ) == noErr &&
							 psPtr != nullptr && psSize > 0u ) {
							pkt.data.parameterSets.emplace_back( psPtr, psPtr + psSize );
						}
					}
				}
			}
		}

		CMBlockBufferRef dataBuf = CMSampleBufferGetDataBuffer( sampleBuffer );
		if ( dataBuf != nullptr ) {
			const size_t totalLen = CMBlockBufferGetDataLength( dataBuf );
			if ( totalLen > 0u ) {
				pkt.data.avccBytes.resize( totalLen );
				const OSStatus copySt =
					CMBlockBufferCopyDataBytes( dataBuf, 0u, totalLen, pkt.data.avccBytes.data() );
				if ( copySt != noErr ) {
					std::lock_guard<std::mutex> lock( self->mutex_ );
					self->lastCallbackStatus_ = copySt;
					return;
				}
				if ( self->cfg_.codecKind == kVideoH264 || self->cfg_.codecKind == kVideoHevc ) {
					buildAnnexBFromAvcc( pkt.data.avccBytes, pkt.data.parameterSets, isKeyframe,
										 pkt.data.naluLengthSize, pkt.data.annexBBytes );
				}
			}
		}

		std::lock_guard<std::mutex> lock( self->mutex_ );
		pkt.data.frameIndex = self->nextEncodedFrameIndex_++;
		if ( self->encodedPackets_.size() < self->cfg_.maxPacketQueueCapacity ) {
			self->encodedPackets_.push_back( std::move( pkt ) );
		} else {
			++self->droppedEncodedPackets_;
			self->forceNextKeyframe_ = true;
			self->lastCallbackStatus_ = kVTAllocationFailedErr;
		}
	}

	static void decompressionOutputCallback( void* decompressionOutputRefCon, void* sourceFrameRefCon,
											 OSStatus status, VTDecodeInfoFlags infoFlags,
											 CVImageBufferRef imageBuffer, CMTime presentationTimeStamp,
											 CMTime presentationDuration ) {
		(void)sourceFrameRefCon;
		(void)infoFlags;
		auto* self = static_cast<VideoToolboxHardwareCodec*>( decompressionOutputRefCon );
		if ( self == nullptr ) {
			return;
		}
		if ( status != noErr || imageBuffer == nullptr ) {
			std::lock_guard<std::mutex> lock( self->mutex_ );
			self->lastCallbackStatus_ = ( status != noErr ) ? status : kVTParameterErr;
			return;
		}

		VideoToolboxDecodedFrame frame{};
		CVPixelBufferRetain( imageBuffer );
		frame.pixelBuffer = imageBuffer;
		frame.width = static_cast<uint32_t>( CVPixelBufferGetWidth( imageBuffer ) );
		frame.height = static_cast<uint32_t>( CVPixelBufferGetHeight( imageBuffer ) );
		if ( CMTIME_IS_VALID( presentationTimeStamp ) ) {
			frame.ptsValue = presentationTimeStamp.value;
			frame.ptsTimescale = presentationTimeStamp.timescale;
		}
		if ( CMTIME_IS_VALID( presentationDuration ) ) {
			frame.durationValue = presentationDuration.value;
			frame.durationTimescale = presentationDuration.timescale;
		}

		std::lock_guard<std::mutex> lock( self->mutex_ );
		if ( self->decodedFrames_.size() < self->cfg_.maxPacketQueueCapacity ) {
			self->decodedFrames_.push_back( std::move( frame ) );
		} else {
			++self->droppedDecodedFrames_;
			self->lastCallbackStatus_ = kVTAllocationFailedErr;
		}
	}

	[[nodiscard]] OSStatus ensureDecoderSession( CMFormatDescriptionRef fmt ) {
		if ( fmt == nullptr ) {
			return kVTParameterErr;
		}
		if ( decSession_ != nullptr && activeDecFormatDesc_ != nullptr &&
			 CMFormatDescriptionEqual( fmt, activeDecFormatDesc_ ) ) {
			return noErr;
		}
		if ( decSession_ != nullptr ) {
			VTDecompressionSessionWaitForAsynchronousFrames( decSession_ );
			VTDecompressionSessionInvalidate( decSession_ );
			CFRelease( decSession_ );
			decSession_ = nullptr;
		}
		if ( activeDecFormatDesc_ != nullptr ) {
			CFRelease( activeDecFormatDesc_ );
			activeDecFormatDesc_ = nullptr;
		}

		NSDictionary* decSpec = @{
			ORRA_PLAT_BRIDGE_ID( kVTVideoDecoderSpecification_EnableHardwareAcceleratedVideoDecoder ) : @YES,
		};
		NSDictionary* dstAttrs = @{
			ORRA_PLAT_BRIDGE_ID( kCVPixelBufferPixelFormatTypeKey ) : @( nv12PixelFormat() ),
			ORRA_PLAT_BRIDGE_ID( kCVPixelBufferMetalCompatibilityKey ) : @YES,
			ORRA_PLAT_BRIDGE_ID( kCVPixelBufferIOSurfacePropertiesKey ) : @{},
		};

		VTDecompressionOutputCallbackRecord cbRecord{};
		cbRecord.decompressionOutputCallback = &decompressionOutputCallback;
		cbRecord.decompressionOutputRefCon = this;

		const OSStatus st = VTDecompressionSessionCreate(
			kCFAllocatorDefault, fmt, ORRA_PLAT_BRIDGE_CFDICT( decSpec ),
			ORRA_PLAT_BRIDGE_CFDICT( dstAttrs ), &cbRecord, &decSession_ );
		if ( st != noErr || decSession_ == nullptr ) {
			return st != noErr ? st : kVTVideoDecoderNotAvailableNowErr;
		}

		CFRetain( fmt );
		activeDecFormatDesc_ = fmt;

		CFBooleanRef usingHw = nullptr;
		if ( VTSessionCopyProperty( decSession_,
									kVTDecompressionPropertyKey_UsingHardwareAcceleratedVideoDecoder,
									kCFAllocatorDefault, &usingHw ) == noErr &&
			 usingHw != nullptr ) {
			usingHwDecoder_ = CFBooleanGetValue( usingHw ) ? true : false;
			CFRelease( usingHw );
		}
		return noErr;
	}

public:
	VideoToolboxHardwareCodec() = default;
	VideoToolboxHardwareCodec( const VideoToolboxHardwareCodec& ) = delete;
	VideoToolboxHardwareCodec& operator=( const VideoToolboxHardwareCodec& ) = delete;

	~VideoToolboxHardwareCodec() noexcept { shutdown(); }

	[[nodiscard]] OSStatus initialize( id<MTLDevice> device,
									   const MediaCodecAndPlatformServicesConfig& config ) {
		shutdown();
		globallyEnabled_ = config.enabled;
		cfg_ = config.videoCodec;
		if ( !globallyEnabled_ || !cfg_.enabled ) {
			return noErr;
		}
		if ( device == nil || cfg_.width < 16u || cfg_.height < 16u || ( cfg_.width % 2u ) != 0u ||
			 ( cfg_.height % 2u ) != 0u ) {
			return kVTParameterErr;
		}

		device_ = device;
		const CVReturn cacheRes =
			CVMetalTextureCacheCreate( kCFAllocatorDefault, nullptr, device_, nullptr, &textureCache_ );
		if ( cacheRes != kCVReturnSuccess || textureCache_ == nullptr ) {
			shutdown();
			return static_cast<OSStatus>( cacheRes );
		}

		NSDictionary* encSpec = @{
			ORRA_PLAT_BRIDGE_ID( kVTVideoEncoderSpecification_EnableHardwareAcceleratedVideoEncoder ) : @YES,
		};
		NSDictionary* srcAttrs = @{
			ORRA_PLAT_BRIDGE_ID( kCVPixelBufferPixelFormatTypeKey ) : @( nv12PixelFormat() ),
			ORRA_PLAT_BRIDGE_ID( kCVPixelBufferWidthKey ) : @( cfg_.width ),
			ORRA_PLAT_BRIDGE_ID( kCVPixelBufferHeightKey ) : @( cfg_.height ),
			ORRA_PLAT_BRIDGE_ID( kCVPixelBufferMetalCompatibilityKey ) : @YES,
			ORRA_PLAT_BRIDGE_ID( kCVPixelBufferIOSurfacePropertiesKey ) : @{},
		};

		const OSStatus encSt = VTCompressionSessionCreate(
			kCFAllocatorDefault, static_cast<int32_t>( cfg_.width ), static_cast<int32_t>( cfg_.height ),
			toCmCodecType( cfg_.codecKind ), ORRA_PLAT_BRIDGE_CFDICT( encSpec ),
			ORRA_PLAT_BRIDGE_CFDICT( srcAttrs ), kCFAllocatorDefault, &compressionOutputCallback, this,
			&encSession_ );
		if ( encSt != noErr || encSession_ == nullptr ) {
			shutdown();
			return encSt != noErr ? encSt : kVTVideoEncoderNotAvailableNowErr;
		}

		(void)VTSessionSetProperty( encSession_, kVTCompressionPropertyKey_RealTime,
									cfg_.realtimeEncode ? kCFBooleanTrue : kCFBooleanFalse );
		(void)VTSessionSetProperty( encSession_, kVTCompressionPropertyKey_AllowFrameReordering,
									cfg_.allowFrameReordering ? kCFBooleanTrue : kCFBooleanFalse );

		const int32_t fpsVal = static_cast<int32_t>( cfg_.fps );
		if ( CFNumberRef fpsNum = CFNumberCreate( kCFAllocatorDefault, kCFNumberSInt32Type, &fpsVal ) ) {
			(void)VTSessionSetProperty( encSession_, kVTCompressionPropertyKey_ExpectedFrameRate, fpsNum );
			CFRelease( fpsNum );
		}

		const int32_t kfVal = static_cast<int32_t>( cfg_.keyframeIntervalFrames );
		if ( CFNumberRef kfNum = CFNumberCreate( kCFAllocatorDefault, kCFNumberSInt32Type, &kfVal ) ) {
			(void)VTSessionSetProperty( encSession_, kVTCompressionPropertyKey_MaxKeyFrameInterval, kfNum );
			CFRelease( kfNum );
		}

		if ( cfg_.maxFrameDelayCount > 0u ) {
			const int32_t delayVal = static_cast<int32_t>( cfg_.maxFrameDelayCount );
			if ( CFNumberRef delayNum =
					 CFNumberCreate( kCFAllocatorDefault, kCFNumberSInt32Type, &delayVal ) ) {
				(void)VTSessionSetProperty( encSession_, kVTCompressionPropertyKey_MaxFrameDelayCount,
											delayNum );
				CFRelease( delayNum );
			}
		}

		if ( cfg_.codecKind == kVideoH264 || cfg_.codecKind == kVideoHevc ) {
			if ( cfg_.bitrateBps <= static_cast<int64_t>( std::numeric_limits<int32_t>::max() ) ) {
				const int32_t br32 = static_cast<int32_t>( cfg_.bitrateBps );
				if ( CFNumberRef brNum = CFNumberCreate( kCFAllocatorDefault, kCFNumberSInt32Type, &br32 ) ) {
					(void)VTSessionSetProperty( encSession_, kVTCompressionPropertyKey_AverageBitRate, brNum );
					CFRelease( brNum );
				}
			} else {
				const int64_t br64 = cfg_.bitrateBps;
				if ( CFNumberRef brNum = CFNumberCreate( kCFAllocatorDefault, kCFNumberSInt64Type, &br64 ) ) {
					(void)VTSessionSetProperty( encSession_, kVTCompressionPropertyKey_AverageBitRate, brNum );
					CFRelease( brNum );
				}
			}
			if ( cfg_.codecKind == kVideoH264 ) {
				(void)VTSessionSetProperty( encSession_, kVTCompressionPropertyKey_ProfileLevel,
											kVTProfileLevel_H264_High_AutoLevel );
				(void)VTSessionSetProperty( encSession_, kVTCompressionPropertyKey_H264EntropyMode,
											kVTH264EntropyMode_CABAC );
			} else {
				(void)VTSessionSetProperty( encSession_, kVTCompressionPropertyKey_ProfileLevel,
											kVTProfileLevel_HEVC_Main_AutoLevel );
			}
		}

		if ( cfg_.colorMatrix == kMatrixRec2020Pq ) {
			(void)VTSessionSetProperty( encSession_, kVTCompressionPropertyKey_ColorPrimaries,
										kCVImageBufferColorPrimaries_ITU_R_2020 );
			(void)VTSessionSetProperty( encSession_, kVTCompressionPropertyKey_YCbCrMatrix,
										kCVImageBufferYCbCrMatrix_ITU_R_2020 );
		} else {
			(void)VTSessionSetProperty( encSession_, kVTCompressionPropertyKey_ColorPrimaries,
										kCVImageBufferColorPrimaries_ITU_R_709_2 );
			(void)VTSessionSetProperty( encSession_, kVTCompressionPropertyKey_YCbCrMatrix,
										kCVImageBufferYCbCrMatrix_ITU_R_709_2 );
		}
		(void)VTSessionSetProperty( encSession_, kVTCompressionPropertyKey_TransferFunction,
									cvTransferFunctionKey() );

		const OSStatus prepSt = VTCompressionSessionPrepareToEncodeFrames( encSession_ );
		if ( prepSt != noErr ) {
			shutdown();
			return prepSt;
		}

		CFBooleanRef usingHw = nullptr;
		if ( VTSessionCopyProperty( encSession_,
									kVTCompressionPropertyKey_UsingHardwareAcceleratedVideoEncoder,
									kCFAllocatorDefault, &usingHw ) == noErr &&
			 usingHw != nullptr ) {
			usingHwEncoder_ = CFBooleanGetValue( usingHw ) ? true : false;
			CFRelease( usingHw );
		}
		return noErr;
	}

	void shutdown() noexcept {
		if ( encSession_ != nullptr ) {
			VTCompressionSessionCompleteFrames( encSession_, kCMTimeInvalid );
			VTCompressionSessionInvalidate( encSession_ );
			CFRelease( encSession_ );
			encSession_ = nullptr;
		}
		if ( decSession_ != nullptr ) {
			VTDecompressionSessionWaitForAsynchronousFrames( decSession_ );
			VTDecompressionSessionInvalidate( decSession_ );
			CFRelease( decSession_ );
			decSession_ = nullptr;
		}
		if ( activeDecFormatDesc_ != nullptr ) {
			CFRelease( activeDecFormatDesc_ );
			activeDecFormatDesc_ = nullptr;
		}
		{
			std::lock_guard<std::mutex> lock( mutex_ );
			encodedPackets_.clear();
			decodedFrames_.clear();
			lastCallbackStatus_ = noErr;
			nextEncodedFrameIndex_ = 0u;
			droppedEncodedPackets_ = 0u;
			droppedDecodedFrames_ = 0u;
			forceNextKeyframe_ = false;
		}
		if ( textureCache_ != nullptr ) {
			CVMetalTextureCacheFlush( textureCache_, 0u );
			CFRelease( textureCache_ );
			textureCache_ = nullptr;
		}
		device_ = nil;
		usingHwEncoder_ = false;
		usingHwDecoder_ = false;
	}

	// Creates an IOSurface-backed Metal-compatible NV12 CVPixelBuffer with exact NCLC tags.
	[[nodiscard]] CVPixelBufferRef createNv12PixelBuffer() const noexcept {
		if ( !globallyEnabled_ || !cfg_.enabled ) {
			return nullptr;
		}
		NSDictionary* attrs = @{
			ORRA_PLAT_BRIDGE_ID( kCVPixelBufferMetalCompatibilityKey ) : @YES,
			ORRA_PLAT_BRIDGE_ID( kCVPixelBufferIOSurfacePropertiesKey ) : @{},
		};
		CVPixelBufferRef pb = nullptr;
		const CVReturn rc = CVPixelBufferCreate( kCFAllocatorDefault, cfg_.width, cfg_.height,
												 nv12PixelFormat(), ORRA_PLAT_BRIDGE_CFDICT( attrs ), &pb );
		if ( rc != kCVReturnSuccess || pb == nullptr ) {
			return nullptr;
		}
		attachColorProperties( pb );
		return pb;
	}

	// Wraps a bi-planar NV12 CVPixelBuffer as zero-copy CVMetalTextureCache Y (R8Unorm) + CbCr (RG8Unorm).
	[[nodiscard]] ZeroCopyMetalVideoFrame wrapNv12ZeroCopy( CVPixelBufferRef pixelBuffer, bool writable,
															int64_t ptsValue = 0, int32_t ptsTimescale = 60,
															int64_t durValue = 1,
															int32_t durTimescale = 60 ) const noexcept {
		ZeroCopyMetalVideoFrame out{};
		if ( textureCache_ == nullptr || pixelBuffer == nullptr ) {
			return out;
		}
		if ( CVPixelBufferGetPlaneCount( pixelBuffer ) < 2u ) {
			return out;
		}

		const MTLTextureUsage usage =
			writable ? ( MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite ) : MTLTextureUsageShaderRead;
		NSDictionary* texAttrs = @{
			ORRA_PLAT_BRIDGE_ID( kCVMetalTextureUsage ) : @( usage ),
		};

		const size_t yW = CVPixelBufferGetWidthOfPlane( pixelBuffer, 0u );
		const size_t yH = CVPixelBufferGetHeightOfPlane( pixelBuffer, 0u );
		const size_t uvW = CVPixelBufferGetWidthOfPlane( pixelBuffer, 1u );
		const size_t uvH = CVPixelBufferGetHeightOfPlane( pixelBuffer, 1u );

		CVMetalTextureRef yCv = nullptr;
		CVMetalTextureRef uvCv = nullptr;
		const CVReturn rcY = CVMetalTextureCacheCreateTextureFromImage(
			kCFAllocatorDefault, textureCache_, pixelBuffer, ORRA_PLAT_BRIDGE_CFDICT( texAttrs ),
			MTLPixelFormatR8Unorm, yW, yH, 0u, &yCv );
		if ( rcY != kCVReturnSuccess || yCv == nullptr ) {
			return out;
		}

		const CVReturn rcUv = CVMetalTextureCacheCreateTextureFromImage(
			kCFAllocatorDefault, textureCache_, pixelBuffer, ORRA_PLAT_BRIDGE_CFDICT( texAttrs ),
			MTLPixelFormatRG8Unorm, uvW, uvH, 1u, &uvCv );
		if ( rcUv != kCVReturnSuccess || uvCv == nullptr ) {
			CFRelease( yCv );
			return out;
		}

		CVPixelBufferRetain( pixelBuffer );
		out.pixelBuffer = pixelBuffer;
		out.yCvTexture = yCv;
		out.cbCrCvTexture = uvCv;
		out.yTexture = CVMetalTextureGetTexture( yCv );
		out.cbCrTexture = CVMetalTextureGetTexture( uvCv );
		out.width = static_cast<uint32_t>( yW );
		out.height = static_cast<uint32_t>( yH );
		out.ptsValue = ptsValue;
		out.ptsTimescale = ptsTimescale;
		out.durationValue = durValue;
		out.durationTimescale = durTimescale;
		return out;
	}

	// Hardware-encodes one NV12 CVPixelBuffer frame with exact 60 fps (or configured fps) CMTime PTS.
	[[nodiscard]] OSStatus encodeNv12Frame( CVPixelBufferRef pixelBuffer, uint64_t frameIndex,
											bool forceKeyframe = false ) {
		if ( !globallyEnabled_ || !cfg_.enabled ) {
			return noErr;
		}
		if ( encSession_ == nullptr || pixelBuffer == nullptr ) {
			return kVTParameterErr;
		}
		const int32_t timescale = static_cast<int32_t>( std::max<uint32_t>( cfg_.fps, 1u ) );
		const CMTime pts = CMTimeMake( static_cast<int64_t>( frameIndex ), timescale );
		const CMTime dur = CMTimeMake( 1, timescale );

		bool consumedForcedKeyframe = false;
		bool requestKeyframe = forceKeyframe || frameIndex == 0u;
		{
			std::lock_guard<std::mutex> lock( mutex_ );
			if ( forceNextKeyframe_ ) {
				requestKeyframe = true;
				forceNextKeyframe_ = false;
				consumedForcedKeyframe = true;
			}
		}

		NSDictionary* frameProps = nil;
		if ( requestKeyframe ) {
			frameProps = @{
				ORRA_PLAT_BRIDGE_ID( kVTEncodeFrameOptionKey_ForceKeyFrame ) : @YES,
			};
		}

		VTEncodeInfoFlags infoFlags = 0u;
		const OSStatus st = VTCompressionSessionEncodeFrame(
			encSession_, pixelBuffer, pts, dur,
			frameProps != nil ? ORRA_PLAT_BRIDGE_CFDICT( frameProps ) : nullptr, nullptr, &infoFlags );
		if ( st != noErr && consumedForcedKeyframe ) {
			std::lock_guard<std::mutex> lock( mutex_ );
			forceNextKeyframe_ = true;
		}
		return st;
	}

	[[nodiscard]] OSStatus flushEncoder() {
		if ( !globallyEnabled_ || !cfg_.enabled || encSession_ == nullptr ) {
			return noErr;
		}
		return VTCompressionSessionCompleteFrames( encSession_, kCMTimeInvalid );
	}

	[[nodiscard]] std::vector<VideoToolboxEncodedPacket> takeEncodedPackets() {
		std::lock_guard<std::mutex> lock( mutex_ );
		std::vector<VideoToolboxEncodedPacket> out;
		out.swap( encodedPackets_ );
		return out;
	}

	// Reconstructs a clean CMSampleBuffer strictly from compressed bitstream bytes + format description
	// and hardware-decodes via VTDecompressionSession.
	[[nodiscard]] OSStatus decodePacket( const VideoToolboxEncodedPacket& pkt ) {
		if ( !globallyEnabled_ || !cfg_.enabled ) {
			return noErr;
		}
		if ( pkt.data.avccBytes.empty() || pkt.formatDesc == nullptr ) {
			return kVTParameterErr;
		}

		const OSStatus decInit = ensureDecoderSession( pkt.formatDesc );
		if ( decInit != noErr ) {
			return decInit;
		}

		CMBlockBufferRef blockBuf = nullptr;
		const size_t byteCount = pkt.data.avccBytes.size();
		OSStatus st = CMBlockBufferCreateWithMemoryBlock(
			kCFAllocatorDefault, nullptr, byteCount, kCFAllocatorDefault, nullptr, 0u, byteCount,
			kCMBlockBufferAssureMemoryNowFlag, &blockBuf );
		if ( st != noErr || blockBuf == nullptr ) {
			return st != noErr ? st : kVTParameterErr;
		}

		st = CMBlockBufferReplaceDataBytes( pkt.data.avccBytes.data(), blockBuf, 0u, byteCount );
		if ( st != noErr ) {
			CFRelease( blockBuf );
			return st;
		}

		CMSampleTimingInfo timing{};
		timing.presentationTimeStamp = CMTimeMake( pkt.data.ptsValue, pkt.data.ptsTimescale );
		timing.duration = CMTimeMake( pkt.data.durationValue, pkt.data.durationTimescale );
		timing.decodeTimeStamp = kCMTimeInvalid;

		const size_t sampleSize = byteCount;
		CMSampleBufferRef sampleBuf = nullptr;
		st = CMSampleBufferCreateReady( kCFAllocatorDefault, blockBuf, pkt.formatDesc, 1, 1, &timing, 1,
										&sampleSize, &sampleBuf );
		CFRelease( blockBuf );
		if ( st != noErr || sampleBuf == nullptr ) {
			return st != noErr ? st : kVTParameterErr;
		}

		VTDecodeInfoFlags decodeInfo = 0u;
		st = VTDecompressionSessionDecodeFrame( decSession_, sampleBuf, 0u, nullptr, &decodeInfo );
		CFRelease( sampleBuf );
		return st;
	}

	[[nodiscard]] OSStatus flushDecoder() {
		if ( !globallyEnabled_ || !cfg_.enabled || decSession_ == nullptr ) {
			return noErr;
		}
		return VTDecompressionSessionWaitForAsynchronousFrames( decSession_ );
	}

	[[nodiscard]] std::vector<VideoToolboxDecodedFrame> takeDecodedFrames() {
		std::lock_guard<std::mutex> lock( mutex_ );
		std::vector<VideoToolboxDecodedFrame> out;
		out.swap( decodedFrames_ );
		return out;
	}

	void flushTextureCache() noexcept {
		if ( textureCache_ != nullptr ) {
			CVMetalTextureCacheFlush( textureCache_, 0u );
		}
	}

	[[nodiscard]] bool usingHardwareEncoder() const noexcept { return usingHwEncoder_; }
	[[nodiscard]] bool usingHardwareDecoder() const noexcept { return usingHwDecoder_; }
	[[nodiscard]] OSStatus lastCallbackStatus() const noexcept {
		std::lock_guard<std::mutex> lock( mutex_ );
		return lastCallbackStatus_;
	}
	[[nodiscard]] uint64_t droppedEncodedPackets() const noexcept {
		std::lock_guard<std::mutex> lock( mutex_ );
		return droppedEncodedPackets_;
	}
	[[nodiscard]] uint64_t droppedDecodedFrames() const noexcept {
		std::lock_guard<std::mutex> lock( mutex_ );
		return droppedDecodedFrames_;
	}
	[[nodiscard]] bool forceNextKeyframePending() const noexcept {
		std::lock_guard<std::mutex> lock( mutex_ );
		return forceNextKeyframe_;
	}
	[[nodiscard]] const VideoCodecConfig& config() const noexcept { return cfg_; }
};

#undef ORRA_PLAT_BRIDGE_ID
#undef ORRA_PLAT_BRIDGE_CFDICT

#endif // __OBJC__

} // namespace engine::platform
