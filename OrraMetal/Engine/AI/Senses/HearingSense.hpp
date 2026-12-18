#pragma once

#include "Engine/AI/Senses/SensoryCommon.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <type_traits>
#include <vector>

#if defined( __ARM_NEON ) && defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::ai::senses {

// ============================================================================
// Independent Composable Hearing Sense (Multi-Band + Binaural ITD/ILD + Masking)
//
// - 5 physically calibrated frequency bands:
//     0: Sub-bass (10-80 Hz)     1: Low-mid (80-500 Hz)
//     2: Mid (500-4000 Hz)       3: High (4-20 kHz)
//     4: Ultrasonic (20-80 kHz — 45 kHz+ cues for rodents/hounds!)
// - Band-specific psychoacoustic masking: rain/wind noise floors + concurrent
//   loud events (thunder, water roar, blasts) mask overlapping & adjacent bands.
// - Binaural ITD/ILD localization uncertainty cone that widens cleanly with
//   reverberation, wall occlusion, portal diffraction, and multi-bounce paths.
// - Temporary threshold shift (TTS) & overload impulse from thunderclap/flashbang.
// - 4-wide ARM64 NEON + 18-core AllCoreTeam evaluation, 0 steady-state allocs,
//   bitwise 1T == 18T determinism.
// ============================================================================

inline constexpr size_t kHearingBandCount = 5u;

enum HearingBand : uint8_t {
	kBandSubBass = 0u,	  // 10 - 80 Hz
	kBandLowMid = 1u,	  // 80 - 500 Hz
	kBandMid = 2u,		  // 500 - 4000 Hz
	kBandHigh = 3u,		  // 4000 - 20000 Hz
	kBandUltrasonic = 4u, // 20000 - 80000 Hz (45 kHz+)
};

struct HearingSenseConfig {
	uint32_t maxListeners = 512u;
	uint32_t maxEventsPerTick = 512u;
	std::array<float, kHearingBandCount> rainBandNoiseDb{ 30.0f, 42.0f, 50.0f, 52.0f, 6.0f };
	std::array<float, kHearingBandCount> windBandNoiseDb{ 48.0f, 42.0f, 32.0f, 24.0f, 4.0f };
	std::array<float, kHearingBandCount> airAbsorptionDbPerM{ 0.002f, 0.008f, 0.025f, 0.090f, 0.350f };
	float upwardMaskingOffsetDb = 12.0f;
	float downwardMaskingOffsetDb = 22.0f;
	float reverbConeWidenRad = 0.75f;
	float bounceConeWidenRad = 0.28f;
	float occlusionConeWidenPerDb = 0.015f;
	float diffractionConeWidenPerDb = 0.020f;
	float minSnrDb = 2.0f;
	float snrFullScaleDb = 36.0f;
	uint32_t parallelMinListeners = 32u;

	[[nodiscard]] static engine::core::ConfigResult<HearingSenseConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		HearingSenseConfig cfg{};
		cfg.maxListeners = r.requireUint( "max_listeners", 1u, 1048576u );
		cfg.maxEventsPerTick = r.requireUint( "max_events_per_tick", 1u, 65536u );
		r.requireFloatArray( "rain_band_noise_db", cfg.rainBandNoiseDb, 0.0f, 100.0f );
		r.requireFloatArray( "wind_band_noise_db", cfg.windBandNoiseDb, 0.0f, 100.0f );
		r.requireFloatArray( "air_absorption_db_per_m", cfg.airAbsorptionDbPerM, 0.0f, 5.0f );
		cfg.upwardMaskingOffsetDb = r.requireFloat( "upward_masking_offset_db", 0.0f, 60.0f );
		cfg.downwardMaskingOffsetDb = r.requireFloat( "downward_masking_offset_db", 0.0f, 60.0f );
		cfg.reverbConeWidenRad = r.requireFloat( "reverb_cone_widen_rad", 0.0f, 3.14f );
		cfg.bounceConeWidenRad = r.requireFloat( "bounce_cone_widen_rad", 0.0f, 2.0f );
		cfg.occlusionConeWidenPerDb = r.requireFloat( "occlusion_cone_widen_per_db", 0.0f, 0.5f );
		cfg.diffractionConeWidenPerDb = r.requireFloat( "diffraction_cone_widen_per_db", 0.0f, 0.5f );
		cfg.minSnrDb = r.requireFloat( "min_snr_db", 0.0f, 30.0f );
		cfg.snrFullScaleDb = r.requireFloat( "snr_full_scale_db", 5.0f, 90.0f );
		cfg.parallelMinListeners = r.requireUint( "parallel_min_listeners", 1u, 65536u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<HearingSenseConfig>( std::move( st ).error() );
		return engine::core::configOk<HearingSenseConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const HearingSenseConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<HearingSenseConfig>( "AI/Senses/HearingSense" );
	}
};

// Shared immutable species auditory Resource (deduplicated once per species).
struct HearingProfile {
	// Per-band minimum audible threshold (dB SPL): higher = less sensitive in that band.
	std::array<float, kHearingBandCount> bandThresholdDb{ 42.0f, 26.0f, 18.0f, 24.0f, 125.0f };
	std::array<float, kHearingBandCount> bandWeight{ 0.70f, 0.90f, 1.00f, 0.95f, 0.0f };
	float maxRangeM = 55.0f;
	float binauralBaselineConeRad = 0.12f; // Free-field ITD/ILD angular precision (~7 deg human)
	float headWidthM = 0.17f;			   // Inter-aural baseline (0 => monaural tripwire!)
	float overloadThresholdDb = 108.0f;	   // Thunderclap/flashbang acoustic overload threshold
	float ttsRecoveryDbPerSec = 10.0f;	   // Temporary threshold shift recovery speed
	float gainScale = 1.0f;

	static constexpr HearingProfile humanGuard() noexcept { return HearingProfile{}; }

	static constexpr HearingProfile foragingRodent() noexcept {
		HearingProfile p{};
		p.bandThresholdDb = { 54.0f, 36.0f, 24.0f, 18.0f, 12.0f }; // Peak ultrasonic 45 kHz+ acuity!
		p.bandWeight = { 0.55f, 0.75f, 0.95f, 1.05f, 1.25f };
		p.maxRangeM = 38.0f;
		p.binauralBaselineConeRad = 0.14f;
		p.headWidthM = 0.032f;
		p.overloadThresholdDb = 104.0f;
		return p;
	}

	static constexpr HearingProfile houndPredator() noexcept {
		HearingProfile p{};
		p.bandThresholdDb = { 38.0f, 22.0f, 12.0f, 10.0f, 14.0f };
		p.bandWeight = { 0.80f, 0.95f, 1.05f, 1.15f, 1.15f };
		p.maxRangeM = 75.0f;
		p.binauralBaselineConeRad = 0.08f; // Mobile pinnae sharpen localization!
		p.headWidthM = 0.13f;
		p.overloadThresholdDb = 105.0f;
		return p;
	}

	static constexpr HearingProfile blindSubterranean() noexcept {
		HearingProfile p{};
		p.bandThresholdDb = { 24.0f, 14.0f, 10.0f, 12.0f, 16.0f };
		p.bandWeight = { 1.15f, 1.10f, 1.15f, 1.10f, 1.05f };
		p.maxRangeM = 65.0f;
		p.binauralBaselineConeRad = 0.07f;
		p.headWidthM = 0.18f;
		p.overloadThresholdDb = 100.0f;
		return p;
	}

	static constexpr HearingProfile acousticTripwire() noexcept {
		HearingProfile p{};
		p.bandThresholdDb = { 32.0f, 24.0f, 20.0f, 24.0f, 80.0f };
		p.bandWeight = { 1.0f, 1.0f, 1.0f, 0.9f, 0.0f };
		p.maxRangeM = 25.0f;
		p.binauralBaselineConeRad = kSensoryPi; // Monaural sensor: omnidirectional trigger only
		p.headWidthM = 0.0f;
		p.overloadThresholdDb = 135.0f;
		return p;
	}
};

// Compact 68-byte per-entity Hearing component (0 B paid when unattached!).
struct HearingSenseComponent {
	using Traits = engine::ecs::TraitsList<SensoryReceiverTrait, HearingSenseTrait>;
	using Handles = engine::ecs::Messages<QuerySensoryStatusMsg>;

	static constexpr uint16_t kFlagEnabled = 1u << 0u;
	static constexpr uint16_t kFlagHeardThisTick = 1u << 1u;
	static constexpr uint16_t kFlagOverloaded = 1u << 2u;
	static constexpr uint16_t kFlagDiffracted = 1u << 3u;

	uint16_t profileIdx = 0u;				   //  2 B
	uint16_t flags = kFlagEnabled;			   //  2 B
	float tempThresholdShiftDb = 0.0f;		   //  4 B (TTS from thunderclap/blast)
	Entity primarySource{};					   //  8 B
	float estimatedPos[3]{ 0.0f, 0.0f, 0.0f }; // 12 B
	float bearing[3]{ 1.0f, 0.0f, 0.0f };	   // 12 B
	float uncertaintyConeRad = 0.0f;		   //  4 B
	float uncertaintyRadiusM = 0.0f;		   //  4 B
	float receivedSnrDb = 0.0f;				   //  4 B
	float intensity = 0.0f;					   //  4 B
	float confidence = 0.0f;				   //  4 B
	float lastHeardTimeSec = -1.0f;			   //  4 B
	uint16_t semanticTag = 0u;				   //  2 B
	uint8_t dominantBand = kBandMid;		   //  1 B
	uint8_t bounceCount = 0u;				   //  1 B

	[[nodiscard]] bool isEnabled() const noexcept { return ( flags & kFlagEnabled ) != 0u; }
	[[nodiscard]] bool heardThisTick() const noexcept { return ( flags & kFlagHeardThisTick ) != 0u; }
	[[nodiscard]] bool isOverloaded() const noexcept { return ( flags & kFlagOverloaded ) != 0u; }
	[[nodiscard]] bool wasDiffracted() const noexcept { return ( flags & kFlagDiffracted ) != 0u; }
	[[nodiscard]] V3 estimatedPosM() const noexcept {
		return V3{ estimatedPos[0], estimatedPos[1], estimatedPos[2] };
	}
	[[nodiscard]] V3 bearingDir() const noexcept { return V3{ bearing[0], bearing[1], bearing[2] }; }

	[[nodiscard]] auto receive( const QuerySensoryStatusMsg&, const SensoryStatusSummary& prior ) const {
		SensoryStatusSummary next = prior;
		next.attachedModalityMask |= kModalityBitHearing;
		if ( heardThisTick() ) {
			next.activeStimulusMask |= kModalityBitHearing;
			if ( confidence > next.peakConfidence ||
				 ( confidence == next.peakConfidence && intensity > next.peakIntensity ) ) {
				next.peakIntensity = intensity;
				next.peakConfidence = confidence;
				next.dominantModality = SenseModality::Hearing;
			}
		}
		return engine::fx::succeed<engine::fx::Never, SensoryQueryServices>( next );
	}
};
static_assert( sizeof( HearingSenseComponent ) == 68u );
static_assert( std::is_trivially_copyable_v<HearingSenseComponent> );

// Multi-band, portal/diffraction-aware acoustic stimulus event.
struct AcousticEvent {
	Entity sourceEntity{};
	V3 sourcePosM{ 0.0f, 0.0f, 0.0f };
	V3 apparentEntryPosM{ 0.0f, 0.0f, 0.0f }; // Portal/reflection entry point (equals sourcePosM when direct)
	std::array<float, kHearingBandCount> bandSplAt1mDb{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	float pathLengthM = 0.0f; // Optional explicit multi-bounce path length (0 => Euclidean distance)
	float maxRangeM = 50.0f;
	float occlusionDb = 0.0f;		// Wall/material transmission loss
	float diffractionLossDb = 0.0f; // Edge/portal diffraction loss
	float reverbRatio01 = 0.0f;		// 0=dry anechoic, 1=diffuse reverberant hall
	uint16_t teamId = 0u;
	uint16_t semanticTag = toTagU16( SensoryTag::Footstep );
	uint8_t bounceCount = 0u; // 0=direct, >=1=reflected or portal diffracted
	uint8_t isMasker = 0u;	  // 1=ambient/loud masker (thunder, waterfall, roar)
	uint16_t pad = 0u;

	static AcousticEvent makeFootstep( Entity src, V3 posM, float baseSplDb = 58.0f,
									   uint16_t team = 0u ) noexcept {
		AcousticEvent ev{};
		ev.sourceEntity = src;
		ev.sourcePosM = posM;
		ev.apparentEntryPosM = posM;
		ev.bandSplAt1mDb = { baseSplDb - 4.0f, baseSplDb - 2.0f, baseSplDb, baseSplDb - 10.0f, 0.0f };
		ev.maxRangeM = 30.0f;
		ev.teamId = team;
		ev.semanticTag = toTagU16( SensoryTag::Footstep );
		return ev;
	}

	static AcousticEvent makeRustle( Entity src, V3 posM, float baseSplDb = 52.0f,
									 uint16_t team = 0u ) noexcept {
		AcousticEvent ev{};
		ev.sourceEntity = src;
		ev.sourcePosM = posM;
		ev.apparentEntryPosM = posM;
		ev.bandSplAt1mDb = { 0.0f, baseSplDb - 14.0f, baseSplDb - 4.0f, baseSplDb, baseSplDb - 18.0f };
		ev.maxRangeM = 25.0f;
		ev.teamId = team;
		ev.semanticTag = toTagU16( SensoryTag::Rustle );
		return ev;
	}

	static AcousticEvent makeUltrasonicCue( Entity src, V3 posM, float spl45kHzDb = 66.0f,
											uint16_t team = 0u ) noexcept {
		AcousticEvent ev{};
		ev.sourceEntity = src;
		ev.sourcePosM = posM;
		ev.apparentEntryPosM = posM;
		ev.bandSplAt1mDb = { 0.0f, 0.0f, 0.0f, 8.0f, spl45kHzDb };
		ev.maxRangeM = 35.0f;
		ev.teamId = team;
		ev.semanticTag = toTagU16( SensoryTag::UltrasonicCue );
		return ev;
	}

	static AcousticEvent makeThunderclap( Entity src, V3 posM, float peakSplDb = 128.0f ) noexcept {
		AcousticEvent ev{};
		ev.sourceEntity = src;
		ev.sourcePosM = posM;
		ev.apparentEntryPosM = posM;
		ev.bandSplAt1mDb = { peakSplDb, peakSplDb - 4.0f, peakSplDb - 12.0f, peakSplDb - 26.0f, 0.0f };
		ev.maxRangeM = 200.0f;
		ev.reverbRatio01 = 0.55f;
		ev.teamId = 0xFFFFu;
		ev.semanticTag = toTagU16( SensoryTag::Thunder );
		ev.isMasker = 1u;
		return ev;
	}

	static AcousticEvent makePortalDiffracted( Entity src, V3 truePosM, V3 portalPosM, float totalPathM,
											   float baseSplDb, float diffractionLossDb, float reverb01,
											   uint8_t bounces, uint16_t tag, uint16_t team = 0u ) noexcept {
		AcousticEvent ev{};
		ev.sourceEntity = src;
		ev.sourcePosM = truePosM;
		ev.apparentEntryPosM = portalPosM;
		ev.bandSplAt1mDb = { baseSplDb - 3.0f, baseSplDb, baseSplDb - 2.0f, baseSplDb - 10.0f, 0.0f };
		ev.pathLengthM = totalPathM;
		ev.maxRangeM = 60.0f;
		ev.diffractionLossDb = diffractionLossDb;
		ev.reverbRatio01 = reverb01;
		ev.bounceCount = bounces;
		ev.teamId = team;
		ev.semanticTag = tag;
		return ev;
	}
};

struct HearingDeliveryStats {
	uint32_t lastSubmitAccepted = 0u;
	uint32_t lastSubmitRejectedSaturation = 0u;
	uint32_t lastSubmitRejectedInvalid = 0u;
	uint32_t lastObservationsEmitted = 0u;
	uint32_t lastObservationsDroppedSaturation = 0u;
	uint32_t lastPublishedCount = 0u;
	uint32_t lastPublishFailures = 0u;
	uint32_t lastPublishSaturationFailures = 0u;
	uint32_t lastPublishUnregisteredFailures = 0u;
	uint32_t pendingPublishCount = 0u;
	uint32_t lastPendingPublishOverflow = 0u;
	uint64_t totalPublishFailures = 0ull;
	uint64_t totalPublishSaturationFailures = 0ull;
	uint64_t totalSubmitRejectedSaturation = 0ull;
	uint64_t totalSubmitRejectedInvalid = 0ull;
	uint64_t totalPendingPublishOverflow = 0ull;
};

class HearingSenseSystem {
	struct ListenerWork {
		Entity entity{};
		SensoryPoseComponent pose{};
		HearingSenseComponent comp{};
		SensoryObservation primaryObs{};
		SensoryObservation overloadObs{};
		uint8_t hasOverloadObs = 0u;
		uint8_t pad[3]{};
	};

	struct PendingPublish {
		engine::events::SimTimeNs simTimeNs = 0u;
		engine::events::DomainId domain = engine::events::kGlobalDomain;
		uint16_t localOrder = 0u;
		uint32_t pad = 0u;
		Entity target{};
		SensoryObservation obs{};
	};

	HearingSenseConfig cfg_{};
	std::vector<HearingProfile> profiles_{};
	std::vector<ListenerWork> work_{};
	size_t workCount_ = 0u;

	std::vector<AcousticEvent> events_{};
	size_t eventCount_ = 0u;
	alignas( 16 ) std::vector<float> evPosX_{};
	alignas( 16 ) std::vector<float> evPosY_{};
	alignas( 16 ) std::vector<float> evPosZ_{};
	alignas( 16 ) std::vector<float> evMaxRangeSq_{};

	ObservationStream observations_{};
	std::vector<PendingPublish> pendingPublish_{};
	size_t pendingPublishCount_ = 0u;
	HearingDeliveryStats stats_{};

	void recordPublishError( engine::events::EventError err ) noexcept {
		++stats_.lastPublishFailures;
		++stats_.totalPublishFailures;
		if ( err == engine::events::EventError::StagingOverflow ) {
			++stats_.lastPublishSaturationFailures;
			++stats_.totalPublishSaturationFailures;
		} else if ( err == engine::events::EventError::ChannelUnregistered ) {
			++stats_.lastPublishUnregisteredFailures;
		}
	}

	void enqueuePendingPublish( const PendingPublish& item ) noexcept {
		if ( pendingPublishCount_ < pendingPublish_.size() ) {
			pendingPublish_[pendingPublishCount_++] = item;
		} else {
			++stats_.lastPendingPublishOverflow;
			++stats_.totalPendingPublishOverflow;
		}
		stats_.pendingPublishCount = static_cast<uint32_t>( pendingPublishCount_ );
	}

	static bool isFiniteV3( V3 v ) noexcept {
		return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
	}

	static float dbPowerSum( float aDb, float bDb ) noexcept {
		if ( aDb <= -80.0f )
			return bDb;
		if ( bDb <= -80.0f )
			return aDb;
		const float hi = std::max( aDb, bDb );
		const float lo = std::min( aDb, bDb );
		return hi + 10.0f * std::log10( 1.0f + std::pow( 10.0f, ( lo - hi ) * 0.1f ) );
	}

	void syncEventSoA() noexcept {
		const size_t n = eventCount_;
		const size_t padded = ( n + 3u ) & ~size_t( 3u );
		for ( size_t i = 0u; i < n; ++i ) {
			const auto& e = events_[i];
			evPosX_[i] = e.apparentEntryPosM.x;
			evPosY_[i] = e.apparentEntryPosM.y;
			evPosZ_[i] = e.apparentEntryPosM.z;
			evMaxRangeSq_[i] = e.maxRangeM * e.maxRangeM;
		}
		for ( size_t i = n; i < padded; ++i ) {
			evPosX_[i] = 1e9f;
			evPosY_[i] = 1e9f;
			evPosZ_[i] = 1e9f;
			evMaxRangeSq_[i] = 0.0f;
		}
	}

	void evaluateListener( size_t idx, float dtSec, const SensoryEnvironment& env ) noexcept {
		auto& w = work_[idx];
		auto& comp = w.comp;
		w.primaryObs = SensoryObservation{};
		w.overloadObs = SensoryObservation{};
		w.hasOverloadObs = 0u;

		comp.flags = static_cast<uint16_t>( comp.flags & HearingSenseComponent::kFlagEnabled );
		if ( !comp.isEnabled() || comp.profileIdx >= profiles_.size() )
			return;

		const HearingProfile& prof = profiles_[comp.profileIdx];

		// Recover temporary threshold shift (TTS)
		comp.tempThresholdShiftDb =
			std::max( 0.0f, comp.tempThresholdShiftDb - prof.ttsRecoveryDbPerSec * dtSec );

		const V3 earPos = w.pose.positionM();
		const V3 fwd = detail::safeNormalize3( w.pose.forwardDir() );
		const float windSpeed = std::sqrt( env.windVelocityMps.x * env.windVelocityMps.x +
										   env.windVelocityMps.y * env.windVelocityMps.y +
										   env.windVelocityMps.z * env.windVelocityMps.z );
		const float wind01 = detail::clamp01( windSpeed / 18.0f );
		const float rain01 = detail::clamp01( env.rainIntensity01 );

		// 1. Compute band-specific ambient + weather noise floor (dB SPL)
		std::array<float, kHearingBandCount> bandNoiseDb{};
		for ( size_t b = 0u; b < kHearingBandCount; ++b ) {
			float floorDb = env.ambientNoiseFloorDb;
			if ( b == kBandUltrasonic )
				floorDb = std::min( floorDb, 8.0f ); // Quiet ultrasonic ambient baseline
			if ( rain01 > 0.0f )
				floorDb = dbPowerSum( floorDb, cfg_.rainBandNoiseDb[b] +
												   20.0f * std::log10( std::max( 0.05f, rain01 ) ) );
			if ( wind01 > 0.0f )
				floorDb = dbPowerSum( floorDb, cfg_.windBandNoiseDb[b] +
												   20.0f * std::log10( std::max( 0.05f, wind01 ) ) );
			bandNoiseDb[b] = floorDb;
		}

		// Accumulate dynamic energetic maskers from concurrent loud events in linear power space
		// so each candidate event's own contribution can be subtracted (preventing self-masking!).
		std::array<double, kHearingBandCount> ambientLinPower{};
		std::array<double, kHearingBandCount> maskerLinPower{};
		for ( size_t b = 0u; b < kHearingBandCount; ++b ) {
			ambientLinPower[b] = std::pow( 10.0, double( bandNoiseDb[b] ) * 0.1 );
			maskerLinPower[b] = ambientLinPower[b];
		}
		float peakReceivedAnyDb = 0.0f;
		Entity overloadSrc{};
		V3 overloadPos = earPos;

		auto computeEventReceivedBands = [&]( const AcousticEvent& ev, float distM,
											  std::array<float, kHearingBandCount>& outDb ) noexcept {
			const float propDist = ( ev.pathLengthM > 0.0f ) ? std::max( ev.pathLengthM, distM ) : distM;
			const float spreadDb = 20.0f * std::log10( std::max( 1.0f, propDist ) );
			for ( size_t b = 0u; b < kHearingBandCount; ++b ) {
				if ( ev.bandSplAt1mDb[b] <= 1.0f ) {
					outDb[b] = -100.0f;
					continue;
				}
				// High frequencies suffer stronger wall occlusion & air absorption
				const float freqOccScale = 0.65f + 0.20f * static_cast<float>( b );
				const float airLoss = cfg_.airAbsorptionDbPerM[b] * propDist;
				outDb[b] = ev.bandSplAt1mDb[b] - spreadDb - airLoss - ev.occlusionDb * freqOccScale -
						   ev.diffractionLossDb;
			}
		};

		auto addEventMaskerContribution = [&]( const AcousticEvent& ev,
											   const std::array<float, kHearingBandCount>& recDb,
											   std::array<double, kHearingBandCount>& dstPower ) noexcept {
			for ( size_t b = 0u; b < kHearingBandCount; ++b ) {
				if ( ( ev.isMasker || recDb[b] > 78.0f ) && recDb[b] > -50.0f ) {
					dstPower[b] += std::pow( 10.0, double( recDb[b] ) * 0.1 );
					// Psychoacoustic upward & downward spread of masking into adjacent bands
					if ( b + 1u < kHearingBandCount )
						dstPower[b + 1u] +=
							std::pow( 10.0, double( recDb[b] - cfg_.upwardMaskingOffsetDb ) * 0.1 );
					if ( b > 0u )
						dstPower[b - 1u] +=
							std::pow( 10.0, double( recDb[b] - cfg_.downwardMaskingOffsetDb ) * 0.1 );
				}
			}
		};

		// First pass: accumulate concurrent maskers & check acoustic overload (thunderclap / flashbang)
		for ( size_t eIdx = 0u; eIdx < eventCount_; ++eIdx ) {
			const auto& ev = events_[eIdx];
			const V3 diff = ev.apparentEntryPosM - earPos;
			const float dSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
			const float maxR = std::min( ev.maxRangeM, prof.maxRangeM * 3.5f );
			if ( dSq > maxR * maxR )
				continue;
			const float distM = std::sqrt( std::max( 0.01f, dSq ) );
			std::array<float, kHearingBandCount> recDb{};
			computeEventReceivedBands( ev, distM, recDb );

			float evPeak = -100.0f;
			for ( size_t b = 0u; b < kHearingBandCount; ++b )
				evPeak = std::max( evPeak, recDb[b] );
			addEventMaskerContribution( ev, recDb, maskerLinPower );
			if ( evPeak > peakReceivedAnyDb ) {
				peakReceivedAnyDb = evPeak;
				overloadSrc = ev.sourceEntity;
				overloadPos = ev.apparentEntryPosM;
			}
		}

		// Acoustic overload / temporary threshold shift (TTS) check
		if ( peakReceivedAnyDb >= prof.overloadThresholdDb ) {
			const float excessDb = peakReceivedAnyDb - prof.overloadThresholdDb;
			comp.tempThresholdShiftDb =
				std::min( 45.0f, std::max( comp.tempThresholdShiftDb, 12.0f + excessDb * 0.8f ) );
			comp.flags |= HearingSenseComponent::kFlagOverloaded;

			SensoryObservation ov{};
			ov.observerEntity = w.entity;
			ov.sourceEntity = overloadSrc;
			ov.setEstimatedPos( overloadPos );
			ov.setBearing( detail::safeNormalize3( overloadPos - earPos, fwd ) );
			ov.uncertaintyRadiusM = 6.0f;
			ov.intensity = detail::clamp01( 0.65f + excessDb / 30.0f );
			ov.confidence = detail::clamp01( 0.70f + excessDb / 30.0f );
			ov.timestampSec = env.simTimeSec;
			ov.chemicalOrSemanticTag = toTagU16( SensoryTag::Thunder );
			ov.modality = SenseModality::Hearing;
			ov.subChannel = kBandSubBass;
			ov.flags = SensoryObservation::kFlagValid | SensoryObservation::kFlagOverload |
					   SensoryObservation::kFlagThreat;
			w.overloadObs = ov;
			w.hasOverloadObs = 1u;
		}

		// Second pass: NEON-accelerated candidate culling + band SNR + binaural ITD/ILD localization
		float bestScore = 0.0f;
		float bestSnrDb = 0.0f;
		float bestConeRad = kSensoryPi;
		float bestUncM = 0.0f;
		uint8_t bestBand = kBandMid;
		const AcousticEvent* bestEvent = nullptr;
		V3 bestBearing = fwd;

		const float ox = earPos.x;
		const float oy = earPos.y;
		const float oz = earPos.z;
		const float listenerBroadRange = prof.maxRangeM * 3.5f;
		const float listenerMaxRangeSq = listenerBroadRange * listenerBroadRange;

		auto evalScalarEvent = [&]( size_t eIdx ) noexcept {
			const auto& ev = events_[eIdx];
			if ( ev.sourceEntity == w.entity )
				return;
			if ( ev.teamId != 0xFFFFu && ev.teamId == w.pose.teamId && ev.teamId != 0u )
				return;

			const float dx = evPosX_[eIdx] - ox;
			const float dy = evPosY_[eIdx] - oy;
			const float dz = evPosZ_[eIdx] - oz;
			const float dSq = dx * dx + dy * dy + dz * dz;
			const float maxR = ev.isMasker ? std::min( ev.maxRangeM, listenerBroadRange )
										   : std::min( ev.maxRangeM, prof.maxRangeM );
			if ( dSq > maxR * maxR )
				return;

			const float distM = std::sqrt( std::max( 0.01f, dSq ) );
			std::array<float, kHearingBandCount> recDb{};
			computeEventReceivedBands( ev, distM, recDb );

			// Subtract this event's own energetic masking power so no loud cue (masker or non-masker)
			// can ever mask itself, while still feeling all OTHER concurrent maskers!
			std::array<double, kHearingBandCount> selfMaskPower{};
			addEventMaskerContribution( ev, recDb, selfMaskPower );
			std::array<float, kHearingBandCount> maskFloor{};
			for ( size_t b = 0u; b < kHearingBandCount; ++b ) {
				const double otherPower = std::max( ambientLinPower[b], maskerLinPower[b] - selfMaskPower[b] );
				maskFloor[b] = static_cast<float>( 10.0 * std::log10( std::max( 1e-12, otherPower ) ) );
			}

			float maxBandWeightedSnr = 0.0f;
			float rawBestSnr = -100.0f;
			uint8_t winBand = kBandMid;
			for ( size_t b = 0u; b < kHearingBandCount; ++b ) {
				if ( prof.bandWeight[b] <= 0.0f || recDb[b] <= -50.0f )
					continue;
				const float effThreshold =
					std::max( prof.bandThresholdDb[b] + comp.tempThresholdShiftDb, maskFloor[b] );
				const float snr = recDb[b] - effThreshold;
				if ( snr >= cfg_.minSnrDb ) {
					const float weighted = snr * prof.bandWeight[b];
					if ( weighted > maxBandWeightedSnr ) {
						maxBandWeightedSnr = weighted;
						rawBestSnr = snr;
						winBand = static_cast<uint8_t>( b );
					}
				}
			}
			if ( maxBandWeightedSnr <= 0.0f )
				return;

			const float score = maxBandWeightedSnr * prof.gainScale;
			if ( score > bestScore ) {
				bestScore = score;
				bestSnrDb = rawBestSnr;
				bestBand = winBand;
				bestEvent = &ev;
				bestBearing = detail::safeNormalize3( V3{ dx, dy, dz }, fwd );

				// Binaural ITD/ILD localization cone calculation
				if ( prof.headWidthM <= 1e-4f ) {
					bestConeRad = kSensoryPi;
					bestUncM = std::max( 1.0f, distM );
				} else {
					const float snrFactor = 1.0f + 6.0f / std::max( 2.0f, rawBestSnr );
					// ITD dominates low bands (<1.5 kHz), ILD dominates high bands; wider pinnae/head sharpens
					// both
					const float headScale =
						std::clamp( 0.17f / std::max( 0.025f, prof.headWidthM ), 0.75f, 1.35f );
					const float cone =
						prof.binauralBaselineConeRad * snrFactor * ( 0.65f + 0.35f * headScale ) +
						cfg_.reverbConeWidenRad * detail::clamp01( ev.reverbRatio01 ) +
						cfg_.bounceConeWidenRad * static_cast<float>( ev.bounceCount ) +
						cfg_.occlusionConeWidenPerDb * std::max( 0.0f, ev.occlusionDb ) +
						cfg_.diffractionConeWidenPerDb * std::max( 0.0f, ev.diffractionLossDb );
					bestConeRad = std::clamp( cone, prof.binauralBaselineConeRad, kSensoryPi );
					const float sinCone = ( bestConeRad >= kSensoryPi * 0.5f ) ? 1.0f : std::sin( bestConeRad );
					bestUncM =
						std::max( 0.15f, distM * sinCone + 0.35f * static_cast<float>( ev.bounceCount ) );
				}
			}
		};

#if defined( __ARM_NEON ) && defined( __aarch64__ )
		static constexpr uint32_t kLaneBits[4] = { 1u, 2u, 4u, 8u };
		const uint32x4_t vLaneBits = vld1q_u32( kLaneBits );
		const float32x4_t vOx = vdupq_n_f32( ox );
		const float32x4_t vOy = vdupq_n_f32( oy );
		const float32x4_t vOz = vdupq_n_f32( oz );
		const float32x4_t vListenerMaxSq = vdupq_n_f32( listenerMaxRangeSq );

		size_t eIdx = 0u;
		for ( ; eIdx + 4u <= eventCount_; eIdx += 4u ) {
			const float32x4_t dx = vsubq_f32( vld1q_f32( evPosX_.data() + eIdx ), vOx );
			const float32x4_t dy = vsubq_f32( vld1q_f32( evPosY_.data() + eIdx ), vOy );
			const float32x4_t dz = vsubq_f32( vld1q_f32( evPosZ_.data() + eIdx ), vOz );
			const float32x4_t dSq = vmlaq_f32( vmlaq_f32( vmulq_f32( dx, dx ), dy, dy ), dz, dz );
			const float32x4_t capSq = vminq_f32( vListenerMaxSq, vld1q_f32( evMaxRangeSq_.data() + eIdx ) );
			const uint32x4_t pass = vcleq_f32( dSq, capSq );
			uint32_t mask = vaddvq_u32( vandq_u32( pass, vLaneBits ) );
			while ( mask ) {
				const uint32_t lane = static_cast<uint32_t>( std::countr_zero( mask ) );
				mask &= mask - 1u;
				evalScalarEvent( eIdx + lane );
			}
		}
		for ( ; eIdx < eventCount_; ++eIdx )
			evalScalarEvent( eIdx );
#else
		(void)listenerMaxRangeSq;
		for ( size_t eIdx = 0u; eIdx < eventCount_; ++eIdx )
			evalScalarEvent( eIdx );
#endif

		if ( bestEvent == nullptr ) {
			comp.receivedSnrDb = 0.0f;
			comp.intensity = 0.0f;
			comp.confidence = 0.0f;
			comp.semanticTag = toTagU16( SensoryTag::None );
			return;
		}

		const float intensity = detail::clamp01( bestScore / std::max( 1.0f, cfg_.snrFullScaleDb ) );
		const float locPenalty = 1.0f - 0.35f * detail::clamp01( bestConeRad / kSensoryPi );
		const float confidence = detail::clamp01( intensity * locPenalty + 0.12f );

		comp.flags |= HearingSenseComponent::kFlagHeardThisTick;
		if ( bestEvent->bounceCount > 0u || bestEvent->diffractionLossDb > 0.0f )
			comp.flags |= HearingSenseComponent::kFlagDiffracted;

		comp.primarySource = bestEvent->sourceEntity;
		comp.estimatedPos[0] = bestEvent->apparentEntryPosM.x;
		comp.estimatedPos[1] = bestEvent->apparentEntryPosM.y;
		comp.estimatedPos[2] = bestEvent->apparentEntryPosM.z;
		comp.bearing[0] = bestBearing.x;
		comp.bearing[1] = bestBearing.y;
		comp.bearing[2] = bestBearing.z;
		comp.uncertaintyConeRad = bestConeRad;
		comp.uncertaintyRadiusM = bestUncM;
		comp.receivedSnrDb = bestSnrDb;
		comp.intensity = intensity;
		comp.confidence = confidence;
		comp.lastHeardTimeSec = env.simTimeSec;
		comp.semanticTag = bestEvent->semanticTag;
		comp.dominantBand = bestBand;
		comp.bounceCount = bestEvent->bounceCount;

		SensoryObservation obs{};
		obs.observerEntity = w.entity;
		obs.sourceEntity = bestEvent->sourceEntity;
		obs.setEstimatedPos( bestEvent->apparentEntryPosM );
		obs.setBearing( bestBearing );
		obs.uncertaintyRadiusM = bestUncM;
		obs.intensity = intensity;
		obs.confidence = confidence;
		obs.timestampSec = env.simTimeSec;
		obs.chemicalOrSemanticTag = bestEvent->semanticTag;
		obs.setAuxMetric( bestConeRad );
		obs.modality = SenseModality::Hearing;
		obs.subChannel = bestBand;
		obs.flags = SensoryObservation::kFlagValid |
					( bestEvent->bounceCount > 0u ? SensoryObservation::kFlagDiffracted : 0u ) |
					( ( bestEvent->semanticTag == toTagU16( SensoryTag::WeaponImpact ) ||
						bestEvent->semanticTag == toTagU16( SensoryTag::Footstep ) )
						  ? SensoryObservation::kFlagThreat
						  : 0u );
		w.primaryObs = obs;
	}

public:
	explicit HearingSenseSystem( const HearingSenseConfig& cfg = {} ) : cfg_( cfg ) {
		reserve( cfg_.maxListeners, cfg_.maxEventsPerTick );
	}

	void reserve( size_t maxListeners, size_t maxEvents ) {
		const size_t padEv = ( maxEvents + 3u ) & ~size_t( 3u );
		profiles_.reserve( 32u );
		work_.resize( maxListeners );
		events_.resize( maxEvents );
		evPosX_.resize( padEv, 1e9f );
		evPosY_.resize( padEv, 1e9f );
		evPosZ_.resize( padEv, 1e9f );
		evMaxRangeSq_.resize( padEv, 0.0f );
		observations_.reserve( maxListeners * 2u );
		pendingPublish_.resize( std::max<size_t>( 16u, maxListeners * 2u ) );
		pendingPublishCount_ = 0u;
		stats_.pendingPublishCount = 0u;
	}

	uint16_t registerProfile( const HearingProfile& prof ) {
		for ( uint16_t i = 0u; i < static_cast<uint16_t>( profiles_.size() ); ++i ) {
			if ( std::memcmp( &profiles_[i], &prof, sizeof( HearingProfile ) ) == 0 )
				return i;
		}
		const uint16_t idx = static_cast<uint16_t>( profiles_.size() );
		profiles_.push_back( prof );
		return idx;
	}

	bool submitEvent( const AcousticEvent& ev ) noexcept {
		if ( !isFiniteV3( ev.sourcePosM ) || !isFiniteV3( ev.apparentEntryPosM ) ||
			 !std::isfinite( ev.maxRangeM ) || ev.maxRangeM < 0.0f || !std::isfinite( ev.pathLengthM ) ||
			 ev.pathLengthM < 0.0f ) {
			++stats_.lastSubmitRejectedInvalid;
			++stats_.totalSubmitRejectedInvalid;
			return false;
		}
		if ( eventCount_ >= events_.size() ) {
			++stats_.lastSubmitRejectedSaturation;
			++stats_.totalSubmitRejectedSaturation;
			return false;
		}
		events_[eventCount_++] = ev;
		++stats_.lastSubmitAccepted;
		return true;
	}

	void clearEvents() noexcept { eventCount_ = 0u; }

	// Attempts to publish retained unaccepted SensoryStimulusEvents in strict FIFO order (0 heap allocs!).
	// Stops on first failure so unaccepted items remain intact and ordered for subsequent retries.
	size_t flushPendingPublications( engine::events::EventBus& bus ) noexcept {
		size_t published = 0u;
		while ( published < pendingPublishCount_ ) {
			const auto& item = pendingPublish_[published];
			auto res = bus.tryPublish<SensoryStimulusEvent>(
				item.simTimeNs, item.domain, SensoryStimulusEvent{ item.obs }, item.target, item.localOrder );
			if ( !res ) {
				recordPublishError( res.error() );
				break;
			}
			++published;
			++stats_.lastPublishedCount;
		}
		if ( published > 0u ) {
			const size_t remaining = pendingPublishCount_ - published;
			for ( size_t i = 0u; i < remaining; ++i )
				pendingPublish_[i] = pendingPublish_[published + i];
			pendingPublishCount_ = remaining;
		}
		stats_.pendingPublishCount = static_cast<uint32_t>( pendingPublishCount_ );
		return published;
	}

	// Evaluate ONLY entities with HearingSenseComponent attached (0 cycles for deaf/unattached!).
	// Preserves queued sounds on negative/invalid dt and makes same-time dt == 0 notifications actionable!
	void tick( Registry& registry, float dtSec, const SensoryEnvironment& env,
			   engine::events::EventBus* bus = nullptr, engine::events::SimTimeNs simTimeNs = 0u,
			   engine::events::DomainId domain = engine::events::kGlobalDomain,
			   uint32_t maxThreads = 0u ) noexcept {
		stats_.lastObservationsEmitted = 0u;
		stats_.lastObservationsDroppedSaturation = 0u;
		stats_.lastPublishedCount = 0u;
		stats_.lastPublishFailures = 0u;
		stats_.lastPublishSaturationFailures = 0u;
		stats_.lastPublishUnregisteredFailures = 0u;
		stats_.lastPendingPublishOverflow = 0u;

		if ( !std::isfinite( dtSec ) || dtSec < 0.0f ) {
			return;
		}

		if ( dtSec == 0.0f && eventCount_ == 0u ) {
			if ( bus != nullptr && pendingPublishCount_ > 0u )
				(void)flushPendingPublications( *bus );
			stats_.pendingPublishCount = static_cast<uint32_t>( pendingPublishCount_ );
			return;
		}

		observations_.clear();

		workCount_ = 0u;
		registry.view<HearingSenseComponent, SensoryPoseComponent>(
			[&]( Entity e, const HearingSenseComponent& comp, const SensoryPoseComponent& pose ) noexcept {
				if ( workCount_ < work_.size() ) {
					auto& slot = work_[workCount_++];
					slot.entity = e;
					slot.pose = pose;
					slot.comp = comp;
				}
			} );

		if ( workCount_ == 0u ) {
			if ( dtSec > 0.0f )
				eventCount_ = 0u;
			if ( bus != nullptr && pendingPublishCount_ > 0u )
				(void)flushPendingPublications( *bus );
			stats_.pendingPublishCount = static_cast<uint32_t>( pendingPublishCount_ );
			return;
		}

		syncEventSoA();

		const uint32_t effectiveThreads = ( workCount_ >= cfg_.parallelMinListeners ) ? maxThreads : 1u;
		if ( effectiveThreads == 1u ) {
			for ( size_t i = 0u; i < workCount_; ++i )
				evaluateListener( i, dtSec, env );
		} else {
			engine::core::allCoreTeam().parallelForRangesDynamic(
				workCount_, 32u,
				[&]( size_t start, size_t end, uint32_t ) noexcept {
					for ( size_t i = start; i < end; ++i )
						evaluateListener( i, dtSec, env );
				},
				effectiveThreads );
		}

		engine::events::EventError blockedErr = engine::events::EventError::StagingOverflow;
		bool busBlocked = false;
		if ( bus != nullptr && pendingPublishCount_ > 0u ) {
			const uint32_t prevFails = stats_.lastPublishFailures;
			const uint32_t prevUnreg = stats_.lastPublishUnregisteredFailures;
			(void)flushPendingPublications( *bus );
			if ( pendingPublishCount_ > 0u ) {
				busBlocked = true;
				if ( stats_.lastPublishUnregisteredFailures > prevUnreg )
					blockedErr = engine::events::EventError::ChannelUnregistered;
				else if ( stats_.lastPublishFailures > prevFails )
					blockedErr = engine::events::EventError::StagingOverflow;
			}
		}

		auto emitAndPublish = [&]( const SensoryObservation& obs, Entity target, uint16_t orderVal ) noexcept {
			if ( observations_.push( obs ) ) {
				++stats_.lastObservationsEmitted;
			} else {
				++stats_.lastObservationsDroppedSaturation;
			}
			if ( bus == nullptr )
				return;
			const PendingPublish item{ simTimeNs, domain, orderVal, 0u, target, obs };
			if ( busBlocked ) {
				recordPublishError( blockedErr );
				enqueuePendingPublish( item );
				return;
			}
			auto res = bus->tryPublish<SensoryStimulusEvent>(
				simTimeNs, domain, SensoryStimulusEvent{ obs }, target, orderVal );
			if ( res ) {
				++stats_.lastPublishedCount;
			} else {
				blockedErr = res.error();
				busBlocked = true;
				recordPublishError( blockedErr );
				enqueuePendingPublish( item );
			}
		};

		uint16_t order = 0u;
		for ( size_t i = 0u; i < workCount_; ++i ) {
			const auto& w = work_[i];
			(void)registry.replace<HearingSenseComponent>( w.entity, w.comp );
			if ( w.primaryObs.isValid() )
				emitAndPublish( w.primaryObs, w.entity, order++ );
			if ( w.hasOverloadObs )
				emitAndPublish( w.overloadObs, w.entity, order++ );
		}

		stats_.pendingPublishCount = static_cast<uint32_t>( pendingPublishCount_ );
		eventCount_ = 0u;
	}

	[[nodiscard]] std::span<const SensoryObservation> observations() const noexcept {
		return observations_.span();
	}
	[[nodiscard]] const HearingDeliveryStats& deliveryStats() const noexcept { return stats_; }
	[[nodiscard]] size_t pendingEventCount() const noexcept { return eventCount_; }
	[[nodiscard]] size_t pendingPublishCount() const noexcept { return pendingPublishCount_; }
	[[nodiscard]] size_t profileCount() const noexcept { return profiles_.size(); }
	[[nodiscard]] size_t lastEvaluatedCount() const noexcept { return workCount_; }
	[[nodiscard]] const HearingSenseConfig& config() const noexcept { return cfg_; }
	static constexpr size_t bytesPerComponent() noexcept { return sizeof( HearingSenseComponent ); }
};

} // namespace engine::ai::senses
