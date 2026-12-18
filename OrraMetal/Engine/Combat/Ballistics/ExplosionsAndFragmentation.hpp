#pragma once

#include "Engine/Color/SpectralEngine.h"
#include "Engine/Combat/Ballistics/BallisticsAndFirearms.hpp"
#include "Engine/Combat/Ballistics/ExplosionsAndFragmentation.h"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::combat::ballistics {

// Strict mirrored configuration schema for
// OrraMetal/Engine/Config/Combat/Ballistics/explosions_and_fragmentation_config.json.
struct ExplosionsAndFragmentationConfig {
	uint32_t maxActiveExplosions = 256u;
	uint32_t maxRegisteredHazards = 512u;
	uint32_t maxShrapnelPerDetonation = 16384u;
	uint32_t maxPressureImpulsesPerDetonation = 16u;
	uint32_t maxCookoffChainDepth = 8u;
	float ambientPressurePa = kExpStdAtmPa;
	float ambientSpeedOfSoundMps = 340.29f;
	float underwaterSoundSpeedMps = kExpWaterSoundSpeedMps;
	float sympatheticOverpressureThresholdPa = 350000.0f;
	float fuelPoolIgnitionFluxWm2 = 22000.0f;
	float ammoCookoffTempK = 495.0f;
	float defaultCasingDensityKgM3 = 7850.0f;
	float mottConstantB = 0.056f;
	float defaultBlastWaveLifetimeSec = 3.0f;
	bool enableFieldBusBlastInjection = true;
	bool enableFieldBusThermalCoupling = true;
	bool enableFieldBusIlluminantFlash = true;
	bool enableMottShrapnelSpawning = true;
	bool enableSympatheticCookoff = true;
	bool enableFuelSlickIgnition = true;
	bool enableCratering = true;

	[[nodiscard]] static engine::core::ConfigResult<ExplosionsAndFragmentationConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ExplosionsAndFragmentationConfig c{};
		c.maxActiveExplosions = r.requireUint( "max_active_explosions", 1u, 16384u );
		c.maxRegisteredHazards = r.requireUint( "max_registered_hazards", 1u, 32768u );
		c.maxShrapnelPerDetonation = r.requireUint( "max_shrapnel_per_detonation", 0u, 262144u );
		c.maxPressureImpulsesPerDetonation = r.requireUint( "max_pressure_impulses_per_detonation", 0u, 128u );
		c.maxCookoffChainDepth = r.requireUint( "max_cookoff_chain_depth", 0u, 64u );
		c.ambientPressurePa = r.requireFloat( "ambient_pressure_pa", 20000.0f, 120000.0f );
		c.ambientSpeedOfSoundMps = r.requireFloat( "ambient_speed_of_sound_mps", 150.0f, 500.0f );
		c.underwaterSoundSpeedMps = r.requireFloat( "underwater_sound_speed_mps", 1000.0f, 2000.0f );
		c.sympatheticOverpressureThresholdPa =
			r.requireFloat( "sympathetic_overpressure_threshold_pa", 10000.0f, 5.0e7f );
		c.fuelPoolIgnitionFluxWm2 = r.requireFloat( "fuel_pool_ignition_flux_wm2", 1000.0f, 1.0e7f );
		c.ammoCookoffTempK = r.requireFloat( "ammo_cookoff_temp_k", 350.0f, 900.0f );
		c.defaultCasingDensityKgM3 = r.requireFloat( "default_casing_density_kg_m3", 500.0f, 20000.0f );
		c.mottConstantB = r.requireFloat( "mott_constant_b", 0.005f, 0.5f );
		c.defaultBlastWaveLifetimeSec = r.requireFloat( "default_blast_wave_lifetime_sec", 0.1f, 30.0f );
		c.enableFieldBusBlastInjection = r.requireBool( "enable_field_bus_blast_injection" );
		c.enableFieldBusThermalCoupling = r.requireBool( "enable_field_bus_thermal_coupling" );
		c.enableFieldBusIlluminantFlash = r.requireBool( "enable_field_bus_illuminant_flash" );
		c.enableMottShrapnelSpawning = r.requireBool( "enable_mott_shrapnel_spawning" );
		c.enableSympatheticCookoff = r.requireBool( "enable_sympathetic_cookoff" );
		c.enableFuelSlickIgnition = r.requireBool( "enable_fuel_slick_ignition" );
		c.enableCratering = r.requireBool( "enable_cratering" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<ExplosionsAndFragmentationConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<ExplosionsAndFragmentationConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ExplosionsAndFragmentationConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ExplosionsAndFragmentationConfig>(
			"Combat/Ballistics/ExplosionsAndFragmentation" );
	}
};

enum class SecondaryHazardKind : uint8_t {
	AmmoCache = 0u,
	FuelDrumOrTank = 1u,
	OrdnanceShell = 2u,
	OilSlickPool = 3u,
};

struct SecondaryExplosiveHazard {
	uint32_t hazardId = 0u;
	SecondaryHazardKind kind = SecondaryHazardKind::AmmoCache;
	ExplosiveRegime regime = kExplosiveTNT;
	CasingGeometry casingGeometry = kCasingCylindricalShell;
	simd_float3 posM{ 0.0f, 0.0f, 0.0f };
	float chargeMassKg = 2.0f;
	float casingMassKg = 3.0f;
	uint32_t fragmentCount = 256u;
	float temperatureK = 293.15f;
	float thermalMassJPerK = 4500.0f;
	float surfaceAreaM2 = 0.5f;
	float sympatheticOverpressurePa = 350000.0f;
	float cookoffTempK = 495.0f;
	float cookoffDelaySec = 0.15f;
	float cookoffCountdownSec = -1.0f;
	uint32_t chainDepth = 0u;
	bool intact = true;
	bool cookingOff = false;
};

struct DetonationDesc {
	simd_float3 posM{ 0.0f, 0.0f, 0.0f };
	simd_float3 dir{ 0.0f, 0.0f, 1.0f };
	ExplosiveRegime regime = kExplosiveTNT;
	CasingGeometry casingGeometry = kCasingCylindricalShell;
	CraterMediumKind craterMedium = kCraterLooseSoil;
	float chargeMassKg = 1.0f;
	float casingMassKg = 0.0f;
	float casingWallThicknessM = 0.006f;
	float casingInnerDiameterM = 0.06f;
	float coneHalfAngleRad = kExpPi;
	float heightOrDepthM = 0.0f;
	uint32_t requestedFragmentCount = 0u;
	uint32_t deterministicSeed = 1u;
	uint32_t chainDepth = 0u;
};

struct DetonationResult {
	uint32_t explosionId = 0u;
	float gurneyVelocityMps = 0.0f;
	float mottMuSqrtKg = 0.0f;
	float totalSpawnedFragmentMassKg = 0.0f;
	uint32_t fragmentsSpawned = 0u;
	uint32_t pressureImpulsesEmitted = 0u;
	bool heatJetSpawned = false;
	bool illuminantFlashPushed = false;
	bool fuelSlickIgnited = false;
	uint32_t hazardsTriggeredImmediate = 0u;
	uint32_t hazardsScheduledCookoff = 0u;
	CraterResult crater{};
};

// Computes Mott scale parameter mu [sqrt(kg)] from casing geometry & Mott material constant B.
[[nodiscard]] inline float evalMottScaleMuSqrtKg( float mottConstantB, float wallThicknessM,
												  float innerDiameterM, float casingMassKg,
												  uint32_t fragmentCount ) noexcept {
	const float targetMeanMass = ( fragmentCount > 0u && casingMassKg > 1.0e-6f )
									 ? ( casingMassKg / static_cast<float>( fragmentCount ) )
									 : 0.0f;
	if ( targetMeanMass > 0.0f ) {
		// Mott exponential law E[m] = 2 * mu^2 -> mu = sqrt(M_avg / 2).
		return std::sqrt( 0.5f * targetMeanMass );
	}
	const float t = std::max( 0.001f, wallThicknessM );
	const float d = std::max( 0.01f, innerDiameterM );
	const float mk = std::max( 1.0e-4f, mottConstantB * std::pow( t, 5.0f / 6.0f ) *
											std::pow( d, 1.0f / 3.0f ) * ( 1.0f + t / d ) );
	return mk;
}

// Computes exact mass-normalization factor so sum(max(kExpMinShrapnelMassKg, raw_i * scale)) == casingMassKg
// identically on both CPU and GPU with zero heap allocations.
[[nodiscard]] inline float computeMottMassNormalizationScale( const ShrapnelSpawnParamsGpu& params,
															  float totalCasingMassKg ) noexcept {
	if ( params.fragmentCount == 0u || totalCasingMassKg <= 1.0e-6f ) {
		return 1.0f;
	}
	const double targetMass = static_cast<double>( totalCasingMassKg );
	const double minFragMass = static_cast<double>( kExpMinShrapnelMassKg );
	double rawSum = 0.0;
	for ( uint32_t i = 0u; i < params.fragmentCount; ++i ) {
		const uint32_t seed = params.baseSeed + i * 1664525u + 1013904223u;
		const float uMass = exp_detail::eHashUniform01( seed, 1u );
		rawSum += static_cast<double>( sampleMottFragmentMassKg( params.mottMuSqrtKg, uMass ) );
	}
	if ( rawSum <= 1.0e-12 ) {
		return 1.0f;
	}
	if ( targetMass <= static_cast<double>( params.fragmentCount ) * minFragMass ) {
		return 1.0e-6f;
	}
	// Exact active-set Newton solve for convex piecewise-linear sum_i max(minFragMass, scale * raw_i) ==
	// targetMass. Converges monotonically from above to the exact unique root in 2..3 passes with zero heap
	// allocations.
	double scale = targetMass / rawSum;
	uint32_t prevClampedCount = 0u;
	for ( uint32_t iter = 0u; iter < 8u; ++iter ) {
		uint32_t clampedCount = 0u;
		double freeRawSum = 0.0;
		for ( uint32_t i = 0u; i < params.fragmentCount; ++i ) {
			const uint32_t seed = params.baseSeed + i * 1664525u + 1013904223u;
			const float uMass = exp_detail::eHashUniform01( seed, 1u );
			const double raw = static_cast<double>( sampleMottFragmentMassKg( params.mottMuSqrtKg, uMass ) );
			if ( raw * scale <= minFragMass ) {
				++clampedCount;
			} else {
				freeRawSum += raw;
			}
		}
		const double remMass = targetMass - static_cast<double>( clampedCount ) * minFragMass;
		if ( freeRawSum <= 1.0e-12 || remMass <= 0.0 ) {
			break;
		}
		const double nextScale = remMass / freeRawSum;
		const bool converged = ( iter > 0u && clampedCount == prevClampedCount ) ||
							   ( std::fabs( nextScale - scale ) <= 1.0e-10 * std::max( 1.0, scale ) );
		scale = nextScale;
		prevClampedCount = clampedCount;
		if ( converged ) {
			break;
		}
	}
	return static_cast<float>( std::max( 1.0e-6, scale ) );
}

// Host C++20 deterministic zero-steady-state-allocation Explosion, Fragmentation & Cook-Off Engine.
class ExplosionEngine {
public:
	ExplosionEngine() noexcept = default;
	explicit ExplosionEngine( const ExplosionsAndFragmentationConfig& cfg ) { initialize( cfg ); }

	void initialize( const ExplosionsAndFragmentationConfig& cfg ) {
		config_ = cfg;
		activeExplosions_.clear();
		activeExplosions_.reserve( cfg.maxActiveExplosions );
		hazards_.clear();
		hazards_.reserve( cfg.maxRegisteredHazards );
		craterHistory_.clear();
		craterHistory_.reserve( cfg.maxActiveExplosions );
		deferredDetonations_.clear();
		deferredDetonations_.reserve( cfg.maxRegisteredHazards );
		simTimeSec_ = 0.0f;
		nextExplosionId_ = 1u;
		totalDetonations_ = 0u;
		totalSecondaryCookoffs_ = 0u;
		velPortHandle_ = engine::core::fields::kInvalidProducerHandle;
		thermalPortHandle_ = engine::core::fields::kInvalidProducerHandle;
		initialized_ = true;
	}

	void resetSimulation() noexcept {
		activeExplosions_.clear();
		craterHistory_.clear();
		deferredDetonations_.clear();
		simTimeSec_ = 0.0f;
		totalDetonations_ = 0u;
		totalSecondaryCookoffs_ = 0u;
	}

	// Attaches live expanding blast-wave wind/overpressure & fireball thermal producers to PhysicalFieldBus.
	void attachToFieldBus( engine::core::fields::PhysicalFieldBus& bus ) noexcept {
		if ( config_.enableFieldBusBlastInjection && bus.velocityPressure().isEnabled() &&
			 velPortHandle_ == engine::core::fields::kInvalidProducerHandle ) {
			velPortHandle_ = bus.velocityPressure().registerProducer( &sampleBlastVelocityPressureCb, this );
		}
		if ( config_.enableFieldBusThermalCoupling && bus.thermalPhase().isEnabled() &&
			 thermalPortHandle_ == engine::core::fields::kInvalidProducerHandle ) {
			thermalPortHandle_ = bus.thermalPhase().registerProducer( &sampleBlastThermalCb, this );
		}
	}

	void detachFromFieldBus( engine::core::fields::PhysicalFieldBus& bus ) noexcept {
		if ( velPortHandle_ != engine::core::fields::kInvalidProducerHandle ) {
			(void)bus.velocityPressure().unregisterProducer( velPortHandle_ );
			velPortHandle_ = engine::core::fields::kInvalidProducerHandle;
		}
		if ( thermalPortHandle_ != engine::core::fields::kInvalidProducerHandle ) {
			(void)bus.thermalPhase().unregisterProducer( thermalPortHandle_ );
			thermalPortHandle_ = engine::core::fields::kInvalidProducerHandle;
		}
	}

	[[nodiscard]] const ExplosionsAndFragmentationConfig& config() const noexcept { return config_; }
	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] uint32_t activeExplosionCount() const noexcept {
		return static_cast<uint32_t>( activeExplosions_.size() );
	}
	[[nodiscard]] uint32_t totalDetonations() const noexcept { return totalDetonations_; }
	[[nodiscard]] uint32_t totalSecondaryCookoffs() const noexcept { return totalSecondaryCookoffs_; }
	[[nodiscard]] float simTimeSec() const noexcept { return simTimeSec_; }
	[[nodiscard]] std::span<const ExplosionEventGpu> activeExplosions() const noexcept {
		return std::span<const ExplosionEventGpu>( activeExplosions_.data(), activeExplosions_.size() );
	}
	[[nodiscard]] std::span<const SecondaryExplosiveHazard> hazards() const noexcept {
		return std::span<const SecondaryExplosiveHazard>( hazards_.data(), hazards_.size() );
	}
	[[nodiscard]] std::span<const CraterResult> craterHistory() const noexcept {
		return std::span<const CraterResult>( craterHistory_.data(), craterHistory_.size() );
	}

	// Register secondary explosive hazards (ammo caches, fuel drums, ordnance) in pre-reserved pool.
	bool registerHazard( const SecondaryExplosiveHazard& hazard ) noexcept {
		if ( hazards_.size() >= hazards_.capacity() ) {
			return false;
		}
		hazards_.push_back( hazard );
		return true;
	}

	void clearHazards() noexcept { hazards_.clear(); }

	// Evaluates superposed instantaneous blast state from all active blast waves at worldPosM.
	[[nodiscard]] BlastSampleGpu sampleSuperposedBlast( simd_float3 worldPosM,
														simd_float3 surfaceNormal = { 0.0f, 0.0f, 1.0f },
														bool useSurfaceIncidence = false ) const noexcept {
		BlastSampleGpu total{};
		if ( activeExplosions_.empty() ) {
			return total;
		}
		total.arrivalTimeSec = 1.0e9f;
		BlastQueryPointGpu q{};
		q.posX = worldPosM.x;
		q.posY = worldPosM.y;
		q.posZ = worldPosM.z;
		q.surfaceNormalX = surfaceNormal.x;
		q.surfaceNormalY = surfaceNormal.y;
		q.surfaceNormalZ = surfaceNormal.z;
		q.queryFlags = useSurfaceIncidence ? 1u : 0u;

		for ( const auto& ev : activeExplosions_ ) {
			q.queryTimeSec = ev.ageSec;
			const BlastSampleGpu s = evalExplosionBlastAtPoint( ev, q, config_.ambientSpeedOfSoundMps,
																config_.underwaterSoundSpeedMps );
			total.incidentOverpressurePa += s.incidentOverpressurePa;
			total.reflectedOverpressurePa += s.reflectedOverpressurePa;
			total.dynamicPressurePa += s.dynamicPressurePa;
			total.positivePhaseDurationSec =
				std::max( total.positivePhaseDurationSec, s.positivePhaseDurationSec );
			total.arrivalTimeSec = std::min( total.arrivalTimeSec, s.arrivalTimeSec );
			total.specificImpulsePaS += s.specificImpulsePaS;
			total.instantaneousOverpressurePa += s.instantaneousOverpressurePa;
			total.thermalFluxWm2 += s.thermalFluxWm2;
			total.soundSplDb = std::max( total.soundSplDb, s.soundSplDb );
			total.vacuumSuctionPa = std::max( total.vacuumSuctionPa, s.vacuumSuctionPa );
			total.bubblePeriodSec = std::max( total.bubblePeriodSec, s.bubblePeriodSec );
			total.sampleFlags |= s.sampleFlags;
		}
		return total;
	}

	// Executes one detonation: shockwave ring + illuminant flash + cratering + Gurney/Mott shrapnel
	// spawned directly into BallisticsEngine + oil-slick ignition + sympathetic/thermal cook-off cascade.
	// Guaranteed 0 heap allocations in steady state.
	[[nodiscard]] DetonationResult
	detonate( const DetonationDesc& desc, BallisticsEngine* ballistics = nullptr,
			  engine::core::fields::PhysicalFieldBus* fieldBus = nullptr ) noexcept {
		DetonationResult res{};
		if ( !initialized_ || desc.chargeMassKg <= 1.0e-5f ) {
			return res;
		}

		const ExplosiveRegimePropsGpu props = makeExplosiveRegimeProps( desc.regime );
		const simd_float3 dirUnit = host_detail::safeNormalize( desc.dir, simd_float3{ 0.0f, 0.0f, 1.0f } );

		ExplosionEventGpu ev{};
		ev.posX = desc.posM.x;
		ev.posY = desc.posM.y;
		ev.posZ = desc.posM.z;
		ev.chargeMassKg = desc.chargeMassKg;
		ev.dirX = dirUnit.x;
		ev.dirY = dirUnit.y;
		ev.dirZ = dirUnit.z;
		ev.casingMassKg = std::max( 0.0f, desc.casingMassKg );
		ev.coneHalfAngleRad = std::clamp( desc.coneHalfAngleRad, 0.05f, kExpPi );
		ev.ageSec = 0.0f;
		ev.heightOrDepthM = desc.heightOrDepthM;
		ev.ambientPressurePa = config_.ambientPressurePa;
		ev.regimeId = desc.regime;
		ev.casingGeometry = desc.casingGeometry;
		ev.craterMedium = desc.craterMedium;
		ev.explosionId = nextExplosionId_++;
		res.explosionId = ev.explosionId;
		++totalDetonations_;

		if ( activeExplosions_.size() < activeExplosions_.capacity() ) {
			activeExplosions_.push_back( ev );
		} else if ( !activeExplosions_.empty() ) {
			// Overwrite oldest wave slot without heap allocation.
			size_t oldest = 0u;
			for ( size_t i = 1u; i < activeExplosions_.size(); ++i ) {
				if ( activeExplosions_[i].ageSec > activeExplosions_[oldest].ageSec ) {
					oldest = i;
				}
			}
			activeExplosions_[oldest] = ev;
		}

		// 1. Cratering evaluation.
		if ( config_.enableCratering ) {
			res.crater = evalExplosionCrater( ev );
			if ( craterHistory_.size() < craterHistory_.capacity() ) {
				craterHistory_.push_back( res.crater );
			}
		}

		// 2. Inject shockwave impulses, illuminant flash, and scorch feedback into PhysicalFieldBus.
		if ( fieldBus != nullptr ) {
			if ( config_.enableFieldBusBlastInjection && fieldBus->velocityPressure().isEnabled() &&
				 config_.maxPressureImpulsesPerDetonation > 0u ) {
				const float refRadiusM =
					std::max( 1.5f, 1.8f * std::cbrt( desc.chargeMassKg * props.tntEquivalenceRE ) );
				BlastQueryPointGpu refQ{};
				refQ.posX = desc.posM.x + refRadiusM;
				refQ.posY = desc.posM.y;
				refQ.posZ = desc.posM.z;
				const BlastSampleGpu refSample = evalExplosionBlastAtPoint(
					ev, refQ, config_.ambientSpeedOfSoundMps, config_.underwaterSoundSpeedMps );

				const uint32_t maxImpulses = config_.maxPressureImpulsesPerDetonation;
				const bool wantVacuum = ( ( props.flags & kExpFlagThermobaricVacuum ) != 0u ) &&
										( refSample.vacuumSuctionPa > 500.0f );
				const uint32_t vacuumSlots = ( wantVacuum && maxImpulses > 1u ) ? 1u : 0u;
				const uint32_t ringCount = maxImpulses - vacuumSlots;

				uint32_t pFlags = engine::core::fields::kPressureFlagSupersonicShock;
				if ( ( props.flags & kExpFlagNonLethalFlashbang ) != 0u ) {
					pFlags = engine::core::fields::kPressureFlagAcousticOnly;
				} else if ( refSample.incidentOverpressurePa > 35000.0f ) {
					pFlags |= engine::core::fields::kPressureFlagStructuralHazard;
				}
				const uint32_t posMeta = engine::core::fields::packPressureImpulseMeta(
					engine::core::fields::kPressureSourceBlastShock, pFlags );

				for ( uint32_t ri = 0u; ri < ringCount && res.pressureImpulsesEmitted < maxImpulses; ++ri ) {
					const float angle =
						( kExpTwoPi * static_cast<float>( ri ) ) / static_cast<float>( ringCount );
					const float rx = std::cos( angle );
					const float ry = std::sin( angle );
					engine::core::fields::PressureImpulseEventGpu imp{};
					imp.worldX = desc.posM.x + rx * refRadiusM;
					imp.worldY = desc.posM.y + ry * refRadiusM;
					imp.worldZ = desc.posM.z;
					imp.overpressurePa = refSample.incidentOverpressurePa;
					imp.impulseDirX = rx;
					imp.impulseDirY = ry;
					imp.impulseDirZ = 0.0f;
					imp.sourceAndFlags = posMeta;
					if ( fieldBus->velocityPressure().pushPressureImpulse( imp ) ) {
						++res.pressureImpulsesEmitted;
					}
				}

				// Thermobaric FAE emits an inward negative-phase vacuum suction impulse within budget.
				if ( vacuumSlots > 0u && res.pressureImpulsesEmitted < maxImpulses ) {
					engine::core::fields::PressureImpulseEventGpu vac{};
					vac.worldX = desc.posM.x;
					vac.worldY = desc.posM.y;
					vac.worldZ = desc.posM.z;
					vac.overpressurePa = -refSample.vacuumSuctionPa;
					vac.impulseDirX = 0.0f;
					vac.impulseDirY = 0.0f;
					vac.impulseDirZ = 0.0f;
					vac.sourceAndFlags = engine::core::fields::packPressureImpulseMeta(
						engine::core::fields::kPressureSourceBlastShock,
						engine::core::fields::kPressureFlagNegativeSuction |
							engine::core::fields::kPressureFlagStructuralHazard );
					if ( fieldBus->velocityPressure().pushPressureImpulse( vac ) ) {
						++res.pressureImpulsesEmitted;
					}
				}
			}

			// Spectral illuminant flash (extreme candela for StunFlashbang & Thermobaric).
			if ( config_.enableFieldBusIlluminantFlash && fieldBus->spectralIlluminants().isEnabled() ) {
				engine::core::fields::SpectralIlluminantSample flash{};
				flash.illuminantId = static_cast<uint32_t>( engine::color::kIlluminantPlanckBlackbody );
				flash.cctKelvin = std::clamp( props.peakFireballTempK, 1800.0f, 6500.0f );
				flash.tintDuv = 0.0f;
				flash.intensityLux = props.luminousFluxCandelaPerKg * desc.chargeMassKg;
				flash.dirX = dirUnit.x;
				flash.dirY = dirUnit.y;
				flash.dirZ = dirUnit.z;
				flash.flags = engine::core::fields::kIlluminantFlagDominant |
							  engine::core::fields::kIlluminantFlagCastsShadows;
				res.illuminantFlashPushed = fieldBus->spectralIlluminants().pushIlluminant( flash );
			}

			// Irreversible char/scorch surface feedback into PorousSubstratePort.
			if ( fieldBus->porousSubstrate().hasFeedbackReceivers() ) {
				const float charAmt =
					std::clamp( props.thermalFraction01 * std::cbrt( desc.chargeMassKg ), 0.05f, 1.0f );
				(void)fieldBus->porousSubstrate().applySurfaceFeedback( desc.posM, 0.0f, charAmt, 0.0f );
			}

			// Detect flammable oil/fuel slick via SurfaceDepositAndLiquidPort and trigger secondary fuel-air
			// burn!
			if ( config_.enableFuelSlickIgnition && desc.regime != kExplosiveFuelAirOilSlick &&
				 desc.chainDepth < config_.maxCookoffChainDepth && fieldBus->surfaceLiquid().hasProducers() ) {
				const auto surf = fieldBus->surfaceLiquid().sampleSurfaceLiquid( desc.posM );
				const bool isFlammable =
					( ( surf.surfaceFlags & engine::core::fields::kSurfFlagFlammableOil ) != 0u ) ||
					( surf.primarySpeciesId == engine::core::fields::kLiquidSpeciesLampOil );
				if ( isFlammable && ( surf.filmThicknessMm > 0.05f || surf.poreSaturation01 > 0.05f ) ) {
					res.fuelSlickIgnited = true;
					// Emit hot burning fuel droplet deposit into SurfaceDepositAndLiquidPort referencing
					// LiquidSpecies.h oil.
					const auto oilSpec = engine::physics::thermo::makeBuiltinLiquidSpecies(
						engine::physics::thermo::kLiquidSpeciesCrudeMotorOil );
					engine::core::fields::SurfaceDepositEventGpu burnOil{};
					burnOil.worldX = desc.posM.x;
					burnOil.worldY = desc.posM.y;
					burnOil.worldZ = desc.posM.z;
					burnOil.volumeMl = std::clamp( surf.filmThicknessMm * 40.0f, 5.0f, 500.0f );
					burnOil.speciesAndFlags = engine::core::fields::packSurfaceDepositMeta(
						engine::core::fields::kLiquidSpeciesLampOil,
						engine::core::fields::kDepositSourceVfxSpray,
						engine::core::fields::kDepositFlagHotThermal |
							engine::core::fields::kDepositFlagVolatile );
					burnOil.impactSpeedMps = 8.0f;
					burnOil.tempC = std::max( 450.0f, oilSpec.boilingTempK - 273.15f );
					burnOil.soluteConcentration01 = oilSpec.absorptionFreshRgbLoad.w;
					(void)fieldBus->surfaceLiquid().pushSurfaceDeposit( burnOil );

					if ( deferredDetonations_.size() < deferredDetonations_.capacity() ) {
						DetonationDesc oilBurn{};
						oilBurn.posM = desc.posM + simd_float3{ 0.0f, 0.0f, 0.2f };
						oilBurn.dir = simd_float3{ 0.0f, 0.0f, 1.0f };
						oilBurn.regime = kExplosiveFuelAirOilSlick;
						oilBurn.casingGeometry = kCasingBareCharge;
						oilBurn.craterMedium = desc.craterMedium;
						oilBurn.chargeMassKg = std::clamp( surf.filmThicknessMm * 0.8f, 0.25f, 8.0f );
						oilBurn.deterministicSeed = desc.deterministicSeed + 7919u;
						oilBurn.chainDepth = desc.chainDepth + 1u;
						deferredDetonations_.push_back( oilBurn );
					}
				}
			}
		}

		// 3. HEAT shaped-charge Munroe hypervelocity copper jet spawned directly into BallisticsEngine.
		if ( ( props.flags & kExpFlagShapedChargeJet ) != 0u && ballistics != nullptr &&
			 props.jetVelocityMps > 100.0f ) {
			ProjectileStateGpu jet{};
			jet.posX = desc.posM.x;
			jet.posY = desc.posM.y;
			jet.posZ = desc.posM.z;
			jet.velX = dirUnit.x * props.jetVelocityMps;
			jet.velY = dirUnit.y * props.jetVelocityMps;
			jet.velZ = dirUnit.z * props.jetVelocityMps;
			jet.massKg = std::max( 0.05f, 0.12f * desc.chargeMassKg );
			jet.diameterM = 0.008f;
			jet.ballisticCoeffKgM2 = jet.massKg / ( jet.diameterM * jet.diameterM );
			jet.packedMeta =
				packProjectileMeta( kAmmoHEAT, kDragModelHypersonicSlender, kWeaponExplosionShrapnel,
									kProjFlagActive | kProjFlagSupersonic | kProjFlagIncendiary );
			BallisticsEngine::ProjectileAux jAux{};
			jAux.muzzlePosM = desc.posM;
			jAux.fireTimeSec = ballistics->simTimeSec();
			jAux.lengthM = 0.25f;
			jAux.dryMassKg = jet.massKg;
			jAux.heatJetPenetrationRhaM = std::clamp( 0.28f * std::cbrt( desc.chargeMassKg ), 0.15f, 1.10f );
			jAux.armorPenetrationFactor = 2.5f;
			res.heatJetSpawned = ( ballistics->spawnProjectile( jet, jAux ) != 0u );
		}

		// 4. Gurney velocity + Mott (1947) mass-conserved physical shrapnel generation into BallisticsEngine.
		if ( config_.enableMottShrapnelSpawning && desc.casingGeometry != kCasingBareCharge &&
			 desc.casingMassKg > 1.0e-4f && desc.requestedFragmentCount > 0u &&
			 ( props.flags & kExpFlagNonLethalFlashbang ) == 0u ) {
			const uint32_t count = std::min( desc.requestedFragmentCount, config_.maxShrapnelPerDetonation );
			const float gurneyVel = evalGurneyVelocityMps( props.gurneyConstantSqrt2EMps, desc.chargeMassKg,
														   desc.casingMassKg, desc.casingGeometry );
			const float muSqrtKg = evalMottScaleMuSqrtKg( config_.mottConstantB, desc.casingWallThicknessM,
														  desc.casingInnerDiameterM, desc.casingMassKg, count );
			res.gurneyVelocityMps = gurneyVel;
			res.mottMuSqrtKg = muSqrtKg;

			ShrapnelSpawnParamsGpu sp{};
			sp.originX = desc.posM.x;
			sp.originY = desc.posM.y;
			sp.originZ = desc.posM.z;
			sp.gurneyVelMps = gurneyVel;
			sp.dirX = dirUnit.x;
			sp.dirY = dirUnit.y;
			sp.dirZ = dirUnit.z;
			sp.coneHalfAngleRad = ( desc.casingGeometry == kCasingDirectionalOpenFace ||
									( props.flags & kExpFlagDirectionalArc ) != 0u )
									  ? std::clamp( desc.coneHalfAngleRad, 0.05f, kExpPi )
									  : kExpPi;
			sp.mottMuSqrtKg = muSqrtKg;
			sp.casingDensityKgM3 = config_.defaultCasingDensityKgM3;
			sp.speedSpreadFrac = ( desc.casingGeometry == kCasingPreFragmentedMatrix ) ? 0.06f : 0.15f;
			sp.fragmentCount = count;
			sp.baseSeed =
				( desc.deterministicSeed != 0u ) ? desc.deterministicSeed : ( ev.explosionId * 977u + 1u );
			sp.startProjectileId = 0u;

			const uint32_t ammo =
				( ( props.flags & kExpFlagIncendiaryFragments ) != 0u ) ? kAmmoIncendiary : kAmmoMottShrapnel;
			const uint32_t extraFlags =
				( ( props.flags & kExpFlagIncendiaryFragments ) != 0u ) ? kProjFlagIncendiary : kProjFlagNone;
			sp.ammoAndFlags = ( ammo & 0xffu ) | ( ( extraFlags & 0xffu ) << 8u );
			sp.massNormalizationScale = computeMottMassNormalizationScale( sp, desc.casingMassKg );

			double massSum = 0.0;
			for ( uint32_t fi = 0u; fi < count; ++fi ) {
				ProjectileStateGpu frag = buildMottShrapnelFragment( sp, fi );
				frag.projectileId = 0u; // Let BallisticsEngine assign unique monotonic ID
				massSum += static_cast<double>( frag.massKg );
				if ( ballistics != nullptr ) {
					BallisticsEngine::ProjectileAux fAux{};
					fAux.muzzlePosM = desc.posM;
					fAux.fireTimeSec = ballistics->simTimeSec();
					fAux.lengthM = frag.diameterM;
					fAux.dryMassKg = frag.massKg;
					fAux.stabilitySg = 0.0f;
					if ( ballistics->spawnProjectile( frag, fAux ) != 0u ) {
						++res.fragmentsSpawned;
					}
				} else {
					++res.fragmentsSpawned;
				}
			}
			res.totalSpawnedFragmentMassKg = static_cast<float>( massSum );
		}

		// 5. Sympathetic detonation & thermal cook-off evaluation against registered hazards.
		if ( config_.enableSympatheticCookoff && desc.chainDepth < config_.maxCookoffChainDepth ) {
			evaluateHazardCascadeFromExplosion( ev, desc.chainDepth, res );
		}

		// Resolve immediate sympathetic chain detonations iteratively (bounded by maxCookoffChainDepth, 0
		// allocs).
		if ( desc.chainDepth == 0u ) {
			flushDeferredDetonations( ballistics, fieldBus );
		}

		return res;
	}

	// Steps active blast wave ages and thermal cook-off timers (0 steady-state heap allocations).
	void step( float dtSec, BallisticsEngine* ballistics = nullptr,
			   engine::core::fields::PhysicalFieldBus* fieldBus = nullptr ) noexcept {
		const float dt = std::clamp( dtSec, 0.0f, 0.1f );
		if ( dt <= 0.0f || !initialized_ ) {
			return;
		}
		simTimeSec_ += dt;

		// Advance active waves and compact expired ones in-place.
		size_t i = 0u;
		while ( i < activeExplosions_.size() ) {
			activeExplosions_[i].ageSec += dt;
			if ( activeExplosions_[i].ageSec > config_.defaultBlastWaveLifetimeSec ) {
				activeExplosions_[i] = activeExplosions_.back();
				activeExplosions_.pop_back();
			} else {
				++i;
			}
		}

		// Advance cooking-off ammo/fuel hazards and fire scheduled secondary detonations.
		if ( config_.enableSympatheticCookoff ) {
			for ( auto& h : hazards_ ) {
				if ( !h.intact || !h.cookingOff ) {
					continue;
				}
				h.cookoffCountdownSec -= dt;
				if ( h.cookoffCountdownSec <= 0.0f ) {
					h.intact = false;
					h.cookingOff = false;
					++totalSecondaryCookoffs_;
					if ( deferredDetonations_.size() < deferredDetonations_.capacity() ) {
						deferredDetonations_.push_back( makeHazardDetonationDesc( h ) );
					}
				}
			}
			flushDeferredDetonations( ballistics, fieldBus );
		}
	}

private:
	[[nodiscard]] static DetonationDesc makeHazardDetonationDesc( const SecondaryExplosiveHazard& h ) noexcept {
		DetonationDesc d{};
		d.posM = h.posM;
		d.dir = simd_float3{ 0.0f, 0.0f, 1.0f };
		d.regime = h.regime;
		d.casingGeometry = h.casingGeometry;
		d.craterMedium = kCraterLooseSoil;
		d.chargeMassKg = h.chargeMassKg;
		d.casingMassKg = h.casingMassKg;
		d.requestedFragmentCount = h.fragmentCount;
		d.deterministicSeed = h.hazardId * 3571u + 13u;
		d.chainDepth = h.chainDepth;
		return d;
	}

	void evaluateHazardCascadeFromExplosion( const ExplosionEventGpu& ev, uint32_t parentDepth,
											 DetonationResult& res ) noexcept {
		for ( auto& h : hazards_ ) {
			if ( !h.intact ) {
				continue;
			}
			BlastQueryPointGpu q{};
			q.posX = h.posM.x;
			q.posY = h.posM.y;
			q.posZ = h.posM.z;
			q.queryTimeSec = 0.0f;
			const BlastSampleGpu s = evalExplosionBlastAtPoint( ev, q, config_.ambientSpeedOfSoundMps,
																config_.underwaterSoundSpeedMps );

			// Immediate sympathetic shock detonation above shock-initiation threshold.
			const float sympThresh = ( h.sympatheticOverpressurePa > 0.0f )
										 ? h.sympatheticOverpressurePa
										 : config_.sympatheticOverpressureThresholdPa;
			if ( s.incidentOverpressurePa >= sympThresh ) {
				h.intact = false;
				h.cookingOff = false;
				h.chainDepth = parentDepth + 1u;
				++totalSecondaryCookoffs_;
				++res.hazardsTriggeredImmediate;
				if ( deferredDetonations_.size() < deferredDetonations_.capacity() ) {
					deferredDetonations_.push_back( makeHazardDetonationDesc( h ) );
				}
				continue;
			}

			// Thermal fireball heat absorption -> delayed ammo/fuel cook-off!
			const float pulseSec = std::max( 0.02f, 8.0f * s.positivePhaseDurationSec );
			const float heatAbsorbedJ = s.thermalFluxWm2 * h.surfaceAreaM2 * pulseSec;
			if ( h.thermalMassJPerK > 1.0f ) {
				h.temperatureK += heatAbsorbedJ / h.thermalMassJPerK;
			}
			const float cookThreshK = ( h.cookoffTempK > 0.0f ) ? h.cookoffTempK : config_.ammoCookoffTempK;
			const bool fluxIgnitesFuel = ( h.kind == SecondaryHazardKind::FuelDrumOrTank ||
										   h.kind == SecondaryHazardKind::OilSlickPool ) &&
										 ( s.thermalFluxWm2 >= config_.fuelPoolIgnitionFluxWm2 );
			if ( !h.cookingOff && ( h.temperatureK >= cookThreshK || fluxIgnitesFuel ) ) {
				h.cookingOff = true;
				h.cookoffCountdownSec = std::max( 0.01f, h.cookoffDelaySec );
				h.chainDepth = parentDepth + 1u;
				++res.hazardsScheduledCookoff;
			}
		}
	}

	void flushDeferredDetonations( BallisticsEngine* ballistics,
								   engine::core::fields::PhysicalFieldBus* fieldBus ) noexcept {
		size_t cursor = 0u;
		while ( cursor < deferredDetonations_.size() ) {
			const DetonationDesc next = deferredDetonations_[cursor++];
			if ( next.chainDepth <= config_.maxCookoffChainDepth ) {
				(void)detonate( next, ballistics, fieldBus );
			}
		}
		deferredDetonations_.clear();
	}

	// PhysicalFieldBus Port 1 callback: blast shock wind velocity + Friedlander overpressure.
	static bool
	sampleBlastVelocityPressureCb( void* ctx, simd_float3 worldPosM,
								   engine::core::fields::VelocityPressureSample& outSample ) noexcept {
		const auto* self = static_cast<const ExplosionEngine*>( ctx );
		if ( self == nullptr || self->activeExplosions_.empty() ) {
			return false;
		}
		bool anyActive = false;
		outSample = engine::core::fields::VelocityPressureSample{};
		for ( const auto& ev : self->activeExplosions_ ) {
			BlastQueryPointGpu q{};
			q.posX = worldPosM.x;
			q.posY = worldPosM.y;
			q.posZ = worldPosM.z;
			q.queryTimeSec = ev.ageSec;
			const BlastSampleGpu s = evalExplosionBlastAtPoint( ev, q, self->config_.ambientSpeedOfSoundMps,
																self->config_.underwaterSoundSpeedMps );
			if ( std::fabs( s.instantaneousOverpressurePa ) < 1.0f ) {
				continue;
			}
			anyActive = true;
			const simd_float3 rad = worldPosM - simd_float3{ ev.posX, ev.posY, ev.posZ };
			const simd_float3 dir = host_detail::safeNormalize( rad, simd_float3{ 1.0f, 0.0f, 0.0f } );
			// Particle wind velocity u_p = sqrt(2 * q_dyn / rho) scaled by signed Friedlander envelope.
			const float sign = ( s.instantaneousOverpressurePa >= 0.0f ) ? 1.0f : -1.0f;
			const float uWind = sign * std::sqrt( ( 2.0f * std::max( 0.0f, s.dynamicPressurePa ) ) / 1.225f ) *
								std::clamp( std::fabs( s.instantaneousOverpressurePa ) /
												std::max( 1.0f, s.incidentOverpressurePa ),
											0.0f, 1.0f );
			outSample.velX += dir.x * uWind;
			outSample.velY += dir.y * uWind;
			outSample.velZ += dir.z * uWind;
			outSample.overpressurePa += s.instantaneousOverpressurePa;
			outSample.mediumFlags |= engine::core::fields::kMediumGas | engine::core::fields::kMediumShockFront;
		}
		return anyActive;
	}

	// PhysicalFieldBus Port 3 callback: fireball radiant/convective thermal flux & ignition flag.
	static bool sampleBlastThermalCb( void* ctx, simd_float3 worldPosM,
									  engine::core::fields::ThermalSample& outSample ) noexcept {
		const auto* self = static_cast<const ExplosionEngine*>( ctx );
		if ( self == nullptr || self->activeExplosions_.empty() ) {
			return false;
		}
		const BlastSampleGpu s = self->sampleSuperposedBlast( worldPosM );
		if ( s.thermalFluxWm2 < 10.0f ) {
			return false;
		}
		outSample = engine::core::fields::ThermalSample{};
		outSample.heatFluxWm2 = s.thermalFluxWm2;
		outSample.temperatureK =
			engine::core::fields::kAmbientTemperatureKelvin + std::min( 2500.0f, s.thermalFluxWm2 * 0.012f );
		if ( s.thermalFluxWm2 >= self->config_.fuelPoolIgnitionFluxWm2 ) {
			outSample.thermalFlags |= engine::core::fields::kThermalIgniting;
		}
		return true;
	}

	ExplosionsAndFragmentationConfig config_{};
	std::vector<ExplosionEventGpu> activeExplosions_{};
	std::vector<SecondaryExplosiveHazard> hazards_{};
	std::vector<CraterResult> craterHistory_{};
	std::vector<DetonationDesc> deferredDetonations_{};
	float simTimeSec_{ 0.0f };
	uint32_t nextExplosionId_{ 1u };
	uint32_t totalDetonations_{ 0u };
	uint32_t totalSecondaryCookoffs_{ 0u };
	engine::core::fields::ProducerHandle velPortHandle_{ engine::core::fields::kInvalidProducerHandle };
	engine::core::fields::ProducerHandle thermalPortHandle_{ engine::core::fields::kInvalidProducerHandle };
	bool initialized_{ false };
};

#ifdef __OBJC__

// Objective-C++ Metal 3.1 GPU batch runner for Mott shrapnel dispersion & Kingery-Bulmash blast fields.
class ExplosionsMetalGpuBatch {
public:
	struct BlastBatchHeaderGpu {
		uint32_t queryCount;
		uint32_t explosionCount;
		float airSpeedOfSoundMps;
		uint32_t pad0;
	};

	ExplosionsMetalGpuBatch() noexcept = default;

	bool initialize( id<MTLDevice> device, id<MTLLibrary> library, uint32_t maxFragments,
					 uint32_t maxBlastQueries, uint32_t maxExplosions, NSError** outError = nullptr ) {
		if ( device == nil || library == nil || maxFragments == 0u || maxBlastQueries == 0u ) {
			return false;
		}
		queue_ = [device newCommandQueue];
		if ( queue_ == nil ) {
			return false;
		}
		id<MTLFunction> fnFrag = [library newFunctionWithName:@"generateMottShrapnelGpu"];
		id<MTLFunction> fnBlast = [library newFunctionWithName:@"evaluateBlastFieldBatchGpu"];
		if ( fnFrag == nil || fnBlast == nil ) {
			return false;
		}
		NSError* localErr = nil;
		psoFrag_ = [device newComputePipelineStateWithFunction:fnFrag error:&localErr];
		if ( psoFrag_ == nil ) {
			if ( outError != nullptr ) {
				*outError = localErr;
			}
			return false;
		}
		psoBlast_ = [device newComputePipelineStateWithFunction:fnBlast error:&localErr];
		if ( outError != nullptr ) {
			*outError = localErr;
		}
		if ( psoBlast_ == nil ) {
			return false;
		}

		maxFragments_ = maxFragments;
		maxQueries_ = maxBlastQueries;
		maxExplosions_ = std::max( 1u, maxExplosions );

		fragBuf_ =
			[device newBufferWithLength:static_cast<NSUInteger>( maxFragments_ ) * sizeof( ProjectileStateGpu )
								options:MTLResourceStorageModeShared];
		expBuf_ =
			[device newBufferWithLength:static_cast<NSUInteger>( maxExplosions_ ) * sizeof( ExplosionEventGpu )
								options:MTLResourceStorageModeShared];
		queryBuf_ =
			[device newBufferWithLength:static_cast<NSUInteger>( maxQueries_ ) * sizeof( BlastQueryPointGpu )
								options:MTLResourceStorageModeShared];
		sampleBuf_ =
			[device newBufferWithLength:static_cast<NSUInteger>( maxQueries_ ) * sizeof( BlastSampleGpu )
								options:MTLResourceStorageModeShared];
		return fragBuf_ != nil && expBuf_ != nil && queryBuf_ != nil && sampleBuf_ != nil;
	}

	bool dispatchGenerateMottShrapnel( const ShrapnelSpawnParamsGpu& params,
									   std::span<ProjectileStateGpu> outFragments,
									   double* outGpuMs = nullptr ) {
		if ( psoFrag_ == nil || queue_ == nil || params.fragmentCount == 0u ||
			 params.fragmentCount > maxFragments_ || outFragments.size() < params.fragmentCount ) {
			return false;
		}
		id<MTLCommandBuffer> cb = [queue_ commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoFrag_];
		[enc setBuffer:fragBuf_ offset:0 atIndex:0];
		[enc setBytes:&params length:sizeof( ShrapnelSpawnParamsGpu ) atIndex:1];
		const NSUInteger tg = std::min<NSUInteger>( psoFrag_.maxTotalThreadsPerThreadgroup, 256u );
		[enc dispatchThreads:MTLSizeMake( params.fragmentCount, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		if ( cb.status != MTLCommandBufferStatusCompleted ) {
			return false;
		}
		if ( outGpuMs != nullptr ) {
			const double s = cb.GPUStartTime;
			const double e = cb.GPUEndTime;
			*outGpuMs = ( e > s ) ? ( ( e - s ) * 1000.0 ) : 0.0;
		}
		std::memcpy( outFragments.data(), [fragBuf_ contents],
					 static_cast<size_t>( params.fragmentCount ) * sizeof( ProjectileStateGpu ) );
		return true;
	}

	bool dispatchEvaluateBlastField( std::span<const ExplosionEventGpu> explosions,
									 std::span<const BlastQueryPointGpu> queries, float airSpeedOfSoundMps,
									 std::span<BlastSampleGpu> outSamples, double* outGpuMs = nullptr ) {
		if ( psoBlast_ == nil || queue_ == nil || queries.empty() || queries.size() > maxQueries_ ||
			 explosions.size() > maxExplosions_ || outSamples.size() < queries.size() ) {
			return false;
		}
		if ( !explosions.empty() ) {
			std::memcpy( [expBuf_ contents], explosions.data(),
						 explosions.size() * sizeof( ExplosionEventGpu ) );
		}
		std::memcpy( [queryBuf_ contents], queries.data(), queries.size() * sizeof( BlastQueryPointGpu ) );

		BlastBatchHeaderGpu hdr{};
		hdr.queryCount = static_cast<uint32_t>( queries.size() );
		hdr.explosionCount = static_cast<uint32_t>( explosions.size() );
		hdr.airSpeedOfSoundMps = airSpeedOfSoundMps;
		hdr.pad0 = 0u;

		id<MTLCommandBuffer> cb = [queue_ commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoBlast_];
		[enc setBuffer:expBuf_ offset:0 atIndex:0];
		[enc setBuffer:queryBuf_ offset:0 atIndex:1];
		[enc setBuffer:sampleBuf_ offset:0 atIndex:2];
		[enc setBytes:&hdr length:sizeof( BlastBatchHeaderGpu ) atIndex:3];
		const NSUInteger tg = std::min<NSUInteger>( psoBlast_.maxTotalThreadsPerThreadgroup, 256u );
		[enc dispatchThreads:MTLSizeMake( queries.size(), 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		if ( cb.status != MTLCommandBufferStatusCompleted ) {
			return false;
		}
		if ( outGpuMs != nullptr ) {
			const double s = cb.GPUStartTime;
			const double e = cb.GPUEndTime;
			*outGpuMs = ( e > s ) ? ( ( e - s ) * 1000.0 ) : 0.0;
		}
		std::memcpy( outSamples.data(), [sampleBuf_ contents], queries.size() * sizeof( BlastSampleGpu ) );
		return true;
	}

private:
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> psoFrag_ = nil;
	id<MTLComputePipelineState> psoBlast_ = nil;
	id<MTLBuffer> fragBuf_ = nil;
	id<MTLBuffer> expBuf_ = nil;
	id<MTLBuffer> queryBuf_ = nil;
	id<MTLBuffer> sampleBuf_ = nil;
	uint32_t maxFragments_{ 0u };
	uint32_t maxQueries_{ 0u };
	uint32_t maxExplosions_{ 0u };
};

#endif // __OBJC__

} // namespace engine::combat::ballistics
