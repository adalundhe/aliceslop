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
// Independent Composable Smell Sense (Lagrangian Wind-Advected Plumes & Trails)
//
// - Compact 48-byte Lagrangian ScentPuff (fixed-capacity ring pool, 0 allocs).
// - Advected by local wind + optional vortex velocity field callback, washed
//   out faster by heavy rain, amplified in persistence & mucosal sensitivity
//   by ambient humidity, and blocked by wall occlusion callbacks.
// - Typed chemical signatures: Blood, Smoke, WetWool, Iron, Oil, Carrion,
//   Food, Pheromone, FearSweat.
// - Real olfactory habituation & receptor cross-desensitization (strong nearby
//   smoke masks faint odors until clear air restores receptor sensitivity).
// - Analytical Gaussian gradient + upwind anemotaxis chemotaxis steering vector.
// - 4-wide ARM64 NEON + 18-core AllCoreTeam spatial evaluation, 0 steady-state
//   allocations, bitwise 1T == 18T determinism.
// ============================================================================

inline constexpr size_t kOlfactoryChemicalSlots =
	32u; // Indices 0..31 cover all chemical SensoryTags (None..PotableWater + custom)

struct SmellSenseConfig {
	uint32_t maxSmellers = 512u;
	uint32_t maxPuffs = 2048u;
	float baseDiffusivityM2S = 0.12f;
	float windTurbulenceDiffusivity = 0.08f;
	float groundTrailAdvectionScale = 0.04f;
	float groundTrailDiffusivityScale = 0.25f;
	float baseDecayPerSec = 0.06f;
	float rainWashoutMultiplier = 6.5f;
	float humidityPersistenceBoost = 1.6f;
	float smokeBuoyancyMps = 0.35f;
	float crossDesensitizationGain = 3.5f;
	float upwindAnemotaxisWeight = 0.55f;
	float minConcentrationCutoff = 0.002f;
	uint32_t parallelMinSmellers = 32u;

	[[nodiscard]] static engine::core::ConfigResult<SmellSenseConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SmellSenseConfig cfg{};
		cfg.maxSmellers = r.requireUint( "max_smellers", 1u, 1048576u );
		cfg.maxPuffs = r.requireUint( "max_puffs", 16u, 1048576u );
		cfg.baseDiffusivityM2S = r.requireFloat( "base_diffusivity_m2_s", 0.001f, 10.0f );
		cfg.windTurbulenceDiffusivity = r.requireFloat( "wind_turbulence_diffusivity", 0.0f, 5.0f );
		cfg.groundTrailAdvectionScale = r.requireFloat( "ground_trail_advection_scale", 0.0f, 1.0f );
		cfg.groundTrailDiffusivityScale = r.requireFloat( "ground_trail_diffusivity_scale", 0.01f, 2.0f );
		cfg.baseDecayPerSec = r.requireFloat( "base_decay_per_sec", 0.0005f, 5.0f );
		cfg.rainWashoutMultiplier = r.requireFloat( "rain_washout_multiplier", 0.0f, 50.0f );
		cfg.humidityPersistenceBoost = r.requireFloat( "humidity_persistence_boost", 0.0f, 10.0f );
		cfg.smokeBuoyancyMps = r.requireFloat( "smoke_buoyancy_mps", 0.0f, 5.0f );
		cfg.crossDesensitizationGain = r.requireFloat( "cross_desensitization_gain", 0.0f, 25.0f );
		cfg.upwindAnemotaxisWeight = r.requireFloat( "upwind_anemotaxis_weight", 0.0f, 1.0f );
		cfg.minConcentrationCutoff = r.requireFloat( "min_concentration_cutoff", 1e-5f, 0.5f );
		cfg.parallelMinSmellers = r.requireUint( "parallel_min_smellers", 1u, 65536u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<SmellSenseConfig>( std::move( st ).error() );
		return engine::core::configOk<SmellSenseConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SmellSenseConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SmellSenseConfig>( "AI/Senses/SmellSense" );
	}
};

// Zero-allocation wind + vortex velocity field callback.
struct WindFieldCallback {
	using Fn = V3 ( * )( void* ctx, V3 posM, float simTimeSec ) noexcept;
	Fn fn = nullptr;
	void* ctx = nullptr;

	[[nodiscard]] V3 sample( V3 posM, float simTimeSec, V3 fallbackWind ) const noexcept {
		return fn ? fn( ctx, posM, simTimeSec ) : fallbackWind;
	}

	template <class Callable> static WindFieldCallback bind( Callable& callable ) noexcept {
		return WindFieldCallback{
			[]( void* p, V3 posM, float t ) noexcept -> V3 {
				return ( *static_cast<Callable*>( p ) )( posM, t );
			},
			std::addressof( callable ),
		};
	}
};

// Compact 48-byte Lagrangian scent puff (<= 48 B/puff!).
struct ScentPuff {
	static constexpr uint8_t kFlagActive = 1u << 0u;
	static constexpr uint8_t kFlagGroundTrail = 1u << 1u;

	float posM[3]{ 0.0f, 0.0f, 0.0f };	 // 12 B
	float velMps[3]{ 0.0f, 0.0f, 0.0f }; // 12 B
	Entity sourceEntity{};				 //  8 B
	float concentration = 0.0f;			 //  4 B
	float radiusM = 0.6f;				 //  4 B (Gaussian sigma)
	float ageSec = 0.0f;				 //  4 B
	uint16_t chemicalTag = 0u;			 //  2 B
	uint8_t flags = 0u;					 //  1 B
	uint8_t pad = 0u;					 //  1 B

	[[nodiscard]] bool isActive() const noexcept { return ( flags & kFlagActive ) != 0u; }
	[[nodiscard]] bool isGroundTrail() const noexcept { return ( flags & kFlagGroundTrail ) != 0u; }
	[[nodiscard]] V3 positionM() const noexcept { return V3{ posM[0], posM[1], posM[2] }; }
	[[nodiscard]] V3 velocityMps() const noexcept { return V3{ velMps[0], velMps[1], velMps[2] }; }
};
static_assert( sizeof( ScentPuff ) == 48u );
static_assert( std::is_trivially_copyable_v<ScentPuff> );

// Shared immutable species olfactory Resource (deduplicated once per species).
struct SmellProfile {
	float detectionThreshold = 0.06f; // Minimum effective concentration to perceive
	float sensitivityGain = 1.0f;	  // Overall olfactory receptor acuity
	float maxSniffRangeM = 35.0f;	  // Spatial culling cutoff
	float habituationRatePerSec = 0.55f;
	float habituationRecoveryPerSec = 0.30f;
	float maxHabituationAtten = 0.65f; // Max self-habituation attenuation on sustained single odor
	float crossMaskingResistance = 1.0f;
	// Chemical affinity weights indexed by SensoryTag (0=None, 1=Blood, 2=Smoke, 3=WetWool,
	// 4=Iron, 5=Oil, 6=Carrion, 7=Food, 8=Pheromone, 9=FearSweat, 10=NutrientSweet, 11=Salt,
	// 12=BitterToxin, 13=AshSulfur, 14=OilPoison, 15=PotableWater, 16..31=Custom chemicals)
	std::array<float, kOlfactoryChemicalSlots> chemicalAffinity{
		0.5f, 1.0f, 1.3f, 0.7f, 0.6f, 0.8f, 1.0f, 1.0f, 0.4f, 0.7f, 0.9f, 0.6f, 0.9f, 1.1f, 1.0f, 0.7f,
		0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f };

	static constexpr SmellProfile humanGuard() noexcept {
		SmellProfile p{};
		p.detectionThreshold = 0.14f;
		p.sensitivityGain = 0.75f;
		p.maxSniffRangeM = 24.0f;
		p.chemicalAffinity = { 0.3f,  0.8f,	 1.5f,	0.5f,  0.4f,  0.9f,	 1.1f,	0.8f,  0.1f,  0.3f,	 0.8f,
							   0.5f,  0.9f,	 1.2f,	1.0f,  0.6f,  0.75f, 0.75f, 0.75f, 0.75f, 0.75f, 0.75f,
							   0.75f, 0.75f, 0.75f, 0.75f, 0.75f, 0.75f, 0.75f, 0.75f, 0.75f, 0.75f };
		return p;
	}

	static constexpr SmellProfile houndTracker() noexcept {
		SmellProfile p{};
		p.detectionThreshold = 0.015f;
		p.sensitivityGain = 2.60f;
		p.maxSniffRangeM = 65.0f;
		p.habituationRatePerSec = 0.35f;
		p.crossMaskingResistance = 1.4f;
		p.chemicalAffinity = { 0.6f, 1.8f, 1.2f, 1.1f, 0.9f, 1.0f, 1.4f, 1.3f, 1.6f, 1.7f, 1.2f,
							   0.9f, 1.3f, 1.2f, 1.2f, 1.1f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
							   1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
		return p;
	}

	static constexpr SmellProfile foragingRodent() noexcept {
		SmellProfile p{};
		p.detectionThreshold = 0.025f;
		p.sensitivityGain = 2.10f;
		p.maxSniffRangeM = 40.0f;
		p.chemicalAffinity = { 0.5f, 1.2f, 1.3f, 0.8f, 0.7f, 1.1f, 1.5f, 1.9f, 1.7f, 1.4f, 1.8f,
							   1.1f, 1.4f, 1.1f, 1.3f, 1.4f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
							   1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
		return p;
	}

	static constexpr SmellProfile blindSubterranean() noexcept {
		SmellProfile p{};
		p.detectionThreshold = 0.020f;
		p.sensitivityGain = 2.40f;
		p.maxSniffRangeM = 55.0f;
		p.chemicalAffinity = { 0.6f, 1.9f, 1.4f, 1.0f, 1.0f, 0.9f, 1.5f, 1.1f, 1.3f, 1.8f, 1.1f,
							   0.9f, 1.3f, 1.4f, 1.2f, 1.2f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
							   1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
		return p;
	}
};

// Compact 68-byte per-entity Smell component (0 B paid when unattached!).
struct SmellSenseComponent {
	using Traits = engine::ecs::TraitsList<SensoryReceiverTrait, SmellSenseTrait>;
	using Handles = engine::ecs::Messages<QuerySensoryStatusMsg>;

	static constexpr uint16_t kFlagEnabled = 1u << 0u;
	static constexpr uint16_t kFlagSmelledThisTick = 1u << 1u;
	static constexpr uint16_t kFlagUpwindLocked = 1u << 2u;
	static constexpr uint16_t kFlagDesensitized = 1u << 3u;

	uint16_t profileIdx = 0u;						 //  2 B
	uint16_t flags = kFlagEnabled;					 //  2 B
	float habituationLevel01 = 0.0f;				 //  4 B
	float backgroundOdorLoad = 0.0f;				 //  4 B (receptor saturation from strong nearby odors)
	uint16_t habituatedChemicalTag = 0u;			 //  2 B
	uint16_t dominantChemicalTag = 0u;				 //  2 B
	Entity dominantSource{};						 //  8 B
	float estimatedSourcePos[3]{ 0.0f, 0.0f, 0.0f }; // 12 B
	float chemotaxisDir[3]{ 0.0f, 0.0f, 0.0f };		 // 12 B (unit upwind + gradient tracking vector!)
	float peakConcentration = 0.0f;					 //  4 B
	float intensity = 0.0f;							 //  4 B
	float confidence = 0.0f;						 //  4 B
	float uncertaintyRadiusM = 0.0f;				 //  4 B
	float lastSmelledTimeSec = -1.0f;				 //  4 B

	[[nodiscard]] bool isEnabled() const noexcept { return ( flags & kFlagEnabled ) != 0u; }
	[[nodiscard]] bool smelledThisTick() const noexcept { return ( flags & kFlagSmelledThisTick ) != 0u; }
	[[nodiscard]] bool isUpwindLocked() const noexcept { return ( flags & kFlagUpwindLocked ) != 0u; }
	[[nodiscard]] bool isDesensitized() const noexcept { return ( flags & kFlagDesensitized ) != 0u; }
	[[nodiscard]] SensoryTag dominantChemical() const noexcept {
		return static_cast<SensoryTag>( dominantChemicalTag );
	}
	[[nodiscard]] V3 chemotaxisVector() const noexcept {
		return V3{ chemotaxisDir[0], chemotaxisDir[1], chemotaxisDir[2] };
	}
	[[nodiscard]] V3 estimatedSourcePosM() const noexcept {
		return V3{ estimatedSourcePos[0], estimatedSourcePos[1], estimatedSourcePos[2] };
	}

	[[nodiscard]] auto receive( const QuerySensoryStatusMsg&, const SensoryStatusSummary& prior ) const {
		SensoryStatusSummary next = prior;
		next.attachedModalityMask |= kModalityBitSmell;
		if ( smelledThisTick() ) {
			next.activeStimulusMask |= kModalityBitSmell;
			if ( confidence > next.peakConfidence ||
				 ( confidence == next.peakConfidence && intensity > next.peakIntensity ) ) {
				next.peakIntensity = intensity;
				next.peakConfidence = confidence;
				next.dominantModality = SenseModality::Smell;
			}
		}
		return engine::fx::succeed<engine::fx::Never, SensoryQueryServices>( next );
	}
};
static_assert( sizeof( SmellSenseComponent ) == 68u );
static_assert( std::is_trivially_copyable_v<SmellSenseComponent> );

// Lagrangian Wind-Advected Olfactory Plume & Ground Trail Field + Evaluator.
class OlfactoryPlumeField {
	struct SmellerWork {
		Entity entity{};
		SensoryPoseComponent pose{};
		SmellSenseComponent comp{};
		SensoryObservation primaryObs{};
	};

	SmellSenseConfig cfg_{};
	std::vector<SmellProfile> profiles_{};
	std::vector<ScentPuff> puffs_{};
	uint32_t nextWriteIdx_ = 0u;
	size_t activePuffCount_ = 0u;

	// Compact active-puff SoA arrays (padded to multiple of 4 for ARM64 NEON!)
	std::vector<uint32_t> activePuffIndices_{};
	alignas( 16 ) std::vector<float> soaPosX_{};
	alignas( 16 ) std::vector<float> soaPosY_{};
	alignas( 16 ) std::vector<float> soaPosZ_{};
	alignas( 16 ) std::vector<float> soaCutoffSq_{};

	std::vector<SmellerWork> work_{};
	size_t workCount_ = 0u;
	ObservationStream observations_{};

	static float chemicalAffinityFor( const SmellProfile& prof, uint16_t tag ) noexcept {
		return ( tag < kOlfactoryChemicalSlots ) ? prof.chemicalAffinity[tag] : 0.75f;
	}

	void compactActivePuffsSoA() noexcept {
		activePuffCount_ = 0u;
		const size_t cap = puffs_.size();
		for ( size_t i = 0u; i < cap; ++i ) {
			const auto& p = puffs_[i];
			if ( !p.isActive() )
				continue;
			const size_t out = activePuffCount_++;
			activePuffIndices_[out] = static_cast<uint32_t>( i );
			soaPosX_[out] = p.posM[0];
			soaPosY_[out] = p.posM[1];
			soaPosZ_[out] = p.posM[2];
			// 3.2 sigma Gaussian support radius
			const float cutR = std::max( 0.5f, p.radiusM * 3.2f );
			soaCutoffSq_[out] = cutR * cutR;
		}
		const size_t padded = ( activePuffCount_ + 3u ) & ~size_t( 3u );
		for ( size_t i = activePuffCount_; i < padded; ++i ) {
			soaPosX_[i] = 1e9f;
			soaPosY_[i] = 1e9f;
			soaPosZ_[i] = 1e9f;
			soaCutoffSq_[i] = 0.0f;
		}
	}

	void evaluateSmeller( size_t idx, float dtSec, const SensoryEnvironment& env, WindFieldCallback windCb,
						  SensoryLosCallback wallCb ) noexcept {
		auto& w = work_[idx];
		auto& comp = w.comp;
		w.primaryObs = SensoryObservation{};

		comp.flags = static_cast<uint16_t>( comp.flags & SmellSenseComponent::kFlagEnabled );
		if ( !comp.isEnabled() || comp.profileIdx >= profiles_.size() )
			return;

		const SmellProfile& prof = profiles_[comp.profileIdx];
		const V3 nosePos = w.pose.positionM();
		const V3 localWind = windCb.sample( nosePos, env.simTimeSec, env.windVelocityMps );
		const float humidityBoost = 1.0f + 0.35f * detail::clamp01( env.humidity01 );

		// Track per-chemical concentration, gradient, strongest source & weighted pos
		struct ChemAccum {
			float totalConc = 0.0f;
			float gradX = 0.0f;
			float gradY = 0.0f;
			float gradZ = 0.0f;
			float posWeightSum = 0.0f;
			float wPosX = 0.0f;
			float wPosY = 0.0f;
			float wPosZ = 0.0f;
			float strongestContrib = 0.0f;
			Entity strongestSource{};
		};
		std::array<ChemAccum, kOlfactoryChemicalSlots> accum{};

		const float ox = nosePos.x;
		const float oy = nosePos.y;
		const float oz = nosePos.z;
		const float maxSniffSq = prof.maxSniffRangeM * prof.maxSniffRangeM;

		auto evalScalarPuff = [&]( size_t activeIdx ) noexcept {
			const auto& puff = puffs_[activePuffIndices_[activeIdx]];
			if ( puff.sourceEntity == w.entity )
				return;
			const float dx = puff.posM[0] - ox;
			const float dy = puff.posM[1] - oy;
			const float dz = puff.posM[2] - oz;
			const float dSq = dx * dx + dy * dy + dz * dz;
			if ( dSq > maxSniffSq || dSq > soaCutoffSq_[activeIdx] )
				return;

			// Wall occlusion blocks odor diffusion through sealed barriers!
			if ( !wallCb.isClear( nosePos, puff.positionM(), w.entity, puff.sourceEntity ) )
				return;

			const float sigma = std::max( 0.25f, puff.radiusM );
			const float invSigmaSq = 1.0f / ( sigma * sigma );
			const float gauss = std::exp( -0.5f * dSq * invSigmaSq );
			const float contrib = puff.concentration * gauss * humidityBoost;
			if ( contrib < cfg_.minConcentrationCutoff * 0.25f )
				return;

			if ( puff.chemicalTag == 0u || puff.chemicalTag >= kOlfactoryChemicalSlots )
				return;
			const size_t slot = static_cast<size_t>( puff.chemicalTag );
			auto& acc = accum[slot];
			acc.totalConc += contrib;
			// Exact analytical spatial gradient of Gaussian puff: d/dx [C * exp(-|x-p|^2/(2s^2))] =
			// C*g*(p-x)/s^2
			const float gScale = contrib * invSigmaSq;
			acc.gradX += gScale * dx;
			acc.gradY += gScale * dy;
			acc.gradZ += gScale * dz;
			acc.posWeightSum += contrib;
			acc.wPosX += contrib * puff.posM[0];
			acc.wPosY += contrib * puff.posM[1];
			acc.wPosZ += contrib * puff.posM[2];
			if ( contrib > acc.strongestContrib ) {
				acc.strongestContrib = contrib;
				acc.strongestSource = puff.sourceEntity;
			}
		};

#if defined( __ARM_NEON ) && defined( __aarch64__ )
		static constexpr uint32_t kLaneBits[4] = { 1u, 2u, 4u, 8u };
		const uint32x4_t vLaneBits = vld1q_u32( kLaneBits );
		const float32x4_t vOx = vdupq_n_f32( ox );
		const float32x4_t vOy = vdupq_n_f32( oy );
		const float32x4_t vOz = vdupq_n_f32( oz );
		const float32x4_t vMaxSniffSq = vdupq_n_f32( maxSniffSq );

		size_t aIdx = 0u;
		for ( ; aIdx + 4u <= activePuffCount_; aIdx += 4u ) {
			const float32x4_t dx = vsubq_f32( vld1q_f32( soaPosX_.data() + aIdx ), vOx );
			const float32x4_t dy = vsubq_f32( vld1q_f32( soaPosY_.data() + aIdx ), vOy );
			const float32x4_t dz = vsubq_f32( vld1q_f32( soaPosZ_.data() + aIdx ), vOz );
			const float32x4_t dSq = vmlaq_f32( vmlaq_f32( vmulq_f32( dx, dx ), dy, dy ), dz, dz );
			const float32x4_t capSq = vminq_f32( vMaxSniffSq, vld1q_f32( soaCutoffSq_.data() + aIdx ) );
			const uint32x4_t pass = vcleq_f32( dSq, capSq );
			uint32_t mask = vaddvq_u32( vandq_u32( pass, vLaneBits ) );
			while ( mask ) {
				const uint32_t lane = static_cast<uint32_t>( std::countr_zero( mask ) );
				mask &= mask - 1u;
				evalScalarPuff( aIdx + lane );
			}
		}
		for ( ; aIdx < activePuffCount_; ++aIdx )
			evalScalarPuff( aIdx );
#else
		for ( size_t aIdx = 0u; aIdx < activePuffCount_; ++aIdx )
			evalScalarPuff( aIdx );
#endif

		// Compute total ambient odor load for receptor saturation / cross-desensitization
		float rawTotalLoad = 0.0f;
		uint16_t rawStrongestTag = 0u;
		float rawStrongestConc = 0.0f;
		for ( size_t c = 1u; c < kOlfactoryChemicalSlots; ++c ) {
			rawTotalLoad += accum[c].totalConc;
			if ( accum[c].totalConc > rawStrongestConc ) {
				rawStrongestConc = accum[c].totalConc;
				rawStrongestTag = static_cast<uint16_t>( c );
			}
		}

		// Update olfactory habituation & receptor saturation state
		const float loadRise = 1.0f - std::exp( -dtSec * 2.2f );
		const float loadDecay = 1.0f - std::exp( -dtSec * prof.habituationRecoveryPerSec );
		const float alphaLoad = ( rawTotalLoad > comp.backgroundOdorLoad ) ? loadRise : loadDecay;
		comp.backgroundOdorLoad = std::clamp(
			comp.backgroundOdorLoad + ( rawTotalLoad - comp.backgroundOdorLoad ) * alphaLoad, 0.0f, 10.0f );

		if ( rawStrongestTag != 0u && rawStrongestConc >= prof.detectionThreshold ) {
			if ( comp.habituatedChemicalTag == rawStrongestTag ) {
				const float hStep = 1.0f - std::exp( -dtSec * prof.habituationRatePerSec *
													 std::min( 3.0f, rawStrongestConc + 0.5f ) );
				comp.habituationLevel01 =
					detail::clamp01( comp.habituationLevel01 + ( 1.0f - comp.habituationLevel01 ) * hStep );
			} else if ( rawStrongestConc > 0.35f ) {
				comp.habituatedChemicalTag = rawStrongestTag;
				comp.habituationLevel01 = std::max( comp.habituationLevel01 * 0.5f, 0.15f );
			}
		} else {
			comp.habituationLevel01 *= std::exp( -dtSec * prof.habituationRecoveryPerSec );
			if ( comp.habituationLevel01 < 1e-3f ) {
				comp.habituationLevel01 = 0.0f;
				comp.habituatedChemicalTag = 0u;
			}
		}

		const float effectiveSaturation =
			comp.backgroundOdorLoad / std::max( 0.25f, prof.crossMaskingResistance );
		if ( effectiveSaturation > 0.45f )
			comp.flags |= SmellSenseComponent::kFlagDesensitized;

		// Select winning perceived chemical after habituation & cross-desensitization masking
		float bestPerceived = 0.0f;
		uint16_t bestTag = 0u;
		for ( size_t c = 1u; c < kOlfactoryChemicalSlots; ++c ) {
			if ( accum[c].totalConc <= cfg_.minConcentrationCutoff )
				continue;
			const float aff = chemicalAffinityFor( prof, static_cast<uint16_t>( c ) );
			float effConc = accum[c].totalConc * prof.sensitivityGain * aff;

			// Self-habituation attenuates prolonged single-odor stimulation
			if ( comp.habituatedChemicalTag == static_cast<uint16_t>( c ) )
				effConc *= ( 1.0f - prof.maxHabituationAtten * comp.habituationLevel01 );

			// Other strong odors (e.g. thick smoke) desensitize weaker secondary scents!
			const float competingLoad = std::max( 0.0f, comp.backgroundOdorLoad - accum[c].totalConc * 0.5f );
			const float effThreshold =
				prof.detectionThreshold *
				( 1.0f + cfg_.crossDesensitizationGain *
							 ( competingLoad / std::max( 0.25f, prof.crossMaskingResistance ) ) );

			if ( effConc >= effThreshold && effConc > bestPerceived ) {
				bestPerceived = effConc;
				bestTag = static_cast<uint16_t>( c );
			}
		}

		if ( bestTag == 0u ) {
			comp.dominantChemicalTag = toTagU16( SensoryTag::None );
			comp.peakConcentration = 0.0f;
			comp.intensity = 0.0f;
			comp.confidence = 0.0f;
			comp.chemotaxisDir[0] = comp.chemotaxisDir[1] = comp.chemotaxisDir[2] = 0.0f;
			return;
		}

		const auto& win = accum[bestTag];
		const float invW = 1.0f / std::max( 1e-6f, win.posWeightSum );
		const V3 centroidPos{ win.wPosX * invW, win.wPosY * invW, win.wPosZ * invW };

		// Compute upwind chemotaxis steering vector: analytical concentration gradient + upwind anemotaxis
		const V3 gradVec{ win.gradX, win.gradY, win.gradZ };
		const float gradLen =
			std::sqrt( gradVec.x * gradVec.x + gradVec.y * gradVec.y + gradVec.z * gradVec.z );
		const V3 gradDir = ( gradLen > 1e-6f )
							   ? ( gradVec * ( 1.0f / gradLen ) )
							   : detail::safeNormalize3( centroidPos - nosePos, w.pose.forwardDir() );

		const float windSpeed =
			std::sqrt( localWind.x * localWind.x + localWind.y * localWind.y + localWind.z * localWind.z );
		V3 chemoDir = gradDir;
		if ( windSpeed > 0.20f ) {
			const V3 upwindDir = localWind * ( -1.0f / windSpeed );
			const float wAnemo = cfg_.upwindAnemotaxisWeight * detail::clamp01( windSpeed / 3.0f );
			chemoDir = detail::safeNormalize3( gradDir * ( 1.0f - wAnemo ) + upwindDir * wAnemo, upwindDir );
			comp.flags |= SmellSenseComponent::kFlagUpwindLocked;
		}

		// Estimate upwind source position along chemotaxis vector
		const float distToCentroid = std::sqrt( ( centroidPos.x - ox ) * ( centroidPos.x - ox ) +
												( centroidPos.y - oy ) * ( centroidPos.y - oy ) +
												( centroidPos.z - oz ) * ( centroidPos.z - oz ) );
		const V3 estSource =
			( windSpeed > 0.20f ) ? ( nosePos + chemoDir * std::max( distToCentroid, 2.5f ) ) : centroidPos;

		const float intensity = detail::clamp01( bestPerceived / ( bestPerceived + 0.65f ) );
		const float confidence = detail::clamp01( intensity * 0.85f + 0.10f );
		const float uncM =
			std::clamp( 1.2f + distToCentroid * 0.45f + ( 1.0f - intensity ) * 3.5f, 0.5f, 25.0f );

		comp.flags |= SmellSenseComponent::kFlagSmelledThisTick;
		comp.dominantChemicalTag = bestTag;
		comp.dominantSource = win.strongestSource;
		comp.estimatedSourcePos[0] = estSource.x;
		comp.estimatedSourcePos[1] = estSource.y;
		comp.estimatedSourcePos[2] = estSource.z;
		comp.chemotaxisDir[0] = chemoDir.x;
		comp.chemotaxisDir[1] = chemoDir.y;
		comp.chemotaxisDir[2] = chemoDir.z;
		comp.peakConcentration = win.totalConc;
		comp.intensity = intensity;
		comp.confidence = confidence;
		comp.uncertaintyRadiusM = uncM;
		comp.lastSmelledTimeSec = env.simTimeSec;

		SensoryObservation obs{};
		obs.observerEntity = w.entity;
		obs.sourceEntity = win.strongestSource;
		obs.setEstimatedPos( estSource );
		obs.setBearing( chemoDir );
		obs.uncertaintyRadiusM = uncM;
		obs.intensity = intensity;
		obs.confidence = confidence;
		obs.timestampSec = env.simTimeSec;
		obs.chemicalOrSemanticTag = bestTag;
		obs.setAuxMetric( std::min( 15.0f, win.totalConc ) );
		obs.modality = SenseModality::Smell;
		obs.subChannel = static_cast<uint8_t>( bestTag );
		obs.flags = SensoryObservation::kFlagValid |
					( comp.isUpwindLocked() ? SensoryObservation::kFlagUpwindGradient : 0u ) |
					( ( bestTag == toTagU16( SensoryTag::Smoke ) || bestTag == toTagU16( SensoryTag::Blood ) )
						  ? SensoryObservation::kFlagThreat
						  : 0u );
		w.primaryObs = obs;
	}

public:
	explicit OlfactoryPlumeField( const SmellSenseConfig& cfg = {} ) : cfg_( cfg ) {
		reserve( cfg_.maxSmellers, cfg_.maxPuffs );
	}

	void reserve( size_t maxSmellers, size_t maxPuffs ) {
		const size_t padPuffs = ( maxPuffs + 3u ) & ~size_t( 3u );
		profiles_.reserve( 32u );
		puffs_.assign( maxPuffs, ScentPuff{} );
		activePuffIndices_.resize( maxPuffs, 0u );
		soaPosX_.resize( padPuffs, 1e9f );
		soaPosY_.resize( padPuffs, 1e9f );
		soaPosZ_.resize( padPuffs, 1e9f );
		soaCutoffSq_.resize( padPuffs, 0.0f );
		work_.resize( maxSmellers );
		observations_.reserve( maxSmellers );
	}

	uint16_t registerProfile( const SmellProfile& prof ) {
		for ( uint16_t i = 0u; i < static_cast<uint16_t>( profiles_.size() ); ++i ) {
			if ( std::memcmp( &profiles_[i], &prof, sizeof( SmellProfile ) ) == 0 )
				return i;
		}
		const uint16_t idx = static_cast<uint16_t>( profiles_.size() );
		profiles_.push_back( prof );
		return idx;
	}

	void clearPuffs() noexcept {
		for ( auto& p : puffs_ )
			p.flags = 0u;
		nextWriteIdx_ = 0u;
		activePuffCount_ = 0u;
	}

	// Emit a Lagrangian airborne plume puff or persistent ground scent trail puff (0 allocs!).
	uint32_t emitPuff( Entity sourceEntity, V3 posM, SensoryTag chemical, float concentration = 1.0f,
					   float initialRadiusM = 0.75f, bool groundTrail = false,
					   V3 initialVelMps = V3{ 0.0f, 0.0f, 0.0f } ) noexcept {
		if ( puffs_.empty() )
			return 0u;
		const uint32_t slot = nextWriteIdx_ % static_cast<uint32_t>( puffs_.size() );
		nextWriteIdx_ = ( slot + 1u ) % static_cast<uint32_t>( puffs_.size() );
		ScentPuff p{};
		p.posM[0] = posM.x;
		p.posM[1] = posM.y;
		p.posM[2] = posM.z;
		p.velMps[0] = initialVelMps.x;
		p.velMps[1] = initialVelMps.y;
		p.velMps[2] = initialVelMps.z;
		p.sourceEntity = sourceEntity;
		p.concentration = std::max( 0.0f, concentration );
		p.radiusM = std::max( 0.25f, initialRadiusM );
		p.ageSec = 0.0f;
		p.chemicalTag = toTagU16( chemical );
		p.flags = ScentPuff::kFlagActive | ( groundTrail ? ScentPuff::kFlagGroundTrail : 0u );
		puffs_[slot] = p;
		return slot;
	}

	// Advect, diffuse, wash out (rain), and persist (humidity) all active Lagrangian puffs (0 allocs!).
	void stepPlumes( float dtSec, const SensoryEnvironment& env, WindFieldCallback windCb = {},
					 uint32_t maxThreads = 0u ) noexcept {
		if ( dtSec <= 0.0f || puffs_.empty() )
			return;

		const float rainWashout = 1.0f + cfg_.rainWashoutMultiplier * detail::clamp01( env.rainIntensity01 );
		const float humidityPersistence =
			1.0f / ( 1.0f + cfg_.humidityPersistenceBoost * detail::clamp01( env.humidity01 ) );
		const float effDecayRate = cfg_.baseDecayPerSec * rainWashout * humidityPersistence;
		const float decayMult = std::exp( -effDecayRate * dtSec );

		auto advectOne = [&]( size_t i ) noexcept {
			auto& p = puffs_[i];
			if ( !p.isActive() )
				return;

			const V3 pos = p.positionM();
			const V3 localWind = windCb.sample( pos, env.simTimeSec, env.windVelocityMps );
			const float windSpeed =
				std::sqrt( localWind.x * localWind.x + localWind.y * localWind.y + localWind.z * localWind.z );
			const bool isGround = p.isGroundTrail();
			const float advScale = isGround ? cfg_.groundTrailAdvectionScale : 1.0f;

			V3 vel = localWind * advScale;
			if ( !isGround && p.chemicalTag == toTagU16( SensoryTag::Smoke ) )
				vel.z += cfg_.smokeBuoyancyMps;

			p.velMps[0] = vel.x;
			p.velMps[1] = vel.y;
			p.velMps[2] = vel.z;
			p.posM[0] += vel.x * dtSec;
			p.posM[1] += vel.y * dtSec;
			p.posM[2] += vel.z * dtSec;

			// Gaussian turbulent plume expansion with approximate volume dilution + decay
			const float oldR = p.radiusM;
			const float diffScale = isGround ? cfg_.groundTrailDiffusivityScale : 1.0f;
			const float turbD =
				( cfg_.baseDiffusivityM2S + cfg_.windTurbulenceDiffusivity * windSpeed ) * diffScale;
			const float newR = std::sqrt( oldR * oldR + 2.0f * turbD * dtSec );
			const float ratio = oldR / std::max( oldR, newR );
			const float dilution = isGround ? ( ratio * ratio ) : ( ratio * ratio * std::sqrt( ratio ) );

			p.radiusM = newR;
			p.ageSec += dtSec;
			p.concentration *= dilution * decayMult;

			if ( p.concentration < cfg_.minConcentrationCutoff ) {
				p.flags = 0u;
				p.concentration = 0.0f;
			}
		};

		const size_t nPuffs = puffs_.size();
		if ( nPuffs >= 1024u && maxThreads != 1u ) {
			engine::core::allCoreTeam().parallelForRangesDynamic(
				nPuffs, 128u,
				[&]( size_t start, size_t end, uint32_t ) noexcept {
					for ( size_t i = start; i < end; ++i )
						advectOne( i );
				},
				maxThreads );
		} else {
			for ( size_t i = 0u; i < nPuffs; ++i )
				advectOne( i );
		}
	}

	// Step plumes + evaluate ONLY entities that have SmellSenseComponent attached (0 cycles otherwise!).
	void tick( Registry& registry, float dtSec, const SensoryEnvironment& env, WindFieldCallback windCb = {},
			   SensoryLosCallback wallCb = {}, engine::events::EventBus* bus = nullptr,
			   engine::events::SimTimeNs simTimeNs = 0u,
			   engine::events::DomainId domain = engine::events::kGlobalDomain,
			   uint32_t maxThreads = 0u ) noexcept {
		observations_.clear();
		if ( dtSec <= 0.0f )
			return;

		stepPlumes( dtSec, env, windCb, maxThreads );

		workCount_ = 0u;
		registry.view<SmellSenseComponent, SensoryPoseComponent>(
			[&]( Entity e, const SmellSenseComponent& comp, const SensoryPoseComponent& pose ) noexcept {
				if ( workCount_ < work_.size() ) {
					auto& slot = work_[workCount_++];
					slot.entity = e;
					slot.pose = pose;
					slot.comp = comp;
				}
			} );

		if ( workCount_ == 0u )
			return;

		compactActivePuffsSoA();

		const uint32_t effectiveThreads = ( workCount_ >= cfg_.parallelMinSmellers ) ? maxThreads : 1u;
		if ( effectiveThreads == 1u ) {
			for ( size_t i = 0u; i < workCount_; ++i )
				evaluateSmeller( i, dtSec, env, windCb, wallCb );
		} else {
			engine::core::allCoreTeam().parallelForRangesDynamic(
				workCount_, 32u,
				[&]( size_t start, size_t end, uint32_t ) noexcept {
					for ( size_t i = start; i < end; ++i )
						evaluateSmeller( i, dtSec, env, windCb, wallCb );
				},
				effectiveThreads );
		}

		uint16_t order = 0u;
		for ( size_t i = 0u; i < workCount_; ++i ) {
			const auto& w = work_[i];
			(void)registry.replace<SmellSenseComponent>( w.entity, w.comp );
			if ( w.primaryObs.isValid() ) {
				(void)observations_.push( w.primaryObs );
				if ( bus != nullptr ) {
					(void)bus->tryPublish<SensoryStimulusEvent>(
						simTimeNs, domain, SensoryStimulusEvent{ w.primaryObs }, w.entity, order++ );
				}
			}
		}
	}

	// Diagnostic helper: query total concentration of a chemical at a world point.
	[[nodiscard]] float sampleConcentrationAt( V3 posM, SensoryTag chemical ) const noexcept {
		float sum = 0.0f;
		const uint16_t targetTag = toTagU16( chemical );
		for ( const auto& p : puffs_ ) {
			if ( !p.isActive() || p.chemicalTag != targetTag )
				continue;
			const float dx = p.posM[0] - posM.x;
			const float dy = p.posM[1] - posM.y;
			const float dz = p.posM[2] - posM.z;
			const float dSq = dx * dx + dy * dy + dz * dz;
			const float sigma = std::max( 0.25f, p.radiusM );
			sum += p.concentration * std::exp( -0.5f * dSq / ( sigma * sigma ) );
		}
		return sum;
	}

	[[nodiscard]] std::span<const SensoryObservation> observations() const noexcept {
		return observations_.span();
	}
	[[nodiscard]] size_t profileCount() const noexcept { return profiles_.size(); }
	[[nodiscard]] size_t activePuffCount() const noexcept { return activePuffCount_; }
	[[nodiscard]] size_t lastEvaluatedCount() const noexcept { return workCount_; }
	[[nodiscard]] const SmellSenseConfig& config() const noexcept { return cfg_; }
	static constexpr size_t bytesPerComponent() noexcept { return sizeof( SmellSenseComponent ); }
	static constexpr size_t bytesPerPuff() noexcept { return sizeof( ScentPuff ); }
};

} // namespace engine::ai::senses
