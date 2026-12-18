#pragma once
// Host C++20 Controller, Strict Config Schema, EventBus Payloads & Zero-Alloc
// 18-Core ARM64 Batch Simulator for Live Coupled Thermomechanical Phase Materials.

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Materials/Frontier/ThermomechanicalPhase.h"

#if defined( __aarch64__ )
#include <arm_neon.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace engine::materials::frontier {

// Trivially copyable cross-system EventBus payload (32 bytes) emitted when an element
// crosses a major phase boundary (black-ice freeze, quench steam burst, ignition/char).
enum class ThermoPhaseEventKind : uint8_t {
	BlackIceFreeze = 0u,
	QuenchSteamBurst = 1u,
	PyrolysisIgnition = 2u,
	IncandescenceOnset = 3u,
	CoagulationGel = 4u,
	SaltEfflorescence = 5u,
	CorrosiveAcidEtch = 6u,
	SubBoilingEvaporationDryout = 7u,
};

struct ThermoPhaseTransitionEvent {
	static constexpr size_t kRingCapacity = 1024u;
	uint32_t elementId = 0u;
	ThermoPhaseEventKind kind = ThermoPhaseEventKind::BlackIceFreeze;
	uint8_t pad0 = 0u;
	uint16_t pad1 = 0u;
	float temperatureK = 293.15f;
	float dynamicFriction = 0.65f;
	float steamFluxKgM2S = 0.f;
	float smokeFluxKgM2S = 0.f;
	float brittleness01 = 0.f;
	float heatReleaseWm2 = 0.f;
};
static_assert( sizeof( ThermoPhaseTransitionEvent ) == 32, "ThermoPhaseTransitionEvent ABI" );
static_assert( std::is_trivially_copyable_v<ThermoPhaseTransitionEvent> );

struct ThermomechanicalPhaseConfig {
	float globalDtScale = 1.0f;
	float blackbodyRadianceScale = 1.0f;
	float incandescenceMinK = 750.0f;
	float steelOxidePreExpNm2S = 1.2e10f;
	float steelOxideActivationK = 9500.0f;
	float steelMeltTempK = 1750.0f;
	float steelJcExponent = 1.0f;
	float steelAustenitizeTempK = 820.0f;
	float steelCriticalQuenchRateKPerS = 25.0f;
	float stoneDryFriction = 0.65f;
	float stoneWetFriction = 0.48f;
	float blackIceFriction = 0.08f;
	float blackIceRoughness = 0.05f;
	float refLiquidFilmMm = 0.50f;
	float timberIgnitionTempK = 573.15f;
	float timberPyrolysisRatePerS = 0.14f;
	uint32_t maxElements = 65536u;
	uint32_t cpuParallelChunk = 256u;

	[[nodiscard]] static engine::core::ConfigResult<ThermomechanicalPhaseConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ThermomechanicalPhaseConfig c{};
		c.globalDtScale = r.requireFloat( "global_dt_scale", 0.05f, 10.0f );
		c.blackbodyRadianceScale = r.requireFloat( "blackbody_radiance_scale", 0.01f, 100.0f );
		c.incandescenceMinK = r.requireFloat( "incandescence_min_k", 600.0f, 1000.0f );
		c.steelOxidePreExpNm2S = r.requireFloat( "steel_oxide_pre_exp_nm2_s", 1.e6f, 1.e14f );
		c.steelOxideActivationK = r.requireFloat( "steel_oxide_activation_k", 4000.0f, 20000.0f );
		c.steelMeltTempK = r.requireFloat( "steel_melt_temp_k", 1200.0f, 2200.0f );
		c.steelJcExponent = r.requireFloat( "steel_jc_exponent", 0.3f, 2.5f );
		c.steelAustenitizeTempK = r.requireFloat( "steel_austenitize_temp_k", 650.0f, 1200.0f );
		c.steelCriticalQuenchRateKPerS = r.requireFloat( "steel_critical_quench_rate_k_per_s", 5.0f, 200.0f );
		c.stoneDryFriction = r.requireFloat( "stone_dry_friction", 0.2f, 1.2f );
		c.stoneWetFriction = r.requireFloat( "stone_wet_friction", 0.15f, 1.0f );
		c.blackIceFriction = r.requireFloat( "black_ice_friction", 0.02f, 0.15f );
		c.blackIceRoughness = r.requireFloat( "black_ice_roughness", 0.02f, 0.20f );
		c.refLiquidFilmMm = r.requireFloat( "ref_liquid_film_mm", 0.05f, 5.0f );
		c.timberIgnitionTempK = r.requireFloat( "timber_ignition_temp_k", 450.0f, 750.0f );
		c.timberPyrolysisRatePerS = r.requireFloat( "timber_pyrolysis_rate_per_s", 0.01f, 2.0f );
		c.maxElements = r.requireUint( "max_elements", 64u, 4194304u );
		c.cpuParallelChunk = r.requireUint( "cpu_parallel_chunk", 16u, 8192u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ThermomechanicalPhaseConfig>( std::move( st ).error() );
		return engine::core::configOk<ThermomechanicalPhaseConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ThermomechanicalPhaseConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ThermomechanicalPhaseConfig>( "Materials/Frontier/ThermomechanicalPhase" );
	}
};

// ============================================================================
// Canonical Material Archetype Builders (Config-Driven)
// ============================================================================
[[nodiscard]] inline ThermoMaterialDesc
makeForgedSteelThermoDesc( const ThermomechanicalPhaseConfig& cfg ) noexcept {
	ThermoMaterialDesc m{};
	m.materialClass = ThermoClassMetalSteel;
	m.arealHeatCapacityJm2K = 14800.f; // 7850 kg/m^3 * 470 J/(kg*K) * 4 mm blade/plate slice
	m.thermalConductivityWmK = 46.f;
	m.emissivity = 0.72f;
	m.baseYieldStressPa = 420.e6f; // 420 MPa forged carbon steel
	m.meltTempK = cfg.steelMeltTempK;
	m.jcThermalExponent = cfg.steelJcExponent;
	m.baseBrittleness01 = 0.12f;
	m.dryFriction = 0.42f;
	m.wetFriction = 0.26f;
	m.baseRoughness = 0.24f;
	m.ignitionTempK = 2400.f;
	m.oxidePreExpNm2S = cfg.steelOxidePreExpNm2S;
	m.oxideActivationK = cfg.steelOxideActivationK;
	m.pyrolysisRatePerS = 0.f;
	m.substrateIorN = 2.50f;
	m.substrateIorK = 3.40f;
	m.oxideFilmIor = 2.35f;
	m.refLiquidFilmMm = cfg.refLiquidFilmMm;
	m.blackIceFriction = cfg.blackIceFriction;
	m.blackIceRoughness = cfg.blackIceRoughness;
	m.incandescenceMinK = cfg.incandescenceMinK;
	m.austenitizeTempK = cfg.steelAustenitizeTempK;
	m.criticalQuenchRateKPerS = cfg.steelCriticalQuenchRateKPerS;
	return m;
}

[[nodiscard]] inline ThermoMaterialDesc
makeWetStoneThermoDesc( const ThermomechanicalPhaseConfig& cfg ) noexcept {
	ThermoMaterialDesc m{};
	m.materialClass = ThermoClassStoneMasonry;
	m.arealHeatCapacityJm2K = 9200.f; // 2300 kg/m^3 * 800 J/(kg*K) * 5 mm surface skin
	m.thermalConductivityWmK = 1.9f;
	m.emissivity = 0.90f;
	m.baseYieldStressPa = 65.e6f;
	m.meltTempK = 1650.f;
	m.jcThermalExponent = 1.15f;
	m.baseBrittleness01 = 0.65f;
	m.dryFriction = cfg.stoneDryFriction;
	m.wetFriction = cfg.stoneWetFriction;
	m.baseRoughness = 0.76f;
	m.ignitionTempK = 2400.f;
	m.oxidePreExpNm2S = 0.f;
	m.oxideActivationK = 12000.f;
	m.pyrolysisRatePerS = 0.f;
	m.substrateIorN = 1.54f;
	m.substrateIorK = 0.f;
	m.oxideFilmIor = 1.48f;
	m.refLiquidFilmMm = cfg.refLiquidFilmMm;
	m.blackIceFriction = cfg.blackIceFriction;
	m.blackIceRoughness = cfg.blackIceRoughness;
	m.incandescenceMinK = cfg.incandescenceMinK;
	m.austenitizeTempK = 2400.f;
	m.criticalQuenchRateKPerS = 200.f;
	return m;
}

[[nodiscard]] inline ThermoMaterialDesc
makeTimberThermoDesc( const ThermomechanicalPhaseConfig& cfg ) noexcept {
	ThermoMaterialDesc m{};
	m.materialClass = ThermoClassCombustibleTimber;
	m.arealHeatCapacityJm2K = 5400.f; // 650 kg/m^3 * 1650 J/(kg*K) * 5 mm surface slice
	m.thermalConductivityWmK = 0.16f;
	m.emissivity = 0.88f;
	m.baseYieldStressPa = 48.e6f;
	m.meltTempK = 1100.f;
	m.jcThermalExponent = 0.85f;
	m.baseBrittleness01 = 0.30f;
	m.dryFriction = 0.58f;
	m.wetFriction = 0.40f;
	m.baseRoughness = 0.68f;
	m.ignitionTempK = cfg.timberIgnitionTempK;
	m.oxidePreExpNm2S = 0.f;
	m.oxideActivationK = 12000.f;
	m.pyrolysisRatePerS = cfg.timberPyrolysisRatePerS;
	m.substrateIorN = 1.50f;
	m.substrateIorK = 0.f;
	m.oxideFilmIor = 1.48f;
	m.refLiquidFilmMm = cfg.refLiquidFilmMm;
	m.blackIceFriction = cfg.blackIceFriction;
	m.blackIceRoughness = cfg.blackIceRoughness;
	m.incandescenceMinK = cfg.incandescenceMinK;
	m.austenitizeTempK = 2400.f;
	m.criticalQuenchRateKPerS = 200.f;
	return m;
}

// ============================================================================
// ARM64 NEON Batch Temperature Prefetch & Summary Statistics (Zero Allocations)
// ============================================================================
struct ThermoBatchSummary {
	float meanTemperatureK = 293.15f;
	float maxTemperatureK = 293.15f;
	float totalSteamFluxKgM2S = 0.f;
	float totalSmokeFluxKgM2S = 0.f;
	uint32_t frozenBlackIceCount = 0u;
	uint32_t incandescentCount = 0u;
};

// Zero-Allocation 18-Core ARM64 NEON CPU Batch Thermomechanical Evolution!
inline void stepThermoPhaseBatchCpu( std::span<ThermoPhaseState> states,
									 std::span<const ThermoMaterialDesc> materials,
									 std::span<const ThermoEnvForcing> forcings,
									 std::span<ThermoCoupledOutput> outputs,
									 const ThermomechanicalPhaseConfig& cfg, uint32_t requestedThreads = 0u ) {
	const size_t rawN = std::min( states.size(), std::min( forcings.size(), outputs.size() ) );
	const size_t n = ( cfg.maxElements > 0u ) ? std::min<size_t>( rawN, cfg.maxElements ) : rawN;
	if ( n == 0u || materials.empty() )
		return;

	const uint32_t matCount = static_cast<uint32_t>( materials.size() );
	const float dtScale = cfg.globalDtScale;
	const float radScale = cfg.blackbodyRadianceScale;
	const size_t minChunk = std::max<size_t>( 16u, cfg.cpuParallelChunk );

	auto stepRange = [&]( size_t start, size_t end, uint32_t ) noexcept {
		for ( size_t i = start; i < end; ++i ) {
#if defined( __aarch64__ )
			if ( i + 8u < end ) {
				__builtin_prefetch( &states[i + 8u], 1, 3 );
				__builtin_prefetch( &forcings[i + 8u], 0, 3 );
			}
#endif
			const ThermoEnvForcing& env = forcings[i];
			const uint32_t rawIdx = static_cast<uint32_t>( std::max( 0.f, env.convViewMatDt.z ) );
			const uint32_t matIdx = rawIdx < matCount ? rawIdx : 0u;
			outputs[i] = stepThermoPhaseElement( states[i], materials[matIdx], env, dtScale, radScale );
		}
	};

	if ( requestedThreads == 1u || n < minChunk * 2u ) {
		stepRange( 0u, n, 0u );
		return;
	}
	engine::core::allCoreTeam().parallelForRangesDynamic( n, minChunk, stepRange, requestedThreads );
}

// Zero-Allocation 18-Core CPU Batch Species-Coupled Thermomechanical Evolution
// (Sub-boiling Penman evaporation, coagulation, salt efflorescence, acid etch).
inline void stepThermoSpeciesPhaseBatchCpu(
	std::span<ThermoPhaseState> states, std::span<ThermoChemicalPhaseState> chemStates,
	std::span<const ThermoMaterialDesc> materials,
	std::span<const engine::physics::thermo::LiquidSpeciesGpu> speciesTable,
	std::span<const ThermoSpeciesEnvForcing> forcings, std::span<ThermoSpeciesCoupledOutput> outputs,
	const ThermomechanicalPhaseConfig& cfg, uint32_t requestedThreads = 0u ) {
	const size_t rawN = std::min( { states.size(), chemStates.size(), forcings.size(), outputs.size() } );
	const size_t n = ( cfg.maxElements > 0u ) ? std::min<size_t>( rawN, cfg.maxElements ) : rawN;
	if ( n == 0u || materials.empty() ) {
		return;
	}
	const uint32_t matCount = static_cast<uint32_t>( materials.size() );
	const float dtScale = cfg.globalDtScale;
	const float radScale = cfg.blackbodyRadianceScale;
	const size_t minChunk = std::max<size_t>( 16u, cfg.cpuParallelChunk );

	auto stepRange = [&]( size_t start, size_t end, uint32_t ) noexcept {
		for ( size_t i = start; i < end; ++i ) {
			const ThermoSpeciesEnvForcing& env = forcings[i];
			const uint32_t rawIdx = static_cast<uint32_t>( std::max( 0.f, env.baseEnv.convViewMatDt.z ) );
			const uint32_t matIdx = rawIdx < matCount ? rawIdx : 0u;
			const uint32_t spId = chemStates[i].speciesId;
			const engine::physics::thermo::LiquidSpeciesGpu sp =
				spId < speciesTable.size() ? speciesTable[spId]
										   : engine::physics::thermo::makeBuiltinLiquidSpecies( spId );
			outputs[i] = stepThermoSpeciesPhaseElement( states[i], chemStates[i], materials[matIdx], sp, env,
														dtScale, radScale );
		}
	};

	if ( requestedThreads == 1u || n < minChunk * 2u ) {
		stepRange( 0u, n, 0u );
		return;
	}
	engine::core::allCoreTeam().parallelForRangesDynamic( n, minChunk, stepRange, requestedThreads );
}

// ARM64 NEON vectorized fast reduction over ThermoCoupledOutput (0 heap allocations).
[[nodiscard]] inline ThermoBatchSummary
summarizeThermoOutputsNeon( std::span<const ThermoCoupledOutput> outputs, float incandescenceMinK = 750.f,
							float blackIceFricThresh = 0.12f ) noexcept {
	ThermoBatchSummary sum{};
	if ( outputs.empty() )
		return sum;

	const size_t n = outputs.size();
	double tempAccum = 0.0;
	double steamAccum = 0.0;
	double smokeAccum = 0.0;
	float maxT = kThermoTempMinK;
	uint32_t iceCnt = 0u;
	uint32_t glowCnt = 0u;

	size_t i = 0u;
#if defined( __aarch64__ )
	float32x4_t vMaxT = vdupq_n_f32( kThermoTempMinK );
	float32x4_t vSteamSum = vdupq_n_f32( 0.f );
	float32x4_t vSmokeSum = vdupq_n_f32( 0.f );
	float32x4_t vTempSum = vdupq_n_f32( 0.f );
	const float32x4_t vGlowThresh = vdupq_n_f32( incandescenceMinK );
	const float32x4_t vIceThresh = vdupq_n_f32( blackIceFricThresh );
	uint32x4_t vIceCnt = vdupq_n_u32( 0u );
	uint32x4_t vGlowCnt = vdupq_n_u32( 0u );
	const uint32x4_t vOne = vdupq_n_u32( 1u );

	for ( ; i + 4u <= n; i += 4u ) {
		const float temps[4] = { outputs[i + 0u].steamSmokeHeatTemp.w, outputs[i + 1u].steamSmokeHeatTemp.w,
								 outputs[i + 2u].steamSmokeHeatTemp.w, outputs[i + 3u].steamSmokeHeatTemp.w };
		const float steams[4] = { outputs[i + 0u].steamSmokeHeatTemp.x, outputs[i + 1u].steamSmokeHeatTemp.x,
								  outputs[i + 2u].steamSmokeHeatTemp.x, outputs[i + 3u].steamSmokeHeatTemp.x };
		const float smokes[4] = { outputs[i + 0u].steamSmokeHeatTemp.y, outputs[i + 1u].steamSmokeHeatTemp.y,
								  outputs[i + 2u].steamSmokeHeatTemp.y, outputs[i + 3u].steamSmokeHeatTemp.y };
		const float frics[4] = { outputs[i + 0u].yieldFricBritCond.y, outputs[i + 1u].yieldFricBritCond.y,
								 outputs[i + 2u].yieldFricBritCond.y, outputs[i + 3u].yieldFricBritCond.y };

		const float32x4_t vt = vld1q_f32( temps );
		const float32x4_t vs = vld1q_f32( steams );
		const float32x4_t vk = vld1q_f32( smokes );
		const float32x4_t vf = vld1q_f32( frics );

		vMaxT = vmaxq_f32( vMaxT, vt );
		vTempSum = vaddq_f32( vTempSum, vt );
		vSteamSum = vaddq_f32( vSteamSum, vs );
		vSmokeSum = vaddq_f32( vSmokeSum, vk );

		vGlowCnt = vaddq_u32( vGlowCnt, vandq_u32( vcgtq_f32( vt, vGlowThresh ), vOne ) );
		vIceCnt = vaddq_u32( vIceCnt, vandq_u32( vcleq_f32( vf, vIceThresh ), vOne ) );
	}
	maxT = vmaxvq_f32( vMaxT );
	tempAccum += static_cast<double>( vaddvq_f32( vTempSum ) );
	steamAccum += static_cast<double>( vaddvq_f32( vSteamSum ) );
	smokeAccum += static_cast<double>( vaddvq_f32( vSmokeSum ) );
	iceCnt += vaddvq_u32( vIceCnt );
	glowCnt += vaddvq_u32( vGlowCnt );
#endif

	for ( ; i < n; ++i ) {
		const float t = outputs[i].steamSmokeHeatTemp.w;
		maxT = std::max( maxT, t );
		tempAccum += static_cast<double>( t );
		steamAccum += static_cast<double>( outputs[i].steamSmokeHeatTemp.x );
		smokeAccum += static_cast<double>( outputs[i].steamSmokeHeatTemp.y );
		if ( t > incandescenceMinK )
			++glowCnt;
		if ( outputs[i].yieldFricBritCond.y <= blackIceFricThresh )
			++iceCnt;
	}

	sum.meanTemperatureK = static_cast<float>( tempAccum / static_cast<double>( n ) );
	sum.maxTemperatureK = maxT;
	sum.totalSteamFluxKgM2S = static_cast<float>( steamAccum );
	sum.totalSmokeFluxKgM2S = static_cast<float>( smokeAccum );
	sum.frozenBlackIceCount = iceCnt;
	sum.incandescentCount = glowCnt;
	return sum;
}

} // namespace engine::materials::frontier
