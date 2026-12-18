#pragma once
#ifndef ORRA_ENGINE_MATERIALS_WEATHERING_FIELD_H_INCLUDED
#define ORRA_ENGINE_MATERIALS_WEATHERING_FIELD_H_INCLUDED

// ============================================================================
// OrraMetal Default Generic Location-, Exposure- & Time-Aware Weathering Engine
//
// 100% engine-generic spatial weathering ABI shared between C++20 & Metal GPU:
//  - Zero game-specific road, street, ward, or location symbols!
//  - Compact 64-byte `LocationContext` (`sizeof == 64`):
//      worldPosM, surfaceNormal, skyAccessibility01, sunExposure01,
//      ambientOcclusion01, drainageFlow01, trafficWear01, thermalHistoryK,
//      impactScratch01, biomeTag, elapsedExposureHours, basePresetId
//  - Evolves all 5 physical strata of `SubstrateStack` continuously:
//      1. Rain-runoff streaks & Washburn capillary porous darkening
//      2. Shaded damp moss & lichen growth
//      3. UV sun-bleaching & pigment chalking
//      4. Wet-metal oxidation / rust / verdigris (salinity & moisture coupled)
//      5. Foot-traffic / mechanical wear polish & deposit scrubbing
//      6. Thermal char & soot gradients from fire / heat exposure
//      7. Impact scratches carving cleanly through patina/paint to bare base
//  - Identical deterministic math on 18-core ARM64 CPU & 40-core Metal GPU!
// ============================================================================

#ifndef ORRA_ENGINE_MATERIALS_SUBSTRATE_MATERIAL_H_INCLUDED
#include "SubstrateMaterial.h"
#endif

#ifdef __METAL_VERSION__
#define ORRA_WTH_THREAD thread
#else
#define ORRA_WTH_THREAD
#endif

namespace engine {
namespace materials {

enum BiomeTag : uint32_t {
	kBiomeTemperate = 0u,
	kBiomeMaritime = 1u,
	kBiomeAlpine = 2u,
	kBiomeArid = 3u,
	kBiomeIndustrial = 4u,
	kBiomeSubterranean = 5u,
	kBiomeTropical = 6u,
	kBiomeBoreal = 7u,
};

// ---------------------------------------------------------------------------
// 100% Engine-Generic Spatial & Historical Location Context (64 bytes exact)
// ---------------------------------------------------------------------------
struct LocationContext {
	SubVec3 worldPosM;			// world position in metres (12 B)
	float elapsedExposureHours; // total environmental exposure duration in hours (4 B)
	SubVec3 surfaceNormal;		// unit surface normal, Z-up (12 B)
	float skyAccessibility01;	// 0 = sheltered under roof/overhang, 1 = open sky (4 B)
	float sunExposure01;		// 0 = deep shade, 1 = direct solar exposure (4 B)
	float ambientOcclusion01;	// 0 = deep crevice/cavity, 1 = fully open convex (4 B)
	float drainageFlow01;		// 0 = dry ridge, 1 = concentrated runoff channel (4 B)
	float trafficWear01;		// 0 = untouched, 1 = heavily trafficked tread/handle (4 B)
	float thermalHistoryK;		// peak/recent thermal exposure in Kelvin (4 B)
	float impactScratch01;		// 0 = intact surface coat, 1 = deep mechanical scratch (4 B)
	uint32_t biomeTag;			// BiomeTag enum (4 B)
	uint32_t basePresetId;		// SubstratePresetId (0..15) (4 B)
};
static_assert( sizeof( LocationContext ) == 64, "LocationContext ABI must be strictly 64 bytes" );

// Global weather & config-driven rate parameters (96 bytes exact)
struct WeatheringEnvironment {
	float rainIntensityMmHr;
	float ambientTempK;
	float relativeHumidity01;
	float salinityGkg;
	float snowfallRateMmHr;
	float windSpeedMps;
	float stormDurationSec;
	float runoffFilmGainMm;
	float runoffStreakContrast;
	float mossGrowthTauHours;
	float mossMaxThicknessMm;
	float mossSunInhibition;
	float uvBleachTauHours;
	float uvMaxBleach01;
	float oxidationTauHours;
	float oxidationMaxThicknessUm;
	float maritimeSalinityBoost;
	float wearPolishRoughnessReduction;
	float wearDepositScrubStrength;
	float charOnsetTempK;
	float charFullTempK;
	float sootMaxThicknessMm;
	float scratchPatinaCarveGain;
	float reserved;
};
static_assert( sizeof( WeatheringEnvironment ) == 96, "WeatheringEnvironment ABI must be 96 bytes" );

inline WeatheringEnvironment defaultWeatheringEnvironment() {
	WeatheringEnvironment e{};
	e.rainIntensityMmHr = 4.5f;
	e.ambientTempK = 286.15f;
	e.relativeHumidity01 = 0.72f;
	e.salinityGkg = 0.5f;
	e.snowfallRateMmHr = 0.0f;
	e.windSpeedMps = 4.0f;
	e.stormDurationSec = 1800.0f;
	e.runoffFilmGainMm = 0.85f;
	e.runoffStreakContrast = 0.35f;
	e.mossGrowthTauHours = 180.0f;
	e.mossMaxThicknessMm = 6.5f;
	e.mossSunInhibition = 0.88f;
	e.uvBleachTauHours = 1200.0f;
	e.uvMaxBleach01 = 0.65f;
	e.oxidationTauHours = 240.0f;
	e.oxidationMaxThicknessUm = 140.0f;
	e.maritimeSalinityBoost = 2.4f;
	e.wearPolishRoughnessReduction = 0.45f;
	e.wearDepositScrubStrength = 0.92f;
	e.charOnsetTempK = 510.0f;
	e.charFullTempK = 760.0f;
	e.sootMaxThicknessMm = 3.0f;
	e.scratchPatinaCarveGain = 1.0f;
	e.reserved = 0.0f;
	return e;
}

// GPU kernel uniform payload (192 bytes exact)
struct WeatheringBatchUniforms {
	uint32_t count;
	uint32_t useInputStacks; // 0 = synthesize from ctx.basePresetId, 1 = evolve inStacks[gid]
	uint32_t writeEvolvedStacks;
	uint32_t reserved;
	WeatheringEnvironment env;
	SubstratePhysicsParams phys;
};
static_assert( sizeof( WeatheringBatchUniforms ) == 192, "WeatheringBatchUniforms ABI must be 192 bytes" );

namespace weather_detail {

// Smooth deterministic spatial field for rain-runoff streaks & organic patchiness (CPU == Metal).
inline float trigHashField( float x, float y, float z ) {
	using namespace sub_detail;
	const float a = sSin( x * 1.73f + y * 2.41f + z * 0.67f );
	const float b = sCos( x * 3.17f - y * 1.93f + z * 1.13f );
	const float c = sSin( ( x - y ) * 5.23f + z * 0.41f );
	return sSaturate( 0.5f + 0.24f * a + 0.16f * b + 0.10f * c );
}

inline float runoffStreakField( SubVec3 posM, SubVec3 normal ) {
	using namespace sub_detail;
	const float verticality = 1.0f - sSaturate( sAbs( normal.z ) );
	// Stretch noise vertically along Z on walls/vertical faces to form authentic runoff streaks
	const float zScale = sMix( 1.0f, 0.18f, verticality );
	const float xyScale = sMix( 0.65f, 2.20f, verticality );
	return trigHashField( posM.x * xyScale, posM.y * xyScale, posM.z * zScale );
}

inline float biomeMoistureMultiplier( uint32_t biomeTag ) {
	if ( biomeTag == kBiomeTropical ) {
		return 1.35f;
	}
	if ( biomeTag == kBiomeMaritime ) {
		return 1.25f;
	}
	if ( biomeTag == kBiomeArid ) {
		return 0.12f;
	}
	if ( biomeTag == kBiomeAlpine ) {
		return 0.65f;
	}
	if ( biomeTag == kBiomeSubterranean ) {
		return 1.10f;
	}
	if ( biomeTag == kBiomeBoreal ) {
		return 0.90f;
	}
	return 1.0f;
}

inline float biomeUvMultiplier( uint32_t biomeTag ) {
	if ( biomeTag == kBiomeArid ) {
		return 1.50f;
	}
	if ( biomeTag == kBiomeAlpine ) {
		return 1.35f;
	}
	if ( biomeTag == kBiomeTropical ) {
		return 1.25f;
	}
	if ( biomeTag == kBiomeSubterranean ) {
		return 0.02f;
	}
	if ( biomeTag == kBiomeBoreal ) {
		return 0.70f;
	}
	return 1.0f;
}

inline float biomeSalinity( uint32_t biomeTag, float baseSalinityGkg ) {
	if ( biomeTag == kBiomeMaritime ) {
		return sub_detail::sMax( baseSalinityGkg, 18.0f );
	}
	if ( biomeTag == kBiomeIndustrial ) {
		return sub_detail::sMax( baseSalinityGkg, 4.5f );
	}
	return baseSalinityGkg;
}

} // namespace weather_detail

// ---------------------------------------------------------------------------
// Unified Continuous Weathering Evolution Function (Identical CPU <-> Metal!)
// Evolves all 5 physical strata of `SubstrateStack` from `LocationContext` + `WeatheringEnvironment`.
// ---------------------------------------------------------------------------
inline SubstrateStack evolveWeatheringStack( ORRA_WTH_THREAD const LocationContext& ctx,
											 ORRA_WTH_THREAD const SubstrateStack& inputStack,
											 ORRA_WTH_THREAD const WeatheringEnvironment& env ) {
	using namespace sub_detail;
	using namespace weather_detail;

	SubstrateStack st = inputStack;
	const uint32_t pid = st.base.presetId < kSubstratePresetCount ? st.base.presetId : kSubstrateGranite;
	const BaseSubstrateDesc baseDesc = kSubstratePresets[pid];

	const float hours = sMax( ctx.elapsedExposureHours, 0.0f );
	const float sky = sSaturate( ctx.skyAccessibility01 );
	const float sun = sSaturate( ctx.sunExposure01 );
	const float ao = sSaturate( ctx.ambientOcclusion01 );
	const float crevice01 = 1.0f - ao;
	const float drainage = sSaturate( ctx.drainageFlow01 );
	const float traffic = sSaturate( ctx.trafficWear01 );
	const float scratch = sSaturate( ctx.impactScratch01 * env.scratchPatinaCarveGain );
	const float upness = sSaturate( ctx.surfaceNormal.z );
	const float streak = runoffStreakField( ctx.worldPosM, ctx.surfaceNormal );
	const float patchNoise =
		trigHashField( ctx.worldPosM.x * 0.45f, ctx.worldPosM.y * 0.45f, ctx.worldPosM.z * 0.45f );

	const float biomeMoist = biomeMoistureMultiplier( ctx.biomeTag );
	const float biomeUv = biomeUvMultiplier( ctx.biomeTag );
	const float effSalinity = biomeSalinity( ctx.biomeTag, env.salinityGkg );

	// 1. Thermal Char & Soot Gradients (fire / explosion thermal history)
	const float charStart = sMin( env.charOnsetTempK, baseDesc.flammabilityCharTempK );
	const float charEnd = sMax( charStart + 60.0f, env.charFullTempK );
	const float rawChar = sSmoothstep( charStart, charEnd, ctx.thermalHistoryK );
	// Organic/textile substrates char deeply; stone/metal accumulate soot gradients
	const float organicGain =
		( baseDesc.category == kSubCategoryOrganic || baseDesc.category == kSubCategoryTextile ) ? 1.0f : 0.55f;
	const float char01 = sSaturate( rawChar * organicGain );
	st.frost.thermalChar01 = sMax( st.frost.thermalChar01, char01 );
	const float heatDryOut = sSmoothstep( 345.0f, 430.0f, ctx.thermalHistoryK );

	// 2. Foot-Traffic / Mechanical Wear Polish & Impact Scratches
	st.base.wear01 =
		sSaturate( sMax( st.base.wear01, traffic * ( env.wearPolishRoughnessReduction / 0.45f ) ) );
	st.base.scratch01 = sSaturate( sMax( st.base.scratch01, scratch ) );

	// 3. UV Sun-Bleaching (high sunExposure * sky * elapsedExposureHours)
	const float uvTime = 1.0f - sExp( -hours / sMax( env.uvBleachTauHours, 1.0f ) );
	const float uvBleach =
		sClamp( sun * ( 0.30f + 0.70f * sky ) * biomeUv * uvTime * env.uvMaxBleach01 * ( 1.0f - 0.5f * char01 ),
				0.0f, env.uvMaxBleach01 );
	st.base.uvBleach01 = sMax( st.base.uvBleach01, uvBleach );

	// 4. Rain-Runoff Streaks, Penman Convective Wind Drying & Local Moisture Flux -> LiquidFilmSlab
	// Penman convective mass transfer scales evaporative drying by (1 + kWindEvap * windSpeedMps * exposure * deficit).
	// Exact 1.0 no-op when windSpeedMps == 0 so zero-wind baselines stay unchanged.
	const float kWindEvap = 0.08f;
	const float windExposure = 0.25f + 0.75f * ao;
	const float vaporDeficit = 1.0f - sSaturate( env.relativeHumidity01 );
	const float windEvapFactor =
		1.0f + kWindEvap * sMax( env.windSpeedMps, 0.0f ) * windExposure * ( 0.35f + 0.65f * vaporDeficit );
	const float windRetentionScale = 1.0f / windEvapFactor;

	const float rainNorm = sSaturate( env.rainIntensityMmHr / 8.0f ) * sMin( 1.0f, biomeMoist );
	const float directRain = rainNorm * sky * ( 0.35f + 0.65f * upness );
	const float streakGain = 1.0f + env.runoffStreakContrast * ( streak - 0.5f ) * 2.0f;
	const float runoffFlux =
		drainage * streakGain * ( 0.30f + 0.70f * rainNorm + 0.25f * env.relativeHumidity01 );
	const float dampRetention = env.relativeHumidity01 * biomeMoist * ( 0.25f + 0.75f * crevice01 ) *
								( 1.0f - 0.55f * sun ) * windRetentionScale;
	const float localMoisture01 =
		sSaturate( sMax( ( directRain + runoffFlux ) * windRetentionScale, dampRetention * 0.65f ) ) *
		( 1.0f - heatDryOut );

	// Populate LiquidFilmSlab when not already carrying an authored OilSlick
	if ( st.liquid.kind != kLiquidOilSlick ) {
		const float runoffFilmMm = ( directRain * 0.55f + runoffFlux * 0.85f ) * env.runoffFilmGainMm *
								   ( 1.0f - heatDryOut ) * windRetentionScale;
		if ( runoffFilmMm > 0.005f ) {
			st.liquid.kind = ( effSalinity > 4.0f ) ? kLiquidBrine : kLiquidRainwater;
			st.liquid.thicknessMm = sMax( st.liquid.thicknessMm * windRetentionScale, runoffFilmMm );
			st.liquid.coverage01 = sMax( st.liquid.coverage01 * windRetentionScale,
										 sSaturate( 1.0f - sExp( -runoffFilmMm / 0.14f ) ) );
			st.liquid.ior = 1.333f;
			st.liquid.contactSeconds =
				sMax( st.liquid.contactSeconds, env.stormDurationSec * sSaturate( directRain + runoffFlux ) );
		} else if ( heatDryOut > 0.5f || windEvapFactor > 1.0001f ) {
			const float dryKeep = ( 1.0f - heatDryOut ) * windRetentionScale;
			st.liquid.coverage01 *= dryKeep;
			st.liquid.thicknessMm *= dryKeep;
		}
		// Fresh mechanical gouges disrupt continuous liquid film along the scored groove
		if ( scratch > 0.5f && env.rainIntensityMmHr < 0.05f ) {
			st.liquid.coverage01 *= ( 1.0f - scratch );
			st.liquid.thicknessMm *= ( 1.0f - scratch );
		}
	}

	// 5. Wet-Metal Oxidation & Rust / Verdigris (ferrous/reactive substrates * moisture * salinity * time)
	if ( baseDesc.reactivityOxidation > 0.01f && hours > 0.0f && st.oxide.kind != kOxidePaintCoat ) {
		const float oxTime = 1.0f - sExp( -hours / sMax( env.oxidationTauHours, 1.0f ) );
		const float salFactor = 1.0f + ( env.maritimeSalinityBoost - 1.0f ) * sSaturate( effSalinity / 18.0f );
		// Sheltered dry metal stays clean; exposed/wet/drainage/crevice metal oxidizes strongly!
		const float oxDrive =
			sSaturate( ( 0.05f * env.relativeHumidity01 + 0.95f * localMoisture01 + 0.35f * sky * rainNorm ) *
					   salFactor * baseDesc.reactivityOxidation * oxTime * ( 0.80f + 0.35f * crevice01 ) );
		const float oxCov = sSaturate( oxDrive * ( 0.78f + 0.32f * patchNoise ) * ( 1.0f - 0.35f * traffic ) );
		const float oxUm = oxDrive * env.oxidationMaxThicknessUm;
		if ( oxCov > 0.01f && oxUm > 0.25f ) {
			st.oxide.kind = kOxideRust;
			st.oxide.coverage01 = sMax( st.oxide.coverage01, oxCov );
			st.oxide.thicknessUm = sMax( st.oxide.thicknessUm, oxUm );
			st.oxide.roughness = 0.85f;
			st.oxide.f0 = 0.045f;
			st.oxide.albedo[0] = 0.27f;
			st.oxide.albedo[1] = 0.095f;
			st.oxide.albedo[2] = 0.038f;
		}
	}

	// 6. Deposit Competition: Thermal Soot > Snowfall > Shaded Damp Moss & Lichen
	const float scrubKeep = sSaturate( 1.0f - traffic * env.wearDepositScrubStrength );
	const float sootThickMm = rawChar * env.sootMaxThicknessMm * ( 0.70f + 0.30f * patchNoise );

	// Shaded damp moss & lichen growth (high moisture + low sunExposure + upward/crevice + time)
	const float mossTime = 1.0f - sExp( -hours / sMax( env.mossGrowthTauHours, 1.0f ) );
	const float shadeFactor = sSaturate( 1.0f - sun * env.mossSunInhibition );
	const float geomNiche = sSaturate( 0.55f * upness + 0.65f * crevice01 );
	const float tempSuit = sSmoothstep( 272.0f, 279.0f, env.ambientTempK ) * ( 1.0f - heatDryOut );
	const float mossDrive =
		sSaturate( shadeFactor * geomNiche * sSaturate( localMoisture01 + 0.45f * dampRetention ) * biomeMoist *
				   mossTime * tempSuit * scrubKeep );
	const float mossCov = sSaturate( mossDrive * ( 0.75f + 0.35f * patchNoise ) );
	const float mossThickMm = mossCov * env.mossMaxThicknessMm;

	// Snowfall accumulation on upward sky-accessible surfaces below freezing
	const float snowCold = sSmoothstep( 275.5f, 272.5f, env.ambientTempK ) * ( 1.0f - heatDryOut );
	const float snowThickMm = sMax( 0.0f, env.snowfallRateMmHr * ( env.stormDurationSec / 3600.0f ) * sky *
											  upness * snowCold * scrubKeep );

	if ( sootThickMm > 0.08f && sootThickMm >= snowThickMm ) {
		st.deposit.kind = kDepositSootChar;
		st.deposit.coverage01 = sMax( st.deposit.coverage01, sSaturate( rawChar * 1.15f ) );
		st.deposit.thicknessMm = sMax( st.deposit.thicknessMm, sootThickMm );
		st.deposit.moisture01 = 0.0f;
	} else if ( snowThickMm > 0.25f ) {
		st.deposit.kind = kDepositSnow;
		st.deposit.coverage01 = sSaturate( 1.0f - sExp( -snowThickMm / 2.5f ) );
		st.deposit.thicknessMm = snowThickMm;
		st.deposit.moisture01 = sSmoothstep( 271.0f, 274.0f, env.ambientTempK ) * 0.4f;
	} else if ( mossCov > 0.04f && mossThickMm > 0.15f && st.deposit.kind != kDepositMud ) {
		st.deposit.kind = kDepositMossLichen;
		st.deposit.coverage01 = sMax( st.deposit.coverage01, mossCov );
		st.deposit.thicknessMm = sMax( st.deposit.thicknessMm, mossThickMm );
		st.deposit.moisture01 = sSaturate( localMoisture01 + 0.35f * dampRetention );
	} else if ( st.deposit.kind != kDepositNone ) {
		// Traffic scrubs pre-existing loose deposits too
		st.deposit.coverage01 *= scrubKeep;
		st.deposit.thicknessMm *= scrubKeep;
	}

	// 7. Surface Temperature & Frost Crust Coupling
	st.frost.surfaceTempK = sMax( env.ambientTempK, ctx.thermalHistoryK > env.ambientTempK ? ctx.thermalHistoryK
																						   : env.ambientTempK );
	st.frost.salinityGkg = sMax( st.frost.salinityGkg, effSalinity );
	if ( env.ambientTempK < 273.15f && heatDryOut < 0.05f ) {
		const float rimeCold = sSmoothstep( 273.5f, 267.0f, env.ambientTempK );
		const float rimeAuto =
			sSaturate( rimeCold * env.relativeHumidity01 * ( 0.4f + 0.6f * sky ) * scrubKeep );
		st.frost.rimeCover01 = sMax( st.frost.rimeCover01, rimeAuto );
	}

	return st;
}

inline GpuMaterialRecord evaluateWeatheringToGpuRecord( ORRA_WTH_THREAD const LocationContext& ctx,
														ORRA_WTH_THREAD const SubstrateStack& inputStack,
														ORRA_WTH_THREAD const WeatheringEnvironment& env,
														ORRA_WTH_THREAD const SubstratePhysicsParams& phys ) {
	const SubstrateStack evolved = evolveWeatheringStack( ctx, inputStack, env );
	return evaluateSubstrateToGpuRecord( evolved, phys );
}

// ---------------------------------------------------------------------------
// Live SurfaceLiquidOpticalState + DecayDeformationEval Weathering Bridge ABI
// ---------------------------------------------------------------------------
struct WeatheringLiveLiquidDecayInput {
	SurfaceLiquidOpticalState liquidState;									  // 64 B
	engine::physics::deformation::multiscale::DecayDeformationEval decayEval; // 96 B
};
static_assert( sizeof( WeatheringLiveLiquidDecayInput ) == 160,
			   "WeatheringLiveLiquidDecayInput ABI must be strictly 160 bytes" );

struct WeatheringResolvedMaterialPair {
	GpuMaterialRecord material;		  // 64 B (base ABI untouched)
	GpuLiquidStainRecord liquidStain; // 64 B (opt-in companion sideband)
};
static_assert( sizeof( WeatheringResolvedMaterialPair ) == 128,
			   "WeatheringResolvedMaterialPair ABI must be strictly 128 bytes" );

struct WeatheringLiquidDecayUniforms {
	WeatheringBatchUniforms base; // 192 B
	uint32_t enableLiveLiquid;
	uint32_t enableLiveDecay;
	float maxOilTranslucency;
	float reserved;
};
static_assert( sizeof( WeatheringLiquidDecayUniforms ) == 208,
			   "WeatheringLiquidDecayUniforms ABI must be strictly 208 bytes" );

// Evolves continuous weathering + live SurfaceLiquidOpticalState + live DecayDeformationEval
// into paired 64 B GpuMaterialRecord + opt-in 64 B GpuLiquidStainRecord (CPU == Metal GPU).
inline WeatheringResolvedMaterialPair evolveWeatheringWithLiquidAndDecay(
	ORRA_WTH_THREAD const LocationContext& ctx, ORRA_WTH_THREAD const SubstrateStack& inputStack,
	ORRA_WTH_THREAD const WeatheringEnvironment& env, ORRA_WTH_THREAD const SubstratePhysicsParams& phys,
	ORRA_WTH_THREAD const WeatheringLiveLiquidDecayInput& liveIn, bool enableLiveLiquid, bool enableLiveDecay,
	float maxOilTranslucency, ORRA_WTH_THREAD SubstrateStack& outEvolvedStack ) {
	using namespace sub_detail;
	using namespace engine::physics::thermo;
	using namespace engine::physics::deformation::multiscale;

	SubstrateStack st = evolveWeatheringStack( ctx, inputStack, env );

	const SurfaceLiquidOpticalState liq = liveIn.liquidState;
	const bool liveLiquidPresent =
		enableLiveLiquid &&
		( liq.filmThicknessMm > 1e-4f || liq.thinFilmNm > 1.0f || liq.poreSaturation01 > 1e-4f ||
		  liq.stainConcentration01 > 1e-4f || liq.liquidCoverage01 > 1e-4f );
	const LiquidSpeciesGpu sp = liveLiquidPresent ? makeBuiltinLiquidSpecies( liq.primarySpeciesId )
												  : makeBuiltinLiquidSpecies( kLiquidSpeciesFreshWater );

	if ( liveLiquidPresent ) {
		if ( ( sp.flags & kLiquidFlagHydrophobicOil ) != 0u || liq.thinFilmNm > 1.0f ) {
			st.liquid.kind = kLiquidOilSlick;
			const float filmNm = liq.thinFilmNm > 1.0f ? liq.thinFilmNm : sp.thinFilmMaxNm;
			st.liquid.thinFilmNm = sMax( st.liquid.thinFilmNm, filmNm );
		} else if ( ( sp.flags & kLiquidFlagEfflorescent ) != 0u ) {
			st.liquid.kind = kLiquidBrine;
			st.frost.salinityGkg = sMax( st.frost.salinityGkg, sp.efflorescenceSoluteFrac * 1000.0f );
		} else if ( st.liquid.kind != kLiquidOilSlick ) {
			st.liquid.kind = kLiquidRainwater;
		}
		st.liquid.thicknessMm = sMax( st.liquid.thicknessMm, liq.filmThicknessMm );
		st.liquid.coverage01 = sMax( st.liquid.coverage01, liq.liquidCoverage01 );
		st.liquid.ior = sp.ior589;
		st.liquid.contactSeconds = sMax( st.liquid.contactSeconds, liq.ageSec );
	}

	outEvolvedStack = st;
	EvaluatedSubstrate evalSub = evaluateSubstrateStack( st, phys );

	const DecayDeformationEval decayEv = liveIn.decayEval;
	const float decayAoSafe = ( decayEv.aoGlintDominantPacked != 0u ) ? decayEvalCavityAo( decayEv ) : 1.0f;
	const float decayFricSafe = ( decayEv.frictionMultiplier > 1e-3f ) ? decayEv.frictionMultiplier : 1.0f;
	const bool liveDecayPresent =
		enableLiveDecay &&
		( sAbs( decayEv.displacementMm ) > 1e-4f || decayEv.albedoBlend01 > 1e-4f ||
		  sAbs( decayEv.roughnessDelta ) > 1e-4f || sAbs( decayEv.metallicDelta ) > 1e-4f ||
		  decayAoSafe < 0.995f || decayEvalPerforationCutout( decayEv ) > 1e-4f || decayEv.thinFilmNm > 1.0f ||
		  decayEv.emissiveR > 1e-4f || decayEv.emissiveG > 1e-4f || decayEv.emissiveB > 1e-4f ||
		  decayEv.structuralKtMultiplier > 1.001f || sAbs( decayFricSafe - 1.0f ) > 1e-3f );

	if ( liveDecayPresent ) {
		evalSub.dynamicFriction = sClamp( evalSub.dynamicFriction * decayFricSafe, 0.02f, 2.0f );
		evalSub.fractureToughnessJm2 =
			sClamp( evalSub.fractureToughnessJm2 / sSqrt( sMax( 1.0f, decayEv.structuralKtMultiplier ) ), 0.1f,
					100000.0f );
		if ( decayEv.microBrdfPacked != 0u ) {
			evalSub.porosity = sClamp( evalSub.porosity + decayEvalPorosityDelta( decayEv ), 0.0f, 0.95f );
			evalSub.sheenWeight = sSaturate( sMax( evalSub.sheenWeight, decayEvalSheenWeight( decayEv ) ) );
			evalSub.anisotropy =
				sClamp( evalSub.anisotropy + decayEvalAnisotropyDelta( decayEv ), -0.95f, 0.95f );
		}
		if ( decayEv.liquidExudateRate > 1e-4f ) {
			evalSub.wetness01 = sSaturate( evalSub.wetness01 + 0.25f * sSaturate( decayEv.liquidExudateRate ) );
		}
	}

	WeatheringResolvedMaterialPair pair{};
	pair.material = packGpuMaterialRecord( evalSub );
	pair.liquidStain = composeLiquidStainRecord( evalSub, liq, sp, decayEv, liveLiquidPresent, liveDecayPresent,
												 maxOilTranslucency );
	return pair;
}

} // namespace materials
} // namespace engine

#undef ORRA_WTH_THREAD

#endif // ORRA_ENGINE_MATERIALS_WEATHERING_FIELD_H_INCLUDED
