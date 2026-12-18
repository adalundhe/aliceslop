// Comprehensive Independent-Oracle Verification Suite for Lane 26:
//   - OrraMetal/Engine/Core/Automation/UniversalAutomationDirector.h
//   - OrraMetal/Engine/Core/Automation/UniversalAutomationDirector.hpp
//   - OrraMetal/Engine/Config/Core/Automation/universal_automation_director_config.json

#import <Foundation/Foundation.h>

#include "Engine/Core/Automation/UniversalAutomationDirector.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <new>
#include <span>
#include <string>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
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
		gAllocCount.store( 0ull, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }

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

using namespace engine::core;
using namespace engine::core::automation;

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( !std::isfinite( _a ) || !std::isfinite( _b ) || std::fabs( _a - _b ) > _e ) {                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

void verifyAllParamsFinite( const UniversalAutomationDirector& dir ) {
	const auto& params = dir.resolvedParams();
	for ( size_t i = 0u; i < kAutomationParamCount; ++i ) {
		CHECK( std::isfinite( params[i] ) );
	}
}

// Independent analytical smoothstep oracle (never invokes production helpers).
double oracleSmoothstep( double t ) noexcept {
	const double c = ( t < 0.0 ) ? 0.0 : ( t > 1.0 ? 1.0 : t );
	return c * c * ( 3.0 - 2.0 * c );
}

// Suite 1: Mirrored JSON Config, Valid Override & 6+ Typed Negative Overrides
UniversalAutomationDirectorConfig testMirroredConfigAndNegativeOverrides() {
	ConfigRegistry reg{};
	const auto baseRes = UniversalAutomationDirectorConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( baseRes ) );
	if ( !baseRes ) {
		std::cerr << "Config load failed: " << baseRes.error().format() << "\n";
		return UniversalAutomationDirectorConfig{};
	}
	const UniversalAutomationDirectorConfig cfg = *baseRes.value();
	CHECK( cfg.schemaVersion == 1u );
	CHECK( cfg.enabled );
	CHECK( cfg.capacities.maxSpatialVolumes == 64u );
	CHECK( cfg.capacities.maxTakeFrames == 600u );
	CHECK_NEAR( cfg.temporal.defaultBpm, 120.0, 1e-6 );
	CHECK( cfg.temporal.defaultSampleRateHz == 48000u );
	CHECK_NEAR( cfg.safetyGovernor.maxFlashesPerSec, 3.0, 1e-6 );
	CHECK_NEAR( cfg.safetyGovernor.maxAudioPeakSplDb, 98.0, 1e-6 );
	CHECK( cfg.safetyGovernor.defaultCvdMode == CvdAccessibilityMode::None );

	// Positive partial override
	{
		ConfigRegistry ovReg{};
		ovReg.setEngineOverrideJson(
			"Core/Automation/UniversalAutomationDirector",
			R"({"capacities":{"max_spatial_volumes":128},"safety_governor":{"default_cvd_mode":"deuteranopia","default_cvd_strength_01":0.75}})" );
		const auto ovRes = UniversalAutomationDirectorConfig::loadDefaultConfig( ovReg );
		CHECK( static_cast<bool>( ovRes ) );
		if ( ovRes ) {
			CHECK( ovRes.value()->capacities.maxSpatialVolumes == 128u );
			CHECK( ovRes.value()->safetyGovernor.defaultCvdMode == CvdAccessibilityMode::Deuteranopia );
			CHECK_NEAR( ovRes.value()->safetyGovernor.defaultCvdStrength01, 0.75, 1e-5 );
		}
	}

	const std::string_view kKey = "Core/Automation/UniversalAutomationDirector";
	auto expectRejected = [&]( const std::string& patch, ConfigErrorCode expected ) {
		ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( kKey, patch );
		const auto r = UniversalAutomationDirectorConfig::loadDefaultConfig( badReg );
		CHECK( !r && r.error().code == expected );
	};

	// 6 distinct typed negative overrides + missing-required-key check
	expectRejected( R"({"schema_version": 99})", ConfigErrorCode::SchemaVersionMismatch );
	expectRejected( R"({"rogue_unknown_key": true})", ConfigErrorCode::UnknownKey );
	expectRejected( R"({"capacities": {"max_spatial_volumes": "not_an_int"}})", ConfigErrorCode::TypeMismatch );
	expectRejected( R"({"safety_governor": {"max_flashes_per_sec": 12.0}})", ConfigErrorCode::RangeViolation );
	expectRejected( R"({"safety_governor": {"default_cvd_mode": "ultraviolet"}})",
					ConfigErrorCode::RangeViolation );
	expectRejected( R"({"pupillary_reflex": {"min_diameter_mm": 5.5, "max_diameter_mm": 4.0}})",
					ConfigErrorCode::RangeViolation );

	{
		ConfigRegistry missingReg{};
		const auto r = missingReg.loadFromMemory<UniversalAutomationDirectorConfig>(
			"neg_missing", R"({"schema_version": 1})" );
		CHECK( !r && r.error().code == ConfigErrorCode::MissingRequiredKey );
	}

	std::cout << "[PASS] Suite 1: Mirrored JSON config + valid override + 6 typed negative overrides\n";
	return cfg;
}

// Suite 2: Opt-In Zero-Cost (0 B allocated & 0 allocs when disabled)
void testOptInZeroCostWhenDisabled( const UniversalAutomationDirectorConfig& baseCfg ) {
	UniversalAutomationDirectorConfig disabledCfg = baseCfg;
	disabledCfg.enabled = false;

	UniversalAutomationDirector dir{};
	CHECK( !dir.isEnabled() );
	CHECK( dir.allocatedBytes() == 0u );

	{
		ScopedZeroAllocProbe probe{};
		dir.initialize( disabledCfg );
		CHECK( !dir.isEnabled() );
		CHECK( dir.allocatedBytes() == 0u );
		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		in.effects.blastOverpressurePa = 12000.0f;
		const DirectorStepSummary sum = dir.step( in );
		CHECK( sum.enabled == 0u );
		CHECK( sum.domainsDispatchedCount == 0u );
		CHECK( probe.allocations() == 0ull );
	}

	std::cout << "[PASS] Suite 2: Opt-in zero-cost verified (0 B footprint, 0 heap allocs when disabled)\n";
}

// Suite 3: All 4 Pillars Standalone + Simultaneous 4-Pillar Composition
void testFourPillarsStandaloneAndComposed( const UniversalAutomationDirectorConfig& baseCfg ) {
	// 3A. Pillar 1 — Location (Sphere, Rotated OBB, Capsule, SplineCorridor, AltitudeBand)
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );

		// Sphere at (0,0,150), r=100, feather=100 -> probe at (150,0,150): sdf=50 -> w = 1 - smoothstep(0.5) =
		// 0.5
		SpatialVolumeDesc sphere{};
		sphere.volumeId = 10u;
		sphere.shape = SpatialVolumeShape::Sphere;
		sphere.centerCm = Vec3f{ 0.0f, 0.0f, 150.0f };
		sphere.radiusCm = 100.0f;
		sphere.featherMarginCm = 100.0f;
		sphere.priority = 10;
		CHECK( sphere.addTarget( AutomationParamId::FilterProMist01, 1.0f, BlendMode::Override ) );
		CHECK( dir.addSpatialVolume( sphere ) != kInvalidAutomationHandle );

		// Rotated 45 deg OBB around Z at (1000,0,150), halfExtents (100,50,100)
		SpatialVolumeDesc box{};
		box.volumeId = 11u;
		box.shape = SpatialVolumeShape::Box;
		box.centerCm = Vec3f{ 1000.0f, 0.0f, 150.0f };
		box.halfExtentsOrEndCm = Vec3f{ 100.0f, 50.0f, 100.0f };
		box.rotation = quatFromAxisAngle( Vec3f{ 0.0f, 0.0f, 1.0f }, 45.0f * kAutomationDegToRad );
		box.featherMarginCm = 50.0f;
		CHECK( box.addTarget( AutomationParamId::CinemaHalation01, 1.2f, BlendMode::Override ) );
		CHECK( dir.addSpatialVolume( box ) != kInvalidAutomationHandle );

		// Capsule segment (2000,0,150) -> (2000,400,150), r=50, feather=50
		SpatialVolumeDesc cap{};
		cap.volumeId = 12u;
		cap.shape = SpatialVolumeShape::Capsule;
		cap.centerCm = Vec3f{ 2000.0f, 0.0f, 150.0f };
		cap.halfExtentsOrEndCm = Vec3f{ 2000.0f, 400.0f, 150.0f };
		cap.radiusCm = 50.0f;
		cap.featherMarginCm = 50.0f;
		CHECK( cap.addTarget( AutomationParamId::NubisCloudCoverage01, 0.9f, BlendMode::Override ) );
		CHECK( dir.addSpatialVolume( cap ) != kInvalidAutomationHandle );

		// SplineCorridor polyline
		SpatialVolumeDesc corr{};
		corr.volumeId = 13u;
		corr.shape = SpatialVolumeShape::SplineCorridor;
		corr.corridorPointsCm[0] = Vec3f{ 3000.0f, 0.0f, 150.0f };
		corr.corridorPointsCm[1] = Vec3f{ 3200.0f, 0.0f, 150.0f };
		corr.corridorPointsCm[2] = Vec3f{ 3200.0f, 200.0f, 150.0f };
		corr.corridorPointCount = 3u;
		corr.radiusCm = 40.0f;
		corr.featherMarginCm = 40.0f;
		CHECK( corr.addTarget( AutomationParamId::SkyAuroraIntensity01, 1.4f, BlendMode::Override ) );
		CHECK( dir.addSpatialVolume( corr ) != kInvalidAutomationHandle );

		// AltitudeBand Z in [500, 700], feather=100
		SpatialVolumeDesc alt{};
		alt.volumeId = 14u;
		alt.shape = SpatialVolumeShape::AltitudeBand;
		alt.minAltitudeCm = 500.0f;
		alt.maxAltitudeCm = 700.0f;
		alt.featherMarginCm = 100.0f;
		CHECK( alt.addTarget( AutomationParamId::SkyTurbidity, 10.0f, BlendMode::Override ) );
		CHECK( dir.addSpatialVolume( alt ) != kInvalidAutomationHandle );

		DirectorFrameInput in{};
		in.cameraPosCm = Vec3f{ 150.0f, 0.0f, 150.0f };
		(void)dir.step( in );
		// Independent oracle: sphere sdf = 150 - 100 = 50, feather = 100 -> w = 1 - smoothstep(0.5) = 0.5
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::FilterProMist01 ), 1.0 - oracleSmoothstep( 0.5 ),
					1e-4 );

		// Inside rotated OBB along rotated local +X (60*cos45, 60*sin45)
		in.frameIndex = 1u;
		in.cameraPosCm = Vec3f{ 1000.0f + 42.4264f, 42.4264f, 150.0f };
		(void)dir.step( in );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::CinemaHalation01 ), 1.2, 1e-4 );

		// Capsule midpoint distance 75 cm (sdf = 25, feather = 50 -> w = 0.5; default cloud = 0.4 ->
		// lerp(0.4,0.9,0.5) = 0.65)
		in.frameIndex = 2u;
		in.cameraPosCm = Vec3f{ 2075.0f, 200.0f, 150.0f };
		(void)dir.step( in );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::NubisCloudCoverage01 ), 0.65, 1e-4 );

		// SplineCorridor inside corner segment
		in.frameIndex = 3u;
		in.cameraPosCm = Vec3f{ 3200.0f, 100.0f, 150.0f };
		(void)dir.step( in );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::SkyAuroraIntensity01 ), 1.4, 1e-4 );

		// AltitudeBand at Z = 475 cm (sdf = 25, feather = 100 -> w = 1 - smoothstep(0.25) = 0.84375)
		in.frameIndex = 4u;
		in.cameraPosCm = Vec3f{ 0.0f, 0.0f, 475.0f };
		(void)dir.step( in );
		const double altW = 1.0 - oracleSmoothstep( 0.25 );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::SkyTurbidity ), 2.5 + ( 10.0 - 2.5 ) * altW, 1e-3 );
	}

	// 3B. Pillar 2 — Event/Trigger (Enter/Exit, TrackMarker, Schmitt Threshold, OneShot/Rearm, Conflict
	// Policies)
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );

		SpatialVolumeDesc v{};
		v.volumeId = 50u;
		v.shape = SpatialVolumeShape::Sphere;
		v.centerCm = Vec3f{ 0.0f, 0.0f, 150.0f };
		v.radiusCm = 100.0f;
		v.featherMarginCm = 20.0f;
		CHECK( dir.addSpatialVolume( v ) != kInvalidAutomationHandle );

		TrackMarkerDesc mk{};
		mk.markerId = 60u;
		mk.domain = TrackMarkerDomain::ArcLengthCm;
		mk.triggerValue = 500.0;
		mk.hysteresis = 20.0;
		CHECK( dir.addTrackMarker( mk ) != kInvalidAutomationHandle );

		TriggerRuleDesc enterRule{};
		enterRule.ruleId = 101u;
		enterRule.eventKind = TriggerEventKind::OnEnterVolume;
		enterRule.sourceId = 50u;
		enterRule.oneShot = 1u;
		enterRule.actionType = TriggerActionType::ParamEnvelope;
		enterRule.targetParam = AutomationParamId::LensGlareIntensity01;
		enterRule.actionBlendMode = BlendMode::Override;
		enterRule.targetValue = 1.5f;
		enterRule.attackSec = 0.0f;
		enterRule.holdSec = 0.20f;
		enterRule.releaseSec = 0.0f;
		CHECK( dir.addTriggerRule( enterRule ) != kInvalidAutomationHandle );

		TriggerRuleDesc markerRule{};
		markerRule.ruleId = 102u;
		markerRule.eventKind = TriggerEventKind::OnTrackMarker;
		markerRule.sourceId = 60u;
		markerRule.conflictPolicy = TriggerConflictPolicy::BlendAdditive;
		markerRule.actionType = TriggerActionType::ParamEnvelope;
		markerRule.targetParam = AutomationParamId::VolumetricBeamIntensity01;
		markerRule.actionBlendMode = BlendMode::Additive;
		markerRule.targetValue = 0.6f;
		markerRule.attackSec = 0.0f;
		markerRule.holdSec = 0.20f;
		markerRule.releaseSec = 0.0f;
		CHECK( dir.addTriggerRule( markerRule ) != kInvalidAutomationHandle );

		TriggerRuleDesc threshRule{};
		threshRule.ruleId = 103u;
		threshRule.eventKind = TriggerEventKind::OnThresholdCross;
		threshRule.thresholdChannel = EffectChannelId::CustomSlot;
		threshRule.customSlot = 2u;
		threshRule.riseThreshold = 0.7f;
		threshRule.fallThreshold = 0.3f;
		threshRule.actionType = TriggerActionType::ParamEnvelope;
		threshRule.targetParam = AutomationParamId::EnergyShieldRipple01;
		threshRule.actionBlendMode = BlendMode::Override;
		threshRule.targetValue = 0.9f;
		threshRule.attackSec = 0.0f;
		threshRule.holdSec = 0.05f;
		threshRule.releaseSec = 0.0f;
		CHECK( dir.addTriggerRule( threshRule ) != kInvalidAutomationHandle );

		DirectorFrameInput in{};
		in.dtSec = 0.05f;
		in.cameraPosCm = Vec3f{ 500.0f, 0.0f, 150.0f };
		in.trackArcLengthCm = 400.0;
		(void)dir.step( in );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::LensGlareIntensity01 ), 0.15, 1e-4 );

		// Enter volume + cross marker + rise above Schmitt threshold
		in.frameIndex = 1u;
		in.cameraPosCm = Vec3f{ 0.0f, 0.0f, 150.0f };
		in.trackArcLengthCm = 550.0;
		in.effects.customChannels[2] = 0.8f;
		(void)dir.step( in );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::LensGlareIntensity01 ), 1.5, 1e-4 );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::VolumetricBeamIntensity01 ), 0.6, 1e-4 );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::EnergyShieldRipple01 ), 0.9, 1e-4 );

		// Schmitt latch stays latched at 0.5 (between fall=0.3 and rise=0.7) -> does NOT re-fire after hold
		// expires
		in.frameIndex = 2u;
		in.effects.customChannels[2] = 0.5f;
		(void)dir.step( in );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::EnergyShieldRipple01 ), 0.0, 1e-4 );

		// Exit and re-enter volume -> one-shot rule must NOT re-fire until rearmTrigger()
		for ( uint32_t k = 0u; k < 6u; ++k ) {
			in.frameIndex = 3u + k;
			in.cameraPosCm = Vec3f{ 500.0f, 0.0f, 150.0f };
			(void)dir.step( in );
		}
		in.frameIndex = 10u;
		in.cameraPosCm = Vec3f{ 0.0f, 0.0f, 150.0f };
		(void)dir.step( in );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::LensGlareIntensity01 ), 0.15, 1e-4 );

		// Rearm -> exit -> re-enter fires again!
		CHECK( dir.rearmTrigger( 101u ) );
		in.frameIndex = 11u;
		in.cameraPosCm = Vec3f{ 500.0f, 0.0f, 150.0f };
		(void)dir.step( in );
		in.frameIndex = 12u;
		in.cameraPosCm = Vec3f{ 0.0f, 0.0f, 150.0f };
		(void)dir.step( in );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::LensGlareIntensity01 ), 1.5, 1e-4 );

		// Conflict policies: Queue replays once active envelope ends; IgnoreIfActive skips overlapping
		// re-trigger.
		TriggerRuleDesc queueRule{};
		queueRule.ruleId = 104u;
		queueRule.eventKind = TriggerEventKind::OnNamedEvent;
		queueRule.sourceId = 404u;
		queueRule.conflictPolicy = TriggerConflictPolicy::Queue;
		queueRule.actionType = TriggerActionType::ParamEnvelope;
		queueRule.targetParam = AutomationParamId::FilterAnamorphicStreak01;
		queueRule.actionBlendMode = BlendMode::Override;
		queueRule.targetValue = 0.8f;
		queueRule.attackSec = 0.0f;
		queueRule.holdSec = 0.10f;
		queueRule.releaseSec = 0.0f;
		CHECK( dir.addTriggerRule( queueRule ) != kInvalidAutomationHandle );

		TriggerRuleDesc ignoreRule = queueRule;
		ignoreRule.ruleId = 105u;
		ignoreRule.sourceId = 405u;
		ignoreRule.conflictPolicy = TriggerConflictPolicy::IgnoreIfActive;
		ignoreRule.targetParam = AutomationParamId::GasStatusIntensity01;
		CHECK( dir.addTriggerRule( ignoreRule ) != kInvalidAutomationHandle );

		dir.pushNamedEvent( 404u );
		dir.pushNamedEvent( 405u );
		in.frameIndex = 13u;
		(void)dir.step( in );		// Both start (elapsed becomes 0.05 < 0.10 -> still active!)
		dir.pushNamedEvent( 404u ); // Queued behind active envelope
		dir.pushNamedEvent( 405u ); // Ignored while active
		in.frameIndex = 14u;
		(void)dir.step( in ); // First 0.10s cycle finishes; Queue resets elapsed to 0, Ignore becomes inactive
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::FilterAnamorphicStreak01 ), 0.8, 1e-4 );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::GasStatusIntensity01 ), 0.8, 1e-4 );
		in.frameIndex = 15u;
		(void)dir.step( in ); // Queue replays second cycle (0.8), IgnoreIfActive stays off (0.0)
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::FilterAnamorphicStreak01 ), 0.8, 1e-4 );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::GasStatusIntensity01 ), 0.0, 1e-4 );
	}

	// 3C. Pillar 3 — Temporal (DiopterLinear, LogStops, 24h Diurnal Wrap, Sample-Accurate 0-Drift Clock)
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		dir.configureMusicalClock( 120.0f, 48000u, 4u, 4u );
		dir.setWorldTimeOfDayHours( 23.5, 1.0f );

		TimelineLaneDesc diopterLane{};
		diopterLane.laneId = 1u;
		diopterLane.targetParam = AutomationParamId::CameraFocusDistanceM;
		diopterLane.driver = TemporalDriverDomain::ShotTimelineSec;
		const uint32_t dIdx = dir.addTimelineLane( diopterLane );
		CHECK( dIdx != kInvalidAutomationHandle );
		CHECK( dir.addLaneKeyframe(
			dIdx, AutomationKeyframe{ 0.0, 1.0f, 0.0f, 0.0f, CurveInterpMode::DiopterLinear } ) );
		CHECK( dir.addLaneKeyframe(
			dIdx, AutomationKeyframe{ 1.0, 10.0f, 0.0f, 0.0f, CurveInterpMode::DiopterLinear } ) );

		TimelineLaneDesc logLane{};
		logLane.laneId = 2u;
		logLane.targetParam = AutomationParamId::CameraFocalLengthMm;
		logLane.driver = TemporalDriverDomain::ShotTimelineSec;
		const uint32_t lIdx = dir.addTimelineLane( logLane );
		CHECK( lIdx != kInvalidAutomationHandle );
		CHECK( dir.addLaneKeyframe( lIdx,
									AutomationKeyframe{ 0.0, 24.0f, 0.0f, 0.0f, CurveInterpMode::LogStops } ) );
		CHECK( dir.addLaneKeyframe( lIdx,
									AutomationKeyframe{ 1.0, 96.0f, 0.0f, 0.0f, CurveInterpMode::LogStops } ) );

		dir.setShotTimeSec( 0.5 );
		dir.setPlaybackMode( TimelinePlaybackMode::Paused );
		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		in.explicitAudioSampleDelta = 800ull;
		(void)dir.step( in );
		// Independent analytical oracles:
		// Diopter midpoint of 1.0 m (1.0 D) and 10.0 m (0.1 D) = 0.55 D -> 1 / 0.55 = 1.8181818 m
		// LogStops midpoint of 24 mm and 96 mm = sqrt(24 * 96) = 48.0 mm
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::CameraFocusDistanceM ), 1.0 / 0.55, 1e-4 );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::CameraFocalLengthMm ), 48.0, 1e-4 );

		// Advance 10 full bars at 120 BPM @ 48000 Hz = 960,000 samples via 1200 frames of 800 samples each.
		dir.setPlaybackMode( TimelinePlaybackMode::Playing );
		dir.setWorldTimeOfDayHours( 23.5, 1.0f );
		for ( uint32_t f = 1u; f < 1200u; ++f ) {
			in.frameIndex = f;
			in.dtSec = 1.0f / 60.0f;
			in.explicitAudioSampleDelta = 800ull;
			(void)dir.step( in );
		}
		// 1 frame at start (800 samples) + 1199 frames * 800 = 960,000 samples == exact bar 10, beat 0!
		CHECK( dir.clocks().musical.samplePosition == 960000ull );
		CHECK( dir.clocks().musical.barIndex == 10ull );
		CHECK( dir.clocks().musical.beatInBar == 0u );
		// Diurnal TOD wrapped smoothly past 24h: 23.5 + 1199/60 = 43.4833 -> mod 24 = 19.4833
		CHECK( dir.clocks().worldTimeOfDayHours >= 0.0 && dir.clocks().worldTimeOfDayHours < 24.0 );
	}

	// 3D. Pillar 4 — Signal Conditioners (Zero-Overshoot Spring + Kalman Noise Filter)
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );

		EffectRouteDesc springRoute{};
		springRoute.routeId = 1u;
		springRoute.sourceChannel = EffectChannelId::CustomSlot;
		springRoute.customSlot = 0u;
		springRoute.targetParam = AutomationParamId::LensPetzvalSwirl01;
		springRoute.blendMode = BlendMode::Override;
		springRoute.conditioner.enableEnvelope = 0u;
		springRoute.conditioner.enableSpring = 1u;
		springRoute.conditioner.springOmegaRadPerSec = 12.0f;
		CHECK( dir.addEffectRoute( springRoute ) != kInvalidAutomationHandle );

		EffectRouteDesc kalmanRoute{};
		kalmanRoute.routeId = 2u;
		kalmanRoute.sourceChannel = EffectChannelId::CustomSlot;
		kalmanRoute.customSlot = 1u;
		kalmanRoute.targetParam = AutomationParamId::CinemaFilmGrain01;
		kalmanRoute.blendMode = BlendMode::Override;
		kalmanRoute.conditioner.enableEnvelope = 0u;
		kalmanRoute.conditioner.enableKalman = 1u;
		kalmanRoute.conditioner.kalmanProcessNoiseQ = 0.005f;
		kalmanRoute.conditioner.kalmanMeasureNoiseR = 0.25f;
		CHECK( dir.addEffectRoute( kalmanRoute ) != kInvalidAutomationHandle );

		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		in.effects.customChannels[0] = 0.0f;
		in.effects.customChannels[1] = 0.5f;
		(void)dir.step( in );

		// Step input 0 -> 1 on critically-damped spring: must NEVER overshoot 1.0 and must converge > 0.99!
		float maxSpring = 0.0f;
		double rawSqErr = 0.0;
		double filtSqErr = 0.0;
		for ( uint32_t f = 1u; f <= 90u; ++f ) {
			in.frameIndex = f;
			in.effects.customChannels[0] = 1.0f;
			const float noise = ( ( f % 2u ) == 0u ) ? 0.20f : -0.20f;
			in.effects.customChannels[1] = 0.5f + noise;
			(void)dir.step( in );
			const float sp = dir.resolvedParam( AutomationParamId::LensPetzvalSwirl01 );
			maxSpring = std::max( maxSpring, sp );
			const float kf = dir.resolvedParam( AutomationParamId::CinemaFilmGrain01 );
			rawSqErr += static_cast<double>( noise * noise );
			filtSqErr += static_cast<double>( ( kf - 0.5f ) * ( kf - 0.5f ) );
		}
		CHECK( maxSpring <= 1.0001f );
		CHECK( dir.resolvedParam( AutomationParamId::LensPetzvalSwirl01 ) > 0.99f );
		CHECK( filtSqErr < rawSqErr * 0.25 );
	}

	// 3E. Simultaneous 4-Pillar Composition through Unified Blend Stack
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );

		// Pillar 1 (priority 10, Override): sets ExposureBiasEv = +2.0 (w=1.0)
		SpatialVolumeDesc vol{};
		vol.volumeId = 1u;
		vol.priority = 10;
		vol.centerCm = Vec3f{ 0.0f, 0.0f, 150.0f };
		vol.radiusCm = 500.0f;
		CHECK( vol.addTarget( AutomationParamId::CameraExposureBiasEv, 2.0f, BlendMode::Override ) );
		CHECK( dir.addSpatialVolume( vol ) != kInvalidAutomationHandle );

		// Pillar 3 (priority 20, Additive): adds +1.0 -> 3.0
		TimelineLaneDesc lane{};
		lane.laneId = 1u;
		lane.targetParam = AutomationParamId::CameraExposureBiasEv;
		lane.blendMode = BlendMode::Additive;
		lane.priority = 20;
		const uint32_t lIdx = dir.addTimelineLane( lane );
		CHECK(
			dir.addLaneKeyframe( lIdx, AutomationKeyframe{ 0.0, 1.0f, 0.0f, 0.0f, CurveInterpMode::Linear } ) );

		// Pillar 4 (priority 30, Multiply): multiplies by 2.0 -> 6.0
		EffectRouteDesc er{};
		er.routeId = 1u;
		er.sourceChannel = EffectChannelId::CustomSlot;
		er.customSlot = 0u;
		er.targetParam = AutomationParamId::CameraExposureBiasEv;
		er.blendMode = BlendMode::Multiply;
		er.priority = 30;
		er.conditioner.enableEnvelope = 0u;
		er.conditioner.outputMin = 1.0f;
		er.conditioner.outputMax = 2.0f;
		CHECK( dir.addEffectRoute( er ) != kInvalidAutomationHandle );

		// Pillar 2 (priority 40, Min): clamps down to 4.5 -> expected exact result = 4.5!
		TriggerRuleDesc tr{};
		tr.ruleId = 1u;
		tr.eventKind = TriggerEventKind::OnNamedEvent;
		tr.sourceId = 777u;
		tr.actionType = TriggerActionType::ParamEnvelope;
		tr.targetParam = AutomationParamId::CameraExposureBiasEv;
		tr.actionBlendMode = BlendMode::Min;
		tr.actionPriority = 40;
		tr.targetValue = 4.5f;
		tr.attackSec = 0.0f;
		tr.holdSec = 0.5f;
		tr.releaseSec = 0.0f;
		CHECK( dir.addTriggerRule( tr ) != kInvalidAutomationHandle );

		dir.pushNamedEvent( 777u );
		DirectorFrameInput in{};
		in.cameraPosCm = Vec3f{ 0.0f, 0.0f, 150.0f };
		in.effects.customChannels[0] = 1.0f;
		(void)dir.step( in );
		// Independent hand-worked stack: Override(2.0) -> Add(+1.0)=3.0 -> Mul(*2.0)=6.0 -> Min(4.5)=4.5
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::CameraExposureBiasEv ), 4.5, 1e-4 );
	}

	std::cout
		<< "[PASS] Suite 3: All 4 pillars standalone + simultaneous 4-pillar blend composition verified\n";
}

// Suite 4: Musical Bar-Quantized MasterCue (0-Sample Drift) & Auto-Follow Chain
void testBarQuantizedMasterCueAndAutoFollow( const UniversalAutomationDirectorConfig& baseCfg ) {
	UniversalAutomationDirector dir{};
	dir.initialize( baseCfg );
	dir.configureMusicalClock( 120.0f, 48000u, 4u,
							   4u ); // 96,000 samples/bar = exact 120 frames at 800 samples/frame

	// Cue 1: Bar-quantized with negative lead (-0.25s on LightingCctKelvin) + positive delay (+0.25s on
	// MusicIntensity01) + auto-follow to Cue 2
	const std::array<MasterCueChannelTarget, 2> cue1Targets = {
		MasterCueChannelTarget{ AutomationParamId::LightingCctKelvin, BlendMode::Override, CueEaseCurve::Linear,
								110, -0.25f, 0.25f, 3200.0f },
		MasterCueChannelTarget{ AutomationParamId::MusicIntensity01, BlendMode::Override, CueEaseCurve::Linear,
								110, +0.25f, 0.25f, 0.90f },
	};
	MasterCueDesc cue1{};
	cue1.cueId = 1001u;
	cue1.quantizeGrid = QuantizeGrid::NextBar;
	cue1.autoFollowDelaySec = 0.50f;
	cue1.autoFollowNextCueId = 1002u;
	CHECK( dir.addMasterCue( cue1, cue1Targets ) != kInvalidAutomationHandle );

	const std::array<MasterCueChannelTarget, 1> cue2Targets = {
		MasterCueChannelTarget{ AutomationParamId::ExoticEmulsionBlend01, BlendMode::Override,
								CueEaseCurve::Step, 120, 0.0f, 0.0f, 1.0f },
	};
	MasterCueDesc cue2{};
	cue2.cueId = 1002u;
	cue2.quantizeGrid = QuantizeGrid::Immediate;
	CHECK( dir.addMasterCue( cue2, cue2Targets ) != kInvalidAutomationHandle );

	// Step 10 frames (8000 samples into bar 0), then trigger Cue 1 -> scheduled for exact bar 1 boundary =
	// 96,000 samples!
	DirectorFrameInput in{};
	in.dtSec = 1.0f / 60.0f;
	in.explicitAudioSampleDelta = 800ull;
	for ( uint32_t f = 0u; f < 10u; ++f ) {
		in.frameIndex = f;
		(void)dir.step( in );
	}
	CHECK( dir.triggerMasterCue( 1001u ) );

	bool leadStartedBeforeBar = false;
	bool firedOnExactBar = false;
	int64_t recordedDrift = -999;
	bool autoFollowFired = false;

	for ( uint32_t f = 10u; f < 170u; ++f ) {
		in.frameIndex = f;
		const DirectorStepSummary sum = dir.step( in );
		const uint64_t sp = dir.clocks().musical.samplePosition;
		if ( sp < 96000ull && dir.resolvedParam( AutomationParamId::LightingCctKelvin ) < 5500.0f ) {
			leadStartedBeforeBar = true;
		}
		if ( sp < 96000ull ) {
			CHECK( sum.lastFiredCueId != 1001u );
			CHECK_NEAR( dir.resolvedParam( AutomationParamId::MusicIntensity01 ), 0.0, 1e-5 );
		}
		if ( sp == 96000ull ) {
			firedOnExactBar = ( sum.lastFiredCueId == 1001u );
			recordedDrift = sum.lastFiredCueSampleDrift;
		}
		if ( dir.resolvedParam( AutomationParamId::ExoticEmulsionBlend01 ) > 0.99f ) {
			autoFollowFired = true;
		}
	}

	CHECK( leadStartedBeforeBar );
	CHECK( firedOnExactBar );
	CHECK( recordedDrift == 0 );
	CHECK( dir.resolvedParam( AutomationParamId::MusicIntensity01 ) > 0.85f );
	CHECK( autoFollowFired );

	std::cout << "[PASS] Suite 4: Bar-quantized MasterCue fired on exact sample 96000 (0-sample drift) + "
				 "lead/delay + auto-follow\n";
}

// Suite 5: Predictive Look-Ahead Horizon (2.0s Prefetch + Exact Cut-Frame Flush)
void testPredictiveLookAheadHorizonAndCutFlush( const UniversalAutomationDirectorConfig& baseCfg ) {
	UniversalAutomationDirector dir{};
	dir.initialize( baseCfg );
	dir.setBoundDomainMask( domainBit( AutomationDomain::WaveOpticsGiSkyClouds ) |
							domainBit( AutomationDomain::StreamingLodAndPacer ) );

	const std::array<MasterCueChannelTarget, 1> cutTargets = {
		MasterCueChannelTarget{ AutomationParamId::MultiSensorModeId, BlendMode::Override, CueEaseCurve::Step,
								120, 0.0f, 0.0f, 1.0f },
	};
	MasterCueDesc cutCue{};
	cutCue.cueId = 2001u;
	cutCue.quantizeGrid = QuantizeGrid::Immediate;
	cutCue.isHardCut = 1u;
	cutCue.scheduledShotTimeSec = 3.0;
	cutCue.destinationChunkId = 0xCAFEBABE1234ull;
	cutCue.destinationPosCm = Vec3f{ 4200.0f, -800.0f, 165.0f };
	cutCue.requiredPsoMask = 0x0015u;
	cutCue.targetFramePacerFps = 24.0f;
	CHECK( dir.addMasterCue( cutCue, cutTargets ) != kInvalidAutomationHandle );

	DirectorFrameInput in{};
	in.dtSec = 1.0f / 60.0f;

	// At t = 0.5 s (2.5 s before cut > 2.0 s look-ahead): NO prefetch yet
	dir.setShotTimeSec( 0.5 );
	dir.setPlaybackMode( TimelinePlaybackMode::Paused );
	(void)dir.step( in );
	CHECK( dir.lastFrameHorizonDirectives().empty() );
	CHECK( dir.domain3Output().taaHistoryReset == 0u );

	// At t = 1.0 s (EXACTLY 2.0 s before cut): Prefetch chunk + PSO warm emitted, NO TAA flush yet!
	dir.setShotTimeSec( 1.0 );
	in.frameIndex = 1u;
	(void)dir.step( in );
	bool sawChunkPrefetch = false;
	bool sawPsoWarm = false;
	bool sawPacerPlan = false;
	for ( const auto& d : dir.lastFrameHorizonDirectives() ) {
		if ( d.kind == PrefetchDirectiveKind::PrefetchWorldChunkAndMips &&
			 d.destinationChunkId == 0xCAFEBABE1234ull && d.executeThisFrame == 0u ) {
			sawChunkPrefetch = true;
		}
		if ( d.kind == PrefetchDirectiveKind::PrewarmShaderPso && d.psoMask == 0x0015u ) {
			sawPsoWarm = true;
		}
		if ( d.kind == PrefetchDirectiveKind::TransitionFramePacer &&
			 std::fabs( d.targetFramePacerFps - 24.0f ) < 1e-3f ) {
			sawPacerPlan = true;
		}
	}
	CHECK( sawChunkPrefetch );
	CHECK( sawPsoWarm );
	CHECK( sawPacerPlan );
	CHECK( dir.domain4Output().nextPrefetchChunkId == 0xCAFEBABE1234ull );
	CHECK( ( dir.domain4Output().psoWarmPriorityMask & 0x0015u ) == 0x0015u );
	CHECK( dir.domain3Output().taaHistoryReset == 0u );
	CHECK( dir.domain3Output().restirHistoryFlush == 0u );

	// Step through cut at t = 3.0 s -> flush MUST trigger on EXACTLY ONE cut frame (not before, not after!)
	dir.setShotTimeSec( 2.95 );
	dir.setPlaybackMode( TimelinePlaybackMode::Playing );
	uint32_t flushFrameCount = 0u;
	for ( uint32_t f = 2u; f < 12u; ++f ) {
		in.frameIndex = f;
		const DirectorStepSummary sum = dir.step( in );
		if ( sum.cutFlushFrame != 0u ) {
			++flushFrameCount;
			CHECK( dir.domain3Output().taaHistoryReset == 1u );
			CHECK( dir.domain3Output().restirHistoryFlush == 1u );
			CHECK( dir.domain3Output().nrcFastAdaptationFlush == 1u );
			CHECK_NEAR( dir.domain4Output().framePacerTargetFps, 24.0, 1e-3 );
		} else {
			CHECK( dir.domain3Output().taaHistoryReset == 0u );
		}
	}
	CHECK( flushFrameCount == 1u );

	std::cout << "[PASS] Suite 5: Predictive Look-Ahead Horizon (2.0s prefetch/PSO warm + single exact "
				 "cut-frame TAA/ReSTIR/NRC flush)\n";
}

// Suite 6: Sidechain Ducking (Speech RMS ducks music, boosts catchlight, calms sway)
void testSidechainDucking( const UniversalAutomationDirectorConfig& baseCfg ) {
	UniversalAutomationDirector dir{};
	dir.initialize( baseCfg );

	// Baseline trauma of 0.8 so we can observe speech calming handheld sway
	EffectRouteDesc baseTrauma{};
	baseTrauma.routeId = 1u;
	baseTrauma.sourceChannel = EffectChannelId::CustomSlot;
	baseTrauma.customSlot = 0u;
	baseTrauma.targetParam = AutomationParamId::CameraHandheldTrauma01;
	baseTrauma.blendMode = BlendMode::Override;
	baseTrauma.priority = 10;
	baseTrauma.conditioner.enableEnvelope = 0u;
	baseTrauma.conditioner.outputMax = 1.0f;
	CHECK( dir.addEffectRoute( baseTrauma ) != kInvalidAutomationHandle );

	SidechainDuckerDesc duckMusic{};
	duckMusic.duckerId = 1u;
	duckMusic.sidechainChannel = EffectChannelId::SpeechRms01;
	duckMusic.targetParam = AutomationParamId::MusicStemMasterGain01;
	duckMusic.blendMode = BlendMode::Multiply;
	duckMusic.invertToBoost = 0u;
	duckMusic.threshold = 0.10f;
	duckMusic.ratio = 4.0f;
	duckMusic.maxDuckOrBoostAmount = 0.65f;
	duckMusic.attackTimeSec = 0.02f;
	duckMusic.releaseTimeSec = 0.15f;
	CHECK( dir.addSidechainDucker( duckMusic ) != kInvalidAutomationHandle );

	SidechainDuckerDesc boostEye = duckMusic;
	boostEye.duckerId = 2u;
	boostEye.targetParam = AutomationParamId::HeroEyeCatchlightBoost;
	boostEye.invertToBoost = 1u;
	boostEye.maxDuckOrBoostAmount = 0.80f;
	CHECK( dir.addSidechainDucker( boostEye ) != kInvalidAutomationHandle );

	SidechainDuckerDesc calmSway = duckMusic;
	calmSway.duckerId = 3u;
	calmSway.targetParam = AutomationParamId::CameraHandheldTrauma01;
	calmSway.invertToBoost = 0u;
	calmSway.maxDuckOrBoostAmount = 0.70f;
	CHECK( dir.addSidechainDucker( calmSway ) != kInvalidAutomationHandle );

	DirectorFrameInput in{};
	in.dtSec = 1.0f / 60.0f;
	in.effects.customChannels[0] = 0.8f;
	in.effects.speechRms01 = 0.0f;
	(void)dir.step( in );
	CHECK_NEAR( dir.resolvedParam( AutomationParamId::MusicStemMasterGain01 ), 1.0, 1e-4 );
	CHECK_NEAR( dir.resolvedParam( AutomationParamId::HeroEyeCatchlightBoost ), 1.0, 1e-4 );
	CHECK_NEAR( dir.resolvedParam( AutomationParamId::CameraHandheldTrauma01 ), 0.8, 1e-4 );

	// Engage live speech RMS = 0.65 for 15 frames (0.25 s)
	in.effects.speechRms01 = 0.65f;
	for ( uint32_t f = 1u; f <= 15u; ++f ) {
		in.frameIndex = f;
		(void)dir.step( in );
	}
	CHECK( dir.resolvedParam( AutomationParamId::MusicStemMasterGain01 ) < 0.45f );
	CHECK( dir.resolvedParam( AutomationParamId::HeroEyeCatchlightBoost ) > 1.65f );
	CHECK( dir.resolvedParam( AutomationParamId::CameraHandheldTrauma01 ) < 0.30f );

	// Silence -> release back toward neutral
	in.effects.speechRms01 = 0.0f;
	for ( uint32_t f = 16u; f <= 90u; ++f ) {
		in.frameIndex = f;
		(void)dir.step( in );
	}
	CHECK( dir.resolvedParam( AutomationParamId::MusicStemMasterGain01 ) > 0.95f );
	CHECK( dir.resolvedParam( AutomationParamId::HeroEyeCatchlightBoost ) < 1.05f );

	std::cout << "[PASS] Suite 6: Sidechain ducking (speech ducks music, boosts eye catchlight, calms handheld "
				 "sway)\n";
}

// Suite 7: Closed-Loop Goal Seekers (Middle-Gray PID, Silhouette Contrast,
//          Attention AF/Auto-Key, Frame-Budget LOD/VRS Governor)
void testClosedLoopGoalSeekers( const UniversalAutomationDirectorConfig& baseCfg ) {
	// 7A. Middle-Gray Exposure PID (18% +/- 0.5% on both bright and dim scenes)
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		GoalSeekerDesc mg{};
		mg.seekerId = 1u;
		mg.kind = GoalSeekerKind::MiddleGrayExposurePid;
		mg.targetMiddleGrayReflectance = 0.18f;
		mg.referenceWhiteNits = 100.0f;
		CHECK( dir.addGoalSeeker( mg ) != kInvalidAutomationHandle );

		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		in.effects.subjectLuminanceNits = 72.0f; // 2 stops too bright
		for ( uint32_t f = 0u; f < 150u; ++f ) {
			in.frameIndex = f;
			(void)dir.step( in );
		}
		const float evBright = dir.resolvedParam( AutomationParamId::CameraExposureBiasEv );
		const float effBrightReflectance = ( 72.0f * std::exp2( evBright ) ) / 100.0f;
		CHECK_NEAR( effBrightReflectance, 0.18, 0.005 );

		// Switch abruptly to dim scene (4.5 nits, 2 stops dark)
		in.effects.subjectLuminanceNits = 4.5f;
		for ( uint32_t f = 150u; f < 330u; ++f ) {
			in.frameIndex = f;
			(void)dir.step( in );
		}
		const float evDim = dir.resolvedParam( AutomationParamId::CameraExposureBiasEv );
		const float effDimReflectance = ( 4.5f * std::exp2( evDim ) ) / 100.0f;
		CHECK_NEAR( effDimReflectance, 0.18, 0.005 );
	}

	// 7B. Silhouette Contrast Seeker (>= 3.5:1)
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		GoalSeekerDesc sc{};
		sc.seekerId = 2u;
		sc.kind = GoalSeekerKind::SilhouetteContrastSeeker;
		sc.targetContrastRatio = 3.5f;
		CHECK( dir.addGoalSeeker( sc ) != kInvalidAutomationHandle );

		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		in.effects.subjectLuminanceNits = 20.0f;
		in.effects.backgroundLuminanceNits = 16.0f; // Natural contrast = 1.25:1
		for ( uint32_t f = 0u; f < 90u; ++f ) {
			in.frameIndex = f;
			(void)dir.step( in );
		}
		const float rimAdded =
			std::max( 0.0f, dir.resolvedParam( AutomationParamId::LightingRimDimmer01 ) - 0.5f );
		const float negFill = dir.resolvedParam( AutomationParamId::LightingNegativeFill01 );
		const float effRatio =
			( 20.0f * ( 1.0f + 0.75f * rimAdded ) ) / std::max( 16.0f * ( 1.0f - 0.65f * negFill ), 1e-4f );
		CHECK( effRatio >= 3.5f );
		CHECK( rimAdded > 0.2f );
		CHECK( negFill > 0.1f );
	}

	// 7C. Attention Auto-Focus / Auto-Key Selector with Human Reaction Lag
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		dir.enableDomainPortPull( AutomationDomain::ChoreographyAndTracks );
		GoalSeekerDesc af{};
		af.seekerId = 3u;
		af.kind = GoalSeekerKind::AttentionAutoFocusAutoKey;
		af.reactionLagSec = 0.18f;
		af.minSwitchHoldSec = 0.25f;
		CHECK( dir.addGoalSeeker( af ) != kInvalidAutomationHandle );

		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		in.cameraPosCm = Vec3f{ 0.0f, 0.0f, 150.0f };
		in.effects.attentionCandidateCount = 2u;
		in.effects.attentionCandidates[0] =
			ActorAttentionSample{ 10u, Vec3f{ 300.0f, 0.0f, 150.0f }, 0.1f, 0.0f, 1.0f };
		in.effects.attentionCandidates[1] =
			ActorAttentionSample{ 20u, Vec3f{ 600.0f, 0.0f, 150.0f }, 0.85f, 0.0f, 1.0f };

		// 3 frames = 0.05 s < 0.18 s reaction lag -> must NOT prematurely snap!
		for ( uint32_t f = 0u; f < 3u; ++f ) {
			in.frameIndex = f;
			(void)dir.step( in );
		}
		CHECK( dir.domain1Output().attentionFocusActorId == 0u );

		// Continue past 0.18 s lag -> must lock onto speaking actor 20 at 6.0 m!
		for ( uint32_t f = 3u; f < 45u; ++f ) {
			in.frameIndex = f;
			(void)dir.step( in );
		}
		CHECK( dir.domain1Output().attentionFocusActorId == 20u );
		CHECK_NEAR( dir.domain1Output().cameraFocusDistanceM, 6.0, 0.15 );

		// Actor 10 starts strong combat telegraph -> after hold + reaction lag, focus switches to actor 10 (3.0
		// m)
		in.effects.attentionCandidates[0].combatTelegraph01 = 0.95f;
		in.effects.attentionCandidates[1].speechRms01 = 0.0f;
		for ( uint32_t f = 45u; f < 130u; ++f ) {
			in.frameIndex = f;
			(void)dir.step( in );
		}
		CHECK( dir.domain1Output().attentionFocusActorId == 10u );
		CHECK_NEAR( dir.domain1Output().cameraFocusDistanceM, 3.0, 0.15 );
	}

	// 7D. Frame-Budget LOD/VRS Governor
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		GoalSeekerDesc gov{};
		gov.seekerId = 4u;
		gov.kind = GoalSeekerKind::FrameBudgetLodVrsGovernor;
		gov.targetBudgetMs = 16.6667f;
		CHECK( dir.addGoalSeeker( gov ) != kInvalidAutomationHandle );

		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		in.effects.targetFrameBudgetMs = 16.6667f;
		in.effects.gpuFrameTimeMs = 24.0f; // Over budget!
		for ( uint32_t f = 0u; f < 60u; ++f ) {
			in.frameIndex = f;
			(void)dir.step( in );
		}
		const float hotVrs = dir.resolvedParam( AutomationParamId::VrsFoveationStrength01 );
		const float hotLod = dir.resolvedParam( AutomationParamId::ClusterLodBias );
		const float hotDrs = dir.resolvedParam( AutomationParamId::DynamicResScale );
		CHECK( hotVrs > 0.35f );
		CHECK( hotLod > 0.5f );
		CHECK( hotDrs < 0.90f );

		// Headroom returns -> governor relaxes cleanly
		in.effects.gpuFrameTimeMs = 9.0f;
		for ( uint32_t f = 60u; f < 240u; ++f ) {
			in.frameIndex = f;
			(void)dir.step( in );
		}
		CHECK( dir.resolvedParam( AutomationParamId::VrsFoveationStrength01 ) < hotVrs );
		CHECK( dir.resolvedParam( AutomationParamId::DynamicResScale ) > hotDrs );
	}

	std::cout << "[PASS] Suite 7: All 4 Closed-Loop Goal Seekers verified (Middle-Gray 18%+/-0.5%, "
				 "Contrast>=3.5:1, Attention AF, Budget Gov)\n";
}

// Suite 8: Closed-Loop Blast Fan-Out & Pupillary Light Reflex
void testBlastFanOutAndPupillaryLightReflex( const UniversalAutomationDirectorConfig& baseCfg ) {
	// 8A. Closed-Loop Blast Fan-Out across Camera, Hanging Light/Brownout, EM, Audio, Haptics, AI, Ragdoll
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		dir.setBoundDomainMask( kAllAutomationDomainsMask );

		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		in.effects.blastOverpressurePa = 12000.0f;
		in.effects.blastImpulseDir = Vec3f{ 0.0f, 1.0f, 0.0f };
		(void)dir.step( in );

		CHECK( dir.domain1Output().cameraHandheldTrauma01 > 0.7f );
		CHECK( dir.domain1Output().lightingPendulumImpulse > 3.5f );
		CHECK( dir.domain1Output().lightingKeyDimmer01 < 0.9f );
		CHECK( dir.domain8Output().powerGridVoltage01 < 0.7f );
		CHECK( dir.domain8Output().emArcDischarge01 > 0.5f );
		CHECK( dir.domain9Output().audioMasterPeakSplDb > 90.0f );
		CHECK( dir.domain11Output().hapticRumbleIntensity01 > 0.6f );
		CHECK( dir.domain11Output().adaptiveTriggerResist01 > 0.5f );
		CHECK( dir.domain5Output().hearingMaskingDb > 35.0f );
		CHECK( dir.domain5Output().crowdPanicWave01 > 0.6f );
		CHECK( dir.domain6Output().ragdollStumbleImpulseNs > 180.0f );
		CHECK( dir.domain7Output().blastShockwaveFanout01 > 0.7f );
	}

	// 8B. Pupillary Light Reflex (bright constricts fast, dark dilates slower)
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		dir.enableDomainPortPull( AutomationDomain::BiomechanicsPhysiologyFacs );

		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		// Bright corneal illumination (15,000 lux) for 0.5 s (30 frames)
		in.effects.ambientCornealLux = 15000.0f;
		for ( uint32_t f = 0u; f < 30u; ++f ) {
			in.frameIndex = f;
			(void)dir.step( in );
		}
		const float after05sBright = dir.domain6Output().pupilDiameterMm;
		for ( uint32_t f = 30u; f < 120u; ++f ) {
			in.frameIndex = f;
			(void)dir.step( in );
		}
		const float steadyBright = dir.domain6Output().pupilDiameterMm;
		CHECK( steadyBright >= 2.0f && steadyBright < 2.65f );
		const float constrictFractionIn05s =
			( 4.75f - after05sBright ) / std::max( 4.75f - steadyBright, 0.1f );

		// Dark adaptation (0.1 lux) for 0.5 s vs steady state (4.0 s)
		in.effects.ambientCornealLux = 0.1f;
		for ( uint32_t f = 120u; f < 150u; ++f ) {
			in.frameIndex = f;
			(void)dir.step( in );
		}
		const float after05sDark = dir.domain6Output().pupilDiameterMm;
		for ( uint32_t f = 150u; f < 420u; ++f ) {
			in.frameIndex = f;
			(void)dir.step( in );
		}
		const float steadyDark = dir.domain6Output().pupilDiameterMm;
		CHECK( steadyDark > 6.5f && steadyDark <= 7.5f );
		const float dilateFractionIn05s =
			( after05sDark - steadyBright ) / std::max( steadyDark - steadyBright, 0.1f );
		// Physiological asymmetry: constriction tau (0.25s) is strictly faster than dilation tau (1.20s)
		CHECK( constrictFractionIn05s > dilateFractionIn05s + 0.30f );
	}

	std::cout << "[PASS] Suite 8: Closed-loop blast fan-out + physiological pupillary light reflex verified\n";
}

// Suite 9: ALL 12 Typed Domain Ports Receive Verified Non-Zero Physical Updates
struct All12PortCapture {
	std::array<uint32_t, kAutomationDomainCount> callCounts{};
	Domain1ChoreographyOutput d1{};
	Domain2VirtualProductionOpticsOutput d2{};
	Domain3WaveOpticsGiSkyOutput d3{};
	Domain4StreamingLodPacerOutput d4{};
	Domain5AiSensesMindOutput d5{};
	Domain6BiomechanicsPhysiologyOutput d6{};
	Domain7CombatHitStopOutput d7{};
	Domain8WorldContinuumEmOutput d8{};
	Domain9AcousticsMusicOutput d9{};
	Domain10MaterialsSensorOutput d10{};
	Domain11GameplaySafetyOutput d11{};
	Domain12SyncControlOutput d12{};

	static void onD1( void* c, const Domain1ChoreographyOutput& v ) noexcept {
		auto* s = static_cast<All12PortCapture*>( c );
		++s->callCounts[0];
		s->d1 = v;
	}
	static void onD2( void* c, const Domain2VirtualProductionOpticsOutput& v ) noexcept {
		auto* s = static_cast<All12PortCapture*>( c );
		++s->callCounts[1];
		s->d2 = v;
	}
	static void onD3( void* c, const Domain3WaveOpticsGiSkyOutput& v ) noexcept {
		auto* s = static_cast<All12PortCapture*>( c );
		++s->callCounts[2];
		s->d3 = v;
	}
	static void onD4( void* c, const Domain4StreamingLodPacerOutput& v ) noexcept {
		auto* s = static_cast<All12PortCapture*>( c );
		++s->callCounts[3];
		s->d4 = v;
	}
	static void onD5( void* c, const Domain5AiSensesMindOutput& v ) noexcept {
		auto* s = static_cast<All12PortCapture*>( c );
		++s->callCounts[4];
		s->d5 = v;
	}
	static void onD6( void* c, const Domain6BiomechanicsPhysiologyOutput& v ) noexcept {
		auto* s = static_cast<All12PortCapture*>( c );
		++s->callCounts[5];
		s->d6 = v;
	}
	static void onD7( void* c, const Domain7CombatHitStopOutput& v ) noexcept {
		auto* s = static_cast<All12PortCapture*>( c );
		++s->callCounts[6];
		s->d7 = v;
	}
	static void onD8( void* c, const Domain8WorldContinuumEmOutput& v ) noexcept {
		auto* s = static_cast<All12PortCapture*>( c );
		++s->callCounts[7];
		s->d8 = v;
	}
	static void onD9( void* c, const Domain9AcousticsMusicOutput& v ) noexcept {
		auto* s = static_cast<All12PortCapture*>( c );
		++s->callCounts[8];
		s->d9 = v;
	}
	static void onD10( void* c, const Domain10MaterialsSensorOutput& v ) noexcept {
		auto* s = static_cast<All12PortCapture*>( c );
		++s->callCounts[9];
		s->d10 = v;
	}
	static void onD11( void* c, const Domain11GameplaySafetyOutput& v ) noexcept {
		auto* s = static_cast<All12PortCapture*>( c );
		++s->callCounts[10];
		s->d11 = v;
	}
	static void onD12( void* c, const Domain12SyncControlOutput& v ) noexcept {
		auto* s = static_cast<All12PortCapture*>( c );
		++s->callCounts[11];
		s->d12 = v;
	}
};

void testAll12DomainPorts( const UniversalAutomationDirectorConfig& baseCfg ) {
	UniversalAutomationDirector dir{};
	dir.initialize( baseCfg );

	All12PortCapture cap{};
	dir.bindDomain1Port( &All12PortCapture::onD1, &cap );
	dir.bindDomain2Port( &All12PortCapture::onD2, &cap );
	dir.bindDomain3Port( &All12PortCapture::onD3, &cap );
	dir.bindDomain4Port( &All12PortCapture::onD4, &cap );
	dir.bindDomain5Port( &All12PortCapture::onD5, &cap );
	dir.bindDomain6Port( &All12PortCapture::onD6, &cap );
	dir.bindDomain7Port( &All12PortCapture::onD7, &cap );
	dir.bindDomain8Port( &All12PortCapture::onD8, &cap );
	dir.bindDomain9Port( &All12PortCapture::onD9, &cap );
	dir.bindDomain10Port( &All12PortCapture::onD10, &cap );
	dir.bindDomain11Port( &All12PortCapture::onD11, &cap );
	dir.bindDomain12Port( &All12PortCapture::onD12, &cap );
	CHECK( dir.boundDomainCount() == 12u );

	// MasterCue driving non-default physical targets simultaneously across ALL 12 domains!
	const std::array<MasterCueChannelTarget, 12> targets = {
		MasterCueChannelTarget{ AutomationParamId::EncounterIntensity01, BlendMode::Override,
								CueEaseCurve::Step, 110, 0.0f, 0.0f, 0.85f },
		MasterCueChannelTarget{ AutomationParamId::LedWallRotationDeg, BlendMode::Override, CueEaseCurve::Step,
								110, 0.0f, 0.0f, 32.0f },
		MasterCueChannelTarget{ AutomationParamId::NubisGodRayGapAlign01, BlendMode::Override,
								CueEaseCurve::Step, 110, 0.0f, 0.0f, 0.78f },
		MasterCueChannelTarget{ AutomationParamId::StreamPrefetchRadiusM, BlendMode::Override,
								CueEaseCurve::Step, 110, 0.0f, 0.0f, 450.0f },
		MasterCueChannelTarget{ AutomationParamId::AiNemesisPresence01, BlendMode::Override, CueEaseCurve::Step,
								110, 0.0f, 0.0f, 0.92f },
		MasterCueChannelTarget{ AutomationParamId::SteppedAnimationRateFps, BlendMode::Override,
								CueEaseCurve::Step, 110, 0.0f, 0.0f, 12.0f },
		MasterCueChannelTarget{ AutomationParamId::ActionPhaseLockWeight01, BlendMode::Override,
								CueEaseCurve::Step, 110, 0.0f, 0.0f, 0.88f },
		MasterCueChannelTarget{ AutomationParamId::OceanBeaufortScale, BlendMode::Override, CueEaseCurve::Step,
								110, 0.0f, 0.0f, 9.0f },
		MasterCueChannelTarget{ AutomationParamId::AudioMediumSubmersion01, BlendMode::Override,
								CueEaseCurve::Step, 110, 0.0f, 0.0f, 0.75f },
		MasterCueChannelTarget{ AutomationParamId::MaterialDecayTimelapseMult, BlendMode::Override,
								CueEaseCurve::Step, 110, 0.0f, 0.0f, 120.0f },
		MasterCueChannelTarget{ AutomationParamId::PuzzleMechanismSignal01, BlendMode::Override,
								CueEaseCurve::Step, 110, 0.0f, 0.0f, 0.95f },
		MasterCueChannelTarget{ AutomationParamId::AbProfileBlend01, BlendMode::Override, CueEaseCurve::Step,
								110, 0.0f, 0.0f, 0.50f },
	};
	MasterCueDesc cue{};
	cue.cueId = 3001u;
	cue.quantizeGrid = QuantizeGrid::Immediate;
	CHECK( dir.addMasterCue( cue, targets ) != kInvalidAutomationHandle );
	CHECK( dir.triggerMasterCue( 3001u ) );
	dir.beginTakeRecording();

	DirectorFrameInput in{};
	in.dtSec = 1.0f / 60.0f;
	const DirectorStepSummary sum = dir.step( in );
	CHECK( sum.domainsDispatchedCount == 12u );
	for ( size_t d = 0u; d < kAutomationDomainCount; ++d ) {
		CHECK( cap.callCounts[d] == 1u );
	}
	CHECK_NEAR( cap.d1.encounterIntensity01, 0.85, 1e-4 );
	CHECK_NEAR( cap.d2.ledWallRotationDeg, 32.0, 1e-4 );
	CHECK_NEAR( cap.d3.nubisGodRayGapAlign01, 0.78, 1e-4 );
	CHECK_NEAR( cap.d4.streamPrefetchRadiusM, 450.0, 1e-3 );
	CHECK_NEAR( cap.d5.nemesisPresence01, 0.92, 1e-4 );
	CHECK_NEAR( cap.d6.steppedAnimationRateFps, 12.0, 1e-4 );
	CHECK_NEAR( cap.d7.actionPhaseLockWeight01, 0.88, 1e-4 );
	CHECK_NEAR( cap.d8.oceanBeaufortScale, 9.0, 1e-4 );
	CHECK_NEAR( cap.d9.audioMediumSubmersion01, 0.75, 1e-4 );
	CHECK_NEAR( cap.d10.materialDecayTimelapseMult, 120.0, 1e-3 );
	CHECK_NEAR( cap.d11.puzzleMechanismSignal01, 0.95, 1e-4 );
	CHECK( cap.d12.recordedTakeFrames == 1u && cap.d12.stateChecksumFnv64 != 0ull );
	verifyAllParamsFinite( dir );

	std::cout
		<< "[PASS] Suite 9: ALL 12 typed opt-in domain ports received verified non-zero physical updates\n";
}

// Suite 10: NON-BYPASSABLE Final-Stage Safety & Accessibility Governor
void testNonBypassableSafetyGovernor( const UniversalAutomationDirectorConfig& baseCfg ) {
	UniversalAutomationDirector dir{};
	dir.initialize( baseCfg );
	dir.enableDomainPortPull( AutomationDomain::ChoreographyAndTracks );
	dir.enableDomainPortPull( AutomationDomain::VirtualProductionAndOptics );
	dir.enableDomainPortPull( AutomationDomain::AcousticsVocalFoleyMusic );
	dir.enableDomainPortPull( AutomationDomain::GameplayHapticsSafety );

	SafetyGovernorProfile prof = dir.safetyProfile();
	prof.maxFlashesPerSec = 3.0f;
	prof.flashLuminanceDeltaThreshold = 0.10f;
	prof.maxAudioPeakSplDb = 98.0f;
	prof.reducedMotionEnabled = 1u;
	prof.reducedMotionMaxDutchRollDeg = 3.0f;
	prof.reducedMotionMaxFovWarpDelta = 0.05f;
	prof.reducedMotionMaxTrauma01 = 0.15f;
	prof.cvdMode = CvdAccessibilityMode::Deuteranopia;
	prof.cvdStrength01 = 0.85f;
	dir.setSafetyProfile( prof );

	// Adversarial 15 Hz strobe burst over 2.0 seconds (120 frames at 60 fps = 2 frames bright, 2 frames dark)
	// PLUS adversarial Dutch roll (35 deg), FOV warp (1.5x), 125 dB SPL, 15 Hz strobe rate, and CVD zero
	// attempt!
	std::vector<double> emittedFlashTimes{};
	double prevLum = -1.0;
	int prevSign = 0;

	DirectorFrameInput in{};
	in.dtSec = 1.0f / 60.0f;

	for ( uint32_t f = 0u; f < 120u; ++f ) {
		in.frameIndex = f;
		const bool brightPhase = ( ( f / 2u ) % 2u ) == 0u;
		const float adversarialKey = brightPhase ? 4.0f : 0.0f;

		// Inject via high-priority Remote override AND VM proposal to verify neither can bypass safety!
		RemoteShowControlCommand rc{};
		rc.kind = RemoteCommandKind::SetParamOverride;
		rc.param = AutomationParamId::LightingKeyDimmer01;
		rc.value = adversarialKey;
		rc.priority = 500;
		CHECK( dir.applyRemoteCommandImmediate( rc ) );

		rc.param = AutomationParamId::LightingStrobeRateHz;
		rc.value = 15.0f;
		CHECK( dir.applyRemoteCommandImmediate( rc ) );

		rc.param = AutomationParamId::CameraDutchRollDeg;
		rc.value = 35.0f;
		CHECK( dir.applyRemoteCommandImmediate( rc ) );

		rc.param = AutomationParamId::CameraFovWarpFactor;
		rc.value = 1.50f;
		CHECK( dir.applyRemoteCommandImmediate( rc ) );

		rc.param = AutomationParamId::CameraHandheldTrauma01;
		rc.value = 1.40f;
		CHECK( dir.applyRemoteCommandImmediate( rc ) );

		rc.param = AutomationParamId::AudioMasterPeakSplDb;
		rc.value = 125.0f;
		CHECK( dir.applyRemoteCommandImmediate( rc ) );

		VmSignalProposal vmTryDisableCvd{};
		vmTryDisableCvd.capabilityMask = static_cast<uint32_t>( VmAutomationCap::WriteAutomationSignal );
		vmTryDisableCvd.gasCost = 2u;
		vmTryDisableCvd.param = AutomationParamId::CvdDaltonizeStrength01;
		vmTryDisableCvd.blendMode = BlendMode::Override;
		vmTryDisableCvd.priority = 900;
		vmTryDisableCvd.value = 0.0f;
		CHECK( dir.submitVmProposal( vmTryDisableCvd ) == VmBridgeStatus::Ok );

		(void)dir.step( in );

		// Independent assertions on final emitted outputs every single frame!
		CHECK( dir.domain1Output().lightingStrobeRateHz <= 3.0001f );
		CHECK( std::fabs( dir.domain1Output().cameraDutchRollDeg ) <= 3.0001f );
		CHECK( dir.domain1Output().cameraFovWarpFactor >= 0.9499f &&
			   dir.domain1Output().cameraFovWarpFactor <= 1.0501f );
		CHECK( dir.domain1Output().cameraHandheldTrauma01 <= 0.1501f );
		CHECK( dir.domain9Output().audioMasterPeakSplDb <= 98.0001f );
		CHECK_NEAR( dir.domain11Output().cvdDaltonizeStrength01, 0.85, 1e-4 );
		CHECK( dir.domain11Output().cvdMode == CvdAccessibilityMode::Deuteranopia );

		// Independent WCAG 2.3.1 flash-pair detector computed strictly from emitted lighting outputs!
		const float k = dir.domain1Output().lightingKeyDimmer01;
		const float fl = dir.domain1Output().lightingFillDimmer01;
		const float w = dir.domain2Output().ledWallBrightnessScale;
		const float expScale = std::exp2( dir.domain1Output().cameraExposureBiasEv );
		const double e = ( 0.65 * k + 0.20 * fl + 0.15 * w ) * expScale;
		const double lum = e / ( 1.0 + e );
		const double tNow = static_cast<double>( f + 1u ) * ( 1.0 / 60.0 );
		if ( prevLum < 0.0 ) {
			prevLum = lum;
		} else {
			const double dLum = lum - prevLum;
			const int sign = ( dLum >= 0.10 ) ? 1 : ( ( dLum <= -0.10 ) ? -1 : 0 );
			if ( sign != 0 ) {
				prevLum = lum;
				if ( prevSign != 0 && sign == -prevSign ) {
					emittedFlashTimes.push_back( tNow );
					prevSign = 0;
				} else {
					prevSign = sign;
				}
			}
		}
	}

	// Verify EVERY sliding 1.0-second window across the 2.0-second 15 Hz burst has <= 3 flashes!
	uint32_t maxFlashesInAny1SecWindow = 0u;
	for ( size_t i = 0u; i < emittedFlashTimes.size(); ++i ) {
		uint32_t count = 0u;
		for ( size_t j = i; j < emittedFlashTimes.size(); ++j ) {
			if ( emittedFlashTimes[j] - emittedFlashTimes[i] <= 1.0 + 1e-6 ) {
				++count;
			}
		}
		maxFlashesInAny1SecWindow = std::max( maxFlashesInAny1SecWindow, count );
	}
	CHECK( maxFlashesInAny1SecWindow <= 3u );
	CHECK( dir.safetyTelemetry().flashesSuppressedTotal > 0u );

	std::cout << "[PASS] Suite 10: Non-bypassable Safety Governor clamped 15Hz burst to "
			  << maxFlashesInAny1SecWindow << " flashes/sec (<=3), Dutch roll<=3deg, SPL<=98dB, CVD forced\n";
}

// Suite 11: Deterministic GGPO Rollback Snapshot & Persistence Delta Round-Trip
void testGgpoRollbackAndPersistenceDelta( const UniversalAutomationDirectorConfig& baseCfg ) {
	// 11A. Bit-Exact GGPO Rollback
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		dir.setBoundDomainMask( kAllAutomationDomainsMask );

		EffectRouteDesc er{};
		er.routeId = 1u;
		er.sourceChannel = EffectChannelId::AudioSplDb;
		er.targetParam = AutomationParamId::CinemaFilmGrain01;
		er.blendMode = BlendMode::Override;
		er.conditioner.inputMin = 40.0f;
		er.conditioner.inputMax = 100.0f;
		er.conditioner.outputMin = 0.05f;
		er.conditioner.outputMax = 1.2f;
		er.conditioner.enableSpring = 1u;
		er.conditioner.enableKalman = 1u;
		CHECK( dir.addEffectRoute( er ) != kInvalidAutomationHandle );

		GoalSeekerDesc gs{};
		gs.seekerId = 1u;
		gs.kind = GoalSeekerKind::MiddleGrayExposurePid;
		CHECK( dir.addGoalSeeker( gs ) != kInvalidAutomationHandle );

		auto makeInput = []( uint32_t f ) noexcept -> DirectorFrameInput {
			DirectorFrameInput in{};
			in.dtSec = 1.0f / 60.0f;
			in.frameIndex = f;
			in.explicitAudioSampleDelta = 800ull;
			in.trackArcLengthCm = static_cast<double>( f ) * 12.5;
			in.effects.audioSplDb = 55.0f + 25.0f * std::sin( static_cast<float>( f ) * 0.17f );
			in.effects.subjectLuminanceNits = 30.0f + 15.0f * std::cos( static_cast<float>( f ) * 0.09f );
			in.effects.ambientCornealLux = 200.0f + 800.0f * ( ( f % 30u < 15u ) ? 1.0f : 0.0f );
			return in;
		};

		AutomationRollbackSnapshot snap60{};
		for ( uint32_t f = 0u; f < 60u; ++f ) {
			(void)dir.step( makeInput( f ) );
		}
		dir.captureRollbackSnapshot( snap60 );
		CHECK( snap60.checksumFnv64 != 0ull );

		// Corrupted snapshot checksum must be rejected cleanly
		AutomationRollbackSnapshot corruptSnap = snap60;
		corruptSnap.pupilDiameterMm += 0.5f;
		CHECK( !dir.restoreRollbackSnapshot( corruptSnap ) );

		// Run frames 60..119 and capture reference end state
		DirectorStepSummary refEndSummary{};
		for ( uint32_t f = 60u; f < 120u; ++f ) {
			refEndSummary = dir.step( makeInput( f ) );
		}
		const std::array<float, kAutomationParamCount> refParams = dir.resolvedParams();

		// Roll back to frame 60 and re-simulate frames 60..119 -> MUST be bit-exact identical!
		CHECK( dir.restoreRollbackSnapshot( snap60 ) );
		DirectorStepSummary replayEndSummary{};
		for ( uint32_t f = 60u; f < 120u; ++f ) {
			replayEndSummary = dir.step( makeInput( f ) );
		}
		const std::array<float, kAutomationParamCount> replayParams = dir.resolvedParams();

		CHECK( replayEndSummary.stateChecksumFnv64 == refEndSummary.stateChecksumFnv64 );
		CHECK( std::memcmp( refParams.data(), replayParams.data(), sizeof( refParams ) ) == 0 );
	}

	// 11B. Persistence Delta Round-Trip (One-Shot Trigger, World TOD, Decay, Blackboard, Tamper Check)
	{
		UniversalAutomationDirector dirA{};
		dirA.initialize( baseCfg );
		dirA.setWorldTimeOfDayHours( 18.25, 0.0f );

		TriggerRuleDesc oneShot{};
		oneShot.ruleId = 500u;
		oneShot.eventKind = TriggerEventKind::OnNamedEvent;
		oneShot.sourceId = 9001u;
		oneShot.oneShot = 1u;
		oneShot.actionType = TriggerActionType::ParamEnvelope;
		oneShot.targetParam = AutomationParamId::CollapseTrigger01;
		oneShot.actionBlendMode = BlendMode::Override;
		oneShot.targetValue = 1.0f;
		oneShot.attackSec = 0.0f;
		oneShot.holdSec = 0.25f;
		oneShot.releaseSec = 0.0f;
		CHECK( dirA.addTriggerRule( oneShot ) != kInvalidAutomationHandle );

		dirA.pushNamedEvent( 9001u );
		DirectorFrameInput in{};
		in.dtSec = 0.1f;
		in.effects.wetnessAndFog01 = 0.65f;
		(void)dirA.step( in );
		CHECK_NEAR( dirA.resolvedParam( AutomationParamId::CollapseTrigger01 ), 1.0, 1e-4 );
		const uint64_t bbKey = hashAutomationId64( "district_bridge_collapsed" );
		CHECK( dirA.setPersistentBlackboard( bbKey, 1.0f ) );

		AutomationPersistenceDelta deltaOut{};
		dirA.exportPersistenceDelta( deltaOut );
		std::array<uint8_t, kPersistenceDeltaWireBytes> wire{};
		CHECK( UniversalAutomationDirector::serializePersistenceDelta( deltaOut, wire ) ==
			   kPersistenceDeltaWireBytes );

		// Tampered byte must fail integrity check
		auto badWire = wire;
		badWire[40] ^= 0xFFu;
		AutomationPersistenceDelta badParsed{};
		CHECK( !UniversalAutomationDirector::deserializePersistenceDelta( badWire, badParsed ) );

		AutomationPersistenceDelta parsed{};
		CHECK( UniversalAutomationDirector::deserializePersistenceDelta( wire, parsed ) );

		UniversalAutomationDirector dirB{};
		dirB.initialize( baseCfg );
		CHECK( dirB.addTriggerRule( oneShot ) != kInvalidAutomationHandle );
		CHECK( dirB.importPersistenceDelta( parsed ) );
		CHECK_NEAR( dirB.clocks().worldTimeOfDayHours, 18.25, 1e-6 );
		float bbVal = 0.0f;
		CHECK( dirB.getPersistentBlackboard( bbKey, bbVal ) && std::fabs( bbVal - 1.0f ) < 1e-5f );

		// Sending event 9001 again into restored dirB MUST NOT re-fire the persisted one-shot trigger!
		dirB.pushNamedEvent( 9001u );
		(void)dirB.step( in );
		CHECK_NEAR( dirB.resolvedParam( AutomationParamId::CollapseTrigger01 ), 0.0, 1e-5 );
	}

	std::cout
		<< "[PASS] Suite 11: GGPO Rollback bit-exact checksum & Persistence Delta binary round-trip verified\n";
}

// Suite 12: Remote Show-Control Desk, Sandboxed VM Bridge, OrraDag A/B & Take Capture
void testRemoteVmAbAndTakeCapture( const UniversalAutomationDirectorConfig& baseCfg ) {
	UniversalAutomationDirector dir{};
	dir.initialize( baseCfg );
	dir.setBoundDomainMask( kAllAutomationDomainsMask );

	// 12A. Remote Show-Control Text Parser & Dispatch
	RemoteShowControlCommand cmd{};
	CHECK( UniversalAutomationDirector::parseRemoteCommandText( "SET_PARAM 12 3800.0", cmd ) );
	CHECK( cmd.kind == RemoteCommandKind::SetParamOverride &&
		   cmd.param == AutomationParamId::LightingCctKelvin );
	CHECK_NEAR( cmd.value, 3800.0, 1e-4 );
	CHECK( dir.enqueueRemoteCommand( cmd ) );

	RemoteShowControlCommand badCmd{};
	CHECK( !UniversalAutomationDirector::parseRemoteCommandText( "UNKNOWN_VERB 1 2", badCmd ) );
	CHECK( !UniversalAutomationDirector::parseRemoteCommandText( "SET_PARAM 99999 1.0", badCmd ) );

	// 12B. Sandboxed Modding VM Bridge (Capability, Gas Metering, NaN Rejection)
	VmSignalProposal denied{};
	denied.capabilityMask =
		static_cast<uint32_t>( VmAutomationCap::ReadTelemetry ); // Missing WriteAutomationSignal
	denied.param = AutomationParamId::SkyOzoneScale;
	denied.value = 2.0f;
	CHECK( dir.submitVmProposal( denied ) == VmBridgeStatus::CapabilityDenied );

	VmSignalProposal nanProp{};
	nanProp.capabilityMask = static_cast<uint32_t>( VmAutomationCap::WriteAutomationSignal );
	nanProp.param = AutomationParamId::SkyOzoneScale;
	nanProp.value = std::numeric_limits<float>::quiet_NaN();
	CHECK( dir.submitVmProposal( nanProp ) == VmBridgeStatus::NonFiniteRejected );

	VmSignalProposal overGas{};
	overGas.capabilityMask = static_cast<uint32_t>( VmAutomationCap::WriteAutomationSignal );
	overGas.gasCost = baseCfg.vmBridge.gasBudgetPerFrame + 10u;
	overGas.param = AutomationParamId::SkyOzoneScale;
	overGas.value = 2.0f;
	CHECK( dir.submitVmProposal( overGas ) == VmBridgeStatus::OutOfGas );

	VmSignalProposal goodVm{};
	goodVm.capabilityMask = static_cast<uint32_t>( VmAutomationCap::WriteAutomationSignal );
	goodVm.gasCost = 25u;
	goodVm.param = AutomationParamId::SkyOzoneScale;
	goodVm.blendMode = BlendMode::Override;
	goodVm.value = 2.4f;
	CHECK( dir.submitVmProposal( goodVm ) == VmBridgeStatus::Ok );

	// 12C. OrraDag A/B Profile Spec (50% Crossfade Oracle)
	AbAutomationProfileSpec ab{};
	ab.mode = AbCompareMode::Crossfade;
	ab.blend01 = 0.5f;
	CHECK( ab.addProfileA( AutomationParamId::HeroSssScatterScale, 0.8f ) );
	CHECK( ab.addProfileB( AutomationParamId::HeroSssScatterScale, 1.6f ) );
	dir.setAbProfileSpec( ab );

	// 12D. Zero-Alloc Take Recorder + Bit-Exact Scrub Replay
	dir.beginTakeRecording();
	DirectorFrameInput in{};
	in.dtSec = 1.0f / 60.0f;
	in.explicitAudioSampleDelta = 800ull;
	std::array<float, kAutomationParamCount> frame30Params{};
	uint64_t frame30Checksum = 0ull;
	double frame30Time = 0.0;

	for ( uint32_t f = 0u; f < 60u; ++f ) {
		in.frameIndex = f;
		const DirectorStepSummary sum = dir.step( in );
		if ( f == 0u ) {
			CHECK_NEAR( dir.resolvedParam( AutomationParamId::LightingCctKelvin ), 3800.0, 1e-3 );
			CHECK_NEAR( dir.resolvedParam( AutomationParamId::SkyOzoneScale ), 2.4, 1e-4 );
			CHECK_NEAR( dir.resolvedParam( AutomationParamId::HeroSssScatterScale ), 1.2, 1e-4 );
			CHECK( dir.domain12Output().vmGasConsumedFrame == 25u );
		}
		if ( f == 30u ) {
			frame30Params = dir.resolvedParams();
			frame30Checksum = sum.stateChecksumFnv64;
			frame30Time = dir.clocks().shotTimelineSec;
		}
	}
	dir.endTakeRecording();
	CHECK( dir.recordedTakeFrameCount() == 60u );

	AutomationTakeFrame scrubbed{};
	CHECK( dir.scrubTakeToTime( frame30Time, scrubbed ) );
	CHECK( scrubbed.frameIndex == 30u );
	CHECK( scrubbed.stateChecksumFnv64 == frame30Checksum );
	CHECK( std::memcmp( scrubbed.resolvedParams.data(), frame30Params.data(), sizeof( frame30Params ) ) == 0 );

	std::cout << "[PASS] Suite 12: Remote desk, sandboxed VM bridge, OrraDag A/B crossfade & bit-exact Take "
				 "scrub replay verified\n";
}

// Suite 13: 500-Frame Steady-State Stress Test — STRICTLY 0 Heap Allocations & 0 NaN/Inf
void testZeroAllocSteadyState500Frames( const UniversalAutomationDirectorConfig& baseCfg ) {
	UniversalAutomationDirector dir{};
	dir.initialize( baseCfg );
	dir.setBoundDomainMask( kAllAutomationDomainsMask );

	// Populate ALL 4 pillars, sidechain, all 4 goal seekers, MasterCue, A/B profile, and Take recording!
	SpatialVolumeDesc vol{};
	vol.volumeId = 1u;
	vol.centerCm = Vec3f{ 0.0f, 0.0f, 150.0f };
	vol.radiusCm = 400.0f;
	vol.featherMarginCm = 150.0f;
	CHECK( vol.addTarget( AutomationParamId::FilterProMist01, 0.45f, BlendMode::Override ) );
	CHECK( dir.addSpatialVolume( vol ) != kInvalidAutomationHandle );

	TrackMarkerDesc mk{};
	mk.markerId = 1u;
	mk.domain = TrackMarkerDomain::ArcLengthCm;
	mk.triggerValue = 250.0;
	CHECK( dir.addTrackMarker( mk ) != kInvalidAutomationHandle );

	TriggerRuleDesc tr{};
	tr.ruleId = 1u;
	tr.eventKind = TriggerEventKind::OnThresholdCross;
	tr.thresholdChannel = EffectChannelId::BlastOverpressurePa;
	tr.riseThreshold = 1000.0f;
	tr.fallThreshold = 300.0f;
	tr.actionType = TriggerActionType::TriggerHitStopMs;
	tr.hitStopDurationMs = 40.0f;
	CHECK( dir.addTriggerRule( tr ) != kInvalidAutomationHandle );

	TimelineLaneDesc lane{};
	lane.laneId = 1u;
	lane.targetParam = AutomationParamId::SkyAuroraIntensity01;
	lane.lfoKind = LfoWaveKind::Sine;
	lane.lfoAmplitude = 0.35f;
	lane.lfoFreqHzOrCyclesPerBeat = 0.5f;
	const uint32_t lIdx = dir.addTimelineLane( lane );
	CHECK( dir.addLaneKeyframe( lIdx, AutomationKeyframe{ 0.0, 0.5f, 0.0f, 0.0f, CurveInterpMode::Linear } ) );
	CHECK( dir.addLaneKeyframe( lIdx, AutomationKeyframe{ 10.0, 1.2f, 0.0f, 0.0f, CurveInterpMode::Linear } ) );

	EffectRouteDesc er{};
	er.routeId = 1u;
	er.sourceChannel = EffectChannelId::Exertion01;
	er.targetParam = AutomationParamId::VocalBreathiness01;
	er.blendMode = BlendMode::Override;
	er.conditioner.enableSpring = 1u;
	er.conditioner.enableKalman = 1u;
	CHECK( dir.addEffectRoute( er ) != kInvalidAutomationHandle );

	SidechainDuckerDesc sc{};
	sc.duckerId = 1u;
	sc.sidechainChannel = EffectChannelId::SpeechRms01;
	sc.targetParam = AutomationParamId::MusicStemMasterGain01;
	CHECK( dir.addSidechainDucker( sc ) != kInvalidAutomationHandle );

	for ( uint8_t gk = 0u; gk < 4u; ++gk ) {
		GoalSeekerDesc gs{};
		gs.seekerId = static_cast<uint32_t>( gk ) + 1u;
		gs.kind = static_cast<GoalSeekerKind>( gk );
		CHECK( dir.addGoalSeeker( gs ) != kInvalidAutomationHandle );
	}

	const std::array<MasterCueChannelTarget, 2> cueT = {
		MasterCueChannelTarget{ AutomationParamId::ExoticEmulsionBlend01, BlendMode::Override,
								CueEaseCurve::Smoothstep, 110, 0.0f, 1.0f, 0.8f },
		MasterCueChannelTarget{ AutomationParamId::VolumetricBeamIntensity01, BlendMode::Override,
								CueEaseCurve::Smoothstep, 110, 0.25f, 0.75f, 1.1f },
	};
	MasterCueDesc mc{};
	mc.cueId = 8001u;
	mc.scheduledShotTimeSec = 4.0;
	mc.isHardCut = 1u;
	mc.destinationChunkId = 0x12345678ull;
	mc.requiredPsoMask = 0x0Fu;
	mc.targetFramePacerFps = 60.0f;
	CHECK( dir.addMasterCue( mc, cueT ) != kInvalidAutomationHandle );

	AbAutomationProfileSpec ab{};
	ab.mode = AbCompareMode::Crossfade;
	ab.blend01 = 0.4f;
	CHECK( ab.addProfileA( AutomationParamId::CinemaHalation01, 0.1f ) );
	CHECK( ab.addProfileB( AutomationParamId::CinemaHalation01, 0.5f ) );
	dir.setAbProfileSpec( ab );

	dir.beginTakeRecording();

	// 500 full steady-state frames under ScopedZeroAllocProbe -> STRICTLY 0 allocations!
	uint64_t totalSteadyAllocs = 0ull;
	uint64_t lastChecksum = 0ull;
	{
		ScopedZeroAllocProbe probe{};
		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		in.explicitAudioSampleDelta = 800ull;
		in.effects.attentionCandidateCount = 2u;

		for ( uint32_t f = 0u; f < 500u; ++f ) {
			in.frameIndex = f;
			in.trackArcLengthCm = static_cast<double>( f ) * 2.0;
			in.cameraPosCm = Vec3f{ 200.0f * std::sin( static_cast<float>( f ) * 0.03f ), 0.0f, 150.0f };
			in.effects.blastOverpressurePa = ( f == 120u || f == 340u ) ? 8500.0f : 0.0f;
			in.effects.speechRms01 = ( ( f % 90u ) < 35u ) ? 0.6f : 0.0f;
			in.effects.exertion01 = 0.5f + 0.4f * std::sin( static_cast<float>( f ) * 0.05f );
			in.effects.subjectLuminanceNits = 22.0f + 10.0f * std::cos( static_cast<float>( f ) * 0.04f );
			in.effects.backgroundLuminanceNits = 14.0f;
			in.effects.ambientCornealLux = 300.0f + 2000.0f * ( ( f % 100u ) < 50u ? 1.0f : 0.0f );
			in.effects.gpuFrameTimeMs = ( f > 200u && f < 300u ) ? 21.0f : 11.0f;
			in.effects.attentionCandidates[0] =
				ActorAttentionSample{ 1u, Vec3f{ 300.0f, 0.0f, 150.0f }, in.effects.speechRms01, 0.0f, 1.0f };
			in.effects.attentionCandidates[1] = ActorAttentionSample{ 2u, Vec3f{ 550.0f, 80.0f, 150.0f }, 0.0f,
																	  ( f > 250u ) ? 0.9f : 0.0f, 1.0f };

			const DirectorStepSummary sum = dir.step( in );
			lastChecksum = sum.stateChecksumFnv64;
			if ( sum.domainsDispatchedCount != 12u ) {
				++gFailures;
			}
		}
		totalSteadyAllocs = probe.allocations();
	}

	CHECK( totalSteadyAllocs == 0ull );
	CHECK( lastChecksum != 0ull );
	CHECK( dir.recordedTakeFrameCount() == 500u );
	verifyAllParamsFinite( dir );

	std::cout << "[PASS] Suite 13: 500 full steady-state frames completed with " << totalSteadyAllocs
			  << " heap allocations, 0 NaN/Inf, checksum=0x" << std::hex << lastChecksum << std::dec << "\n";
}

// Suite 14: Adversarial Regression Hardening (All 16 P0/P1/P2 Fixes)
void testAdversarialRegressionHardening( const UniversalAutomationDirectorConfig& baseCfg ) {
	// 14.1 [P0 #1 + P1 #12] VM UINT32_MAX gas overflow, engine-control param block, priority clamp, Additive
	// clamp
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		dir.setBoundDomainMask( kAllAutomationDomainsMask );

		VmSignalProposal p1{};
		p1.capabilityMask = static_cast<uint32_t>( VmAutomationCap::WriteAutomationSignal );
		p1.gasCost = 10u;
		p1.param = AutomationParamId::SkyOzoneScale;
		p1.blendMode = BlendMode::Override;
		p1.priority = 900; // Must be clamped <= 150 (strictly below Remote Desk priority 200)
		p1.value = 3.5f;
		CHECK( dir.submitVmProposal( p1 ) == VmBridgeStatus::Ok );

		// Overflow attack: 10 + UINT32_MAX would wrap to 9 <= 1000 without subtraction check!
		VmSignalProposal overflowGas = p1;
		overflowGas.gasCost = std::numeric_limits<uint32_t>::max();
		CHECK( dir.submitVmProposal( overflowGas ) == VmBridgeStatus::OutOfGas );

		// Blocked engine-control parameters must be denied to WriteAutomationSignal
		const std::array<AutomationParamId, 5> blockedParams = {
			AutomationParamId::TemporalHistoryResetFlag, AutomationParamId::FramePacerTargetFps,
			AutomationParamId::DynamicResScale,			 AutomationParamId::HitStopRemainingMs,
			AutomationParamId::TakeCaptureActive01,
		};
		for ( AutomationParamId bp : blockedParams ) {
			VmSignalProposal bad = p1;
			bad.param = bp;
			CHECK( dir.submitVmProposal( bad ) == VmBridgeStatus::CapabilityDenied );
		}

		// Invalid BlendMode and out-of-range weight must be rejected
		VmSignalProposal badMode = p1;
		badMode.blendMode = static_cast<BlendMode>( 99u );
		CHECK( dir.submitVmProposal( badMode ) == VmBridgeStatus::InvalidParam );

		VmSignalProposal badWeightHi = p1;
		badWeightHi.weight = 2.5f;
		CHECK( dir.submitVmProposal( badWeightHi ) == VmBridgeStatus::InvalidParam );

		VmSignalProposal badWeightLo = p1;
		badWeightLo.weight = -0.1f;
		CHECK( dir.submitVmProposal( badWeightLo ) == VmBridgeStatus::InvalidParam );

		// Remote Desk at priority 200 must outrank VM proposal that requested priority 900
		RemoteShowControlCommand remoteWin{};
		remoteWin.kind = RemoteCommandKind::SetParamOverride;
		remoteWin.param = AutomationParamId::SkyOzoneScale;
		remoteWin.blendMode = BlendMode::Override;
		remoteWin.priority = 200;
		remoteWin.value = 1.75f;
		CHECK( dir.applyRemoteCommandImmediate( remoteWin ) );

		// Additive overflow guard: huge layerWeight on TimelineLane must clamp to [0, 1] and never produce Inf
		TimelineLaneDesc hugeAdd{};
		hugeAdd.laneId = 90u;
		hugeAdd.targetParam = AutomationParamId::SkyAuroraIntensity01;
		hugeAdd.blendMode = BlendMode::Additive;
		hugeAdd.layerWeight = 1e38f;
		const uint32_t laneIdx = dir.addTimelineLane( hugeAdd );
		CHECK( laneIdx != kInvalidAutomationHandle );
		CHECK( dir.addLaneKeyframe( laneIdx,
									AutomationKeyframe{ 0.0, 1.5f, 0.0f, 0.0f, CurveInterpMode::Linear } ) );

		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		(void)dir.step( in );
		CHECK( dir.domain12Output().vmGasConsumedFrame == 10u );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::SkyOzoneScale ), 1.75, 1e-4 );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::SkyAuroraIntensity01 ), 1.5, 1e-4 );
	}

	// 14.2 [P0 #2] Tampered rollback snapshot OOB ringHead / activeCueCount / activeTriggerActionCount rejected
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		(void)dir.step( in );

		AutomationRollbackSnapshot validSnap{};
		dir.captureRollbackSnapshot( validSnap );

		AutomationRollbackSnapshot badRingHead = validSnap;
		badRingHead.safetyState.ringHead = kMaxSafetyFlashTimestamps;
		CHECK( !dir.restoreRollbackSnapshot( badRingHead ) );

		AutomationRollbackSnapshot badRingCount = validSnap;
		badRingCount.safetyState.ringCount = kMaxSafetyFlashTimestamps + 1u;
		CHECK( !dir.restoreRollbackSnapshot( badRingCount ) );

		AutomationRollbackSnapshot badCueCount = validSnap;
		badCueCount.activeCueCount = 32u;
		CHECK( !dir.restoreRollbackSnapshot( badCueCount ) );

		AutomationRollbackSnapshot badActionCount = validSnap;
		badActionCount.activeTriggerActionCount = 64u;
		CHECK( !dir.restoreRollbackSnapshot( badActionCount ) );

		AutomationRollbackSnapshot badOverrideCount = validSnap;
		badOverrideCount.remoteOverrideCount = 64u;
		CHECK( !dir.restoreRollbackSnapshot( badOverrideCount ) );

		(void)dir.step( in );
		verifyAllParamsFinite( dir );
	}

	// 14.3 [P0 #3 + P2 #14] BT.1702 Exposure (+4<->-4 EV, +4<->+12 EV), Beam strobe & 0.5 flashes/sec window
	{
		auto measureMaxFlashes = []( const std::vector<double>& times, double windowSec ) -> uint32_t {
			uint32_t maxCount = 0u;
			for ( size_t i = 0u; i < times.size(); ++i ) {
				uint32_t c = 0u;
				for ( size_t j = i; j < times.size(); ++j ) {
					if ( times[j] - times[i] <= windowSec + 1e-6 ) {
						++c;
					}
				}
				maxCount = std::max( maxCount, c );
			}
			return maxCount;
		};

		auto oracleFullLuminance = []( const UniversalAutomationDirector& d ) noexcept -> double {
			const double expScale = std::exp2( static_cast<double>( d.domain1Output().cameraExposureBiasEv ) +
											   static_cast<double>( d.domain2Output().cinemaDualIsoGainEv ) );
			const double light =
				0.65 * d.domain1Output().lightingKeyDimmer01 + 0.20 * d.domain1Output().lightingFillDimmer01 +
				0.15 * d.domain2Output().ledWallBrightnessScale + 0.08 * d.domain1Output().lightingRimDimmer01 +
				0.08 * d.domain2Output().ledCeilingSoftbox01 +
				0.08 * d.domain10Output().volumetricBeamIntensity01;
			const double e = light * expScale;
			return e / ( 1.0 + e );
		};

		// 30 Hz +4 <-> -4 EV Exposure strobe
		{
			UniversalAutomationDirector dir{};
			dir.initialize( baseCfg );
			dir.setBoundDomainMask( kAllAutomationDomainsMask );
			std::vector<double> flashTimes{};
			double prevLum = -1.0;
			int prevSign = 0;
			DirectorFrameInput in{};
			in.dtSec = 1.0f / 60.0f;
			for ( uint32_t f = 0u; f < 120u; ++f ) {
				in.frameIndex = f;
				RemoteShowControlCommand rc{};
				rc.kind = RemoteCommandKind::SetParamOverride;
				rc.param = AutomationParamId::CameraExposureBiasEv;
				rc.value = ( ( f % 2u ) == 0u ) ? 4.0f : -4.0f;
				rc.priority = 500;
				CHECK( dir.applyRemoteCommandImmediate( rc ) );
				(void)dir.step( in );
				const double lum = oracleFullLuminance( dir );
				const double tNow = static_cast<double>( f + 1u ) / 60.0;
				if ( prevLum < 0.0 ) {
					prevLum = lum;
				} else {
					const double dl = lum - prevLum;
					const int s = ( dl >= 0.10 ) ? 1 : ( ( dl <= -0.10 ) ? -1 : 0 );
					if ( s != 0 ) {
						prevLum = lum;
						if ( prevSign != 0 && s == -prevSign ) {
							flashTimes.push_back( tNow );
							prevSign = 0;
						} else {
							prevSign = s;
						}
					}
				}
			}
			CHECK( measureMaxFlashes( flashTimes, 1.0 ) <= 3u );
			CHECK( dir.safetyTelemetry().flashesSuppressedTotal > 0u );
		}

		// 30 Hz +4 <-> +12 EV Exposure strobe (with dim key)
		{
			UniversalAutomationDirector dir{};
			dir.initialize( baseCfg );
			dir.setBoundDomainMask( kAllAutomationDomainsMask );
			auto setRemote = [&]( AutomationParamId pid, float val ) {
				RemoteShowControlCommand rc{};
				rc.kind = RemoteCommandKind::SetParamOverride;
				rc.param = pid;
				rc.value = val;
				rc.priority = 500;
				CHECK( dir.applyRemoteCommandImmediate( rc ) );
			};
			setRemote( AutomationParamId::LightingKeyDimmer01, 0.05f );
			setRemote( AutomationParamId::LightingFillDimmer01, 0.0f );
			setRemote( AutomationParamId::LedWallBrightnessScale, 0.0f );
			setRemote( AutomationParamId::LightingRimDimmer01, 0.0f );
			setRemote( AutomationParamId::LedCeilingSoftbox01, 0.0f );
			std::vector<double> flashTimes{};
			double prevLum = -1.0;
			int prevSign = 0;
			DirectorFrameInput in{};
			in.dtSec = 1.0f / 60.0f;
			for ( uint32_t f = 0u; f < 120u; ++f ) {
				in.frameIndex = f;
				setRemote( AutomationParamId::CameraExposureBiasEv, ( ( f % 2u ) == 0u ) ? 12.0f : 4.0f );
				(void)dir.step( in );
				const double lum = oracleFullLuminance( dir );
				const double tNow = static_cast<double>( f + 1u ) / 60.0;
				if ( prevLum < 0.0 ) {
					prevLum = lum;
				} else {
					const double dl = lum - prevLum;
					const int s = ( dl >= 0.10 ) ? 1 : ( ( dl <= -0.10 ) ? -1 : 0 );
					if ( s != 0 ) {
						prevLum = lum;
						if ( prevSign != 0 && s == -prevSign ) {
							flashTimes.push_back( tNow );
							prevSign = 0;
						} else {
							prevSign = s;
						}
					}
				}
			}
			CHECK( measureMaxFlashes( flashTimes, 1.0 ) <= 3u );
			CHECK( dir.safetyTelemetry().flashesSuppressedTotal > 0u );
		}

		// maxFlashesPerSec = 0.5f genuinely enforces <= 1 flash per 2.0s window
		{
			UniversalAutomationDirector dir{};
			dir.initialize( baseCfg );
			dir.setBoundDomainMask( kAllAutomationDomainsMask );
			SafetyGovernorProfile sp = dir.safetyProfile();
			sp.maxFlashesPerSec = 0.5f;
			dir.setSafetyProfile( sp );
			std::vector<double> flashTimes{};
			double prevLum = -1.0;
			int prevSign = 0;
			DirectorFrameInput in{};
			in.dtSec = 1.0f / 60.0f;
			for ( uint32_t f = 0u; f < 240u; ++f ) {
				in.frameIndex = f;
				RemoteShowControlCommand rc{};
				rc.kind = RemoteCommandKind::SetParamOverride;
				rc.param = AutomationParamId::LightingKeyDimmer01;
				rc.value = ( ( ( f / 2u ) % 2u ) == 0u ) ? 4.0f : 0.0f;
				rc.priority = 500;
				CHECK( dir.applyRemoteCommandImmediate( rc ) );
				(void)dir.step( in );
				const double lum = oracleFullLuminance( dir );
				const double tNow = static_cast<double>( f + 1u ) / 60.0;
				if ( prevLum < 0.0 ) {
					prevLum = lum;
				} else {
					const double dl = lum - prevLum;
					const int s = ( dl >= 0.10 ) ? 1 : ( ( dl <= -0.10 ) ? -1 : 0 );
					if ( s != 0 ) {
						prevLum = lum;
						if ( prevSign != 0 && s == -prevSign ) {
							flashTimes.push_back( tNow );
							prevSign = 0;
						} else {
							prevSign = s;
						}
					}
				}
			}
			CHECK( measureMaxFlashes( flashTimes, 2.0 ) <= 1u );
		}
	}

	// 14.4 [P0 #4 + P1 #9] NaN-safe clamp01/clampF, SafetyGovernorProfile NaN sanitization & Goal Seeker NaN
	// immunity
	{
		const float qnan = std::numeric_limits<float>::quiet_NaN();
		CHECK( clamp01( qnan ) == 0.0f );
		CHECK( clampF( qnan, -5.0f, 5.0f ) == -5.0f );

		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		SafetyGovernorProfile nanProf{};
		nanProf.maxFlashesPerSec = qnan;
		nanProf.flashLuminanceDeltaThreshold = qnan;
		nanProf.maxAudioPeakSplDb = qnan;
		nanProf.reducedMotionEnabled = 1u;
		nanProf.reducedMotionMaxDutchRollDeg = qnan;
		nanProf.reducedMotionMaxFovWarpDelta = qnan;
		nanProf.reducedMotionMaxTrauma01 = qnan;
		nanProf.cvdStrength01 = qnan;
		dir.setSafetyProfile( nanProf );

		auto setRemote = [&]( AutomationParamId pid, float val ) {
			RemoteShowControlCommand rc{};
			rc.kind = RemoteCommandKind::SetParamOverride;
			rc.param = pid;
			rc.value = val;
			rc.priority = 500;
			CHECK( dir.applyRemoteCommandImmediate( rc ) );
		};
		setRemote( AutomationParamId::CameraDutchRollDeg, 45.0f );
		setRemote( AutomationParamId::CameraFovWarpFactor, 1.8f );
		setRemote( AutomationParamId::CameraHandheldTrauma01, 1.5f );
		setRemote( AutomationParamId::AudioMasterPeakSplDb, 125.0f );
		setRemote( AutomationParamId::LightingStrobeRateHz, 30.0f );

		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		(void)dir.step( in );
		CHECK( std::fabs( dir.resolvedParam( AutomationParamId::CameraDutchRollDeg ) ) <= 3.0001f );
		CHECK( dir.resolvedParam( AutomationParamId::CameraFovWarpFactor ) <= 1.0501f );
		CHECK( dir.resolvedParam( AutomationParamId::CameraHandheldTrauma01 ) <= 0.1501f );
		CHECK( dir.resolvedParam( AutomationParamId::AudioMasterPeakSplDb ) <= 98.0001f );
		CHECK( dir.resolvedParam( AutomationParamId::LightingStrobeRateHz ) <= 3.0001f );

		// Goal Seeker NaN immunity across all 3 seekers
		UniversalAutomationDirector gsDir{};
		gsDir.initialize( baseCfg );
		GoalSeekerDesc mg{};
		mg.seekerId = 1u;
		mg.kind = GoalSeekerKind::MiddleGrayExposurePid;
		CHECK( gsDir.addGoalSeeker( mg ) != kInvalidAutomationHandle );
		GoalSeekerDesc af{};
		af.seekerId = 2u;
		af.kind = GoalSeekerKind::AttentionAutoFocusAutoKey;
		CHECK( gsDir.addGoalSeeker( af ) != kInvalidAutomationHandle );
		GoalSeekerDesc gov{};
		gov.seekerId = 3u;
		gov.kind = GoalSeekerKind::FrameBudgetLodVrsGovernor;
		CHECK( gsDir.addGoalSeeker( gov ) != kInvalidAutomationHandle );

		DirectorFrameInput gsIn{};
		gsIn.dtSec = 1.0f / 60.0f;
		gsIn.cameraPosCm = Vec3f{ 0.0f, 0.0f, 150.0f };
		gsIn.effects.subjectLuminanceNits = 72.0f;
		gsIn.effects.gpuFrameTimeMs = 22.0f;
		gsIn.effects.attentionCandidateCount = 1u;
		gsIn.effects.attentionCandidates[0] =
			ActorAttentionSample{ 10u, Vec3f{ 500.0f, 0.0f, 150.0f }, 0.9f, 0.0f, 1.0f };
		for ( uint32_t f = 0u; f < 30u; ++f ) {
			gsIn.frameIndex = f;
			(void)gsDir.step( gsIn );
		}

		// Inject a single poisoned NaN frame
		DirectorFrameInput badIn = gsIn;
		badIn.frameIndex = 30u;
		badIn.cameraPosCm = Vec3f{ qnan, 0.0f, 150.0f };
		badIn.effects.subjectLuminanceNits = qnan;
		badIn.effects.gpuFrameTimeMs = qnan;
		badIn.effects.attentionCandidates[0].positionCm = Vec3f{ qnan, qnan, qnan };
		(void)gsDir.step( badIn );
		verifyAllParamsFinite( gsDir );

		// Resume valid frames -> must converge cleanly without permanent NaN poisoning
		for ( uint32_t f = 31u; f < 180u; ++f ) {
			gsIn.frameIndex = f;
			(void)gsDir.step( gsIn );
		}
		verifyAllParamsFinite( gsDir );
		const float ev = gsDir.resolvedParam( AutomationParamId::CameraExposureBiasEv );
		CHECK_NEAR( ( 72.0f * std::exp2( ev ) ) / 100.0f, 0.18, 0.005 );
		CHECK_NEAR( gsDir.resolvedParam( AutomationParamId::CameraFocusDistanceM ), 5.0, 0.15 );
		CHECK( gsDir.resolvedParam( AutomationParamId::VrsFoveationStrength01 ) > 0.30f );
	}

	// 14.5 [P0 #5] Remote SetSafetyReducedMotion=0 cannot override active user Reduced Motion floor
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		SafetyGovernorProfile sp = dir.safetyProfile();
		sp.reducedMotionEnabled = 1u;
		dir.setSafetyProfile( sp );

		RemoteShowControlCommand tryDisable{};
		tryDisable.kind = RemoteCommandKind::SetSafetyReducedMotion;
		tryDisable.value = 0.0f;
		CHECK( dir.applyRemoteCommandImmediate( tryDisable ) );
		CHECK( dir.safetyProfile().reducedMotionEnabled == 1u );

		RemoteShowControlCommand rollCmd{};
		rollCmd.kind = RemoteCommandKind::SetParamOverride;
		rollCmd.param = AutomationParamId::CameraDutchRollDeg;
		rollCmd.value = 40.0f;
		rollCmd.priority = 500;
		CHECK( dir.applyRemoteCommandImmediate( rollCmd ) );

		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		(void)dir.step( in );
		CHECK( dir.safetyProfile().reducedMotionEnabled == 1u );
		CHECK( std::fabs( dir.resolvedParam( AutomationParamId::CameraDutchRollDeg ) ) <= 3.0001f );
	}

	// 14.6 [P1 #6] unbindDomainPort() & shutdown() null callbacks and reset stale re-init state
	{
		struct LocalCounter {
			uint32_t calls = 0u;
			static void onD1( void* ctx, const Domain1ChoreographyOutput& ) noexcept {
				++static_cast<LocalCounter*>( ctx )->calls;
			}
		};
		LocalCounter counter{};
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		dir.bindDomain1Port( &LocalCounter::onD1, &counter );
		dir.beginTakeRecording();

		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		(void)dir.step( in );
		CHECK( counter.calls == 1u );

		dir.unbindDomainPort( AutomationDomain::ChoreographyAndTracks );
		dir.enableDomainPortPull( AutomationDomain::ChoreographyAndTracks );
		in.frameIndex = 1u;
		(void)dir.step( in );
		CHECK( counter.calls == 1u ); // Sink was nulled -> never invoked again!

		dir.initialize( baseCfg );
		dir.enableDomainPortPull( AutomationDomain::SyncPersistenceRemoteDag );
		in.frameIndex = 0u;
		(void)dir.step( in );
		CHECK( dir.domain12Output().takeRecordingActive == 0u );
		CHECK( dir.domain12Output().vmGasConsumedFrame == 0u );
	}

	// 14.7 [P1 #7 + P1 #8] dt=0.0 holds pupillary/ducker state; PID stable at dt=0.20s and recovers from +6 EV
	// sat
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		SidechainDuckerDesc sc{};
		sc.duckerId = 1u;
		sc.sidechainChannel = EffectChannelId::SpeechRms01;
		sc.targetParam = AutomationParamId::MusicStemMasterGain01;
		sc.blendMode = BlendMode::Multiply;
		sc.maxDuckOrBoostAmount = 0.65f;
		CHECK( dir.addSidechainDucker( sc ) != kInvalidAutomationHandle );

		DirectorFrameInput zeroDt{};
		zeroDt.dtSec = 0.0f;
		zeroDt.effects.ambientCornealLux = 50000.0f;
		zeroDt.effects.speechRms01 = 0.95f;
		(void)dir.step( zeroDt );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::PupilDiameterMm ), 4.75, 1e-4 );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::MusicStemMasterGain01 ), 1.0, 1e-4 );

		// PID numerical stability at dt = 0.20s (> 0.153s Euler limit)
		UniversalAutomationDirector pidBigDt{};
		pidBigDt.initialize( baseCfg );
		GoalSeekerDesc mg{};
		mg.seekerId = 1u;
		mg.kind = GoalSeekerKind::MiddleGrayExposurePid;
		CHECK( pidBigDt.addGoalSeeker( mg ) != kInvalidAutomationHandle );

		DirectorFrameInput bigIn{};
		bigIn.dtSec = 0.20f;
		bigIn.effects.subjectLuminanceNits = 72.0f;
		for ( uint32_t f = 0u; f < 25u; ++f ) {
			bigIn.frameIndex = f;
			(void)pidBigDt.step( bigIn );
		}
		const float evBig = pidBigDt.resolvedParam( AutomationParamId::CameraExposureBiasEv );
		CHECK_NEAR( ( 72.0f * std::exp2( evBig ) ) / 100.0f, 0.18, 0.005 );

		// PID recovery after +6.0 EV saturation
		UniversalAutomationDirector pidSat{};
		pidSat.initialize( baseCfg );
		CHECK( pidSat.addGoalSeeker( mg ) != kInvalidAutomationHandle );
		DirectorFrameInput satIn{};
		satIn.dtSec = 1.0f / 60.0f;
		satIn.effects.subjectLuminanceNits = 0.01f;
		for ( uint32_t f = 0u; f < 120u; ++f ) {
			satIn.frameIndex = f;
			(void)pidSat.step( satIn );
		}
		CHECK_NEAR( pidSat.resolvedParam( AutomationParamId::CameraExposureBiasEv ), 6.0, 1e-3 );
		satIn.effects.subjectLuminanceNits = 72.0f;
		for ( uint32_t f = 120u; f < 240u; ++f ) {
			satIn.frameIndex = f;
			(void)pidSat.step( satIn );
		}
		const float evRec = pidSat.resolvedParam( AutomationParamId::CameraExposureBiasEv );
		CHECK_NEAR( ( 72.0f * std::exp2( evRec ) ) / 100.0f, 0.18, 0.005 );
	}

	// 14.8 [P2 #13] 140 BPM @ 48 kHz beat phase has 0 discontinuity across beat 7 (sample 144000)
	{
		MusicalBeatBarClock clk{};
		clk.bpm = 140.0f;
		clk.sampleRateHz = 48000u;
		clk.beatsPerBar = 4u;
		clk.subdivisionsPerBeat = 4u;
		double prevTotal = -1.0;
		for ( uint64_t sp = 143998ull; sp <= 144002ull; ++sp ) {
			clk.samplePosition = sp;
			clk.recomputeDerived();
			const double curTotal = static_cast<double>( clk.totalBeats ) + clk.beatPhase01;
			if ( prevTotal >= 0.0 ) {
				CHECK( curTotal >= prevTotal );
				CHECK( ( curTotal - prevTotal ) < 0.001 );
			}
			if ( sp == 144000ull ) {
				CHECK( clk.totalBeats == 7ull );
				CHECK( clk.beatPhase01 <= 1e-9 );
			}
			prevTotal = curTotal;
		}
		clk.bpm = std::numeric_limits<float>::quiet_NaN();
		clk.recomputeDerived();
		CHECK( std::isfinite( clk.samplesPerBeatExact ) && std::isfinite( clk.beatPhase01 ) );
	}

	// 14.9 [P1 #10] Rollback restores remoteOverrides_ cleanly without leaking future overrides + checksum
	// coverage
	{
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		AbAutomationProfileSpec ab{};
		ab.mode = AbCompareMode::Crossfade;
		ab.blend01 = 0.25f;
		CHECK( ab.addProfileA( AutomationParamId::HeroSssScatterScale, 1.0f ) );
		CHECK( ab.addProfileB( AutomationParamId::HeroSssScatterScale, 2.0f ) );
		dir.setAbProfileSpec( ab );

		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		for ( uint32_t f = 0u; f < 5u; ++f ) {
			in.frameIndex = f;
			(void)dir.step( in );
		}
		AutomationRollbackSnapshot snap5{};
		dir.captureRollbackSnapshot( snap5 );

		// Inject future remote override, A/B blend change, and queued command
		RemoteShowControlCommand futureOv{};
		futureOv.kind = RemoteCommandKind::SetParamOverride;
		futureOv.param = AutomationParamId::LightingCctKelvin;
		futureOv.value = 2400.0f;
		futureOv.priority = 220;
		CHECK( dir.applyRemoteCommandImmediate( futureOv ) );
		RemoteShowControlCommand futureBlend{};
		futureBlend.kind = RemoteCommandKind::SetAbProfileBlend;
		futureBlend.value = 0.9f;
		CHECK( dir.applyRemoteCommandImmediate( futureBlend ) );
		CHECK( dir.enqueueRemoteCommand( futureOv ) );
		in.frameIndex = 5u;
		(void)dir.step( in );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::LightingCctKelvin ), 2400.0, 1e-3 );

		// Enqueue pending remote command & VM proposal right before rollback -> both MUST be cleared!
		CHECK( dir.enqueueRemoteCommand( futureOv ) );
		VmSignalProposal strayVm{};
		strayVm.capabilityMask = static_cast<uint32_t>( VmAutomationCap::WriteAutomationSignal );
		strayVm.gasCost = 20u;
		strayVm.param = AutomationParamId::SkyOzoneScale;
		strayVm.blendMode = BlendMode::Override;
		strayVm.value = 3.2f;
		CHECK( dir.submitVmProposal( strayVm ) == VmBridgeStatus::Ok );

		// Rollback to frame 5 -> future override, queued remote cmd, VM proposal & blend must NOT leak!
		CHECK( dir.restoreRollbackSnapshot( snap5 ) );
		dir.enableDomainPortPull( AutomationDomain::SyncPersistenceRemoteDag );
		in.frameIndex = 5u;
		(void)dir.step( in );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::LightingCctKelvin ), 5600.0, 1e-3 );
		CHECK_NEAR( dir.resolvedParam( AutomationParamId::SkyOzoneScale ), 1.0, 1e-3 );
		CHECK_NEAR( dir.abProfileSpec().blend01, 0.25, 1e-5 );
		CHECK( dir.domain12Output().vmGasConsumedFrame == 0u );

		// Checksum must detect mutations in previously unhashed fields
		AutomationRollbackSnapshot m1 = snap5;
		m1.clocks.shotTimeScale = 3.0f;
		CHECK( !dir.restoreRollbackSnapshot( m1 ) );
		AutomationRollbackSnapshot m2 = snap5;
		m2.goalSeekerStates[0].smoothedGpuMs = 99.0f;
		CHECK( !dir.restoreRollbackSnapshot( m2 ) );
		AutomationRollbackSnapshot m3 = snap5;
		m3.safetyState.initialized ^= 1u;
		CHECK( !dir.restoreRollbackSnapshot( m3 ) );
	}

	// 14.10 [P1 #11 + P2 #14/15/16] MasterCue lookahead/cut-flush/0s auto-follow, parser, TrackMarker &
	// persistence
	{
		// Quantized shot-scheduled hard-cut cue flushes ONCE at musical grid (no premature/double flush),
		// emits Flush & TransitionFramePacer in predictHorizon(), and 0s auto-follow fires with 0-frame delay.
		UniversalAutomationDirector dir{};
		dir.initialize( baseCfg );
		dir.configureMusicalClock( 120.0f, 48000u, 4u,
								   4u ); // 24000 samples/beat = 30 frames @ 800 samples/frame

		const std::array<MasterCueChannelTarget, 1> qT = {
			MasterCueChannelTarget{ AutomationParamId::MultiSensorSweep01, BlendMode::Override,
									CueEaseCurve::Step, 110, 0.0f, 0.0f, 0.8f },
		};
		MasterCueDesc qCue{};
		qCue.cueId = 7001u;
		qCue.quantizeGrid = QuantizeGrid::NextBeat;
		qCue.isHardCut = 1u;
		qCue.scheduledShotTimeSec = 0.1;
		qCue.targetFramePacerFps = 24.0f;
		qCue.autoFollowDelaySec = 0.0f;
		qCue.autoFollowNextCueId = 7002u;
		CHECK( dir.addMasterCue( qCue, qT ) != kInvalidAutomationHandle );

		const std::array<MasterCueChannelTarget, 1> fT = {
			MasterCueChannelTarget{ AutomationParamId::ExoticEmulsionBlend01, BlendMode::Override,
									CueEaseCurve::Step, 110, 0.0f, 0.0f, 0.9f },
		};
		MasterCueDesc fCue{};
		fCue.cueId = 7002u;
		fCue.quantizeGrid = QuantizeGrid::Immediate;
		CHECK( dir.addMasterCue( fCue, fT ) != kInvalidAutomationHandle );

		DirectorFrameInput in{};
		in.dtSec = 1.0f / 60.0f;
		in.explicitAudioSampleDelta = 800ull;
		uint32_t flushes = 0u;
		bool sawArmedFlushDir = false;
		bool sawArmedPacerDir = false;
		bool autoFollowSameFrame = false;
		for ( uint32_t f = 0u; f < 40u; ++f ) {
			in.frameIndex = f;
			const DirectorStepSummary sum = dir.step( in );
			if ( sum.cutFlushFrame != 0u ) {
				++flushes;
				CHECK( dir.clocks().musical.samplePosition == 24000ull );
				autoFollowSameFrame = ( dir.resolvedParam( AutomationParamId::ExoticEmulsionBlend01 ) > 0.85f );
			}
			if ( dir.clocks().shotTimelineSec > 0.12 && dir.clocks().musical.samplePosition < 24000ull ) {
				for ( const auto& d : dir.lastFrameHorizonDirectives() ) {
					if ( d.sourceCueId == 7001u && d.kind == PrefetchDirectiveKind::FlushTemporalAndGiHistory &&
						 d.executeThisFrame == 0u ) {
						sawArmedFlushDir = true;
					}
					if ( d.sourceCueId == 7001u && d.kind == PrefetchDirectiveKind::TransitionFramePacer &&
						 d.executeThisFrame == 0u ) {
						sawArmedPacerDir = true;
					}
				}
			}
		}
		CHECK( flushes == 1u );
		CHECK( sawArmedFlushDir );
		CHECK( sawArmedPacerDir );
		CHECK( autoFollowSameFrame );

		// t == 0.0 cue fires once on start; triggerMasterCue returns false when pool full
		UniversalAutomationDirectorConfig tinyCfg = baseCfg;
		tinyCfg.capacities.maxActiveMasterCues = 1u;
		UniversalAutomationDirector t0Dir{};
		t0Dir.initialize( tinyCfg );
		MasterCueDesc c0{};
		c0.cueId = 8100u;
		c0.scheduledShotTimeSec = 0.0;
		c0.isHardCut = 1u;
		CHECK( t0Dir.addMasterCue( c0, fT ) != kInvalidAutomationHandle );
		MasterCueDesc c1{};
		c1.cueId = 8101u;
		CHECK( t0Dir.addMasterCue( c1, fT ) != kInvalidAutomationHandle );

		DirectorFrameInput t0In{};
		t0In.dtSec = 1.0f / 60.0f;
		t0In.frameIndex = 5u; // non-zero initial frameIndex still catches t == 0.0!
		const DirectorStepSummary s0 = t0Dir.step( t0In );
		CHECK( s0.cutFlushFrame == 1u );
		t0In.frameIndex = 6u;
		const DirectorStepSummary s1 = t0Dir.step( t0In );
		CHECK( s1.cutFlushFrame == 0u );
		CHECK( !t0Dir.triggerMasterCue( 8101u ) ); // Pool capacity 1 is occupied by c0!

		// Explicit scrub-onto-cut flushes once; loop wraparound crossing (prev, dur] U [0, cur] fires cue
		{
			UniversalAutomationDirector scDir{};
			scDir.initialize( baseCfg );
			MasterCueDesc scrubCue{};
			scrubCue.cueId = 8200u;
			scrubCue.scheduledShotTimeSec = 5.0;
			scrubCue.isHardCut = 1u;
			CHECK( scDir.addMasterCue( scrubCue, fT ) != kInvalidAutomationHandle );
			scDir.setPlaybackMode( TimelinePlaybackMode::Paused );
			scDir.setShotTimeSec( 5.0 );
			DirectorFrameInput scIn{};
			scIn.dtSec = 1.0f / 60.0f;
			CHECK( scDir.step( scIn ).cutFlushFrame == 1u );
			scIn.frameIndex = 1u;
			CHECK( scDir.step( scIn ).cutFlushFrame == 0u );

			UniversalAutomationDirector lpDir{};
			lpDir.initialize( baseCfg );
			lpDir.setShotDurationSec( 1.0, true );
			MasterCueDesc wrapCue{};
			wrapCue.cueId = 8201u;
			wrapCue.scheduledShotTimeSec = 0.02;
			wrapCue.isHardCut = 1u;
			CHECK( lpDir.addMasterCue( wrapCue, fT ) != kInvalidAutomationHandle );
			lpDir.setShotTimeSec( 0.99 );
			lpDir.setPlaybackMode( TimelinePlaybackMode::Playing );
			DirectorFrameInput lpIn{};
			lpIn.dtSec = 0.05f; // 0.99 + 0.05 -> wraps to 0.04, crossing 0.02!
			CHECK( lpDir.step( lpIn ).cutFlushFrame == 1u );
		}

		// PupilDiameterMm widened traits [1.5, 9.0] + initial worldTimeOfDayHours=24.0 normalization
		{
			UniversalAutomationDirectorConfig widePupilCfg = baseCfg;
			widePupilCfg.pupillaryReflex.minDiameterMm = 1.5f;
			widePupilCfg.pupillaryReflex.maxDiameterMm = 9.0f;
			widePupilCfg.temporal.defaultWorldTimeOfDayHours = 24.0;
			UniversalAutomationDirector pDir{};
			pDir.initialize( widePupilCfg );
			CHECK_NEAR( pDir.clocks().worldTimeOfDayHours, 0.0, 1e-9 );
			DirectorFrameInput pIn{};
			pIn.dtSec = 0.1f;
			pIn.effects.ambientCornealLux = 1e6f;
			for ( uint32_t f = 0u; f < 30u; ++f ) {
				pIn.frameIndex = f;
				(void)pDir.step( pIn );
			}
			CHECK( pDir.resolvedParam( AutomationParamId::PupilDiameterMm ) < 1.8f );
			pIn.effects.ambientCornealLux = 0.0f;
			for ( uint32_t f = 30u; f < 130u; ++f ) {
				pIn.frameIndex = f;
				(void)pDir.step( pIn );
			}
			CHECK( pDir.resolvedParam( AutomationParamId::PupilDiameterMm ) > 8.5f );
		}

		// parseRemoteCommandText exact arity & +Inf float narrowing rejection
		RemoteShowControlCommand parsed{};
		CHECK( !UniversalAutomationDirector::parseRemoteCommandText( "SET_PARAM 12 1e300", parsed ) );
		CHECK( !UniversalAutomationDirector::parseRemoteCommandText( "SET_PARAM 12 3800.0 extra", parsed ) );
		CHECK( !UniversalAutomationDirector::parseRemoteCommandText( "CLEAR_OVERRIDES junk", parsed ) );
		CHECK( !UniversalAutomationDirector::parseRemoteCommandText( "FIRE_CUE 1 2", parsed ) );
		CHECK( UniversalAutomationDirector::parseRemoteCommandText( "CLEAR_OVERRIDES   \n", parsed ) );

		// importPersistenceDelta rejects NaN blackboard entry and tampered checksum
		AutomationPersistenceDelta badDelta{};
		dir.exportPersistenceDelta( badDelta );
		badDelta.blackboardCount = 1u;
		badDelta.blackboard[0] = PersistenceBlackboardEntry{ hashAutomationId64( "bad" ),
															 std::numeric_limits<float>::quiet_NaN(), 1u };
		badDelta.checksumFnv64 = 0ull;
		CHECK( !dir.importPersistenceDelta( badDelta ) );

		AutomationPersistenceDelta badSum{};
		dir.exportPersistenceDelta( badSum );
		badSum.savedWetness01 = 0.9f;
		CHECK( !dir.importPersistenceDelta( badSum ) );

		// TrackMarker hysteresis does not re-fire on immediate reverse crossing
		UniversalAutomationDirector mkDir{};
		mkDir.initialize( baseCfg );
		TrackMarkerDesc mk{};
		mk.markerId = 42u;
		mk.domain = TrackMarkerDomain::ArcLengthCm;
		mk.triggerOnForward = 1u;
		mk.triggerOnReverse = 1u;
		mk.oneShot = 0u;
		mk.triggerValue = 500.0;
		mk.hysteresis = 20.0;
		CHECK( mkDir.addTrackMarker( mk ) != kInvalidAutomationHandle );
		TriggerRuleDesc mkRule{};
		mkRule.ruleId = 42u;
		mkRule.eventKind = TriggerEventKind::OnTrackMarker;
		mkRule.sourceId = 42u;
		mkRule.conflictPolicy = TriggerConflictPolicy::BlendAdditive;
		mkRule.actionType = TriggerActionType::ParamEnvelope;
		mkRule.targetParam = AutomationParamId::VolumetricBeamIntensity01;
		mkRule.actionBlendMode = BlendMode::Additive;
		mkRule.targetValue = 0.5f;
		mkRule.attackSec = 0.0f;
		mkRule.holdSec = 0.5f;
		mkRule.releaseSec = 0.0f;
		CHECK( mkDir.addTriggerRule( mkRule ) != kInvalidAutomationHandle );

		DirectorFrameInput mkIn{};
		mkIn.dtSec = 1.0f / 60.0f;
		mkIn.trackArcLengthCm = 490.0;
		(void)mkDir.step( mkIn );
		mkIn.frameIndex = 1u;
		mkIn.trackArcLengthCm = 505.0; // Crosses forward -> fires once (0.5)
		(void)mkDir.step( mkIn );
		CHECK_NEAR( mkDir.resolvedParam( AutomationParamId::VolumetricBeamIntensity01 ), 0.5, 1e-4 );
		mkIn.frameIndex = 2u;
		mkIn.trackArcLengthCm = 470.0; // Crosses back past hysteresis -> rearms only, MUST NOT double-fire!
		(void)mkDir.step( mkIn );
		CHECK_NEAR( mkDir.resolvedParam( AutomationParamId::VolumetricBeamIntensity01 ), 0.5, 1e-4 );

		// Config bounds: allowed_capability_mask > 7 and cvd_mode=none with strength > 0 rejected
		{
			ConfigRegistry r1{};
			r1.setEngineOverrideJson( "Core/Automation/UniversalAutomationDirector",
									  R"({"vm_bridge":{"allowed_capability_mask":255}})" );
			const auto res1 = UniversalAutomationDirectorConfig::loadDefaultConfig( r1 );
			CHECK( !res1 && res1.error().code == ConfigErrorCode::RangeViolation );

			ConfigRegistry r2{};
			r2.setEngineOverrideJson(
				"Core/Automation/UniversalAutomationDirector",
				R"({"safety_governor":{"default_cvd_mode":"none","default_cvd_strength_01":0.5}})" );
			const auto res2 = UniversalAutomationDirectorConfig::loadDefaultConfig( r2 );
			CHECK( !res2 && res2.error().code == ConfigErrorCode::RangeViolation );
		}
	}

	std::cout << "[PASS] Suite 14: All 16 blind adversarial review P0/P1/P2 regressions verified\n";
}

} // namespace

int main() {
	@autoreleasepool {
		const UniversalAutomationDirectorConfig cfg = testMirroredConfigAndNegativeOverrides();
		testOptInZeroCostWhenDisabled( cfg );
		testFourPillarsStandaloneAndComposed( cfg );
		testBarQuantizedMasterCueAndAutoFollow( cfg );
		testPredictiveLookAheadHorizonAndCutFlush( cfg );
		testSidechainDucking( cfg );
		testClosedLoopGoalSeekers( cfg );
		testBlastFanOutAndPupillaryLightReflex( cfg );
		testAll12DomainPorts( cfg );
		testNonBypassableSafetyGovernor( cfg );
		testGgpoRollbackAndPersistenceDelta( cfg );
		testRemoteVmAbAndTakeCapture( cfg );
		testZeroAllocSteadyState500Frames( cfg );
		testAdversarialRegressionHardening( cfg );

		if ( gFailures != 0 ) {
			std::cerr << "\nUniversalAutomationDirectorTest FAILED with " << gFailures << " failure(s).\n";
			return 1;
		}
		std::cout << "\nALL 14 UniversalAutomationDirectorTest SUITES PASSED (0 failures).\n";
		return 0;
	}
}
