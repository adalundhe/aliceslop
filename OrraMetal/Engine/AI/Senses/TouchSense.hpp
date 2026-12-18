#pragma once

#include "Engine/AI/Senses/SensoryCommon.hpp"
#include "Engine/Materials/MaterialTraits.hpp"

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
// Independent Composable Touch / Somatosensory Sense (4 Sub-Channels)
//
// 1. Cutaneous Contact & Pressure (garment/body brush, grab, raindrop pelt,
//    weapon graze with anatomical zone awareness — back-of-neck reflex!).
// 2. Substrate Seismic / Vibration Sensing (footsteps & collapses transmitted
//    through ground/floor weighted directly by MaterialTraits impedance &
//    elastodynamic Rayleigh-wave damping — stone/wood carry far; mud damps!).
// 3. Air-Draft & Vortex Wake Sensing (detects local velocity shear from a fast
//    blade swing or sprint right behind the entity in total pitch darkness!).
// 4. Thermoception & Nociception (radiant fire/lamp heat flux, cold rain
//    thermal drain, and localized pain impulses).
//
// 4-wide ARM64 NEON + 18-core AllCoreTeam evaluation, 0 steady-state allocs,
// bitwise 1T == 18T determinism, 0 B paid when unattached.
// ============================================================================

enum TouchChannelMask : uint8_t {
	kTouchNone = 0u,
	kTouchCutaneous = 1u << 0u,
	kTouchSeismic = 1u << 1u,
	kTouchAirDraft = 1u << 2u,
	kTouchThermal = 1u << 3u,
	kTouchAll = kTouchCutaneous | kTouchSeismic | kTouchAirDraft | kTouchThermal,
};

enum class AnatomicalZone : uint8_t {
	Generic = 0u,
	Head = 1u,
	Face = 2u,
	BackOfNeck = 3u,
	TorsoFront = 4u,
	TorsoBack = 5u,
	LeftArm = 6u,
	RightArm = 7u,
	Hands = 8u,
	Legs = 9u,
	Feet = 10u,
};

enum class CutaneousContactKind : uint8_t {
	GarmentBrush = 0u,
	BodyBrush = 1u,
	Grab = 2u,
	RaindropPelt = 3u,
	WeaponGraze = 4u,
};

enum class AirWakeKind : uint8_t {
	BladeSwing = 0u,
	SprintWake = 1u,
	DoorGust = 2u,
	ProjectilePass = 3u,
};

struct TouchSenseConfig {
	uint32_t maxEntities = 512u;
	uint32_t maxCutaneousEvents = 256u;
	uint32_t maxSeismicEvents = 256u;
	uint32_t maxAirWakes = 256u;
	uint32_t maxThermalSources = 128u;
	uint32_t maxPainEvents = 128u;
	float seismicReferenceImpedanceRayl = 1.0e7f;
	float seismicAttenuationScale = 1.0f;
	float airWakeShearThresholdPa = 0.45f;
	float radiantHeatThresholdWm2 = 35.0f;
	float radiantHeatFullScaleWm2 = 600.0f;
	float coldRainDrainThresholdC = -1.2f;
	float skinThermalTauSec = 3.5f;
	uint32_t parallelMinEntities = 32u;

	[[nodiscard]] static engine::core::ConfigResult<TouchSenseConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		TouchSenseConfig cfg{};
		cfg.maxEntities = r.requireUint( "max_entities", 1u, 1048576u );
		cfg.maxCutaneousEvents = r.requireUint( "max_cutaneous_events", 1u, 65536u );
		cfg.maxSeismicEvents = r.requireUint( "max_seismic_events", 1u, 65536u );
		cfg.maxAirWakes = r.requireUint( "max_air_wakes", 1u, 65536u );
		cfg.maxThermalSources = r.requireUint( "max_thermal_sources", 1u, 65536u );
		cfg.maxPainEvents = r.requireUint( "max_pain_events", 1u, 65536u );
		cfg.seismicReferenceImpedanceRayl =
			r.requireFloat( "seismic_reference_impedance_rayl", 1.0e4f, 1.0e9f );
		cfg.seismicAttenuationScale = r.requireFloat( "seismic_attenuation_scale", 0.05f, 10.0f );
		cfg.airWakeShearThresholdPa = r.requireFloat( "air_wake_shear_threshold_pa", 0.01f, 50.0f );
		cfg.radiantHeatThresholdWm2 = r.requireFloat( "radiant_heat_threshold_wm2", 1.0f, 500.0f );
		cfg.radiantHeatFullScaleWm2 = r.requireFloat( "radiant_heat_full_scale_wm2", 50.0f, 10000.0f );
		cfg.coldRainDrainThresholdC = r.requireFloat( "cold_rain_drain_threshold_c", -20.0f, -0.05f );
		cfg.skinThermalTauSec = r.requireFloat( "skin_thermal_tau_sec", 0.1f, 60.0f );
		cfg.parallelMinEntities = r.requireUint( "parallel_min_entities", 1u, 65536u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<TouchSenseConfig>( std::move( st ).error() );
		return engine::core::configOk<TouchSenseConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const TouchSenseConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<TouchSenseConfig>( "AI/Senses/TouchSense" );
	}
};

// Shared immutable species somatosensory Resource (deduplicated once per species).
struct TouchProfile {
	uint8_t enabledChannels = kTouchAll;
	uint8_t pad[3]{};
	float cutaneousThresholdKPa = 0.25f;
	float cutaneousGain = 1.0f;
	float backOfNeckAlertGain = 2.4f;
	float seismicThreshold = 0.035f; // Minimum received ground vibration amplitude
	float seismicMaxRangeM = 28.0f;
	float seismicGain = 1.0f;
	float airDraftSensitivity = 1.0f;
	float airDraftMaxRangeM = 4.5f;
	float thermalSensitivity = 1.0f;
	float thermalMaxRangeM = 18.0f;
	float coldInsulation01 = 0.35f; // Clothing/fur thermal insulation against cold rain

	static constexpr TouchProfile humanGuard() noexcept {
		TouchProfile p{};
		p.enabledChannels = kTouchAll;
		p.seismicThreshold = 0.08f;
		p.seismicMaxRangeM = 18.0f;
		p.seismicGain = 0.85f;
		p.airDraftSensitivity = 1.05f;
		p.coldInsulation01 = 0.45f;
		return p;
	}

	static constexpr TouchProfile blindSubterranean() noexcept {
		TouchProfile p{};
		p.enabledChannels = kTouchSeismic | kTouchAirDraft | kTouchCutaneous | kTouchThermal;
		p.seismicThreshold = 0.012f; // Ultra-sensitive substrate vibration mechanoreceptors!
		p.seismicMaxRangeM = 45.0f;
		p.seismicGain = 2.20f;
		p.airDraftSensitivity = 1.75f;
		p.airDraftMaxRangeM = 7.0f;
		return p;
	}

	static constexpr TouchProfile foragingRodent() noexcept {
		TouchProfile p{};
		p.enabledChannels = kTouchSeismic | kTouchAirDraft | kTouchCutaneous;
		p.seismicThreshold = 0.018f;
		p.seismicMaxRangeM = 30.0f;
		p.seismicGain = 1.85f;
		p.airDraftSensitivity = 2.10f; // Whisker/vibrissae air-wake detection!
		p.airDraftMaxRangeM = 5.0f;
		return p;
	}

	static constexpr TouchProfile seismicOnlySensor() noexcept {
		TouchProfile p{};
		p.enabledChannels = kTouchSeismic;
		p.seismicThreshold = 0.015f;
		p.seismicMaxRangeM = 40.0f;
		p.seismicGain = 2.0f;
		return p;
	}
};

// Compact 68-byte per-entity Touch component (0 B paid when unattached!).
struct TouchSenseComponent {
	using Traits = engine::ecs::TraitsList<SensoryReceiverTrait, TouchSenseTrait>;
	using Handles = engine::ecs::Messages<QuerySensoryStatusMsg>;

	static constexpr uint16_t kFlagEnabled = 1u << 0u;
	static constexpr uint16_t kFlagCutaneousHit = 1u << 1u;
	static constexpr uint16_t kFlagSeismicHit = 1u << 2u;
	static constexpr uint16_t kFlagAirDraftHit = 1u << 3u;
	static constexpr uint16_t kFlagThermalHit = 1u << 4u;
	static constexpr uint16_t kFlagPainHit = 1u << 5u;

	uint16_t profileIdx = 0u;								 //  2 B
	uint16_t flags = kFlagEnabled;							 //  2 B
	float skinTempDeltaC = 0.0f;							 //  4 B
	float radiantFluxWm2 = 0.0f;							 //  4 B
	float seismicPeakAccel = 0.0f;							 //  4 B
	float airShearPa = 0.0f;								 //  4 B
	Entity primarySource{};									 //  8 B
	float estimatedPos[3]{ 0.0f, 0.0f, 0.0f };				 // 12 B
	float bearing[3]{ 1.0f, 0.0f, 0.0f };					 // 12 B
	float intensity = 0.0f;									 //  4 B
	float confidence = 0.0f;								 //  4 B
	float lastTouchedTimeSec = -1.0f;						 //  4 B
	uint16_t semanticTag = 0u;								 //  2 B
	SenseModality dominantSubModality = SenseModality::None; //  1 B
	AnatomicalZone anatomicalZone = AnatomicalZone::Generic; //  1 B

	[[nodiscard]] bool isEnabled() const noexcept { return ( flags & kFlagEnabled ) != 0u; }
	[[nodiscard]] bool feltCutaneous() const noexcept { return ( flags & kFlagCutaneousHit ) != 0u; }
	[[nodiscard]] bool feltSeismic() const noexcept { return ( flags & kFlagSeismicHit ) != 0u; }
	[[nodiscard]] bool feltAirDraft() const noexcept { return ( flags & kFlagAirDraftHit ) != 0u; }
	[[nodiscard]] bool feltThermal() const noexcept { return ( flags & kFlagThermalHit ) != 0u; }
	[[nodiscard]] bool feltPain() const noexcept { return ( flags & kFlagPainHit ) != 0u; }
	[[nodiscard]] bool feltAnythingThisTick() const noexcept {
		return ( flags & ( kFlagCutaneousHit | kFlagSeismicHit | kFlagAirDraftHit | kFlagThermalHit |
						   kFlagPainHit ) ) != 0u;
	}
	[[nodiscard]] V3 bearingDir() const noexcept { return V3{ bearing[0], bearing[1], bearing[2] }; }

	[[nodiscard]] auto receive( const QuerySensoryStatusMsg&, const SensoryStatusSummary& prior ) const {
		SensoryStatusSummary next = prior;
		next.attachedModalityMask |= kModalityBitTouchAny;
		if ( feltCutaneous() )
			next.activeStimulusMask |= kModalityBitTouchCutaneous;
		if ( feltSeismic() )
			next.activeStimulusMask |= kModalityBitTouchSeismic;
		if ( feltAirDraft() )
			next.activeStimulusMask |= kModalityBitTouchAirDraft;
		if ( feltThermal() || feltPain() )
			next.activeStimulusMask |= kModalityBitTouchThermal;
		if ( feltAnythingThisTick() &&
			 ( confidence > next.peakConfidence ||
			   ( confidence == next.peakConfidence && intensity > next.peakIntensity ) ) ) {
			next.peakIntensity = intensity;
			next.peakConfidence = confidence;
			next.dominantModality = dominantSubModality;
		}
		return engine::fx::succeed<engine::fx::Never, SensoryQueryServices>( next );
	}
};
static_assert( sizeof( TouchSenseComponent ) == 68u );
static_assert( std::is_trivially_copyable_v<TouchSenseComponent> );

// ============================================================================
// 4 Somatosensory Input Event Types
// ============================================================================
struct CutaneousContactEvent {
	Entity observerEntity{};
	Entity sourceEntity{};
	V3 contactPosM{ 0.0f, 0.0f, 0.0f };
	float pressureKPa = 1.0f;
	CutaneousContactKind kind = CutaneousContactKind::BodyBrush;
	AnatomicalZone zone = AnatomicalZone::TorsoBack;
	uint16_t pad = 0u;
};

struct SeismicImpulseEvent {
	Entity sourceEntity{};
	V3 originPosM{ 0.0f, 0.0f, 0.0f };
	float impulseEnergyJ = 25.0f; // Footstep ~15-45 J; collapse ~5000+ J
	float dominantFreqHz = 28.0f; // Rayleigh wave dominant frequency
	float maxRangeM = 35.0f;
	uint32_t substrateStockId = engine::materials::StockWhin; // Direct MaterialTraits stock!
	float substrateWetness01 = 0.0f;
	float substrateIce01 = 0.0f;
	uint16_t teamId = 0u;
	uint16_t semanticTag = toTagU16( SensoryTag::SeismicFootstep );
};

struct AirWakeEvent {
	Entity sourceEntity{};
	V3 originPosM{ 0.0f, 0.0f, 0.0f };
	V3 velocityMps{ 0.0f, 0.0f, 0.0f }; // Blade or sprinter velocity vector
	float wakeRadiusM = 1.6f;			// Vortex core influence radius
	float characteristicWidthM = 0.12f; // Blade chord / torso width
	AirWakeKind kind = AirWakeKind::BladeSwing;
	uint8_t pad = 0u;
	uint16_t teamId = 0u;
};

struct ThermalSource {
	Entity sourceEntity{};
	V3 posM{ 0.0f, 0.0f, 0.0f };
	float radiantPowerW = 12000.0f; // Campfire ~10-40 kW, oil lamp ~150 W, forge ~80 kW
	float maxRangeM = 16.0f;
	uint16_t semanticTag = toTagU16( SensoryTag::RadiantHeat );
	uint16_t pad = 0u;
	bool active = true;

	static ThermalSource fromBlackbody( Entity src, V3 posM, float surfaceTempC, float areaM2,
										float emissivity = 0.92f, float ambientTempC = 14.0f,
										float maxRangeM = 16.0f ) noexcept {
		const double tK = static_cast<double>( surfaceTempC ) + 273.15;
		const double aK = static_cast<double>( ambientTempC ) + 273.15;
		const double t4 = tK * tK * tK * tK;
		const double a4 = aK * aK * aK * aK;
		const float powerW = static_cast<float>(
			std::max( 0.0, static_cast<double>( emissivity ) * static_cast<double>( kSensoryStefanBoltzmann ) *
							   static_cast<double>( areaM2 ) * ( t4 - a4 ) ) );
		return ThermalSource{ src, posM, powerW, maxRangeM, toTagU16( SensoryTag::RadiantHeat ), 0u, true };
	}
};

struct PainImpulseEvent {
	Entity observerEntity{};
	Entity sourceEntity{};
	V3 impactPosM{ 0.0f, 0.0f, 0.0f };
	float painIntensity01 = 0.8f;
	AnatomicalZone zone = AnatomicalZone::TorsoFront;
	uint8_t pad[3]{};
};

// Direct MaterialTraits-backed substrate seismic propagation descriptor.
struct SubstrateSeismicProps {
	float impedanceRayl = 1.0e7f;
	float waveSpeedMps = 3500.0f;
	float dampingRatio = 0.45f;
	float couplingFactor = 1.0f;
};

[[nodiscard]] inline SubstrateSeismicProps
evaluateSubstrateSeismic( uint32_t stockId, float wetness01, float ice01,
						  float refImpedanceRayl = 1.0e7f ) noexcept {
	const auto base = engine::materials::detail::stockBaseline( stockId );
	const float bulkModulusPa = std::max( 1.0e6f, base.youngsPa / 1.5f );
	const float cRaw = std::sqrt( bulkModulusPa / std::max( 1.0f, base.densityKgM3 ) );
	const engine::materials::BulkTrait bulk{ base.densityKgM3, bulkModulusPa, base.densityKgM3 * cRaw, cRaw };
	const engine::materials::MechanicalTrait mech{ base.youngsPa,	   0.25f,
												   base.yieldPa,	   base.fractureJm2,
												   base.dryFriction,   base.wetFriction,
												   base.dryFriction,   base.restitution,
												   base.durabilityJm2, base.compliancePerPa,
												   base.yieldPa,	   base.yieldPa };
	const engine::materials::PorousTrait porous{ base.porosity,
												 base.capPorosity,
												 1.0e-5f,
												 base.sorptivity,
												 base.conductivityMps,
												 base.advDeg,
												 base.recDeg,
												 base.manningN,
												 0.01f,
												 0.1f,
												 20.0f,
												 0.38f };
	const auto resp = engine::materials::synthesizeAcousticFracture(
		bulk, mech, porous, detail::clamp01( wetness01 ), detail::clamp01( ice01 ) );

	const float rhoEff = bulk.densityKgM3 + porous.connectedPorosity * detail::clamp01( wetness01 ) * 1000.0f;
	const float cEff = resp.impedanceRayl / std::max( 1.0f, rhoEff );
	const float coupling =
		detail::clamp01( std::sqrt( resp.impedanceRayl / std::max( 1.0e4f, refImpedanceRayl ) ) );
	return SubstrateSeismicProps{ resp.impedanceRayl, std::max( 20.0f, cEff ), resp.dampingRatio, coupling };
}

class SomatosensorySystem {
	struct EntityWork {
		Entity entity{};
		SensoryPoseComponent pose{};
		TouchSenseComponent comp{};
		std::array<SensoryObservation, 4u> outObs{};
		uint8_t obsCount = 0u;
		uint8_t pad[3]{};
	};

	TouchSenseConfig cfg_{};
	std::vector<TouchProfile> profiles_{};
	std::vector<EntityWork> work_{};
	size_t workCount_ = 0u;

	std::vector<CutaneousContactEvent> cutaneous_{};
	size_t cutaneousCount_ = 0u;
	std::vector<SeismicImpulseEvent> seismic_{};
	size_t seismicCount_ = 0u;
	alignas( 16 ) std::vector<float> seisPosX_{};
	alignas( 16 ) std::vector<float> seisPosY_{};
	alignas( 16 ) std::vector<float> seisPosZ_{};
	alignas( 16 ) std::vector<float> seisMaxRangeSq_{};
	std::vector<SubstrateSeismicProps> seisProps_{};

	std::vector<AirWakeEvent> airWakes_{};
	size_t airWakeCount_ = 0u;
	std::vector<ThermalSource> thermalSources_{};
	std::vector<PainImpulseEvent> painEvents_{};
	size_t painCount_ = 0u;

	ObservationStream observations_{};

	static float anatomicalSensitivity( AnatomicalZone zone, const TouchProfile& prof ) noexcept {
		switch ( zone ) {
			case AnatomicalZone::BackOfNeck:
				return prof.backOfNeckAlertGain;
			case AnatomicalZone::Face:
			case AnatomicalZone::Hands:
				return 1.65f;
			case AnatomicalZone::Head:
			case AnatomicalZone::TorsoBack:
				return 1.25f;
			case AnatomicalZone::Feet:
				return 1.15f;
			default:
				return 1.0f;
		}
	}

	void syncSeismicSoA() noexcept {
		const size_t n = seismicCount_;
		const size_t padded = ( n + 3u ) & ~size_t( 3u );
		for ( size_t i = 0u; i < n; ++i ) {
			const auto& s = seismic_[i];
			seisPosX_[i] = s.originPosM.x;
			seisPosY_[i] = s.originPosM.y;
			seisPosZ_[i] = s.originPosM.z;
			seisMaxRangeSq_[i] = s.maxRangeM * s.maxRangeM;
			seisProps_[i] = evaluateSubstrateSeismic( s.substrateStockId, s.substrateWetness01,
													  s.substrateIce01, cfg_.seismicReferenceImpedanceRayl );
		}
		for ( size_t i = n; i < padded; ++i ) {
			seisPosX_[i] = 1e9f;
			seisPosY_[i] = 1e9f;
			seisPosZ_[i] = 1e9f;
			seisMaxRangeSq_[i] = 0.0f;
		}
	}

	void evaluateEntity( size_t idx, float dtSec, const SensoryEnvironment& env,
						 SensoryLosCallback thermalLos ) noexcept {
		auto& w = work_[idx];
		auto& comp = w.comp;
		w.obsCount = 0u;

		comp.flags = static_cast<uint16_t>( comp.flags & TouchSenseComponent::kFlagEnabled );
		comp.radiantFluxWm2 = 0.0f;
		comp.seismicPeakAccel = 0.0f;
		comp.airShearPa = 0.0f;
		comp.intensity = 0.0f;
		comp.confidence = 0.0f;
		comp.semanticTag = toTagU16( SensoryTag::None );
		comp.dominantSubModality = SenseModality::None;

		if ( !comp.isEnabled() || comp.profileIdx >= profiles_.size() )
			return;

		const TouchProfile& prof = profiles_[comp.profileIdx];
		const V3 pos = w.pose.positionM();
		const V3 fwd = detail::safeNormalize3( w.pose.forwardDir() );

		auto recordDominant = [&]( const SensoryObservation& obs, AnatomicalZone zone ) noexcept {
			if ( w.obsCount < w.outObs.size() )
				w.outObs[w.obsCount++] = obs;
			if ( obs.intensity > comp.intensity ||
				 ( obs.intensity == comp.intensity && obs.confidence > comp.confidence ) ) {
				comp.primarySource = obs.sourceEntity;
				comp.estimatedPos[0] = obs.estimatedPos[0];
				comp.estimatedPos[1] = obs.estimatedPos[1];
				comp.estimatedPos[2] = obs.estimatedPos[2];
				comp.bearing[0] = obs.bearing[0];
				comp.bearing[1] = obs.bearing[1];
				comp.bearing[2] = obs.bearing[2];
				comp.intensity = obs.intensity;
				comp.confidence = obs.confidence;
				comp.lastTouchedTimeSec = env.simTimeSec;
				comp.semanticTag = obs.chemicalOrSemanticTag;
				comp.dominantSubModality = obs.modality;
				comp.anatomicalZone = zone;
			}
		};

		// --------------------------------------------------------------------
		// 1. Cutaneous Contact & Pressure Channel
		// --------------------------------------------------------------------
		if ( ( prof.enabledChannels & kTouchCutaneous ) != 0u ) {
			float bestCutScore = 0.0f;
			const CutaneousContactEvent* bestCut = nullptr;
			for ( size_t c = 0u; c < cutaneousCount_; ++c ) {
				const auto& ev = cutaneous_[c];
				if ( ev.observerEntity != w.entity )
					continue;
				const float zoneMul = anatomicalSensitivity( ev.zone, prof );
				const float effPress = ev.pressureKPa * zoneMul * prof.cutaneousGain;
				if ( effPress < prof.cutaneousThresholdKPa )
					continue;
				const float kindWeight =
					( ev.kind == CutaneousContactKind::WeaponGraze || ev.kind == CutaneousContactKind::Grab )
						? 1.5f
						: ( ( ev.kind == CutaneousContactKind::RaindropPelt ) ? 0.25f : 1.0f );
				const float score = effPress * kindWeight;
				if ( score > bestCutScore ) {
					bestCutScore = score;
					bestCut = &ev;
				}
			}
			if ( bestCut != nullptr ) {
				comp.flags |= TouchSenseComponent::kFlagCutaneousHit;
				const bool neckAlert = ( bestCut->zone == AnatomicalZone::BackOfNeck );
				const float intensity =
					detail::clamp01( ( neckAlert ? 0.45f : 0.0f ) + bestCutScore / ( bestCutScore + 1.8f ) );
				const float conf =
					detail::clamp01( neckAlert ? std::max( 0.90f, intensity ) : ( 0.55f + 0.40f * intensity ) );
				uint16_t tag = toTagU16( SensoryTag::BodyBrush );
				if ( neckAlert )
					tag = toTagU16( SensoryTag::BackOfNeckBrush );
				else if ( bestCut->kind == CutaneousContactKind::WeaponGraze )
					tag = toTagU16( SensoryTag::WeaponGraze );
				else if ( bestCut->kind == CutaneousContactKind::Grab )
					tag = toTagU16( SensoryTag::Grab );
				else if ( bestCut->kind == CutaneousContactKind::RaindropPelt )
					tag = toTagU16( SensoryTag::Rain );

				SensoryObservation obs{};
				obs.observerEntity = w.entity;
				obs.sourceEntity = bestCut->sourceEntity;
				obs.setEstimatedPos( bestCut->contactPosM );
				obs.setBearing( detail::safeNormalize3( bestCut->contactPosM - pos, -fwd ) );
				obs.uncertaintyRadiusM = 0.20f;
				obs.intensity = intensity;
				obs.confidence = conf;
				obs.timestampSec = env.simTimeSec;
				obs.chemicalOrSemanticTag = tag;
				obs.setAuxMetric( bestCut->pressureKPa );
				obs.modality = SenseModality::TouchCutaneous;
				obs.subChannel = static_cast<uint8_t>( bestCut->zone );
				const bool isThreat = neckAlert || bestCut->kind == CutaneousContactKind::WeaponGraze ||
									  bestCut->kind == CutaneousContactKind::Grab;
				obs.flags =
					SensoryObservation::kFlagValid | ( isThreat ? SensoryObservation::kFlagThreat : 0u );
				recordDominant( obs, bestCut->zone );
			}
		}

		// --------------------------------------------------------------------
		// 2. Substrate Seismic / Vibration Channel (MaterialTraits Impedance + NEON)
		// --------------------------------------------------------------------
		if ( ( prof.enabledChannels & kTouchSeismic ) != 0u && seismicCount_ > 0u ) {
			float bestAccel = 0.0f;
			const SeismicImpulseEvent* bestSeis = nullptr;
			float bestDistM = 0.0f;

			const float ox = pos.x;
			const float oy = pos.y;
			const float oz = pos.z;
			const float profMaxSq = prof.seismicMaxRangeM * prof.seismicMaxRangeM;

			auto evalScalarSeis = [&]( size_t sIdx ) noexcept {
				const auto& ev = seismic_[sIdx];
				if ( ev.sourceEntity == w.entity )
					return;
				if ( ev.teamId != 0u && ev.teamId == w.pose.teamId )
					return;
				const float dx = seisPosX_[sIdx] - ox;
				const float dy = seisPosY_[sIdx] - oy;
				const float dz = seisPosZ_[sIdx] - oz;
				const float dSq = dx * dx + dy * dy + dz * dz;
				const float maxR = std::min( ev.maxRangeM, prof.seismicMaxRangeM );
				if ( dSq > maxR * maxR )
					return;

				const float distM = std::sqrt( std::max( 0.25f, dSq ) );
				const auto& props = seisProps_[sIdx];
				// Elastodynamic Rayleigh surface wave: 1/sqrt(r) geometric spreading * exp(-alpha * r)
				const float alphaPerM = cfg_.seismicAttenuationScale *
										( kSensoryPi * ev.dominantFreqHz * props.dampingRatio ) /
										std::max( 20.0f, props.waveSpeedMps );
				const float geomSpread = 1.0f / std::sqrt( std::max( 1.0f, distM ) );
				const float energyScale = std::sqrt( std::max( 0.0f, ev.impulseEnergyJ ) / 25.0f );
				const float receivedAmp = energyScale * props.couplingFactor * geomSpread *
										  std::exp( -alphaPerM * distM ) * prof.seismicGain;

				if ( receivedAmp >= prof.seismicThreshold && receivedAmp > bestAccel ) {
					bestAccel = receivedAmp;
					bestSeis = &ev;
					bestDistM = distM;
				}
			};

#if defined( __ARM_NEON ) && defined( __aarch64__ )
			static constexpr uint32_t kLaneBits[4] = { 1u, 2u, 4u, 8u };
			const uint32x4_t vLaneBits = vld1q_u32( kLaneBits );
			const float32x4_t vOx = vdupq_n_f32( ox );
			const float32x4_t vOy = vdupq_n_f32( oy );
			const float32x4_t vOz = vdupq_n_f32( oz );
			const float32x4_t vProfMaxSq = vdupq_n_f32( profMaxSq );

			size_t sIdx = 0u;
			for ( ; sIdx + 4u <= seismicCount_; sIdx += 4u ) {
				const float32x4_t dx = vsubq_f32( vld1q_f32( seisPosX_.data() + sIdx ), vOx );
				const float32x4_t dy = vsubq_f32( vld1q_f32( seisPosY_.data() + sIdx ), vOy );
				const float32x4_t dz = vsubq_f32( vld1q_f32( seisPosZ_.data() + sIdx ), vOz );
				const float32x4_t dSq = vmlaq_f32( vmlaq_f32( vmulq_f32( dx, dx ), dy, dy ), dz, dz );
				const float32x4_t capSq = vminq_f32( vProfMaxSq, vld1q_f32( seisMaxRangeSq_.data() + sIdx ) );
				const uint32x4_t pass = vcleq_f32( dSq, capSq );
				uint32_t mask = vaddvq_u32( vandq_u32( pass, vLaneBits ) );
				while ( mask ) {
					const uint32_t lane = static_cast<uint32_t>( std::countr_zero( mask ) );
					mask &= mask - 1u;
					evalScalarSeis( sIdx + lane );
				}
			}
			for ( ; sIdx < seismicCount_; ++sIdx )
				evalScalarSeis( sIdx );
#else
			(void)profMaxSq;
			for ( size_t sIdx = 0u; sIdx < seismicCount_; ++sIdx )
				evalScalarSeis( sIdx );
#endif

			if ( bestSeis != nullptr ) {
				comp.flags |= TouchSenseComponent::kFlagSeismicHit;
				comp.seismicPeakAccel = bestAccel;
				const float intensity = detail::clamp01( bestAccel / ( bestAccel + 0.35f ) );
				const float conf = detail::clamp01( intensity * 0.85f + 0.12f );

				SensoryObservation obs{};
				obs.observerEntity = w.entity;
				obs.sourceEntity = bestSeis->sourceEntity;
				obs.setEstimatedPos( bestSeis->originPosM );
				obs.setBearing( detail::safeNormalize3( bestSeis->originPosM - pos, fwd ) );
				obs.uncertaintyRadiusM = std::max( 0.45f, bestDistM * 0.22f );
				obs.intensity = intensity;
				obs.confidence = conf;
				obs.timestampSec = env.simTimeSec;
				obs.chemicalOrSemanticTag = bestSeis->semanticTag;
				obs.setAuxMetric( std::min( 15.0f, bestAccel ) );
				obs.modality = SenseModality::TouchSeismic;
				obs.subChannel = static_cast<uint8_t>( AnatomicalZone::Feet );
				obs.flags = SensoryObservation::kFlagValid | SensoryObservation::kFlagThreat;
				recordDominant( obs, AnatomicalZone::Feet );
			}
		}

		// --------------------------------------------------------------------
		// 3. Air-Draft & Vortex Wake Channel (Blade Swing / Sprint in Pitch Darkness!)
		// --------------------------------------------------------------------
		if ( ( prof.enabledChannels & kTouchAirDraft ) != 0u && airWakeCount_ > 0u ) {
			float bestShearPa = 0.0f;
			const AirWakeEvent* bestWake = nullptr;
			const float maxR = prof.airDraftMaxRangeM;

			for ( size_t a = 0u; a < airWakeCount_; ++a ) {
				const auto& wk = airWakes_[a];
				if ( wk.sourceEntity == w.entity )
					continue;
				if ( wk.teamId != 0u && wk.teamId == w.pose.teamId )
					continue;
				const V3 diff = wk.originPosM - pos;
				const float dSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
				const float lim = std::min( maxR, wk.wakeRadiusM * 3.0f );
				if ( dSq > lim * lim )
					continue;
				const float speedSq = wk.velocityMps.x * wk.velocityMps.x +
									  wk.velocityMps.y * wk.velocityMps.y + wk.velocityMps.z * wk.velocityMps.z;
				if ( speedSq < 0.25f )
					continue;

				// Dynamic wake pressure & vortex shedding shear decaying with Gaussian wake radius
				const float sigma = std::max( 0.25f, wk.wakeRadiusM );
				const float spatialDecay = std::exp( -0.5f * dSq / ( sigma * sigma ) );
				const float sizeCoupling = std::clamp( wk.characteristicWidthM / 0.12f, 0.4f, 3.0f );
				const float qDynPa = 0.5f * kSensoryAirDensityKgM3 * speedSq * 0.08f * sizeCoupling *
									 spatialDecay * prof.airDraftSensitivity;
				if ( qDynPa >= cfg_.airWakeShearThresholdPa && qDynPa > bestShearPa ) {
					bestShearPa = qDynPa;
					bestWake = &wk;
				}
			}

			if ( bestWake != nullptr ) {
				comp.flags |= TouchSenseComponent::kFlagAirDraftHit;
				comp.airShearPa = bestShearPa;
				const float intensity = detail::clamp01( bestShearPa / ( bestShearPa + 4.5f ) );
				const float conf = detail::clamp01( 0.55f + 0.42f * intensity );
				const uint16_t tag = ( bestWake->kind == AirWakeKind::BladeSwing )
										 ? toTagU16( SensoryTag::BladeAirWake )
										 : toTagU16( SensoryTag::SprintAirWake );

				SensoryObservation obs{};
				obs.observerEntity = w.entity;
				obs.sourceEntity = bestWake->sourceEntity;
				obs.setEstimatedPos( bestWake->originPosM );
				obs.setBearing( detail::safeNormalize3( bestWake->originPosM - pos, -fwd ) );
				obs.uncertaintyRadiusM = 0.65f;
				obs.intensity = intensity;
				obs.confidence = conf;
				obs.timestampSec = env.simTimeSec;
				obs.chemicalOrSemanticTag = tag;
				obs.setAuxMetric( std::min( 15.0f, bestShearPa ) );
				obs.modality = SenseModality::TouchAirDraft;
				obs.subChannel = static_cast<uint8_t>( AnatomicalZone::BackOfNeck );
				obs.flags = SensoryObservation::kFlagValid | SensoryObservation::kFlagThreat;
				recordDominant( obs, AnatomicalZone::BackOfNeck );
			}
		}

		// --------------------------------------------------------------------
		// 4. Thermoception & Nociception Channel (Radiant Heat, Cold Rain Drain, Pain)
		// --------------------------------------------------------------------
		if ( ( prof.enabledChannels & kTouchThermal ) != 0u ) {
			float totalFluxWm2 = 0.0f;
			float bestFluxWm2 = 0.0f;
			const ThermalSource* bestHeat = nullptr;
			for ( const auto& src : thermalSources_ ) {
				if ( !src.active || src.sourceEntity == w.entity )
					continue;
				const V3 diff = src.posM - pos;
				const float dSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
				const float maxR = std::min( src.maxRangeM, prof.thermalMaxRangeM );
				if ( dSq > maxR * maxR )
					continue;
				if ( !thermalLos.isClear( pos, src.posM, w.entity, src.sourceEntity ) )
					continue;
				const float flux = src.radiantPowerW / ( 4.0f * kSensoryPi * std::max( 0.25f, dSq ) );
				totalFluxWm2 += flux;
				if ( flux > bestFluxWm2 ) {
					bestFluxWm2 = flux;
					bestHeat = &src;
				}
			}
			comp.radiantFluxWm2 = totalFluxWm2;

			// Update skin temperature drift from radiant heating vs cold rain convective drain
			const float windSpeed = std::sqrt( env.windVelocityMps.x * env.windVelocityMps.x +
											   env.windVelocityMps.y * env.windVelocityMps.y +
											   env.windVelocityMps.z * env.windVelocityMps.z );
			const float coldDrive = std::max( 0.0f, 22.0f - env.ambientTempC ) *
									( 0.04f + 0.16f * detail::clamp01( env.rainIntensity01 ) ) *
									( 1.0f + 0.08f * windSpeed ) * ( 1.0f - prof.coldInsulation01 );
			const float heatDrive = ( totalFluxWm2 / 140.0f ) * prof.thermalSensitivity;
			const float targetDeltaC = std::clamp( heatDrive - coldDrive, -12.0f, 18.0f );
			const float thermAlpha = 1.0f - std::exp( -dtSec / std::max( 0.1f, cfg_.skinThermalTauSec ) );
			comp.skinTempDeltaC += ( targetDeltaC - comp.skinTempDeltaC ) * thermAlpha;

			// Nociception (localized pain) takes highest priority within thermal/nociceptive channel
			float bestPain = 0.0f;
			const PainImpulseEvent* winPain = nullptr;
			for ( size_t p = 0u; p < painCount_; ++p ) {
				if ( painEvents_[p].observerEntity == w.entity && painEvents_[p].painIntensity01 > bestPain ) {
					bestPain = painEvents_[p].painIntensity01;
					winPain = &painEvents_[p];
				}
			}

			if ( winPain != nullptr ) {
				comp.flags |= TouchSenseComponent::kFlagPainHit | TouchSenseComponent::kFlagThermalHit;
				SensoryObservation obs{};
				obs.observerEntity = w.entity;
				obs.sourceEntity = winPain->sourceEntity;
				obs.setEstimatedPos( winPain->impactPosM );
				obs.setBearing( detail::safeNormalize3( winPain->impactPosM - pos, fwd ) );
				obs.uncertaintyRadiusM = 0.15f;
				obs.intensity = detail::clamp01( winPain->painIntensity01 );
				obs.confidence = 0.98f;
				obs.timestampSec = env.simTimeSec;
				obs.chemicalOrSemanticTag = toTagU16( SensoryTag::PainImpulse );
				obs.modality = SenseModality::TouchThermal;
				obs.subChannel = static_cast<uint8_t>( winPain->zone );
				obs.flags = SensoryObservation::kFlagValid | SensoryObservation::kFlagThreat;
				recordDominant( obs, winPain->zone );
			} else if ( bestHeat != nullptr &&
						totalFluxWm2 * prof.thermalSensitivity >= cfg_.radiantHeatThresholdWm2 ) {
				comp.flags |= TouchSenseComponent::kFlagThermalHit;
				const float intensity = detail::clamp01( ( totalFluxWm2 * prof.thermalSensitivity ) /
														 cfg_.radiantHeatFullScaleWm2 );
				const float conf = detail::clamp01( 0.45f + 0.50f * intensity );

				SensoryObservation obs{};
				obs.observerEntity = w.entity;
				obs.sourceEntity = bestHeat->sourceEntity;
				obs.setEstimatedPos( bestHeat->posM );
				obs.setBearing( detail::safeNormalize3( bestHeat->posM - pos, fwd ) );
				const float dist = std::sqrt(
					std::max( 0.1f, ( bestHeat->posM.x - pos.x ) * ( bestHeat->posM.x - pos.x ) +
										( bestHeat->posM.y - pos.y ) * ( bestHeat->posM.y - pos.y ) +
										( bestHeat->posM.z - pos.z ) * ( bestHeat->posM.z - pos.z ) ) );
				obs.uncertaintyRadiusM = std::max( 0.4f, dist * 0.25f );
				obs.intensity = intensity;
				obs.confidence = conf;
				obs.timestampSec = env.simTimeSec;
				obs.chemicalOrSemanticTag = bestHeat->semanticTag;
				obs.setAuxMetric( std::min( 15.0f, totalFluxWm2 * 0.01f ) );
				obs.modality = SenseModality::TouchThermal;
				obs.subChannel = static_cast<uint8_t>( AnatomicalZone::Face );
				obs.flags = SensoryObservation::kFlagValid |
							( intensity > 0.55f ? SensoryObservation::kFlagThreat : 0u );
				recordDominant( obs, AnatomicalZone::Face );
			} else if ( comp.skinTempDeltaC <= cfg_.coldRainDrainThresholdC ) {
				comp.flags |= TouchSenseComponent::kFlagThermalHit;
				const float intensity = detail::clamp01( -comp.skinTempDeltaC / 8.0f );
				SensoryObservation obs{};
				obs.observerEntity = w.entity;
				obs.sourceEntity = Entity{};
				obs.setEstimatedPos( pos );
				obs.setBearing( V3{ 0.0f, 0.0f, 1.0f } );
				obs.uncertaintyRadiusM = 2.0f;
				obs.intensity = intensity;
				obs.confidence = 0.85f;
				obs.timestampSec = env.simTimeSec;
				obs.chemicalOrSemanticTag = toTagU16( SensoryTag::ColdDrain );
				obs.modality = SenseModality::TouchThermal;
				obs.subChannel = static_cast<uint8_t>( AnatomicalZone::TorsoFront );
				obs.flags = SensoryObservation::kFlagValid;
				recordDominant( obs, AnatomicalZone::TorsoFront );
			}
		}
	}

public:
	explicit SomatosensorySystem( const TouchSenseConfig& cfg = {} ) : cfg_( cfg ) {
		reserve( cfg_.maxEntities );
	}

	void reserve( size_t maxEntities ) {
		const size_t padSeis = ( cfg_.maxSeismicEvents + 3u ) & ~size_t( 3u );
		profiles_.reserve( 32u );
		work_.resize( maxEntities );
		cutaneous_.resize( cfg_.maxCutaneousEvents );
		seismic_.resize( cfg_.maxSeismicEvents );
		seisPosX_.resize( padSeis, 1e9f );
		seisPosY_.resize( padSeis, 1e9f );
		seisPosZ_.resize( padSeis, 1e9f );
		seisMaxRangeSq_.resize( padSeis, 0.0f );
		seisProps_.resize( cfg_.maxSeismicEvents );
		airWakes_.resize( cfg_.maxAirWakes );
		thermalSources_.reserve( cfg_.maxThermalSources );
		painEvents_.resize( cfg_.maxPainEvents );
		observations_.reserve( maxEntities * 4u );
	}

	uint16_t registerProfile( const TouchProfile& prof ) {
		for ( uint16_t i = 0u; i < static_cast<uint16_t>( profiles_.size() ); ++i ) {
			if ( std::memcmp( &profiles_[i], &prof, sizeof( TouchProfile ) ) == 0 )
				return i;
		}
		const uint16_t idx = static_cast<uint16_t>( profiles_.size() );
		profiles_.push_back( prof );
		return idx;
	}

	bool submitCutaneous( const CutaneousContactEvent& ev ) noexcept {
		if ( cutaneousCount_ >= cutaneous_.size() )
			return false;
		cutaneous_[cutaneousCount_++] = ev;
		return true;
	}

	bool submitSeismic( const SeismicImpulseEvent& ev ) noexcept {
		if ( seismicCount_ >= seismic_.size() )
			return false;
		seismic_[seismicCount_++] = ev;
		return true;
	}

	bool submitAirWake( const AirWakeEvent& ev ) noexcept {
		if ( airWakeCount_ >= airWakes_.size() )
			return false;
		airWakes_[airWakeCount_++] = ev;
		return true;
	}

	bool submitPain( const PainImpulseEvent& ev ) noexcept {
		if ( painCount_ >= painEvents_.size() )
			return false;
		painEvents_[painCount_++] = ev;
		return true;
	}

	void clearThermalSources() noexcept { thermalSources_.clear(); }

	uint32_t addThermalSource( const ThermalSource& src ) {
		const uint32_t idx = static_cast<uint32_t>( thermalSources_.size() );
		thermalSources_.push_back( src );
		return idx;
	}

	void tick( Registry& registry, float dtSec, const SensoryEnvironment& env,
			   SensoryLosCallback thermalLos = {}, engine::events::EventBus* bus = nullptr,
			   engine::events::SimTimeNs simTimeNs = 0u,
			   engine::events::DomainId domain = engine::events::kGlobalDomain,
			   uint32_t maxThreads = 0u ) noexcept {
		observations_.clear();
		if ( dtSec <= 0.0f ) {
			cutaneousCount_ = seismicCount_ = airWakeCount_ = painCount_ = 0u;
			return;
		}

		workCount_ = 0u;
		registry.view<TouchSenseComponent, SensoryPoseComponent>(
			[&]( Entity e, const TouchSenseComponent& comp, const SensoryPoseComponent& pose ) noexcept {
				if ( workCount_ < work_.size() ) {
					auto& slot = work_[workCount_++];
					slot.entity = e;
					slot.pose = pose;
					slot.comp = comp;
				}
			} );

		if ( workCount_ == 0u ) {
			cutaneousCount_ = seismicCount_ = airWakeCount_ = painCount_ = 0u;
			return;
		}

		syncSeismicSoA();

		const uint32_t effectiveThreads = ( workCount_ >= cfg_.parallelMinEntities ) ? maxThreads : 1u;
		if ( effectiveThreads == 1u ) {
			for ( size_t i = 0u; i < workCount_; ++i )
				evaluateEntity( i, dtSec, env, thermalLos );
		} else {
			engine::core::allCoreTeam().parallelForRangesDynamic(
				workCount_, 32u,
				[&]( size_t start, size_t end, uint32_t ) noexcept {
					for ( size_t i = start; i < end; ++i )
						evaluateEntity( i, dtSec, env, thermalLos );
				},
				effectiveThreads );
		}

		uint16_t order = 0u;
		for ( size_t i = 0u; i < workCount_; ++i ) {
			const auto& w = work_[i];
			(void)registry.replace<TouchSenseComponent>( w.entity, w.comp );
			for ( uint8_t k = 0u; k < w.obsCount; ++k ) {
				(void)observations_.push( w.outObs[k] );
				if ( bus != nullptr ) {
					(void)bus->tryPublish<SensoryStimulusEvent>(
						simTimeNs, domain, SensoryStimulusEvent{ w.outObs[k] }, w.entity, order++ );
				}
			}
		}

		cutaneousCount_ = seismicCount_ = airWakeCount_ = painCount_ = 0u;
	}

	[[nodiscard]] std::span<const SensoryObservation> observations() const noexcept {
		return observations_.span();
	}
	[[nodiscard]] size_t profileCount() const noexcept { return profiles_.size(); }
	[[nodiscard]] size_t lastEvaluatedCount() const noexcept { return workCount_; }
	[[nodiscard]] const TouchSenseConfig& config() const noexcept { return cfg_; }
	static constexpr size_t bytesPerComponent() noexcept { return sizeof( TouchSenseComponent ); }
};

} // namespace engine::ai::senses
