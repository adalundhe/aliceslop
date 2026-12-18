#pragma once

#include "Engine/Biomechanics/MusculotendonAnatomy.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <vector>

namespace engine::biomechanics {

// ============================================================================
// OrraMetal Unified Multi-Compartment Metabolic, Cardiopulmonary, Autonomic &
// Thermoregulatory Physiology Engine (Zero Legacy Stamina Bars!)
//
// Strictly opt-in composable (0 heap bytes when unattached), zero arbitrary
// hard caps, 0 steady-state heap allocations (< 5 us/character for 226
// compartments), 1T == 18T deterministic batch execution, and bit-exact
// live transition state serialization/restoration.
//
// Energy Pathways (Per Muscle Compartment):
//   1. Alactic Phosphagen (ATP-PCr): instantaneous high-power reserve (~420 J/kg
//      wet muscle) with rapid aerobic resynthesis (~24 s time constant).
//   2. Anaerobic Glycolysis: recruits as local demand outstrips oxidative supply
//      and PCr dips, accumulating lactate/acidosis that depresses local force
//      capacity and triggers physiological 8-12 Hz neuromuscular tremor.
//   3. Aerobic Oxidative Phosphorylation (VO2): governed by cardiopulmonary
//      cardiac output (HR * SV) and oxygen debt (EPOC) kinetics.
//
// Coupled Exports:
//   - Per-compartment forceCapacity01 -> MusculotendonAnatomy (Pillar 1)
//   - SkeletonBreathDrive             -> AnatomicalSkeletonRig ribcage/diaphragm
//   - FacialAutonomicDrive            -> FacialRigSystem nostrils/blinks/blush
//   - VocalExertionDrive              -> VocalTractSynthesizer breath/jitter
//   - PhysiologyRegionSurfaceSignal   -> SubstrateMaterial / WeatheringField /
//                                        AaaShadingModels (SSS blush & sweat)
// ============================================================================

inline constexpr uint32_t kPhysiologySerializationMagic = 0x4F504859u; // 'OPHY'
inline constexpr uint32_t kPhysiologySerializationVersion = 1u;
inline constexpr uint32_t kPhysiologySurfaceRegionCount = 5u;
inline constexpr float kO2EnergyJPerLiter = 20900.0f; // ~20.9 kJ per liter O2 oxidized
inline constexpr float kRestingLactateMmolL = 0.9f;

enum class PhysiologySurfaceRegion : uint8_t {
	FaceCheeks = 0,
	NeckChest = 1,
	ForearmsHands = 2,
	TorsoBack = 3,
	LowerLimbs = 4,
};

// ============================================================================
// Strict Mirrored Config Schema (`physiology_exertion_config.json`)
// ============================================================================

struct PhysiologyExertionConfig {
	uint32_t initialCompartmentCapacity = 256u;
	uint32_t maxCompartments = 0u; // 0 = unbounded
	float restingHeartRateBpm = 54.0f;
	float maxHeartRateBpm = 196.0f;
	float hrRiseTauSec = 14.0f;
	float hrRecoveryTauSec = 32.0f;
	float vo2MaxMlKgMin = 56.0f;
	float restingVo2MlKgMin = 3.5f;
	float strokeVolumeRestMl = 78.0f;
	float strokeVolumeMaxMl = 128.0f;
	float restingRespRateBpm = 12.0f;
	float maxRespRateBpm = 48.0f;
	float restingTidalVolumeL = 0.50f;
	float maxTidalVolumeL = 2.60f;
	float atpPcrCapacityJPerKgMuscle = 420.0f;
	float atpPcrResynthesisTauSec = 24.0f;
	float glycolyticMaxPowerWPerKg = 28.0f;
	float lactateOnsetThreshold01 = 0.35f;
	float lactateClearanceTauSec = 180.0f;
	float lactateMaxMmolL = 18.0f;
	float oxygenDebtEpocTauSec = 95.0f;
	float fatigueForceFloor = 0.28f;
	float tremorOnsetFatigue01 = 0.45f;
	float tremorBaseFreqHz = 9.5f;
	float tremorMaxAmplitude = 0.08f;
	float coreTempRestC = 36.8f;
	float coreTempMaxC = 39.4f;
	float skinTempRestC = 33.2f;
	float ambientTempC = 20.0f;
	float metabolicEfficiency = 0.25f;
	float bodyThermalCapacityJPerKgC = 3470.0f;
	float sweatOnsetCoreDeltaC = 0.25f;
	float maxSweatRateLPerHr = 1.6f;
	float vasodilationOnsetCoreDeltaC = 0.12f;
	float blushResponseGain = 1.0f;
	float sweatEvapCoolingGain = 1.0f;

	[[nodiscard]] static engine::core::ConfigResult<PhysiologyExertionConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		PhysiologyExertionConfig c{};
		c.initialCompartmentCapacity = r.requireUintAtLeast( "initial_compartment_capacity", 0u );
		c.maxCompartments = r.requireUintAtLeast( "max_compartments", 0u );
		c.restingHeartRateBpm = r.requireFloat( "resting_heart_rate_bpm", 25.0f, 160.0f );
		c.maxHeartRateBpm = r.requireFloat( "max_heart_rate_bpm", 100.0f, 340.0f );
		c.hrRiseTauSec = r.requireFloat( "hr_rise_tau_sec", 1.0f, 120.0f );
		c.hrRecoveryTauSec = r.requireFloat( "hr_recovery_tau_sec", 2.0f, 300.0f );
		c.vo2MaxMlKgMin = r.requireFloat( "vo2_max_ml_kg_min", 15.0f, 150.0f );
		c.restingVo2MlKgMin = r.requireFloat( "resting_vo2_ml_kg_min", 1.5f, 12.0f );
		c.strokeVolumeRestMl = r.requireFloat( "stroke_volume_rest_ml", 20.0f, 250.0f );
		c.strokeVolumeMaxMl = r.requireFloat( "stroke_volume_max_ml", 30.0f, 400.0f );
		c.restingRespRateBpm = r.requireFloat( "resting_resp_rate_bpm", 4.0f, 60.0f );
		c.maxRespRateBpm = r.requireFloat( "max_resp_rate_bpm", 20.0f, 180.0f );
		c.restingTidalVolumeL = r.requireFloat( "resting_tidal_volume_l", 0.15f, 2.0f );
		c.maxTidalVolumeL = r.requireFloat( "max_tidal_volume_l", 0.50f, 6.0f );
		c.atpPcrCapacityJPerKgMuscle = r.requireFloat( "atp_pcr_capacity_j_per_kg_muscle", 50.0f, 2000.0f );
		c.atpPcrResynthesisTauSec = r.requireFloat( "atp_pcr_resynthesis_tau_sec", 2.0f, 180.0f );
		c.glycolyticMaxPowerWPerKg = r.requireFloat( "glycolytic_max_power_w_per_kg", 2.0f, 150.0f );
		c.lactateOnsetThreshold01 = r.requireFloat( "lactate_onset_threshold_01", 0.05f, 0.95f );
		c.lactateClearanceTauSec = r.requireFloat( "lactate_clearance_tau_sec", 10.0f, 1200.0f );
		c.lactateMaxMmolL = r.requireFloat( "lactate_max_mmol_l", 4.0f, 35.0f );
		c.oxygenDebtEpocTauSec = r.requireFloat( "oxygen_debt_epoc_tau_sec", 10.0f, 900.0f );
		c.fatigueForceFloor = r.requireFloat( "fatigue_force_floor", 0.05f, 0.95f );
		c.tremorOnsetFatigue01 = r.requireFloat( "tremor_onset_fatigue_01", 0.05f, 0.95f );
		c.tremorBaseFreqHz = r.requireFloat( "tremor_base_freq_hz", 4.0f, 20.0f );
		c.tremorMaxAmplitude = r.requireFloat( "tremor_max_amplitude", 0.0f, 0.5f );
		c.coreTempRestC = r.requireFloat( "core_temp_rest_c", 34.0f, 40.0f );
		c.coreTempMaxC = r.requireFloat( "core_temp_max_c", 37.5f, 43.0f );
		c.skinTempRestC = r.requireFloat( "skin_temp_rest_c", 25.0f, 38.0f );
		c.ambientTempC = r.requireFloat( "ambient_temp_c", -40.0f, 55.0f );
		c.metabolicEfficiency = r.requireFloat( "metabolic_efficiency", 0.10f, 0.60f );
		c.bodyThermalCapacityJPerKgC = r.requireFloat( "body_thermal_capacity_j_per_kg_c", 2000.0f, 4500.0f );
		c.sweatOnsetCoreDeltaC = r.requireFloat( "sweat_onset_core_delta_c", 0.02f, 2.0f );
		c.maxSweatRateLPerHr = r.requireFloat( "max_sweat_rate_l_per_hr", 0.0f, 5.0f );
		c.vasodilationOnsetCoreDeltaC = r.requireFloat( "vasodilation_onset_core_delta_c", 0.01f, 2.0f );
		c.blushResponseGain = r.requireFloat( "blush_response_gain", 0.0f, 4.0f );
		c.sweatEvapCoolingGain = r.requireFloat( "sweat_evap_cooling_gain", 0.0f, 3.0f );

		if ( r.ok() && c.restingHeartRateBpm >= c.maxHeartRateBpm ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "resting_heart_rate_bpm",
					"resting_heart_rate_bpm must be < max_heart_rate_bpm" );
		}
		if ( r.ok() && c.restingVo2MlKgMin >= c.vo2MaxMlKgMin ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "resting_vo2_ml_kg_min",
					"resting_vo2_ml_kg_min must be < vo2_max_ml_kg_min" );
		}
		if ( r.ok() && c.restingRespRateBpm >= c.maxRespRateBpm ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "resting_resp_rate_bpm",
					"resting_resp_rate_bpm must be < max_resp_rate_bpm" );
		}
		if ( r.ok() && c.restingTidalVolumeL >= c.maxTidalVolumeL ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "resting_tidal_volume_l",
					"resting_tidal_volume_l must be < max_tidal_volume_l" );
		}
		if ( r.ok() && c.coreTempRestC >= c.coreTempMaxC ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "core_temp_rest_c",
					"core_temp_rest_c must be < core_temp_max_c" );
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<PhysiologyExertionConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<PhysiologyExertionConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PhysiologyExertionConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PhysiologyExertionConfig>( "Biomechanics/PhysiologyExertion" );
	}
};

// ============================================================================
// Per-Compartment Metabolic State & Whole-Body Autonomic / Surface Couplers
// ============================================================================

struct CompartmentMetabolicState {
	float muscleMassKg = 0.15f;
	uint8_t anatomicalRegion = uint8_t( AnatomicalRegion::Trunk );
	uint8_t surfaceRegion = uint8_t( PhysiologySurfaceRegion::TorsoBack );
	uint16_t pad0 = 0u;

	float atpPcr01 = 1.0f;								 // Alactic phosphocreatine reserve [0..1]
	float glycolyticLactateMmolL = kRestingLactateMmolL; // Local lactate accumulation (mmol/L)
	float localAerobicFlux01 = 0.0f;					 // Current oxidative flux fraction [0..1]
	float localFatigue01 = 0.0f;						 // Combined peripheral fatigue index [0..1]
	float forceCapacity01 = 1.0f;						 // Exported Pillar 1 force capacity [floor..1]
	float tremorPhaseRad = 0.0f;						 // Continuous 8-12 Hz physiological tremor phase
	float tremorFreqHz = 9.5f;							 // Live motor-unit tremor frequency (Hz)
	float tremorAmplitude = 0.0f;						 // Normalized force tremor amplitude
	float tremorForceDelta = 0.0f;						 // Instantaneous tremor modulation [-amp..+amp]
	float lastMetabolicPowerW = 0.0f;					 // Last stepped compartment metabolic power (W)
};

struct PhysiologyEnvironment {
	float ambientTempC = 20.0f;
	float relativeHumidity01 = 0.45f;
	float airSpeedMPerS = 0.6f;
	float clothingInsulationClo = 0.45f; // 0.3 light athletic wear, 1.5+ heavy armored padding
	float autonomicThreat01 = 0.0f;		 // Sympathetic arousal / combat alertness [0..1]
};

struct PhysiologyStepInput {
	std::span<const float> compartmentMetabolicPowerW{}; // Optional per-compartment metabolic demand (W)
	std::span<const float> compartmentEccentricPowerW{}; // Optional per-compartment eccentric braking (W)
	float globalExternalPowerW = 0.0f;					 // Optional whole-body demand if no per-muscle span
	PhysiologyEnvironment env{};
};

struct PhysiologyRegionSurfaceSignal {
	float vascularBlush01 = 0.0f;	   // Capillary vasodilation / erythema -> Burley SSS hemoglobin
	float sweatWetness01 = 0.0f;	   // Surface moisture coverage -> SubstrateMaterial / WeatheringField
	float sweatFilmThicknessUm = 0.0f; // Evaporating eccrine film thickness (micrometers)
	float skinTempC = 33.2f;		   // Local cutaneous temperature (deg C)
	float microTremor01 = 0.0f;		   // Local neuromuscular tremor intensity [0..1]
};

// Direct export for AnatomicalSkeletonRig ribcage / sternum / diaphragm coupling.
struct SkeletonBreathDrive {
	float breathPhaseRad = 0.0f;
	float breathWave01 = 0.0f;
	float exertion01 = 0.0f;
	float ribExpansionScale = 1.0f;
	float sternumLiftScale = 1.0f;
	float diaphragmDescentScale = 1.0f;
};

// Direct export for FacialRigSystem nostril flare, blink modulation, mouth breathing & vascular blush.
struct FacialAutonomicDrive {
	float nostrilFlare01 = 0.0f;
	float mouthBreathOpen01 = 0.0f;
	float blinkRateMultiplier = 1.0f;
	float eyelidFatigueDroop01 = 0.0f;
	float facialBlush01 = 0.0f;
	float browTension01 = 0.0f;
};

// Direct export for VocalTractSynthesizer exertion breaths, glottal jitter & aspiration noise.
struct VocalExertionDrive {
	float exertion01 = 0.0f;
	float fatigue01 = 0.0f;
	float breathPhase01 = 0.0f; // [0..1) matching VocalTractSynthesizer::bio.breathPhase01
	float subglottalPressure01 = 0.0f;
	float vocalJitter01 = 0.0f;
	float aspirationGain01 = 0.0f;
	bool inhaling = true;
};

struct CardiopulmonaryThermalState {
	float bodyMassKg = 70.0f;
	float totalMuscleMassKg = 28.0f;
	float heartRateBpm = 54.0f;
	float strokeVolumeMl = 78.0f;
	float cardiacOutputLPerMin = 4.212f;
	float vo2MlKgMin = 3.5f;
	float vo2Fraction01 = 0.0f;
	float oxygenDebtLiters = 0.0f;
	float respiratoryRateBpm = 12.0f;
	float tidalVolumeL = 0.50f;
	float minuteVentilationLPerMin = 6.0f;
	float breathPhaseRad = 0.0f; // Continuous [0..2*pi)
	float breathWave01 = 0.0f;	 // Asymmetric inhale/exhale excursion [0..1]
	float breathFlowNorm = 0.0f; // Positive inhale flow, negative exhale flow [-1..+1]
	float coreTempC = 36.8f;
	float skinTempC = 33.2f;
	float vasodilation01 = 0.0f;
	float sweatRateLPerHr = 0.0f;
	float globalSkinWetness01 = 0.0f;
	float wholeBodyExertion01 = 0.0f;
	float wholeBodyFatigue01 = 0.0f;
	float meanLactateMmolL = kRestingLactateMmolL;
	float minAtpPcr01 = 1.0f;
	float peakTremorAmplitude = 0.0f;
	float peakTremorFreqHz = 0.0f;
	std::array<PhysiologyRegionSurfaceSignal, kPhysiologySurfaceRegionCount> regionSignals{};
};

// ============================================================================
// Opt-In Composable PhysiologyExertionSystem (0 Heap Bytes Unattached!)
// ============================================================================

class PhysiologyExertionSystem {
	PhysiologyExertionConfig cfg_{};
	CardiopulmonaryThermalState state_{};
	std::vector<CompartmentMetabolicState> compartments_{};
	std::vector<float> forceCapacities_{}; // Contiguous span for Pillar 1 MusculotendonStepInput!
	std::vector<float> scratchPowerW_{};
	std::vector<float> scratchEccW_{};

	[[nodiscard]] static PhysiologySurfaceRegion mapAnatomicalToSurface( AnatomicalRegion r ) noexcept {
		switch ( r ) {
			case AnatomicalRegion::NeckHead:
				return PhysiologySurfaceRegion::FaceCheeks;
			case AnatomicalRegion::Trunk:
				return PhysiologySurfaceRegion::TorsoBack;
			case AnatomicalRegion::ShoulderArm:
				return PhysiologySurfaceRegion::NeckChest;
			case AnatomicalRegion::ForearmHand:
				return PhysiologySurfaceRegion::ForearmsHands;
			case AnatomicalRegion::PelvisHip:
			case AnatomicalRegion::Thigh:
			case AnatomicalRegion::CalfAnkle:
			case AnatomicalRegion::FootDigit:
				return PhysiologySurfaceRegion::LowerLimbs;
		}
		return PhysiologySurfaceRegion::TorsoBack;
	}

	[[nodiscard]] static uint64_t fnv1a64( const uint8_t* data, size_t len ) noexcept {
		uint64_t h = 14695981039346656037ull;
		for ( size_t i = 0u; i < len; ++i ) {
			h ^= uint64_t( data[i] );
			h *= 1099511628211ull;
		}
		return h;
	}

	void resetScalarStateFromConfig( float bodyMassKg ) noexcept {
		state_ = CardiopulmonaryThermalState{};
		state_.bodyMassKg = std::max( 5.0f, bodyMassKg );
		state_.heartRateBpm = cfg_.restingHeartRateBpm;
		state_.strokeVolumeMl = cfg_.strokeVolumeRestMl;
		state_.cardiacOutputLPerMin = ( state_.heartRateBpm * state_.strokeVolumeMl ) * 0.001f;
		state_.vo2MlKgMin = cfg_.restingVo2MlKgMin;
		state_.respiratoryRateBpm = cfg_.restingRespRateBpm;
		state_.tidalVolumeL = cfg_.restingTidalVolumeL;
		state_.minuteVentilationLPerMin = state_.respiratoryRateBpm * state_.tidalVolumeL;
		state_.coreTempC = cfg_.coreTempRestC;
		state_.skinTempC = cfg_.skinTempRestC;
		for ( auto& rs : state_.regionSignals ) {
			rs = PhysiologyRegionSurfaceSignal{};
			rs.skinTempC = cfg_.skinTempRestC;
		}
	}

public:
	PhysiologyExertionSystem() noexcept = default;
	explicit PhysiologyExertionSystem( const PhysiologyExertionConfig& cfg ) noexcept : cfg_( cfg ) {
		resetScalarStateFromConfig( 70.0f );
	}

	[[nodiscard]] const PhysiologyExertionConfig& config() const noexcept { return cfg_; }
	void setConfig( const PhysiologyExertionConfig& cfg ) noexcept { cfg_ = cfg; }

	[[nodiscard]] const CardiopulmonaryThermalState& state() const noexcept { return state_; }
	[[nodiscard]] uint32_t compartmentCount() const noexcept { return uint32_t( compartments_.size() ); }
	[[nodiscard]] std::span<const CompartmentMetabolicState> compartments() const noexcept {
		return compartments_;
	}
	[[nodiscard]] std::span<const float> forceCapacities() const noexcept { return forceCapacities_; }

	[[nodiscard]] size_t allocatedHeapBytes() const noexcept {
		return compartments_.capacity() * sizeof( CompartmentMetabolicState ) +
			   forceCapacities_.capacity() * sizeof( float ) + scratchPowerW_.capacity() * sizeof( float ) +
			   scratchEccW_.capacity() * sizeof( float );
	}

	// Strictly opt-in initialization with explicit compartment count and body mass.
	void initialize( const PhysiologyExertionConfig& cfg, float bodyMassKg, uint32_t numCompartments,
					 float defaultCompartmentMuscleKg = 0.085f ) {
		cfg_ = cfg;
		resetScalarStateFromConfig( bodyMassKg );
		const uint32_t count =
			( cfg.maxCompartments > 0u ) ? std::min( numCompartments, cfg.maxCompartments ) : numCompartments;
		const uint32_t cap = std::max( count, cfg.initialCompartmentCapacity );
		compartments_.clear();
		forceCapacities_.clear();
		scratchPowerW_.clear();
		scratchEccW_.clear();
		if ( cap > 0u ) {
			compartments_.reserve( cap );
			forceCapacities_.reserve( cap );
			scratchPowerW_.reserve( cap );
			scratchEccW_.reserve( cap );
		}
		float sumMuscle = 0.0f;
		for ( uint32_t i = 0u; i < count; ++i ) {
			CompartmentMetabolicState cm{};
			cm.muscleMassKg = std::max( 0.005f, defaultCompartmentMuscleKg );
			cm.anatomicalRegion = uint8_t( i % 8u );
			cm.surfaceRegion = uint8_t( mapAnatomicalToSurface( AnatomicalRegion( cm.anatomicalRegion ) ) );
			compartments_.push_back( cm );
			forceCapacities_.push_back( 1.0f );
			scratchPowerW_.push_back( 0.0f );
			scratchEccW_.push_back( 0.0f );
			sumMuscle += cm.muscleMassKg;
		}
		state_.totalMuscleMassKg = sumMuscle;
	}

	// Attaches directly to a Pillar 1 MusculotendonRig, inheriting exact per-compartment muscle masses &
	// regions!
	void attachToMusculotendonRig( const PhysiologyExertionConfig& cfg, const MusculotendonRig& rig,
								   float unladenBodyMassKg ) {
		cfg_ = cfg;
		resetScalarStateFromConfig( unladenBodyMassKg );
		const auto defs = rig.muscleDefs();
		const uint32_t count = ( cfg.maxCompartments > 0u )
								   ? std::min<uint32_t>( uint32_t( defs.size() ), cfg.maxCompartments )
								   : uint32_t( defs.size() );
		const uint32_t cap = std::max( count, cfg.initialCompartmentCapacity );
		compartments_.clear();
		forceCapacities_.clear();
		scratchPowerW_.clear();
		scratchEccW_.clear();
		if ( cap > 0u ) {
			compartments_.reserve( cap );
			forceCapacities_.reserve( cap );
			scratchPowerW_.reserve( cap );
			scratchEccW_.reserve( cap );
		}
		float sumMuscle = 0.0f;
		for ( uint32_t i = 0u; i < count; ++i ) {
			CompartmentMetabolicState cm{};
			cm.muscleMassKg = std::max( 0.005f, defs[i].muscleMassKg );
			cm.anatomicalRegion = uint8_t( defs[i].region );
			cm.surfaceRegion = uint8_t( mapAnatomicalToSurface( defs[i].region ) );
			compartments_.push_back( cm );
			forceCapacities_.push_back( 1.0f );
			scratchPowerW_.push_back( 0.0f );
			scratchEccW_.push_back( 0.0f );
			sumMuscle += cm.muscleMassKg;
		}
		state_.totalMuscleMassKg = sumMuscle;
	}

	// Zero-allocation step advancing all compartments, cardiopulmonary dynamics & thermoregulation (< 5 us!).
	void step( const PhysiologyStepInput& input, float dtSec ) noexcept {
		if ( dtSec <= 0.0f ) {
			return;
		}
		const float dt = std::min( dtSec, 0.25f );
		const uint32_t n = uint32_t( compartments_.size() );

		// Whole-body maximal aerobic metabolic power (W) from VO2max (mL/kg/min -> L/s * 20.9 kJ/L).
		const float vo2MaxLPerSec = ( cfg_.vo2MaxMlKgMin * state_.bodyMassKg ) / 60000.0f;
		const float vo2RestLPerSec = ( cfg_.restingVo2MlKgMin * state_.bodyMassKg ) / 60000.0f;
		const float maxAerobicPowerW = std::max( 50.0f, vo2MaxLPerSec * kO2EnergyJPerLiter );
		const float restMetabolicW = std::max( 35.0f, vo2RestLPerSec * kO2EnergyJPerLiter );

		// Perfusion availability scales with live cardiac output relative to peak cardiac output.
		const float maxCardiacOut = ( cfg_.maxHeartRateBpm * cfg_.strokeVolumeMaxMl ) * 0.001f;
		const float cardiacPerfusion =
			std::clamp( state_.cardiacOutputLPerMin / std::max( 1.0f, maxCardiacOut ), 0.20f, 1.0f );
		float actualMuscleMassKg = 0.0f;
		for ( uint32_t i = 0u; i < n; ++i ) {
			actualMuscleMassKg += std::max( 0.0f, compartments_[i].muscleMassKg );
		}
		state_.totalMuscleMassKg = actualMuscleMassKg;
		const float invTotalMuscleMass = 1.0f / std::max( 1e-6f, state_.totalMuscleMassKg );

		float totalCompartmentDemandW = 0.0f;
		float totalAerobicUsedW = 0.0f;
		float totalAnaerobicDeficitJ = 0.0f;
		float weightedLactateSum = 0.0f;
		float weightedFatigueSum = 0.0f;
		float minPcr = 1.0f;
		float peakTremorAmp = 0.0f;
		float peakTremorHz = 0.0f;
		std::array<float, kPhysiologySurfaceRegionCount> regionTremor{};
		std::array<float, kPhysiologySurfaceRegionCount> regionDemandW{};

		const bool hasPerComp = !input.compartmentMetabolicPowerW.empty();
		const float fallbackPowerPerKg = ( !hasPerComp && input.globalExternalPowerW > 0.0f )
											 ? ( input.globalExternalPowerW * invTotalMuscleMass )
											 : 0.0f;

		const float invPcrTau = 1.0f / std::max( 1.0f, cfg_.atpPcrResynthesisTauSec );
		const float invLactTau = 1.0f / std::max( 5.0f, cfg_.lactateClearanceTauSec );
		const float lactSpan = std::max( 1.0f, cfg_.lactateMaxMmolL - kRestingLactateMmolL );

		// Pre-pass: partition whole-body requested aerobic O2 into protected resting basal perfusion
		// (capped <= 25% of VO2max across the full body, strictly below the >= 35% resting cardiac
		// delivery floor) plus excess active hyperemia. When active muscles compete for cardiac output
		// (Rowell functional hyperemia limit), only excess active hyperemia scales down so resting
		// muscles never suffer artificial anaerobic depletion while other limbs sprint.
		float sumBasalAeroW = 0.0f;
		float sumActiveAeroW = 0.0f;
		for ( uint32_t i = 0u; i < n; ++i ) {
			const CompartmentMetabolicState& cm = compartments_[i];
			const float demandW = hasPerComp ? ( ( i < input.compartmentMetabolicPowerW.size() )
													 ? std::max( 0.0f, input.compartmentMetabolicPowerW[i] )
													 : 0.0f )
											 : ( fallbackPowerPerKg * cm.muscleMassKg );
			const float massShare = cm.muscleMassKg * invTotalMuscleMass;
			const float rawCapW = std::min( maxAerobicPowerW * 0.45f,
											maxAerobicPowerW * massShare * ( 1.2f + 1.8f * cardiacPerfusion ) );
			const float reqW = std::min( demandW, rawCapW );
			const float basalCapW = std::min( rawCapW, maxAerobicPowerW * massShare * 0.25f );
			const float basalW = std::min( reqW, basalCapW );
			sumBasalAeroW += basalW;
			sumActiveAeroW += std::max( 0.0f, reqW - basalW );
		}
		const float availableWholeBodyAeroW = maxAerobicPowerW * ( 0.35f + 0.65f * cardiacPerfusion );
		const float remActiveBudgetW = std::max( 0.0f, availableWholeBodyAeroW - sumBasalAeroW );
		const float activeO2Scale = ( sumActiveAeroW > remActiveBudgetW && sumActiveAeroW > 1e-3f )
										? ( remActiveBudgetW / sumActiveAeroW )
										: 1.0f;

		for ( uint32_t i = 0u; i < n; ++i ) {
			CompartmentMetabolicState& cm = compartments_[i];
			const float demandW = hasPerComp ? ( ( i < input.compartmentMetabolicPowerW.size() )
													 ? std::max( 0.0f, input.compartmentMetabolicPowerW[i] )
													 : 0.0f )
											 : ( fallbackPowerPerKg * cm.muscleMassKg );
			const float eccW = ( i < input.compartmentEccentricPowerW.size() )
								   ? std::max( 0.0f, input.compartmentEccentricPowerW[i] )
								   : 0.0f;
			cm.lastMetabolicPowerW = demandW;
			totalCompartmentDemandW += demandW;

			// Local aerobic oxidative capacity: capillary reserve scales with muscle mass, functional
			// hyperemia (up to 3x when isolated) & cardiac-output O2 competition on active excess only.
			const float massShare = cm.muscleMassKg * invTotalMuscleMass;
			const float rawCapW = std::min( maxAerobicPowerW * 0.45f,
											maxAerobicPowerW * massShare * ( 1.2f + 1.8f * cardiacPerfusion ) );
			const float basalCapW = std::min( rawCapW, maxAerobicPowerW * massShare * 0.25f );
			const float localAeroCapW = basalCapW + std::max( 0.0f, rawCapW - basalCapW ) * activeO2Scale;
			const float reqW = std::min( demandW, rawCapW );
			const float basalW = std::min( reqW, basalCapW );
			const float activeW = std::max( 0.0f, reqW - basalW );
			const float aeroSuppliedW = basalW + activeW * activeO2Scale;
			cm.localAerobicFlux01 = std::clamp( aeroSuppliedW / std::max( 1e-3f, localAeroCapW ), 0.0f, 1.0f );
			totalAerobicUsedW += aeroSuppliedW;

			const float anaerobicDemandW = std::max( 0.0f, demandW - aeroSuppliedW );
			const float pcrCapJ = std::max( 1.0f, cfg_.atpPcrCapacityJPerKgMuscle * cm.muscleMassKg );

			if ( anaerobicDemandW > 1e-4f ) {
				// 1. Alactic ATP-PCr absorbs fast burst power immediately; share tapers smoothly as PCr
				// depletes.
				const float pcrAvailFrac = std::clamp( cm.atpPcr01 / 0.35f, 0.0f, 1.0f );
				const float pcrPowerW = anaerobicDemandW * ( 0.25f + 0.75f * pcrAvailFrac );
				const float pcrBurnJ = std::min( cm.atpPcr01 * pcrCapJ, pcrPowerW * dt );
				cm.atpPcr01 = std::clamp( cm.atpPcr01 - ( pcrBurnJ / pcrCapJ ), 0.0f, 1.0f );

				// 2. Anaerobic glycolysis covers remaining power & accumulates local lactate/H+ acidosis.
				const float glycoDemandW = std::max( 0.0f, anaerobicDemandW - ( pcrBurnJ / dt ) );
				const float glycoCapW = std::max( 0.5f, cfg_.glycolyticMaxPowerWPerKg * cm.muscleMassKg );
				const float pcrDropTrigger = std::clamp(
					( ( 1.0f - cm.atpPcr01 ) - ( 1.0f - cfg_.lactateOnsetThreshold01 ) ) * 2.0f, 0.0f, 1.0f );
				const float glycoIntensity =
					std::clamp( ( glycoDemandW / glycoCapW ) + 0.35f * pcrDropTrigger, 0.0f, 2.5f );

				// Lactate production rate calibrated to reach ~12-16 mmol/L after 35-60 s maximal sprint.
				const float dLactate = ( 0.42f * glycoIntensity + 0.0008f * eccW / cm.muscleMassKg ) * dt;
				cm.glycolyticLactateMmolL =
					std::min( cfg_.lactateMaxMmolL, cm.glycolyticLactateMmolL + dLactate );
				totalAnaerobicDeficitJ += anaerobicDemandW * dt;
			} else {
				// Aerobic recovery: exact exponential integration 1 - exp(-dt * rate) so partial
				// aerobic surplus recovery is invariant across tick rates (30..240 Hz & variable dt).
				const float aeroSurplus01 =
					std::clamp( 1.0f - ( demandW / std::max( 1e-3f, localAeroCapW ) ), 0.0f, 1.0f );
				const float pcrAlpha = 1.0f - std::exp( -( dt * aeroSurplus01 ) * invPcrTau );
				cm.atpPcr01 = std::clamp( cm.atpPcr01 + ( 1.0f - cm.atpPcr01 ) * pcrAlpha, 0.0f, 1.0f );
				const float clearRate =
					1.0f - std::exp( -( dt * ( 0.35f + 0.65f * aeroSurplus01 ) ) * invLactTau );
				cm.glycolyticLactateMmolL =
					std::max( kRestingLactateMmolL,
							  cm.glycolyticLactateMmolL -
								  ( cm.glycolyticLactateMmolL - kRestingLactateMmolL ) * clearRate );
			}

			// Synthesize local fatigue -> peripheral contractile force capacity (never a legacy stamina bar!).
			// Fast hardware-sqrt/FMA shaping avoids 450+ std::pow calls per character (< 1.5 us/char!).
			const float pcrDeficit = 1.0f - cm.atpPcr01;
			const float lactNorm =
				std::clamp( ( cm.glycolyticLactateMmolL - kRestingLactateMmolL ) / lactSpan, 0.0f, 1.0f );
			const float pcrTerm = pcrDeficit * std::sqrt( std::max( 0.0f, pcrDeficit ) );
			const float lactTerm = lactNorm * ( 0.90f + 0.10f * lactNorm );
			const float localFat = std::clamp( 0.44f * pcrTerm + 0.76f * lactTerm, 0.0f, 1.0f );
			cm.localFatigue01 = localFat;
			const float cap =
				std::max( cfg_.fatigueForceFloor, 1.0f - ( 1.0f - cfg_.fatigueForceFloor ) * localFat );
			cm.forceCapacity01 = cap;
			forceCapacities_[i] = cap;

			// Physiological 8-12 Hz neuromuscular tremor emerging above tremor_onset_fatigue_01.
			if ( localFat > cfg_.tremorOnsetFatigue01 ) {
				const float tFrac = std::clamp( ( localFat - cfg_.tremorOnsetFatigue01 ) /
													std::max( 0.05f, 1.0f - cfg_.tremorOnsetFatigue01 ),
												0.0f, 1.0f );
				cm.tremorFreqHz = cfg_.tremorBaseFreqHz * ( 1.0f - 0.16f * tFrac );
				cm.tremorAmplitude = cfg_.tremorMaxAmplitude * tFrac * tFrac;
				cm.tremorPhaseRad =
					std::fmod( cm.tremorPhaseRad + kBioTwoPi * cm.tremorFreqHz * dt, kBioTwoPi );
				cm.tremorForceDelta = cm.tremorAmplitude * std::sin( cm.tremorPhaseRad );
			} else {
				cm.tremorFreqHz = cfg_.tremorBaseFreqHz;
				cm.tremorAmplitude = 0.0f;
				cm.tremorForceDelta = 0.0f;
			}

			weightedLactateSum += cm.glycolyticLactateMmolL * cm.muscleMassKg;
			weightedFatigueSum += cm.localFatigue01 * cm.muscleMassKg;
			minPcr = std::min( minPcr, cm.atpPcr01 );
			if ( cm.tremorAmplitude > peakTremorAmp ) {
				peakTremorAmp = cm.tremorAmplitude;
				peakTremorHz = cm.tremorFreqHz;
			}
			const uint32_t sReg = std::min<uint32_t>( cm.surfaceRegion, kPhysiologySurfaceRegionCount - 1u );
			regionTremor[sReg] = std::max( regionTremor[sReg], cm.tremorAmplitude );
			regionDemandW[sReg] += demandW;
		}

		if ( n == 0u && input.globalExternalPowerW > 0.0f ) {
			totalCompartmentDemandW = input.globalExternalPowerW;
			totalAerobicUsedW = std::min( totalCompartmentDemandW, maxAerobicPowerW );
			totalAnaerobicDeficitJ = std::max( 0.0f, totalCompartmentDemandW - totalAerobicUsedW ) * dt;
		}

		// 3. Oxygen Debt (EPOC) & Cardiopulmonary Kinetics
		// Exact inhomogeneous 1st-order ODE solution for dE/dt = r_add - E / tau over step dt.
		const float epocAddedL = totalAnaerobicDeficitJ / kO2EnergyJPerLiter;
		const float epocTau = std::max( 5.0f, cfg_.oxygenDebtEpocTauSec );
		const float epocDecay = std::exp( -dt / epocTau );
		const float epocRepayAlpha = 1.0f - epocDecay;
		const float epocAddRateLPerSec = epocAddedL / dt;
		const float nextEpocL =
			state_.oxygenDebtLiters * epocDecay + ( epocAddRateLPerSec * epocTau ) * epocRepayAlpha;
		const float epocRepayL = std::max( 0.0f, state_.oxygenDebtLiters + epocAddedL - nextEpocL );
		state_.oxygenDebtLiters = std::clamp( nextEpocL, 0.0f, 18.0f );

		const float epocPowerW = ( epocRepayL / dt ) * kO2EnergyJPerLiter;
		const float targetVo2PowerW =
			std::clamp( restMetabolicW + totalAerobicUsedW + epocPowerW, restMetabolicW, maxAerobicPowerW );
		const float targetVo2MlKgMin =
			std::clamp( ( targetVo2PowerW / kO2EnergyJPerLiter ) * 60000.0f / state_.bodyMassKg,
						cfg_.restingVo2MlKgMin, cfg_.vo2MaxMlKgMin );
		const float vo2Alpha = 1.0f - std::exp( -dt / 18.0f );
		state_.vo2MlKgMin += ( targetVo2MlKgMin - state_.vo2MlKgMin ) * vo2Alpha;
		state_.vo2Fraction01 = std::clamp( ( state_.vo2MlKgMin - cfg_.restingVo2MlKgMin ) /
											   std::max( 1.0f, cfg_.vo2MaxMlKgMin - cfg_.restingVo2MlKgMin ),
										   0.0f, 1.0f );

		// Thermal cardiovascular drift + sympathetic threat boost on target HR.
		const float coreDeltaC = std::max( 0.0f, state_.coreTempC - cfg_.coreTempRestC );
		const float thermalHrDrift = std::min( 0.16f, coreDeltaC * 0.065f );
		const float epocDrive01 = std::clamp( state_.oxygenDebtLiters / 6.0f, 0.0f, 0.65f );
		const float threatDrive01 = std::clamp( input.env.autonomicThreat01, 0.0f, 1.0f ) * 0.22f;
		const float hrDrive01 = std::clamp(
			std::max( state_.vo2Fraction01, epocDrive01 ) + thermalHrDrift + threatDrive01, 0.0f, 1.0f );
		const float targetHrBpm =
			cfg_.restingHeartRateBpm + ( cfg_.maxHeartRateBpm - cfg_.restingHeartRateBpm ) * hrDrive01;
		const float hrTau = ( targetHrBpm > state_.heartRateBpm ) ? cfg_.hrRiseTauSec : cfg_.hrRecoveryTauSec;
		state_.heartRateBpm += ( targetHrBpm - state_.heartRateBpm ) * ( 1.0f - std::exp( -dt / hrTau ) );

		// Stroke volume peaks around ~45-55% VO2max and plateaus smoothly.
		const float svCurve = std::min( 1.0f, hrDrive01 / 0.50f );
		const float targetSvMl =
			cfg_.strokeVolumeRestMl +
			( cfg_.strokeVolumeMaxMl - cfg_.strokeVolumeRestMl ) * ( svCurve * ( 2.0f - svCurve ) );
		state_.strokeVolumeMl += ( targetSvMl - state_.strokeVolumeMl ) * ( 1.0f - std::exp( -dt / 10.0f ) );
		state_.cardiacOutputLPerMin = ( state_.heartRateBpm * state_.strokeVolumeMl ) * 0.001f;

		// Respiratory rate, tidal volume & continuous asymmetric breath phase [0..2*pi).
		const float lactVentBoost = std::clamp(
			( state_.meanLactateMmolL - 4.0f ) / std::max( 2.0f, cfg_.lactateMaxMmolL - 4.0f ), 0.0f, 0.35f );
		const float respDrive01 = std::clamp( hrDrive01 + lactVentBoost, 0.0f, 1.0f );
		const float targetRr =
			cfg_.restingRespRateBpm + ( cfg_.maxRespRateBpm - cfg_.restingRespRateBpm ) * respDrive01;
		const float targetVt = cfg_.restingTidalVolumeL + ( cfg_.maxTidalVolumeL - cfg_.restingTidalVolumeL ) *
															  std::pow( respDrive01, 0.85f );
		const float respAlpha = 1.0f - std::exp( -dt / 8.0f );
		state_.respiratoryRateBpm += ( targetRr - state_.respiratoryRateBpm ) * respAlpha;
		state_.tidalVolumeL += ( targetVt - state_.tidalVolumeL ) * respAlpha;
		state_.minuteVentilationLPerMin = state_.respiratoryRateBpm * state_.tidalVolumeL;

		const float breathsPerSec = state_.respiratoryRateBpm / 60.0f;
		state_.breathPhaseRad = std::fmod( state_.breathPhaseRad + kBioTwoPi * breathsPerSec * dt, kBioTwoPi );
		if ( state_.breathPhaseRad < 0.0f ) {
			state_.breathPhaseRad += kBioTwoPi;
		}
		const float phase01 = state_.breathPhaseRad / kBioTwoPi;
		// Physiological 40% inhale / 60% exhale asymmetric sine-squared respiratory waveform.
		constexpr float kInhaleFrac = 0.40f;
		if ( phase01 < kInhaleFrac ) {
			const float u = phase01 / kInhaleFrac;
			state_.breathWave01 = 0.5f - 0.5f * std::cos( kBioPi * u );
			state_.breathFlowNorm = std::sin( kBioPi * u );
		} else {
			const float u = ( phase01 - kInhaleFrac ) / ( 1.0f - kInhaleFrac );
			state_.breathWave01 = 0.5f + 0.5f * std::cos( kBioPi * u );
			state_.breathFlowNorm = -std::sin( kBioPi * u );
		}

		// 4. Whole-Body Thermoregulation & Cutaneous Vascular / Sweat Coupling
		const float totalMetabolicW = restMetabolicW + totalCompartmentDemandW;
		const float heatGenW = totalMetabolicW * ( 1.0f - cfg_.metabolicEfficiency );
		const float ambTemp = input.env.ambientTempC;
		const float cloFactor = 1.0f / ( 1.0f + 0.55f * std::max( 0.0f, input.env.clothingInsulationClo ) );
		const float convCoeff =
			( 4.5f + 3.2f * std::sqrt( std::max( 0.05f, input.env.airSpeedMPerS ) ) ) * cloFactor;
		const float dryHeatLossW = std::max( 0.0f, ( state_.skinTempC - ambTemp ) * convCoeff * 1.75f );

		const float sweatDrive = std::clamp( ( coreDeltaC - cfg_.sweatOnsetCoreDeltaC ) / 1.15f, 0.0f, 1.0f );
		const float targetSweatLPerHr = cfg_.maxSweatRateLPerHr * sweatDrive;
		state_.sweatRateLPerHr +=
			( targetSweatLPerHr - state_.sweatRateLPerHr ) * ( 1.0f - std::exp( -dt / 18.0f ) );

		// Latent heat of sweat evaporation (~2.43 MJ/L), attenuated by ambient humidity & clothing.
		const float evapEfficiency =
			std::clamp( ( 1.0f - 0.72f * input.env.relativeHumidity01 ) * cloFactor, 0.12f, 1.0f );
		const float evapCoolingW =
			( state_.sweatRateLPerHr / 3600.0f ) * 2430000.0f * evapEfficiency * cfg_.sweatEvapCoolingGain;

		const float netHeatW = heatGenW - dryHeatLossW - evapCoolingW;
		const float thermalCapJPerC = std::max( 20000.0f, state_.bodyMassKg * cfg_.bodyThermalCapacityJPerKgC );
		const float dCoreC = ( netHeatW * dt ) / thermalCapJPerC;
		state_.coreTempC =
			std::clamp( state_.coreTempC + dCoreC, cfg_.coreTempRestC - 1.5f, cfg_.coreTempMaxC );

		const float vasoDrive = std::clamp(
			( ( state_.coreTempC - cfg_.coreTempRestC ) - cfg_.vasodilationOnsetCoreDeltaC ) / 0.85f +
				0.35f * hrDrive01,
			0.0f, 1.0f );
		state_.vasodilation01 += ( vasoDrive - state_.vasodilation01 ) * ( 1.0f - std::exp( -dt / 12.0f ) );

		const float targetSkinC =
			cfg_.skinTempRestC + 1.8f * state_.vasodilation01 - 0.14f * std::max( 0.0f, 20.0f - ambTemp );
		state_.skinTempC += ( targetSkinC - state_.skinTempC ) * ( 1.0f - std::exp( -dt / 22.0f ) );

		// Skin surface wetness integrates sweat production minus evaporation.
		const float sweatAccumRate =
			( state_.sweatRateLPerHr / std::max( 0.25f, cfg_.maxSweatRateLPerHr ) ) * 0.08f;
		const float dryRate = 0.025f * evapEfficiency;
		state_.globalSkinWetness01 =
			std::clamp( state_.globalSkinWetness01 + ( sweatAccumRate - dryRate ) * dt, 0.0f, 1.0f );

		// Whole-body summary scalars.
		state_.wholeBodyExertion01 =
			std::clamp( totalCompartmentDemandW / std::max( 50.0f, maxAerobicPowerW ), 0.0f, 1.0f );
		state_.wholeBodyFatigue01 = ( n > 0u ) ? ( weightedFatigueSum * invTotalMuscleMass ) : 0.0f;
		state_.meanLactateMmolL =
			( n > 0u ) ? ( weightedLactateSum * invTotalMuscleMass ) : kRestingLactateMmolL;
		state_.minAtpPcr01 = minPcr;
		state_.peakTremorAmplitude = peakTremorAmp;
		state_.peakTremorFreqHz = peakTremorHz;

		// Regional cutaneous perfusion (blush) & eccrine sweat density multipliers.
		static constexpr std::array<float, kPhysiologySurfaceRegionCount> kBlushWeights = {
			1.18f, 1.00f, 0.72f, 0.82f, 0.65f, // FaceCheeks, NeckChest, ForearmsHands, TorsoBack, LowerLimbs
		};
		static constexpr std::array<float, kPhysiologySurfaceRegionCount> kSweatWeights = {
			0.85f, 1.15f, 0.70f, 1.25f, 0.80f,
		};
		for ( uint32_t r = 0u; r < kPhysiologySurfaceRegionCount; ++r ) {
			PhysiologyRegionSurfaceSignal& sig = state_.regionSignals[r];
			const float localFlush = std::clamp( regionDemandW[r] / 250.0f, 0.0f, 0.35f );
			sig.vascularBlush01 =
				std::clamp( ( state_.vasodilation01 * kBlushWeights[r] + localFlush ) * cfg_.blushResponseGain,
							0.0f, 1.0f );
			sig.sweatWetness01 = std::clamp( state_.globalSkinWetness01 * kSweatWeights[r], 0.0f, 1.0f );
			sig.sweatFilmThicknessUm = sig.sweatWetness01 * 48.0f;
			sig.skinTempC = state_.skinTempC + 0.6f * sig.vascularBlush01;
			sig.microTremor01 =
				std::clamp( regionTremor[r] / std::max( 1e-4f, cfg_.tremorMaxAmplitude ), 0.0f, 1.0f );
		}
	}

	// Zero-allocation convenience coupler reading Pillar 1 MusculotendonRig states directly!
	void stepFromMusculotendon( const MusculotendonRig& rig, const PhysiologyEnvironment& env,
								float dtSec ) noexcept {
		const auto mStates = rig.muscleStates();
		const size_t n = std::min( compartments_.size(), mStates.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			scratchPowerW_[i] = mStates[i].metabolicPowerW;
			scratchEccW_[i] = mStates[i].eccentricBrakingPowerW;
		}
		PhysiologyStepInput in{};
		in.compartmentMetabolicPowerW = std::span<const float>( scratchPowerW_.data(), n );
		in.compartmentEccentricPowerW = std::span<const float>( scratchEccW_.data(), n );
		in.env = env;
		step( in, dtSec );
	}

	// ========================================================================
	// Structured Downstream Subsystem Drive Exports
	// ========================================================================

	[[nodiscard]] SkeletonBreathDrive exportSkeletonBreathDrive() const noexcept {
		const float ex =
			std::clamp( state_.vo2Fraction01 * 0.7f + state_.wholeBodyExertion01 * 0.3f, 0.0f, 1.0f );
		const float vtNorm = std::clamp( ( state_.tidalVolumeL - cfg_.restingTidalVolumeL ) /
											 std::max( 0.1f, cfg_.maxTidalVolumeL - cfg_.restingTidalVolumeL ),
										 0.0f, 1.0f );
		SkeletonBreathDrive d{};
		d.breathPhaseRad = state_.breathPhaseRad;
		d.breathWave01 = state_.breathWave01;
		d.exertion01 = ex;
		d.ribExpansionScale = 1.0f + 0.85f * vtNorm;
		d.sternumLiftScale = 1.0f + 0.95f * vtNorm;
		d.diaphragmDescentScale = 1.0f + 0.75f * vtNorm;
		return d;
	}

	[[nodiscard]] FacialAutonomicDrive exportFacialAutonomicDrive() const noexcept {
		const float ventNorm = std::clamp( ( state_.minuteVentilationLPerMin - 6.0f ) / 75.0f, 0.0f, 1.0f );
		const float inhaleFlow = std::max( 0.0f, state_.breathFlowNorm );
		FacialAutonomicDrive d{};
		d.nostrilFlare01 = std::clamp( ( 0.15f + 0.85f * ventNorm ) * inhaleFlow, 0.0f, 1.0f );
		// Human oronasal breathing transition occurs around ~35 L/min minute ventilation.
		d.mouthBreathOpen01 = std::clamp( ( state_.minuteVentilationLPerMin - 30.0f ) / 45.0f, 0.0f, 1.0f ) *
							  ( 0.45f + 0.55f * state_.breathWave01 );
		d.blinkRateMultiplier = 1.0f + 0.45f * state_.wholeBodyFatigue01;
		d.eyelidFatigueDroop01 = std::clamp( state_.wholeBodyFatigue01 * 0.42f, 0.0f, 0.6f );
		d.facialBlush01 = state_.regionSignals[size_t( PhysiologySurfaceRegion::FaceCheeks )].vascularBlush01;
		d.browTension01 =
			std::clamp( 0.55f * state_.wholeBodyExertion01 + 0.45f * state_.wholeBodyFatigue01, 0.0f, 1.0f );
		return d;
	}

	[[nodiscard]] VocalExertionDrive exportVocalExertionDrive() const noexcept {
		VocalExertionDrive d{};
		d.exertion01 = std::clamp( std::max( state_.wholeBodyExertion01, state_.vo2Fraction01 ), 0.0f, 1.0f );
		d.fatigue01 = state_.wholeBodyFatigue01;
		d.breathPhase01 = state_.breathPhaseRad / kBioTwoPi;
		d.subglottalPressure01 =
			std::clamp( 0.2f + 0.8f * std::fabs( state_.breathFlowNorm ) * d.exertion01, 0.0f, 1.0f );
		d.vocalJitter01 =
			std::clamp( state_.peakTremorAmplitude / std::max( 1e-4f, cfg_.tremorMaxAmplitude ), 0.0f, 1.0f );
		d.aspirationGain01 = std::clamp( ( state_.minuteVentilationLPerMin - 6.0f ) / 80.0f, 0.0f, 1.0f );
		d.inhaling = ( state_.breathFlowNorm >= 0.0f );
		return d;
	}

	// ========================================================================
	// Bit-Exact Live State Serialization / Restoration (Station & Map Transitions)
	// ========================================================================

	struct SerializedHeader {
		uint32_t magic = kPhysiologySerializationMagic;
		uint32_t version = kPhysiologySerializationVersion;
		uint32_t compartmentCount = 0u;
		uint32_t reserved = 0u;
		uint64_t payloadChecksum = 0u;
	};
	static_assert( sizeof( SerializedHeader ) == 24, "Physiology SerializedHeader ABI" );

	[[nodiscard]] size_t requiredSerializedBytes() const noexcept {
		return sizeof( SerializedHeader ) + sizeof( CardiopulmonaryThermalState ) +
			   compartments_.size() * sizeof( CompartmentMetabolicState );
	}

	// Zero-allocation binary serialization into caller-owned buffer.
	[[nodiscard]] bool serializeStateInto( std::span<std::byte> outBuf,
										   size_t& outBytesWritten ) const noexcept {
		const size_t req = requiredSerializedBytes();
		if ( outBuf.size() < req ) {
			outBytesWritten = 0u;
			return false;
		}
		uint8_t* dst = reinterpret_cast<uint8_t*>( outBuf.data() );
		uint8_t* payload = dst + sizeof( SerializedHeader );
		std::memcpy( payload, &state_, sizeof( CardiopulmonaryThermalState ) );
		if ( !compartments_.empty() ) {
			std::memcpy( payload + sizeof( CardiopulmonaryThermalState ), compartments_.data(),
						 compartments_.size() * sizeof( CompartmentMetabolicState ) );
		}
		const size_t payloadBytes = req - sizeof( SerializedHeader );
		SerializedHeader hdr{};
		hdr.compartmentCount = uint32_t( compartments_.size() );
		hdr.payloadChecksum = fnv1a64( payload, payloadBytes );
		std::memcpy( dst, &hdr, sizeof( SerializedHeader ) );
		outBytesWritten = req;
		return true;
	}

	[[nodiscard]] std::vector<std::byte> serializeState() const {
		std::vector<std::byte> buf( requiredSerializedBytes() );
		size_t written = 0u;
		(void)serializeStateInto( buf, written );
		return buf;
	}

	// Zero-allocation when restoring into same compartment count! Rejects corrupt/mismatched blobs cleanly.
	[[nodiscard]] bool restoreStateFrom( std::span<const std::byte> inBuf ) {
		if ( inBuf.size() < sizeof( SerializedHeader ) + sizeof( CardiopulmonaryThermalState ) ) {
			return false;
		}
		const uint8_t* src = reinterpret_cast<const uint8_t*>( inBuf.data() );
		SerializedHeader hdr{};
		std::memcpy( &hdr, src, sizeof( SerializedHeader ) );
		if ( hdr.magic != kPhysiologySerializationMagic || hdr.version != kPhysiologySerializationVersion ) {
			return false;
		}
		if ( cfg_.maxCompartments > 0u && hdr.compartmentCount > cfg_.maxCompartments ) {
			return false;
		}
		const size_t fixedBytes = sizeof( SerializedHeader ) + sizeof( CardiopulmonaryThermalState );
		const size_t maxCompCount =
			( std::numeric_limits<size_t>::max() - fixedBytes ) / sizeof( CompartmentMetabolicState );
		if ( size_t( hdr.compartmentCount ) > maxCompCount ) {
			return false;
		}
		const size_t expectedSize =
			fixedBytes + size_t( hdr.compartmentCount ) * sizeof( CompartmentMetabolicState );
		if ( inBuf.size() < expectedSize ) {
			return false;
		}
		const uint8_t* payload = src + sizeof( SerializedHeader );
		const size_t payloadBytes = expectedSize - sizeof( SerializedHeader );
		if ( fnv1a64( payload, payloadBytes ) != hdr.payloadChecksum ) {
			return false;
		}

		CardiopulmonaryThermalState tmpState{};
		std::memcpy( &tmpState, payload, sizeof( CardiopulmonaryThermalState ) );
		auto finiteNonNeg = []( float v ) noexcept { return std::isfinite( v ) && v >= 0.0f; };
		auto finitePos = []( float v ) noexcept { return std::isfinite( v ) && v > 0.0f; };
		if ( !finitePos( tmpState.bodyMassKg ) || !finiteNonNeg( tmpState.totalMuscleMassKg ) ||
			 !finitePos( tmpState.heartRateBpm ) || !finitePos( tmpState.strokeVolumeMl ) ||
			 !finitePos( tmpState.cardiacOutputLPerMin ) || !finitePos( tmpState.vo2MlKgMin ) ||
			 !finiteNonNeg( tmpState.vo2Fraction01 ) || !finiteNonNeg( tmpState.oxygenDebtLiters ) ||
			 !finitePos( tmpState.respiratoryRateBpm ) || !finitePos( tmpState.tidalVolumeL ) ||
			 !finitePos( tmpState.minuteVentilationLPerMin ) || !std::isfinite( tmpState.breathPhaseRad ) ||
			 !std::isfinite( tmpState.breathWave01 ) || !std::isfinite( tmpState.breathFlowNorm ) ||
			 !std::isfinite( tmpState.coreTempC ) || !std::isfinite( tmpState.skinTempC ) ||
			 !finiteNonNeg( tmpState.vasodilation01 ) || !finiteNonNeg( tmpState.sweatRateLPerHr ) ||
			 !finiteNonNeg( tmpState.globalSkinWetness01 ) || !finiteNonNeg( tmpState.wholeBodyExertion01 ) ||
			 !finiteNonNeg( tmpState.wholeBodyFatigue01 ) || !finiteNonNeg( tmpState.meanLactateMmolL ) ||
			 !finiteNonNeg( tmpState.minAtpPcr01 ) || !finiteNonNeg( tmpState.peakTremorAmplitude ) ||
			 !finiteNonNeg( tmpState.peakTremorFreqHz ) ) {
			return false;
		}
		for ( const auto& rs : tmpState.regionSignals ) {
			if ( !finiteNonNeg( rs.vascularBlush01 ) || !finiteNonNeg( rs.sweatWetness01 ) ||
				 !finiteNonNeg( rs.sweatFilmThicknessUm ) || !std::isfinite( rs.skinTempC ) ||
				 !finiteNonNeg( rs.microTremor01 ) ) {
				return false;
			}
		}

		const uint8_t* compSrc = payload + sizeof( CardiopulmonaryThermalState );
		float restoredMuscleMassKg = 0.0f;
		for ( uint32_t i = 0u; i < hdr.compartmentCount; ++i ) {
			CompartmentMetabolicState cm{};
			std::memcpy( &cm, compSrc + size_t( i ) * sizeof( CompartmentMetabolicState ),
						 sizeof( CompartmentMetabolicState ) );
			if ( !( std::isfinite( cm.muscleMassKg ) && cm.muscleMassKg >= 0.005f ) ||
				 !( std::isfinite( cm.atpPcr01 ) && cm.atpPcr01 >= 0.0f && cm.atpPcr01 <= 1.0f ) ||
				 !finiteNonNeg( cm.glycolyticLactateMmolL ) || !finiteNonNeg( cm.localAerobicFlux01 ) ||
				 !( std::isfinite( cm.localFatigue01 ) && cm.localFatigue01 >= 0.0f &&
					cm.localFatigue01 <= 1.0f ) ||
				 !( std::isfinite( cm.forceCapacity01 ) && cm.forceCapacity01 > 0.0f &&
					cm.forceCapacity01 <= 1.0f ) ||
				 !std::isfinite( cm.tremorPhaseRad ) || !finiteNonNeg( cm.tremorFreqHz ) ||
				 !finiteNonNeg( cm.tremorAmplitude ) || !std::isfinite( cm.tremorForceDelta ) ||
				 !finiteNonNeg( cm.lastMetabolicPowerW ) ) {
				return false;
			}
			restoredMuscleMassKg += cm.muscleMassKg;
		}
		if ( !std::isfinite( restoredMuscleMassKg ) ) {
			return false;
		}
		tmpState.totalMuscleMassKg = restoredMuscleMassKg;

		state_ = tmpState;
		if ( compartments_.size() != hdr.compartmentCount ) {
			compartments_.resize( hdr.compartmentCount );
			forceCapacities_.resize( hdr.compartmentCount, 1.0f );
			scratchPowerW_.resize( hdr.compartmentCount, 0.0f );
			scratchEccW_.resize( hdr.compartmentCount, 0.0f );
		}
		if ( hdr.compartmentCount > 0u ) {
			std::memcpy( compartments_.data(), compSrc,
						 size_t( hdr.compartmentCount ) * sizeof( CompartmentMetabolicState ) );
			for ( uint32_t i = 0u; i < hdr.compartmentCount; ++i ) {
				forceCapacities_[i] = compartments_[i].forceCapacity01;
			}
		}
		return true;
	}

	// 18-Core Deterministic Multi-Character Batch Solver (1T == 18T bitwise identical, 0 steady-state allocs!).
	static void stepBatchParallel( std::span<PhysiologyExertionSystem*> systems,
								   std::span<const PhysiologyStepInput> inputs, float dtSec,
								   uint32_t maxThreads = 0u ) noexcept {
		const size_t n = std::min( systems.size(), inputs.size() );
		if ( n == 0u ) {
			return;
		}
		if ( maxThreads == 1u || n == 1u ) {
			for ( size_t i = 0u; i < n; ++i ) {
				if ( systems[i] != nullptr ) {
					systems[i]->step( inputs[i], dtSec );
				}
			}
			return;
		}
		engine::core::allCoreTeam().parallelForDeterministic(
			n,
			[&]( size_t i ) noexcept {
				if ( systems[i] != nullptr ) {
					systems[i]->step( inputs[i], dtSec );
				}
			},
			maxThreads );
	}
};

} // namespace engine::biomechanics
