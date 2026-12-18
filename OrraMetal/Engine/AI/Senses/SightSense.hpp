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
// Independent Composable Sight Sense (Photopic/Scotopic/UV/NIR/Thermal)
//
// - Species-configurable triple-zone cones: Foveal + Binocular + Wide Monocular
//   peripheral (supports > 180 deg prey FOV up to 340+ deg via exact NEON math).
// - Real dark-adaptation & flash-glare recovery dynamics (rod/cone transition).
// - Motion-contrast acuity (stationary camouflaged targets in rain/shadow stay
//   concealed; sudden angular motion pops out above detection threshold).
// - Beer-Lambert fog/rain optical extinction + backlit silhouette contrast boost.
// - Deterministic round-robin time-sliced LOS occlusion callback + 4-slot cache.
// - 4-wide ARM64 NEON + 18-core AllCoreTeam SoA batch evaluation, 0 steady-state
//   allocations, bitwise 1T == 18T determinism.
// ============================================================================

enum SpectralBand : uint8_t {
	kSpectralNone = 0u,
	kSpectralPhotopic = 1u << 0u,
	kSpectralScotopic = 1u << 1u,
	kSpectralUV = 1u << 2u,
	kSpectralNIR = 1u << 3u,
	kSpectralThermal = 1u << 4u,
};

enum class SightConeZone : uint8_t {
	None = 0u,
	Foveal = 1u,
	Binocular = 2u,
	Monocular = 3u,
};

struct SightSenseConfig {
	uint32_t maxObservers = 512u;
	uint32_t maxTargets = 256u;
	uint32_t maxFlashesPerTick = 32u;
	uint32_t losBudgetPerTick = 64u;
	float losCacheTtlSec = 0.75f;
	float fogExtinctionPerM = 0.14f;
	float rainExtinctionPerM = 0.055f;
	float thermalExtinctionScale = 0.20f;
	float backlitSilhouetteBoost = 0.72f;
	float motionContrastBoost = 2.40f;
	float motionRefRadPerSec = 0.18f;
	float detectionContrastThreshold = 0.24f;
	float focusAttentionBoost = 0.45f;
	float glareOverloadThreshold = 0.65f;
	uint32_t parallelMinObservers = 32u;
	uint32_t maxCandidatesPerObserver = 4u;
	uint32_t losCacheSlotsPerEntity = 4u;

	[[nodiscard]] static engine::core::ConfigResult<SightSenseConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SightSenseConfig cfg{};
		cfg.maxObservers = r.requireUint( "max_observers", 1u, 1048576u );
		cfg.maxTargets = r.requireUint( "max_targets", 1u, 65536u );
		cfg.maxFlashesPerTick = r.requireUint( "max_flashes_per_tick", 1u, 65536u );
		cfg.losBudgetPerTick = r.requireUint( "los_budget_per_tick", 1u, 1048576u );
		cfg.losCacheTtlSec = r.requireFloat( "los_cache_ttl_sec", 0.01f, 30.0f );
		cfg.fogExtinctionPerM = r.requireFloat( "fog_extinction_per_m", 0.0f, 5.0f );
		cfg.rainExtinctionPerM = r.requireFloat( "rain_extinction_per_m", 0.0f, 5.0f );
		cfg.thermalExtinctionScale = r.requireFloat( "thermal_extinction_scale", 0.01f, 1.0f );
		cfg.backlitSilhouetteBoost = r.requireFloat( "backlit_silhouette_boost", 0.0f, 5.0f );
		cfg.motionContrastBoost = r.requireFloat( "motion_contrast_boost", 0.0f, 10.0f );
		cfg.motionRefRadPerSec = r.requireFloat( "motion_ref_rad_per_sec", 0.01f, 10.0f );
		cfg.detectionContrastThreshold = r.requireFloat( "detection_contrast_threshold", 0.01f, 2.0f );
		cfg.focusAttentionBoost = r.requireFloat( "focus_attention_boost", 0.0f, 3.0f );
		cfg.glareOverloadThreshold = r.requireFloat( "glare_overload_threshold", 0.1f, 1.0f );
		cfg.parallelMinObservers = r.requireUint( "parallel_min_observers", 1u, 65536u );
		if ( obj.contains( "max_candidates_per_observer" ) )
			cfg.maxCandidatesPerObserver = r.requireUint( "max_candidates_per_observer", 1u, 64u );
		if ( obj.contains( "los_cache_slots_per_entity" ) )
			cfg.losCacheSlotsPerEntity = r.requireUint( "los_cache_slots_per_entity", 1u, 64u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<SightSenseConfig>( std::move( st ).error() );
		return engine::core::configOk<SightSenseConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SightSenseConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SightSenseConfig>( "AI/Senses/SightSense" );
	}
};

// Shared immutable species visual Resource (deduplicated once per species).
struct SightProfile {
	float fovealRangeM = 34.0f;
	float fovealHalfAngleRad = 0.22f; // ~12.6 deg half-angle
	float binocularRangeM = 24.0f;
	float binocularHalfAngleRad = 1.05f; // ~60 deg half-angle (120 deg binocular overlap)
	float monocularRangeM = 18.0f;
	float monocularHalfAngleRad = 1.66f; // ~95 deg half-angle (190 deg total human FOV)
	float verticalHalfAngleRad = 0.72f;
	float fovealAcuity = 1.15f;
	float binocularAcuity = 0.85f;
	float monocularAcuity = 0.52f;
	float monocularMotionGain = 1.45f;
	float photopicTransitionLux = 10.0f;
	float scotopicMinLux = 0.002f;
	float scotopicSensitivity = 0.68f;
	float darkAdaptTauSec = 12.0f;
	float lightAdaptTauSec = 1.2f;
	float glareRecoveryTauSec = 2.5f;
	float uvSensitivity = 0.0f;
	float nirSensitivity = 0.0f;
	float thermalSensitivity = 0.0f;
	float thermalRangeM = 0.0f;
	uint8_t spectralMask = kSpectralPhotopic | kSpectralScotopic;
	uint8_t pad[3]{};

	static constexpr SightProfile humanGuard() noexcept { return SightProfile{}; }

	static constexpr SightProfile preyBird310Deg() noexcept {
		SightProfile p{};
		p.fovealRangeM = 30.0f;
		p.fovealHalfAngleRad = 0.20f;
		p.binocularRangeM = 18.0f;
		p.binocularHalfAngleRad = 0.30f; // narrow frontal binocular overlap (~34 deg)
		p.monocularRangeM = 26.0f;
		p.monocularHalfAngleRad = 2.71f; // ~155.3 deg half-angle => 310.6 deg panoramic FOV!
		p.verticalHalfAngleRad = 1.05f;
		p.fovealAcuity = 1.20f;
		p.binocularAcuity = 0.90f;
		p.monocularAcuity = 0.72f;
		p.monocularMotionGain = 1.75f;
		p.uvSensitivity = 0.85f;
		p.spectralMask = kSpectralPhotopic | kSpectralScotopic | kSpectralUV;
		return p;
	}

	static constexpr SightProfile foragingRodent() noexcept {
		SightProfile p{};
		p.fovealRangeM = 10.0f;
		p.fovealHalfAngleRad = 0.28f;
		p.binocularRangeM = 9.0f;
		p.binocularHalfAngleRad = 0.52f;
		p.monocularRangeM = 12.0f;
		p.monocularHalfAngleRad = 2.55f; // ~292 deg wide predator-watch periphery
		p.verticalHalfAngleRad = 1.15f;
		p.fovealAcuity = 0.65f;
		p.binocularAcuity = 0.55f;
		p.monocularAcuity = 0.48f;
		p.monocularMotionGain = 1.90f;
		p.scotopicSensitivity = 0.85f;
		p.darkAdaptTauSec = 6.0f;
		p.uvSensitivity = 0.75f;
		p.spectralMask = kSpectralPhotopic | kSpectralScotopic | kSpectralUV;
		return p;
	}

	static constexpr SightProfile thermalPredator() noexcept {
		SightProfile p{};
		p.fovealRangeM = 38.0f;
		p.fovealHalfAngleRad = 0.26f;
		p.binocularRangeM = 30.0f;
		p.binocularHalfAngleRad = 0.92f;
		p.monocularRangeM = 20.0f;
		p.monocularHalfAngleRad = 1.48f;
		p.scotopicSensitivity = 0.92f;
		p.darkAdaptTauSec = 5.0f;
		p.nirSensitivity = 0.70f;
		p.thermalSensitivity = 1.10f;
		p.thermalRangeM = 24.0f;
		p.spectralMask = kSpectralPhotopic | kSpectralScotopic | kSpectralNIR | kSpectralThermal;
		return p;
	}
};

// Compact 68-byte per-entity Sight component (0 B paid when unattached!).
struct SightSenseComponent {
	using Traits = engine::ecs::TraitsList<SensoryReceiverTrait, SightSenseTrait>;
	using Handles = engine::ecs::Messages<QuerySensoryStatusMsg>;

	static constexpr uint16_t kFlagEnabled = 1u << 0u;
	static constexpr uint16_t kFlagSawThisTick = 1u << 1u;
	static constexpr uint16_t kFlagFovealLock = 1u << 2u;
	static constexpr uint16_t kFlagGlareOverloaded = 1u << 3u;
	static constexpr uint16_t kFlagMotionPop = 1u << 4u;
	static constexpr uint16_t kFlagBacklitSilhouette = 1u << 5u;

	uint16_t profileIdx = 0u;						 //  2 B
	uint16_t flags = kFlagEnabled;					 //  2 B
	float adaptationLevel01 = 0.0f;					 //  4 B (0=photopic light-adapted, 1=scotopic dark-adapted)
	float glareBlindness01 = 0.0f;					 //  4 B (0=clear, 1=flash-blinded)
	float focusBiasDir[3]{ 0.0f, 0.0f, 0.0f };		 // 12 B (optional cue direction from Cortex/Hearing)
	float focusBiasWeight01 = 0.0f;					 //  4 B
	Entity primaryTarget{};							 //  8 B
	float primaryTargetPos[3]{ 0.0f, 0.0f, 0.0f };	 // 12 B
	float primaryIntensity = 0.0f;					 //  4 B
	float primaryConfidence = 0.0f;					 //  4 B
	float primaryUncertaintyM = 0.0f;				 //  4 B
	float lastSeenTimeSec = -1.0f;					 //  4 B
	uint16_t primaryTag = 0u;						 //  2 B
	SightConeZone primaryCone = SightConeZone::None; // 1 B
	uint8_t activeSpectralBand = kSpectralNone;		 //  1 B

	[[nodiscard]] bool isEnabled() const noexcept { return ( flags & kFlagEnabled ) != 0u; }
	[[nodiscard]] bool sawThisTick() const noexcept { return ( flags & kFlagSawThisTick ) != 0u; }
	[[nodiscard]] bool isGlareOverloaded() const noexcept { return ( flags & kFlagGlareOverloaded ) != 0u; }
	[[nodiscard]] V3 primaryTargetPosM() const noexcept {
		return V3{ primaryTargetPos[0], primaryTargetPos[1], primaryTargetPos[2] };
	}

	void setFocusBias( V3 dir, float weight01 ) noexcept {
		const V3 n = detail::safeNormalize3( dir, V3{ 0.0f, 0.0f, 0.0f } );
		focusBiasDir[0] = n.x;
		focusBiasDir[1] = n.y;
		focusBiasDir[2] = n.z;
		focusBiasWeight01 = detail::clamp01( weight01 );
	}

	void clearFocusBias() noexcept {
		focusBiasDir[0] = focusBiasDir[1] = focusBiasDir[2] = 0.0f;
		focusBiasWeight01 = 0.0f;
	}

	[[nodiscard]] auto receive( const QuerySensoryStatusMsg&, const SensoryStatusSummary& prior ) const {
		SensoryStatusSummary next = prior;
		next.attachedModalityMask |= kModalityBitSight;
		if ( sawThisTick() ) {
			next.activeStimulusMask |= kModalityBitSight;
			if ( primaryConfidence > next.peakConfidence ||
				 ( primaryConfidence == next.peakConfidence && primaryIntensity > next.peakIntensity ) ) {
				next.peakIntensity = primaryIntensity;
				next.peakConfidence = primaryConfidence;
				next.dominantModality = SenseModality::Sight;
			}
		}
		return engine::fx::succeed<engine::fx::Never, SensoryQueryServices>( next );
	}
};
static_assert( sizeof( SightSenseComponent ) == 68u );
static_assert( std::is_trivially_copyable_v<SightSenseComponent> );

struct SightTarget {
	Entity entity{};
	V3 posM{ 0.0f, 0.0f, 0.0f };
	V3 velMps{ 0.0f, 0.0f, 0.0f };
	float baseContrast01 = 0.85f;	  // Albedo/edge luminance contrast against background
	float camouflageFactor01 = 1.0f;  // 1.0=uncamouflaged, 0.15=heavily camouflaged
	float backlitSilhouette01 = 0.0f; // 0..1 rim/backlit silhouette contrast
	float surfaceTempC = 34.0f;		  // Skin/body temperature for Thermal spectral band
	float uvReflectance01 = 0.0f;	  // UV reflectivity (trails, plumage, markings)
	float boundingRadiusM = 0.45f;
	uint16_t teamId = 0u;
	uint16_t semanticTag = toTagU16( SensoryTag::None );
	bool active = true;
};

struct FlashStimulus {
	Entity sourceEntity{};
	V3 posM{ 0.0f, 0.0f, 0.0f };
	float intensityLux = 100000.0f;
	float radiusM = 18.0f;
};

class SightSenseSystem {
	static constexpr size_t kMaxCandidatesPerObserver = 4u;
	static constexpr size_t kLosCacheSlots = 4u;

	struct LosCandidate {
		uint16_t targetIdx = 0u;
		uint16_t signalQ12 = 0u;
		uint16_t distCm = 0u;
		uint8_t coneZone = 0u;
		uint8_t spectralBand = 0u;
		uint16_t semanticTag = 0u;
		uint8_t extraFlags = 0u;
		uint8_t losClear = 0u;
	};
	static_assert( sizeof( LosCandidate ) == 12u );

	struct LosCacheEntry {
		Entity target{};
		float lastCheckSec = -1000.0f;
		uint8_t valid = 0u;
		uint8_t clear = 0u;
		uint16_t pad = 0u;
	};
	static_assert( sizeof( LosCacheEntry ) == 16u );

	struct ObserverWork {
		Entity entity{};
		SensoryPoseComponent pose{};
		SightSenseComponent comp{};
		uint16_t candidateCount = 0u;
		uint8_t hasGlareObs = 0u;
		uint8_t pad = 0u;
		SensoryObservation primaryObs{};
		SensoryObservation glareObs{};
	};

	SightSenseConfig cfg_{};
	uint32_t maxCandidatesPerObserver_ = static_cast<uint32_t>( kMaxCandidatesPerObserver );
	uint32_t losCacheSlots_ = static_cast<uint32_t>( kLosCacheSlots );
	std::vector<SightProfile> profiles_{};
	std::vector<ObserverWork> work_{};
	std::vector<LosCandidate> candidatesFlat_{};
	size_t workCount_ = 0u;

	static constexpr uint32_t kNoLosRow = 0xFFFFFFFFu;

	struct LosRowMeta {
		Entity entity{};
		uint32_t lastEpoch = 0u;
	};

	// Generation-checked pooled LOS cache (supports arbitrary sparse Entity::index & clean recycle!)
	std::vector<LosCacheEntry> losCacheFlat_{};
	std::vector<LosRowMeta> losRowMeta_{};
	std::vector<uint32_t> losRowHash_{};
	uint32_t losRowHashMask_ = 0u;
	uint32_t losRowsUsed_ = 0u;
	uint32_t losTickEpoch_ = 0u;

	[[nodiscard]] static uint32_t nextPow2AtLeast( size_t n ) noexcept {
		size_t p = 16u;
		while ( p < n && p < ( size_t( 1u ) << 30u ) )
			p <<= 1u;
		return static_cast<uint32_t>( p );
	}

	[[nodiscard]] static uint32_t hashEntityIdx( uint32_t idx ) noexcept {
		const uint32_t h = idx * 2654435761u;
		return h ^ ( h >> 16u );
	}

	void rebuildLosRowHash() noexcept {
		std::fill( losRowHash_.begin(), losRowHash_.end(), kNoLosRow );
		for ( uint32_t r = 0u; r < losRowsUsed_; ++r ) {
			if ( !static_cast<bool>( losRowMeta_[r].entity ) )
				continue;
			uint32_t pos = hashEntityIdx( losRowMeta_[r].entity.index ) & losRowHashMask_;
			while ( losRowHash_[pos] != kNoLosRow )
				pos = ( pos + 1u ) & losRowHashMask_;
			losRowHash_[pos] = r;
		}
	}

	[[nodiscard]] uint32_t findLosRow( Entity observer ) const noexcept {
		if ( losRowHash_.empty() || !static_cast<bool>( observer ) )
			return kNoLosRow;
		uint32_t pos = hashEntityIdx( observer.index ) & losRowHashMask_;
		for ( uint32_t probe = 0u; probe <= losRowHashMask_; ++probe ) {
			const uint32_t row = losRowHash_[pos];
			if ( row == kNoLosRow )
				return kNoLosRow;
			if ( losRowMeta_[row].entity == observer )
				return row;
			pos = ( pos + 1u ) & losRowHashMask_;
		}
		return kNoLosRow;
	}

	[[nodiscard]] uint32_t ensureLosRow( Entity observer ) noexcept {
		if ( losRowHash_.empty() || !static_cast<bool>( observer ) )
			return kNoLosRow;
		uint32_t pos = hashEntityIdx( observer.index ) & losRowHashMask_;
		for ( uint32_t probe = 0u; probe <= losRowHashMask_; ++probe ) {
			const uint32_t row = losRowHash_[pos];
			if ( row == kNoLosRow ) {
				if ( losRowsUsed_ < losRowMeta_.size() ) {
					const uint32_t newRow = losRowsUsed_++;
					losRowMeta_[newRow] = LosRowMeta{ observer, losTickEpoch_ };
					losRowHash_[pos] = newRow;
					LosCacheEntry* arr = losCacheFlat_.data() + size_t( newRow ) * losCacheSlots_;
					for ( uint32_t k = 0u; k < losCacheSlots_; ++k )
						arr[k] = LosCacheEntry{};
					return newRow;
				}
				break;
			}
			if ( losRowMeta_[row].entity.index == observer.index ) {
				if ( losRowMeta_[row].entity.generation != observer.generation ) {
					LosCacheEntry* arr = losCacheFlat_.data() + size_t( row ) * losCacheSlots_;
					for ( uint32_t k = 0u; k < losCacheSlots_; ++k )
						arr[k] = LosCacheEntry{};
					losRowMeta_[row].entity = observer;
				}
				losRowMeta_[row].lastEpoch = losTickEpoch_;
				return row;
			}
			pos = ( pos + 1u ) & losRowHashMask_;
		}
		uint32_t evictRow = kNoLosRow;
		for ( uint32_t r = 0u; r < losRowsUsed_; ++r ) {
			if ( losRowMeta_[r].lastEpoch == losTickEpoch_ )
				continue;
			if ( evictRow == kNoLosRow || losRowMeta_[r].lastEpoch < losRowMeta_[evictRow].lastEpoch )
				evictRow = r;
		}
		if ( evictRow == kNoLosRow )
			return kNoLosRow;
		losRowMeta_[evictRow] = LosRowMeta{ observer, losTickEpoch_ };
		LosCacheEntry* arr = losCacheFlat_.data() + size_t( evictRow ) * losCacheSlots_;
		for ( uint32_t k = 0u; k < losCacheSlots_; ++k )
			arr[k] = LosCacheEntry{};
		rebuildLosRowHash();
		return evictRow;
	}

	[[nodiscard]] LosCandidate* observerCandidates( size_t idx ) noexcept {
		return candidatesFlat_.data() + idx * maxCandidatesPerObserver_;
	}

	std::vector<SightTarget> targets_{};
	alignas( 16 ) std::vector<float> tgtPosX_{};
	alignas( 16 ) std::vector<float> tgtPosY_{};
	alignas( 16 ) std::vector<float> tgtPosZ_{};
	std::vector<uint16_t> tgtTeam_{};
	std::vector<uint8_t> tgtActive_{};

	std::vector<FlashStimulus> flashes_{};
	size_t flashCount_ = 0u;

	ObservationStream observations_{};
	uint32_t losRoundRobinCursor_ = 0u;
	uint32_t lastTickLosChecks_ = 0u;

	void syncTargetSoA() noexcept {
		const size_t n = targets_.size();
		const size_t padded = ( n + 3u ) & ~size_t( 3u );
		for ( size_t i = 0u; i < n; ++i ) {
			const auto& t = targets_[i];
			tgtPosX_[i] = t.posM.x;
			tgtPosY_[i] = t.posM.y;
			tgtPosZ_[i] = t.posM.z;
			tgtTeam_[i] = t.teamId;
			tgtActive_[i] = t.active ? 1u : 0u;
		}
		for ( size_t i = n; i < padded; ++i ) {
			tgtPosX_[i] = 1e9f;
			tgtPosY_[i] = 1e9f;
			tgtPosZ_[i] = 1e9f;
			tgtTeam_[i] = 0xFFFFu;
			tgtActive_[i] = 0u;
		}
	}

	LosCacheEntry* findLosCache( Entity observer, Entity target ) noexcept {
		const uint32_t row = findLosRow( observer );
		if ( row == kNoLosRow )
			return nullptr;
		LosCacheEntry* arr = losCacheFlat_.data() + size_t( row ) * losCacheSlots_;
		for ( uint32_t k = 0u; k < losCacheSlots_; ++k ) {
			if ( arr[k].valid && arr[k].target == target )
				return &arr[k];
		}
		return nullptr;
	}

	LosCacheEntry* upsertLosCache( Entity observer, Entity target, float simTimeSec ) noexcept {
		const uint32_t row = ensureLosRow( observer );
		if ( row == kNoLosRow )
			return nullptr;
		LosCacheEntry* arr = losCacheFlat_.data() + size_t( row ) * losCacheSlots_;
		for ( uint32_t k = 0u; k < losCacheSlots_; ++k ) {
			if ( arr[k].valid && arr[k].target == target )
				return &arr[k];
		}
		for ( uint32_t k = 0u; k < losCacheSlots_; ++k ) {
			if ( !arr[k].valid ) {
				arr[k] = LosCacheEntry{ target, simTimeSec, 1u, 0u, 0u };
				return &arr[k];
			}
		}
		uint32_t oldest = 0u;
		for ( uint32_t k = 1u; k < losCacheSlots_; ++k ) {
			if ( arr[k].lastCheckSec < arr[oldest].lastCheckSec )
				oldest = k;
		}
		arr[oldest] = LosCacheEntry{ target, simTimeSec, 1u, 0u, 0u };
		return &arr[oldest];
	}

	void evaluateObserverBroadphase( size_t idx, float dtSec, const SensoryEnvironment& env ) noexcept {
		auto& w = work_[idx];
		auto& comp = w.comp;
		w.candidateCount = 0u;
		w.hasGlareObs = 0u;
		w.primaryObs = SensoryObservation{};
		w.glareObs = SensoryObservation{};

		// Clear per-tick transient flags while preserving enabled bit
		comp.flags = static_cast<uint16_t>( comp.flags & SightSenseComponent::kFlagEnabled );
		if ( !comp.isEnabled() || comp.profileIdx >= profiles_.size() )
			return;

		const SightProfile& prof = profiles_[comp.profileIdx];
		const V3 eyePos = w.pose.positionM();
		const V3 fwd = detail::safeNormalize3( w.pose.forwardDir() );

		// 1. Update photopic/scotopic adaptation & glare recovery dynamics
		const float lux = std::max( 0.0f, env.ambientLightLux );
		const float darkTarget = 1.0f - detail::clamp01( lux / std::max( 0.01f, prof.photopicTransitionLux ) );
		const float adaptTau =
			( darkTarget > comp.adaptationLevel01 ) ? prof.darkAdaptTauSec : prof.lightAdaptTauSec;
		const float adaptAlpha = 1.0f - std::exp( -dtSec / std::max( 0.05f, adaptTau ) );
		comp.adaptationLevel01 =
			detail::clamp01( comp.adaptationLevel01 + ( darkTarget - comp.adaptationLevel01 ) * adaptAlpha );

		// Exponential glare recovery
		comp.glareBlindness01 *= std::exp( -dtSec / std::max( 0.05f, prof.glareRecoveryTauSec ) );
		if ( comp.glareBlindness01 < 1e-4f )
			comp.glareBlindness01 = 0.0f;

		// Process flash stimuli (flashbang / lightning / flare)
		float peakFlashGlare = 0.0f;
		Entity flashSource{};
		V3 flashPos = eyePos;
		for ( size_t f = 0u; f < flashCount_; ++f ) {
			const auto& fl = flashes_[f];
			const V3 diff = fl.posM - eyePos;
			const float dSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
			if ( dSq > fl.radiusM * fl.radiusM )
				continue;
			const float dist = std::sqrt( std::max( 0.01f, dSq ) );
			const V3 dir = diff * ( 1.0f / dist );
			const float facingCos = dir.x * fwd.x + dir.y * fwd.y + dir.z * fwd.z;
			const float angleFactor =
				( facingCos > -0.25f ) ? ( 0.35f + 0.65f * std::max( 0.0f, facingCos ) ) : 0.20f;
			const float distAtten = 1.0f / ( 1.0f + 0.12f * dSq );
			// Dark-adapted eyes suffer stronger glare bleach from sudden bright flashes!
			const float darkAmplifier = 1.0f + 0.65f * comp.adaptationLevel01;
			const float glareAdd =
				detail::clamp01( ( fl.intensityLux / 35000.0f ) * distAtten * angleFactor * darkAmplifier );
			if ( glareAdd > peakFlashGlare ) {
				peakFlashGlare = glareAdd;
				flashSource = fl.sourceEntity;
				flashPos = fl.posM;
			}
		}
		if ( peakFlashGlare > 0.01f ) {
			comp.glareBlindness01 = detail::clamp01( std::max( comp.glareBlindness01, peakFlashGlare ) );
			// Flash immediately bleaches scotopic rod adaptation!
			comp.adaptationLevel01 =
				detail::clamp01( comp.adaptationLevel01 * ( 1.0f - 0.85f * peakFlashGlare ) );
			if ( comp.glareBlindness01 >= cfg_.glareOverloadThreshold ) {
				comp.flags |= SightSenseComponent::kFlagGlareOverloaded;
				SensoryObservation gObs{};
				gObs.observerEntity = w.entity;
				gObs.sourceEntity = flashSource;
				gObs.setEstimatedPos( flashPos );
				gObs.setBearing( detail::safeNormalize3( flashPos - eyePos, fwd ) );
				gObs.uncertaintyRadiusM = 4.0f;
				gObs.intensity = comp.glareBlindness01;
				gObs.confidence = detail::clamp01( comp.glareBlindness01 );
				gObs.timestampSec = env.simTimeSec;
				gObs.chemicalOrSemanticTag = toTagU16( SensoryTag::Flashbang );
				gObs.modality = SenseModality::Sight;
				gObs.subChannel = static_cast<uint8_t>( SightConeZone::Foveal );
				gObs.flags = SensoryObservation::kFlagValid | SensoryObservation::kFlagOverload |
							 SensoryObservation::kFlagThreat;
				w.glareObs = gObs;
				w.hasGlareObs = 1u;
			}
		}

		// Compute effective optical light responsiveness from Photopic + adapted Scotopic + NIR
		const float glarePenalty = 1.0f - 0.92f * comp.glareBlindness01;
		float photopicResp = 0.0f;
		if ( ( prof.spectralMask & kSpectralPhotopic ) != 0u ) {
			photopicResp = lux / ( lux + std::max( 0.01f, prof.photopicTransitionLux ) );
		}
		float scotopicResp = 0.0f;
		if ( ( prof.spectralMask & kSpectralScotopic ) != 0u && lux >= prof.scotopicMinLux ) {
			// Scotopic rod vision requires dark adaptationLevel01 to unlock in dim light!
			const float dimSignal = std::log10( lux / prof.scotopicMinLux + 1.0f ) / 3.0f;
			const float adaptedGain = 0.14f + 0.86f * comp.adaptationLevel01;
			scotopicResp = prof.scotopicSensitivity * detail::clamp01( dimSignal ) * adaptedGain;
		}
		float nirResp = 0.0f;
		if ( ( prof.spectralMask & kSpectralNIR ) != 0u ) {
			nirResp = prof.nirSensitivity * detail::clamp01( 0.35f + 0.65f * comp.adaptationLevel01 );
		}
		const float opticalLightResp = std::max( { photopicResp, scotopicResp, nirResp } ) * glarePenalty;
		const bool hasThermal =
			( ( prof.spectralMask & kSpectralThermal ) != 0u ) && prof.thermalSensitivity > 0.0f;
		const bool hasUV = ( ( prof.spectralMask & kSpectralUV ) != 0u ) && prof.uvSensitivity > 0.0f;

		const float maxConeRange = std::max( { prof.fovealRangeM, prof.binocularRangeM, prof.monocularRangeM,
											   hasThermal ? prof.thermalRangeM : 0.0f } );
		const float maxConeRangeSq = maxConeRange * maxConeRange;

		const float cosFov = std::cos( std::clamp( prof.fovealHalfAngleRad, 0.02f, kSensoryPi - 0.01f ) );
		const float cosBin = std::cos( std::clamp( prof.binocularHalfAngleRad, 0.02f, kSensoryPi - 0.01f ) );
		const float cosMono = std::cos( std::clamp( prof.monocularHalfAngleRad, 0.02f, kSensoryPi - 0.01f ) );
		const float cosMonoSq = cosMono * cosMono;
		const bool wideMono = ( cosMono < 0.0f );
		const float tanVert = std::tan( std::clamp( prof.verticalHalfAngleRad, 0.05f, 1.54f ) );
		const float tanVertSq = tanVert * tanVert;

		const float hFwdLenSq = fwd.x * fwd.x + fwd.y * fwd.y;
		const float invHFwd = hFwdLenSq > 1e-10f ? ( 1.0f / std::sqrt( hFwdLenSq ) ) : 1.0f;
		const float fwdX = hFwdLenSq > 1e-10f ? ( fwd.x * invHFwd ) : 1.0f;
		const float fwdY = hFwdLenSq > 1e-10f ? ( fwd.y * invHFwd ) : 0.0f;

		const float sigmaExt = cfg_.fogExtinctionPerM * detail::clamp01( env.fogDensity01 ) +
							   cfg_.rainExtinctionPerM * detail::clamp01( env.rainIntensity01 );

		const V3 focusDir{ comp.focusBiasDir[0], comp.focusBiasDir[1], comp.focusBiasDir[2] };
		const bool hasFocusBias =
			comp.focusBiasWeight01 > 1e-4f &&
			( focusDir.x * focusDir.x + focusDir.y * focusDir.y + focusDir.z * focusDir.z ) > 0.5f;

		const size_t nTargets = targets_.size();
		const float ox = eyePos.x;
		const float oy = eyePos.y;
		const float oz = eyePos.z;

		auto evalScalarTarget = [&]( size_t tIdx ) noexcept {
			if ( !tgtActive_[tIdx] || tgtTeam_[tIdx] == w.pose.teamId )
				return;
			const auto& tgt = targets_[tIdx];
			if ( tgt.entity == w.entity )
				return;

			const float dx = tgtPosX_[tIdx] - ox;
			const float dy = tgtPosY_[tIdx] - oy;
			const float dz = tgtPosZ_[tIdx] - oz;
			const float hSq = dx * dx + dy * dy;
			const float dSq = hSq + dz * dz;
			if ( dSq > maxConeRangeSq || dSq < 1e-6f )
				return;

			if ( dz * dz > tanVertSq * hSq )
				return;

			const float dist = std::sqrt( dSq );
			const float invDist = 1.0f / dist;
			const float hLen = std::sqrt( std::max( 1e-8f, hSq ) );
			const float hCos = ( dx * fwdX + dy * fwdY ) / hLen;

			if ( hCos < cosMono )
				return;

			// Determine best cone zone (Foveal > Binocular > Monocular)
			SightConeZone zone = SightConeZone::None;
			float zoneAcuity = 0.0f;
			float zoneRange = 0.0f;
			float motionZoneMul = 1.0f;
			if ( hCos >= cosFov && dist <= prof.fovealRangeM ) {
				zone = SightConeZone::Foveal;
				zoneAcuity = prof.fovealAcuity;
				zoneRange = prof.fovealRangeM;
				motionZoneMul = 1.0f;
			} else if ( hCos >= cosBin && dist <= prof.binocularRangeM ) {
				zone = SightConeZone::Binocular;
				zoneAcuity = prof.binocularAcuity;
				zoneRange = prof.binocularRangeM;
				motionZoneMul = 1.15f;
			} else if ( dist <= prof.monocularRangeM || ( hasThermal && dist <= prof.thermalRangeM ) ) {
				zone = SightConeZone::Monocular;
				zoneAcuity = prof.monocularAcuity;
				zoneRange = std::max( prof.monocularRangeM, hasThermal ? prof.thermalRangeM : 0.0f );
				motionZoneMul = prof.monocularMotionGain;
			} else {
				return;
			}

			const V3 dir{ dx * invDist, dy * invDist, dz * invDist };

			// Tangential angular velocity (rad/s) for motion-contrast pop-out
			const V3 relVel = tgt.velMps - w.pose.velocityMps();
			const float radialSpeed = relVel.x * dir.x + relVel.y * dir.y + relVel.z * dir.z;
			const V3 tangVel = relVel - dir * radialSpeed;
			const float tangSpeed =
				std::sqrt( tangVel.x * tangVel.x + tangVel.y * tangVel.y + tangVel.z * tangVel.z );
			const float angVelRadS = tangSpeed * invDist;
			const float motionPop =
				cfg_.motionContrastBoost * motionZoneMul *
				( 1.0f - std::exp( -angVelRadS / std::max( 0.01f, cfg_.motionRefRadPerSec ) ) );

			// Beer-Lambert atmospheric extinction (fog + rain)
			const float opticalTrans = std::exp( -sigmaExt * dist );
			const float rangeAtten = 1.0f - 0.55f * detail::clamp01( dist / std::max( 0.5f, zoneRange ) );

			// Attentional focus narrowing boost (when cued by Hearing/Cortex)
			float focusMul = 1.0f;
			if ( hasFocusBias ) {
				const float align =
					std::max( 0.0f, dir.x * focusDir.x + dir.y * focusDir.y + dir.z * focusDir.z );
				focusMul = 1.0f + cfg_.focusAttentionBoost * comp.focusBiasWeight01 * ( align * align );
			}

			// Evaluate spectral channels and pick strongest physical signal
			const float staticContrast = tgt.baseContrast01 * tgt.camouflageFactor01;
			const float backlitSignal = cfg_.backlitSilhouetteBoost *
										detail::clamp01( tgt.backlitSilhouette01 ) * opticalTrans *
										glarePenalty;
			const float rainCamoDamp = 1.0f - 0.30f * detail::clamp01( env.rainIntensity01 );
			const float effectiveOpticalContrast =
				( staticContrast * rainCamoDamp + motionPop * ( 0.35f + 0.65f * tgt.baseContrast01 ) ) *
					opticalLightResp * opticalTrans +
				backlitSignal;

			float bestSignal = effectiveOpticalContrast * zoneAcuity * rangeAtten * focusMul;
			uint8_t bestBand = ( photopicResp >= scotopicResp ) ? kSpectralPhotopic : kSpectralScotopic;
			uint16_t outTag = tgt.semanticTag;
			uint8_t extraFlags = 0u;

			if ( motionPop > staticContrast * 1.15f && motionPop > 0.35f ) {
				extraFlags |= 1u; // motion pop flag
				if ( outTag == toTagU16( SensoryTag::None ) )
					outTag = toTagU16( SensoryTag::MotionPop );
			}
			if ( backlitSignal > staticContrast * opticalLightResp * opticalTrans * 1.1f &&
				 backlitSignal > 0.25f ) {
				extraFlags |= 2u; // backlit silhouette flag
				if ( outTag == toTagU16( SensoryTag::None ) )
					outTag = toTagU16( SensoryTag::Silhouette );
			}

			// UV band evaluation
			if ( hasUV && tgt.uvReflectance01 > 0.05f && lux > 0.5f ) {
				const float uvSignal = prof.uvSensitivity * tgt.uvReflectance01 *
									   detail::clamp01( lux / 50.0f ) * opticalTrans * zoneAcuity * rangeAtten *
									   focusMul * glarePenalty;
				if ( uvSignal > bestSignal ) {
					bestSignal = uvSignal;
					bestBand = kSpectralUV;
					if ( outTag == toTagU16( SensoryTag::None ) )
						outTag = toTagU16( SensoryTag::UvTrail );
				}
			}

			// Thermal band evaluation (cuts through pitch darkness & dense fog!)
			if ( hasThermal && dist <= prof.thermalRangeM ) {
				const float tempDeltaC = std::max( 0.0f, tgt.surfaceTempC - env.ambientTempC );
				const float thermalTrans = std::exp( -sigmaExt * cfg_.thermalExtinctionScale * dist );
				const float thermalRangeAtten =
					1.0f - 0.50f * detail::clamp01( dist / std::max( 0.5f, prof.thermalRangeM ) );
				const float thermalSignal = prof.thermalSensitivity * detail::clamp01( tempDeltaC / 22.0f ) *
											thermalTrans * thermalRangeAtten * focusMul * glarePenalty;
				if ( thermalSignal > bestSignal ) {
					bestSignal = thermalSignal;
					bestBand = kSpectralThermal;
					if ( outTag == toTagU16( SensoryTag::None ) )
						outTag = toTagU16( SensoryTag::ThermalBody );
				}
			}

			if ( bestSignal < cfg_.detectionContrastThreshold )
				return;

			const LosCandidate cand{
				static_cast<uint16_t>( tIdx ),
				static_cast<uint16_t>( std::clamp( std::lround( bestSignal * 4096.0f ), 0L, 65535L ) ),
				static_cast<uint16_t>( std::clamp( std::lround( dist * 100.0f ), 0L, 65535L ) ),
				static_cast<uint8_t>( zone ),
				bestBand,
				outTag,
				extraFlags,
				0u,
			};

			LosCandidate* cands = observerCandidates( idx );
			if ( w.candidateCount < maxCandidatesPerObserver_ ) {
				cands[w.candidateCount++] = cand;
			} else {
				uint32_t weakest = 0u;
				for ( uint32_t k = 1u; k < maxCandidatesPerObserver_; ++k ) {
					if ( cands[k].signalQ12 < cands[weakest].signalQ12 )
						weakest = k;
				}
				if ( cand.signalQ12 > cands[weakest].signalQ12 )
					cands[weakest] = cand;
			}
		};

#if defined( __ARM_NEON ) && defined( __aarch64__ )
		static constexpr uint32_t kLaneBits[4] = { 1u, 2u, 4u, 8u };
		const uint32x4_t vLaneBits = vld1q_u32( kLaneBits );
		const float32x4_t vOx = vdupq_n_f32( ox );
		const float32x4_t vOy = vdupq_n_f32( oy );
		const float32x4_t vOz = vdupq_n_f32( oz );
		const float32x4_t vFwdX = vdupq_n_f32( fwdX );
		const float32x4_t vFwdY = vdupq_n_f32( fwdY );
		const float32x4_t vMaxRangeSq = vdupq_n_f32( maxConeRangeSq );
		const float32x4_t vCosMonoSq = vdupq_n_f32( cosMonoSq );
		const float32x4_t vTanVertSq = vdupq_n_f32( tanVertSq );
		const float32x4_t vZero = vdupq_n_f32( 0.0f );

		size_t tIdx = 0u;
		for ( ; tIdx + 4u <= nTargets; tIdx += 4u ) {
			const float32x4_t dx = vsubq_f32( vld1q_f32( tgtPosX_.data() + tIdx ), vOx );
			const float32x4_t dy = vsubq_f32( vld1q_f32( tgtPosY_.data() + tIdx ), vOy );
			const float32x4_t dz = vsubq_f32( vld1q_f32( tgtPosZ_.data() + tIdx ), vOz );

			const float32x4_t hSq = vmlaq_f32( vmulq_f32( dx, dx ), dy, dy );
			const float32x4_t dSq = vmlaq_f32( hSq, dz, dz );

			const uint32x4_t inRange = vcleq_f32( dSq, vMaxRangeSq );
			const uint32x4_t inVert = vcleq_f32( vmulq_f32( dz, dz ), vmulq_f32( vTanVertSq, hSq ) );

			const float32x4_t hDot = vmlaq_f32( vmulq_f32( dx, vFwdX ), dy, vFwdY );
			const float32x4_t hDotSq = vmulq_f32( hDot, hDot );
			const float32x4_t rhs = vmulq_f32( vCosMonoSq, hSq );
			uint32x4_t inCone;
			if ( !wideMono ) {
				inCone = vandq_u32( vcgeq_f32( hDot, vZero ), vcgeq_f32( hDotSq, rhs ) );
			} else {
				// Wide monocular prey cone (> 180 deg, cosMono < 0): exact branchless test!
				inCone = vorrq_u32( vcgeq_f32( hDot, vZero ), vcleq_f32( hDotSq, rhs ) );
			}

			const uint32x4_t pass = vandq_u32( vandq_u32( inRange, inVert ), inCone );
			uint32_t mask = vaddvq_u32( vandq_u32( pass, vLaneBits ) );
			while ( mask ) {
				const uint32_t lane = static_cast<uint32_t>( std::countr_zero( mask ) );
				mask &= mask - 1u;
				evalScalarTarget( tIdx + lane );
			}
		}
		for ( ; tIdx < nTargets; ++tIdx )
			evalScalarTarget( tIdx );
#else
		for ( size_t tIdx = 0u; tIdx < nTargets; ++tIdx )
			evalScalarTarget( tIdx );
#endif

		// Sort candidates deterministically by highest signal descending, tie-break by targetIdx
		LosCandidate* cands = observerCandidates( idx );
		for ( uint16_t a = 1u; a < w.candidateCount; ++a ) {
			const LosCandidate key = cands[a];
			uint16_t b = a;
			while ( b > 0u && ( key.signalQ12 > cands[b - 1u].signalQ12 ||
								( key.signalQ12 == cands[b - 1u].signalQ12 &&
								  key.targetIdx < cands[b - 1u].targetIdx ) ) ) {
				cands[b] = cands[b - 1u];
				--b;
			}
			cands[b] = key;
		}
	}

	void finalizeObserverPostLos( size_t idx, const SensoryEnvironment& env ) noexcept {
		auto& w = work_[idx];
		auto& comp = w.comp;
		const V3 eyePos = w.pose.positionM();
		const LosCandidate* cands = observerCandidates( idx );

		const LosCandidate* best = nullptr;
		for ( uint16_t k = 0u; k < w.candidateCount; ++k ) {
			if ( cands[k].losClear != 0u ) {
				best = &cands[k];
				break; // Already sorted by strongest signal!
			}
		}

		if ( best == nullptr ) {
			comp.primaryIntensity = 0.0f;
			comp.primaryConfidence = 0.0f;
			comp.primaryCone = SightConeZone::None;
			return;
		}

		const auto& tgt = targets_[best->targetIdx];
		const float signal = static_cast<float>( best->signalQ12 ) * ( 1.0f / 4096.0f );
		const float dist = static_cast<float>( best->distCm ) * 0.01f;
		const float conf = detail::clamp01( ( signal - cfg_.detectionContrastThreshold ) / 0.85f + 0.25f );
		const float intensity = detail::clamp01( signal );
		const auto zone = static_cast<SightConeZone>( best->coneZone );

		// Spatial uncertainty tightest in fovea, wider in monocular periphery
		const float angErrRad = ( zone == SightConeZone::Foveal )
									? 0.015f
									: ( ( zone == SightConeZone::Binocular ) ? 0.045f : 0.14f );
		const float uncM = std::max( 0.05f, dist * angErrRad * ( 1.0f + 0.5f * comp.glareBlindness01 ) );

		comp.flags |= SightSenseComponent::kFlagSawThisTick;
		if ( zone == SightConeZone::Foveal )
			comp.flags |= SightSenseComponent::kFlagFovealLock;
		if ( ( best->extraFlags & 1u ) != 0u )
			comp.flags |= SightSenseComponent::kFlagMotionPop;
		if ( ( best->extraFlags & 2u ) != 0u )
			comp.flags |= SightSenseComponent::kFlagBacklitSilhouette;

		comp.primaryTarget = tgt.entity;
		comp.primaryTargetPos[0] = tgt.posM.x;
		comp.primaryTargetPos[1] = tgt.posM.y;
		comp.primaryTargetPos[2] = tgt.posM.z;
		comp.primaryIntensity = intensity;
		comp.primaryConfidence = conf;
		comp.primaryUncertaintyM = uncM;
		comp.lastSeenTimeSec = env.simTimeSec;
		comp.primaryTag = best->semanticTag;
		comp.primaryCone = zone;
		comp.activeSpectralBand = best->spectralBand;

		SensoryObservation obs{};
		obs.observerEntity = w.entity;
		obs.sourceEntity = tgt.entity;
		obs.setEstimatedPos( tgt.posM );
		obs.setBearing( detail::safeNormalize3( tgt.posM - eyePos, w.pose.forwardDir() ) );
		obs.uncertaintyRadiusM = uncM;
		obs.intensity = intensity;
		obs.confidence = conf;
		obs.timestampSec = env.simTimeSec;
		obs.chemicalOrSemanticTag = best->semanticTag;
		obs.setAuxMetric( static_cast<float>( best->spectralBand ) );
		obs.modality = SenseModality::Sight;
		obs.subChannel = best->coneZone;
		obs.flags = SensoryObservation::kFlagValid;
		w.primaryObs = obs;
	}

public:
	explicit SightSenseSystem( const SightSenseConfig& cfg = {} ) : cfg_( cfg ) {
		reserve( cfg_.maxObservers, cfg_.maxTargets );
	}

	void reserve( size_t maxObservers, size_t maxTargets ) {
		maxCandidatesPerObserver_ = std::clamp<uint32_t>( cfg_.maxCandidatesPerObserver, 1u, 64u );
		losCacheSlots_ = std::clamp<uint32_t>( cfg_.losCacheSlotsPerEntity, 1u, 64u );
		const size_t padTargets = ( maxTargets + 3u ) & ~size_t( 3u );
		profiles_.reserve( 32u );
		work_.resize( maxObservers );
		candidatesFlat_.resize( maxObservers * maxCandidatesPerObserver_ );
		const size_t rowCap = std::max<size_t>( 1u, maxObservers );
		losCacheFlat_.assign( rowCap * losCacheSlots_, LosCacheEntry{} );
		losRowMeta_.assign( rowCap, LosRowMeta{} );
		const uint32_t losHashSz = nextPow2AtLeast( rowCap * 2u + 8u );
		losRowHash_.assign( losHashSz, kNoLosRow );
		losRowHashMask_ = losHashSz - 1u;
		losRowsUsed_ = 0u;
		losTickEpoch_ = 0u;
		targets_.reserve( maxTargets );
		tgtPosX_.resize( padTargets, 1e9f );
		tgtPosY_.resize( padTargets, 1e9f );
		tgtPosZ_.resize( padTargets, 1e9f );
		tgtTeam_.resize( padTargets, 0xFFFFu );
		tgtActive_.resize( padTargets, 0u );
		flashes_.resize( cfg_.maxFlashesPerTick );
		observations_.reserve( maxObservers * 2u );
	}

	uint16_t registerProfile( const SightProfile& prof ) {
		for ( uint16_t i = 0u; i < static_cast<uint16_t>( profiles_.size() ); ++i ) {
			if ( std::memcmp( &profiles_[i], &prof, sizeof( SightProfile ) ) == 0 )
				return i;
		}
		const uint16_t idx = static_cast<uint16_t>( profiles_.size() );
		profiles_.push_back( prof );
		return idx;
	}

	void clearTargets() noexcept { targets_.clear(); }

	uint32_t addTarget( const SightTarget& tgt ) {
		const uint32_t idx = static_cast<uint32_t>( targets_.size() );
		targets_.push_back( tgt );
		const size_t padded = ( targets_.size() + 3u ) & ~size_t( 3u );
		if ( tgtPosX_.size() < padded ) {
			tgtPosX_.resize( padded, 1e9f );
			tgtPosY_.resize( padded, 1e9f );
			tgtPosZ_.resize( padded, 1e9f );
			tgtTeam_.resize( padded, 0xFFFFu );
			tgtActive_.resize( padded, 0u );
		}
		return idx;
	}

	void updateTarget( uint32_t idx, V3 posM, V3 velMps, float camouflageFactor01 = 1.0f,
					   float backlitSilhouette01 = 0.0f, bool active = true ) noexcept {
		if ( idx < targets_.size() ) {
			targets_[idx].posM = posM;
			targets_[idx].velMps = velMps;
			targets_[idx].camouflageFactor01 = camouflageFactor01;
			targets_[idx].backlitSilhouette01 = backlitSilhouette01;
			targets_[idx].active = active;
		}
	}

	bool submitFlash( const FlashStimulus& fl ) noexcept {
		if ( flashCount_ >= flashes_.size() )
			return false;
		flashes_[flashCount_++] = fl;
		return true;
	}

	// Evaluate ONLY entities that have SightSenseComponent attached (0 cycles for blind entities!).
	void tick( Registry& registry, float dtSec, const SensoryEnvironment& env, SensoryLosCallback los = {},
			   engine::events::EventBus* bus = nullptr, engine::events::SimTimeNs simTimeNs = 0u,
			   engine::events::DomainId domain = engine::events::kGlobalDomain,
			   uint32_t maxThreads = 0u ) noexcept {
		observations_.clear();
		lastTickLosChecks_ = 0u;
		if ( dtSec <= 0.0f ) {
			flashCount_ = 0u;
			return;
		}

		if ( ++losTickEpoch_ == 0u )
			losTickEpoch_ = 1u;

		// Gather ONLY entities with SightSenseComponent + SensoryPoseComponent (0 allocs)
		workCount_ = 0u;
		registry.view<SightSenseComponent, SensoryPoseComponent>(
			[&]( Entity e, const SightSenseComponent& comp, const SensoryPoseComponent& pose ) noexcept {
				if ( workCount_ < work_.size() ) {
					auto& slot = work_[workCount_++];
					slot.entity = e;
					slot.pose = pose;
					slot.comp = comp;
				}
			} );

		if ( workCount_ == 0u ) {
			flashCount_ = 0u;
			return;
		}

		syncTargetSoA();

		const uint32_t effectiveThreads = ( workCount_ >= cfg_.parallelMinObservers ) ? maxThreads : 1u;

		// Phase 1: Parallel 18-core (chunked, zero false-sharing) + 4-wide NEON broadphase
		if ( effectiveThreads == 1u ) {
			for ( size_t i = 0u; i < workCount_; ++i )
				evaluateObserverBroadphase( i, dtSec, env );
		} else {
			engine::core::allCoreTeam().parallelForRangesDynamic(
				workCount_, 32u,
				[&]( size_t start, size_t end, uint32_t ) noexcept {
					for ( size_t i = start; i < end; ++i )
						evaluateObserverBroadphase( i, dtSec, env );
				},
				effectiveThreads );
		}

		// Phase 2: Deterministic round-robin time-sliced LOS occlusion pass
		uint32_t losUsed = 0u;
		const uint32_t budget = cfg_.losBudgetPerTick;
		const uint32_t startCursor =
			workCount_ > 0u ? ( losRoundRobinCursor_ % static_cast<uint32_t>( workCount_ ) ) : 0u;
		uint32_t nextCursor = startCursor;

		for ( size_t step = 0u; step < workCount_; ++step ) {
			const size_t i = ( static_cast<size_t>( startCursor ) + step ) % workCount_;
			auto& w = work_[i];
			if ( w.candidateCount == 0u )
				continue;
			const V3 eye = w.pose.positionM();
			LosCandidate* cands = observerCandidates( i );
			for ( uint16_t k = 0u; k < w.candidateCount; ++k ) {
				auto& cand = cands[k];
				const auto& tgt = targets_[cand.targetIdx];
				if ( losUsed < budget ) {
					const bool clear = los.isClear( eye, tgt.posM, w.entity, tgt.entity );
					if ( auto* entry = upsertLosCache( w.entity, tgt.entity, env.simTimeSec ) ) {
						entry->lastCheckSec = env.simTimeSec;
						entry->clear = clear ? 1u : 0u;
					}
					cand.losClear = clear ? 1u : 0u;
					++losUsed;
					nextCursor = static_cast<uint32_t>( ( i + 1u ) % workCount_ );
				} else {
					const auto* cached = findLosCache( w.entity, tgt.entity );
					const bool cacheFresh =
						( cached != nullptr ) &&
						( ( env.simTimeSec - cached->lastCheckSec ) <= cfg_.losCacheTtlSec );
					cand.losClear = ( cacheFresh && cached->clear != 0u ) ? 1u : 0u;
				}
			}
		}
		losRoundRobinCursor_ = nextCursor;
		lastTickLosChecks_ = losUsed;

		// Phase 3: Post-LOS observation synthesis (parallel only when large enough to amortize barrier)
		if ( effectiveThreads == 1u || workCount_ < 2048u ) {
			for ( size_t i = 0u; i < workCount_; ++i )
				finalizeObserverPostLos( i, env );
		} else {
			engine::core::allCoreTeam().parallelForRangesDynamic(
				workCount_, 64u,
				[&]( size_t start, size_t end, uint32_t ) noexcept {
					for ( size_t i = start; i < end; ++i )
						finalizeObserverPostLos( i, env );
				},
				effectiveThreads );
		}

		// Phase 4: Deterministic writeback to Registry + EventBus publish (0 allocs!)
		uint16_t order = 0u;
		for ( size_t i = 0u; i < workCount_; ++i ) {
			const auto& w = work_[i];
			(void)registry.replace<SightSenseComponent>( w.entity, w.comp );
			if ( w.primaryObs.isValid() ) {
				(void)observations_.push( w.primaryObs );
				if ( bus != nullptr ) {
					(void)bus->tryPublish<SensoryStimulusEvent>(
						simTimeNs, domain, SensoryStimulusEvent{ w.primaryObs }, w.entity, order++ );
				}
			}
			if ( w.hasGlareObs ) {
				(void)observations_.push( w.glareObs );
				if ( bus != nullptr ) {
					(void)bus->tryPublish<SensoryStimulusEvent>(
						simTimeNs, domain, SensoryStimulusEvent{ w.glareObs }, w.entity, order++ );
				}
			}
		}

		flashCount_ = 0u;
	}

	[[nodiscard]] std::span<const SensoryObservation> observations() const noexcept {
		return observations_.span();
	}
	[[nodiscard]] size_t profileCount() const noexcept { return profiles_.size(); }
	[[nodiscard]] uint32_t lastTickLosChecks() const noexcept { return lastTickLosChecks_; }
	[[nodiscard]] size_t lastEvaluatedCount() const noexcept { return workCount_; }
	[[nodiscard]] const SightSenseConfig& config() const noexcept { return cfg_; }
	static constexpr size_t bytesPerComponent() noexcept { return sizeof( SightSenseComponent ); }
};

} // namespace engine::ai::senses
