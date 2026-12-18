#pragma once
// Host C++20 Controller, Strict Config Schema, Canonical Archetype Builders &
// 18-Core Batch Evaluator for 3D Volumetric Interior Stratigraphy.

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Materials/Frontier/StratifiedInterior.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace engine::materials::frontier {

struct StratifiedInteriorConfig {
	float rainHalfSaturation = 0.08f;
	float wetRoughnessFloor = 0.06f;
	float wetRoughnessScale = 0.45f;
	float moistureImpedanceGain = 0.12f;
	float defaultBoundaryNoiseAmpMm = 0.35f;
	float defaultBoundaryNoiseFreqInvMm = 0.08f;
	uint32_t maxProfiles = 512u;
	uint32_t cpuParallelChunk = 256u;

	[[nodiscard]] static engine::core::ConfigResult<StratifiedInteriorConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		StratifiedInteriorConfig c{};
		c.rainHalfSaturation = r.requireFloat( "rain_half_saturation", 0.001f, 5.0f );
		c.wetRoughnessFloor = r.requireFloat( "wet_roughness_floor", 0.02f, 0.4f );
		c.wetRoughnessScale = r.requireFloat( "wet_roughness_scale", 0.1f, 1.0f );
		c.moistureImpedanceGain = r.requireFloat( "moisture_impedance_gain", 0.0f, 1.0f );
		c.defaultBoundaryNoiseAmpMm = r.requireFloat( "default_boundary_noise_amp_mm", 0.0f, 5.0f );
		c.defaultBoundaryNoiseFreqInvMm = r.requireFloat( "default_boundary_noise_freq_inv_mm", 0.001f, 2.0f );
		c.maxProfiles = r.requireUint( "max_profiles", 16u, 16384u );
		c.cpuParallelChunk = r.requireUint( "cpu_parallel_chunk", 16u, 8192u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<StratifiedInteriorConfig>( std::move( st ).error() );
		return engine::core::configOk<StratifiedInteriorConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const StratifiedInteriorConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<StratifiedInteriorConfig>( "Materials/Frontier/StratifiedInterior" );
	}
};

[[nodiscard]] inline MaterialStratum makeStratum( float maxDepthMm, SiVec3 albedoRgb, float dryRoughness,
												  float f0, float metallic01, float porosity01,
												  float wetDarken01, float sorptivityMmRootS,
												  float fractureToughnessJm2, float acousticImpedanceMRayl,
												  float transitionWidthMm ) noexcept {
	MaterialStratum s{};
	s.maxDepthMm = std::max( 0.02f, maxDepthMm );
	s.albedoRoughUnorm8 = stratified_detail::siPackU8x4( albedoRgb.x, albedoRgb.y, albedoRgb.z, dryRoughness );
	s.f0MetalPorosUnorm8 = stratified_detail::siPackU8x4(
		f0, metallic01, std::clamp( porosity01 / kMaxStratumPorosity, 0.f, 1.f ), wetDarken01 );
	s.sorptivityMmRootS = std::max( 0.f, sorptivityMmRootS );
	s.fractureToughnessJm2 = std::max( 1.f, fractureToughnessJm2 );
	s.acousticImpedanceMRayl = std::max( 0.1f, acousticImpedanceMRayl );
	s.transitionWidthMm = std::max( 0.005f, transitionWidthMm );
	return s;
}

// Archetype 0: Masonry Wall
// Chipped Limewash (0-2 mm) -> Weathered Mortar (2-12 mm) -> Porous Brick (12-80 mm) -> Dry Inner Brick Core
[[nodiscard]] inline StratifiedMaterialProfile
makeMasonryWallStratifiedProfile( float boundaryNoiseAmpMm = 0.0f,
								  float boundaryNoiseFreqInvMm = 0.08f ) noexcept {
	StratifiedMaterialProfile p{};
	p.profileId = 1u;
	p.stratumCount = 4u;
	p.boundaryNoiseAmpMm = std::max( 0.0f, boundaryNoiseAmpMm );
	p.boundaryNoiseFreqInvMm = std::max( 0.001f, boundaryNoiseFreqInvMm );
	p.strata[0] = makeStratum( 2.0f, SiVec3{ 0.78f, 0.75f, 0.69f }, 0.86f, 0.035f, 0.0f, 0.28f, 0.42f, 0.18f,
							   45.f, 4.2f, 0.35f );
	p.strata[1] = makeStratum( 12.0f, SiVec3{ 0.54f, 0.51f, 0.46f }, 0.90f, 0.038f, 0.0f, 0.24f, 0.48f, 0.26f,
							   95.f, 5.8f, 1.20f );
	p.strata[2] = makeStratum( 80.0f, SiVec3{ 0.42f, 0.17f, 0.12f }, 0.82f, 0.042f, 0.0f, 0.22f, 0.52f, 0.34f,
							   185.f, 7.6f, 4.00f );
	p.strata[3] = makeStratum( 500.0f, SiVec3{ 0.33f, 0.13f, 0.09f }, 0.78f, 0.045f, 0.0f, 0.15f, 0.45f, 0.14f,
							   240.f, 8.9f, 4.00f );
	return p;
}

[[nodiscard]] inline StratifiedMaterialProfile
makeMasonryWallStratifiedProfile( const StratifiedInteriorConfig& cfg ) noexcept {
	return makeMasonryWallStratifiedProfile( cfg.defaultBoundaryNoiseAmpMm, cfg.defaultBoundaryNoiseFreqInvMm );
}

// Archetype 1: Rusted Forged Iron / Steel
// Oxidized Rust Skin (0-0.4 mm) -> Bright Forged Steel Core (>0.4 mm)
[[nodiscard]] inline StratifiedMaterialProfile
makeRustedSteelStratifiedProfile( float boundaryNoiseAmpMm = 0.0f,
								  float boundaryNoiseFreqInvMm = 0.15f ) noexcept {
	StratifiedMaterialProfile p{};
	p.profileId = 2u;
	p.stratumCount = 2u;
	p.boundaryNoiseAmpMm = std::max( 0.0f, boundaryNoiseAmpMm );
	p.boundaryNoiseFreqInvMm = std::max( 0.001f, boundaryNoiseFreqInvMm );
	p.strata[0] = makeStratum( 0.40f, SiVec3{ 0.34f, 0.13f, 0.06f }, 0.84f, 0.055f, 0.0f, 0.18f, 0.45f, 0.12f,
							   65.f, 14.0f, 0.06f );
	p.strata[1] = makeStratum( 200.0f, SiVec3{ 0.64f, 0.66f, 0.70f }, 0.22f, 0.580f, 0.98f, 0.0f, 0.05f, 0.0f,
							   28000.f, 45.6f, 0.06f );
	return p;
}

[[nodiscard]] inline StratifiedMaterialProfile
makeRustedSteelStratifiedProfile( const StratifiedInteriorConfig& cfg ) noexcept {
	return makeRustedSteelStratifiedProfile( cfg.defaultBoundaryNoiseAmpMm, cfg.defaultBoundaryNoiseFreqInvMm );
}

// Archetype 2: Charred Structural Timber
// Charred Bark (0-8 mm) -> Wet Sapwood (8-35 mm) -> Golden Heartwood Core (>35 mm)
[[nodiscard]] inline StratifiedMaterialProfile
makeCharredTimberStratifiedProfile( float boundaryNoiseAmpMm = 0.0f,
									float boundaryNoiseFreqInvMm = 0.06f ) noexcept {
	StratifiedMaterialProfile p{};
	p.profileId = 3u;
	p.stratumCount = 3u;
	p.boundaryNoiseAmpMm = std::max( 0.0f, boundaryNoiseAmpMm );
	p.boundaryNoiseFreqInvMm = std::max( 0.001f, boundaryNoiseFreqInvMm );
	p.strata[0] = makeStratum( 8.0f, SiVec3{ 0.05f, 0.045f, 0.04f }, 0.94f, 0.025f, 0.0f, 0.48f, 0.30f, 0.28f,
							   35.f, 0.9f, 1.0f );
	p.strata[1] = makeStratum( 35.0f, SiVec3{ 0.46f, 0.33f, 0.20f }, 0.64f, 0.040f, 0.0f, 0.35f, 0.48f, 0.30f,
							   420.f, 2.4f, 2.5f );
	p.strata[2] = makeStratum( 300.0f, SiVec3{ 0.58f, 0.40f, 0.18f }, 0.52f, 0.042f, 0.0f, 0.15f, 0.38f, 0.08f,
							   780.f, 3.6f, 2.5f );
	return p;
}

[[nodiscard]] inline StratifiedMaterialProfile
makeCharredTimberStratifiedProfile( const StratifiedInteriorConfig& cfg ) noexcept {
	return makeCharredTimberStratifiedProfile( cfg.defaultBoundaryNoiseAmpMm,
											   cfg.defaultBoundaryNoiseFreqInvMm );
}

[[nodiscard]] inline StratifiedMaterialProfile
resolveStratifiedProfileNoiseDefaults( StratifiedMaterialProfile p,
									   const StratifiedInteriorConfig& cfg ) noexcept {
	if ( p.boundaryNoiseAmpMm < 0.0f ) {
		p.boundaryNoiseAmpMm = cfg.defaultBoundaryNoiseAmpMm;
	}
	if ( p.boundaryNoiseFreqInvMm <= 0.0f ) {
		p.boundaryNoiseFreqInvMm = cfg.defaultBoundaryNoiseFreqInvMm;
	}
	return p;
}

// Zero-Allocation 18-Core CPU Batch Interior Stratigraphy Evaluator.
// Returns the number of samples with an invalid/out-of-range profile index (each marked via
// makeInvalidStratifiedInteriorEval() instead of silently substituting profile 0).
inline uint32_t evaluateStratifiedBatchCpu( std::span<const StratifiedMaterialProfile> profiles,
											std::span<const StratifiedSampleInput> inputs,
											std::span<StratifiedInteriorEval> outputs,
											const StratifiedInteriorConfig& cfg,
											uint32_t requestedThreads = 0u ) {
	const size_t n = std::min( inputs.size(), outputs.size() );
	if ( n == 0u )
		return 0u;
	if ( profiles.empty() ) {
		const StratifiedInteriorEval invalidEval = makeInvalidStratifiedInteriorEval();
		for ( size_t i = 0u; i < n; ++i ) {
			outputs[i] = invalidEval;
		}
		return static_cast<uint32_t>( n );
	}
	const uint32_t maxAllowed = cfg.maxProfiles > 0u ? cfg.maxProfiles : static_cast<uint32_t>( profiles.size() );
	const uint32_t profCount = static_cast<uint32_t>( std::min<size_t>( profiles.size(), maxAllowed ) );
	const size_t minChunk = std::max<size_t>( 16u, cfg.cpuParallelChunk );
	std::atomic<uint32_t> invalidCount{ 0u };

	auto evalRange = [&]( size_t start, size_t end, uint32_t ) noexcept {
		uint32_t localInvalid = 0u;
		for ( size_t i = start; i < end; ++i ) {
			const StratifiedSampleInput& in = inputs[i];
			uint32_t profIdx = 0u;
			if ( !resolveStratifiedProfileIndex( in.exposureRainProf.z, profCount, profIdx ) ) {
				outputs[i] = makeInvalidStratifiedInteriorEval();
				++localInvalid;
				continue;
			}
			const SiVec3 pos{ in.posAndDepthMm.x, in.posAndDepthMm.y, in.posAndDepthMm.z };
			const float totalDepth =
				std::max( 0.f, in.posAndDepthMm.w ) + std::max( 0.f, in.exposureRainProf.w );
			const StratifiedMaterialProfile prof =
				resolveStratifiedProfileNoiseDefaults( profiles[profIdx], cfg );
			outputs[i] = evaluateStratifiedInterior( prof, pos, totalDepth, in.exposureRainProf.x,
													 in.exposureRainProf.y, cfg.rainHalfSaturation,
													 cfg.wetRoughnessFloor, cfg.wetRoughnessScale,
													 cfg.moistureImpedanceGain );
		}
		if ( localInvalid > 0u ) {
			invalidCount.fetch_add( localInvalid, std::memory_order_relaxed );
		}
	};

	if ( requestedThreads == 1u || n < minChunk * 2u ) {
		evalRange( 0u, n, 0u );
		return invalidCount.load( std::memory_order_relaxed );
	}
	engine::core::allCoreTeam().parallelForRangesDynamic( n, minChunk, evalRange, requestedThreads );
	return invalidCount.load( std::memory_order_relaxed );
}

// Zero-Allocation 18-Core CPU Batch Multi-Species Seepage, Drying, Efflorescence & Decay Evaluator.
inline uint32_t evaluateStratifiedSeepageDecayBatchCpu(
	std::span<const StratifiedMaterialProfile> profiles,
	std::span<const engine::physics::thermo::LiquidSpeciesGpu> speciesTable,
	std::span<const StratifiedSeepageDecayQuery> queries,
	std::span<const engine::physics::deformation::multiscale::DecayDeformationEval> decayEvals,
	std::span<StratifiedSeepageDecayEval> outputs, const StratifiedInteriorConfig& cfg,
	uint32_t requestedThreads = 0u ) {
	const size_t n = std::min( queries.size(), outputs.size() );
	if ( n == 0u ) {
		return 0u;
	}
	if ( profiles.empty() ) {
		const StratifiedSeepageDecayEval invalidEval = makeInvalidStratifiedSeepageDecayEval();
		for ( size_t i = 0u; i < n; ++i ) {
			outputs[i] = invalidEval;
		}
		return static_cast<uint32_t>( n );
	}
	const uint32_t maxAllowed = cfg.maxProfiles > 0u ? cfg.maxProfiles : static_cast<uint32_t>( profiles.size() );
	const uint32_t profCount = static_cast<uint32_t>( std::min<size_t>( profiles.size(), maxAllowed ) );
	const bool applyDecay = decayEvals.size() >= n;
	const size_t minChunk = std::max<size_t>( 16u, cfg.cpuParallelChunk );
	std::atomic<uint32_t> invalidCount{ 0u };

	auto evalRange = [&]( size_t start, size_t end, uint32_t ) noexcept {
		uint32_t localInvalid = 0u;
		const engine::physics::deformation::multiscale::DecayDeformationEval noDecay{};
		for ( size_t i = start; i < end; ++i ) {
			const StratifiedSeepageDecayQuery& q = queries[i];
			if ( q.profileIndex >= profCount ) {
				outputs[i] = makeInvalidStratifiedSeepageDecayEval();
				++localInvalid;
				continue;
			}
			const engine::physics::thermo::LiquidSpeciesGpu sp =
				q.speciesId < speciesTable.size()
					? speciesTable[q.speciesId]
					: engine::physics::thermo::makeBuiltinLiquidSpecies( q.speciesId );
			const StratifiedMaterialProfile prof =
				resolveStratifiedProfileNoiseDefaults( profiles[q.profileIndex], cfg );
			outputs[i] = evaluateStratifiedSeepageWithDecay( prof, sp, q,
															 applyDecay ? decayEvals[i] : noDecay, applyDecay,
															 cfg.rainHalfSaturation, cfg.wetRoughnessFloor,
															 cfg.wetRoughnessScale, cfg.moistureImpedanceGain );
		}
		if ( localInvalid > 0u ) {
			invalidCount.fetch_add( localInvalid, std::memory_order_relaxed );
		}
	};

	if ( requestedThreads == 1u || n < minChunk * 2u ) {
		evalRange( 0u, n, 0u );
		return invalidCount.load( std::memory_order_relaxed );
	}
	engine::core::allCoreTeam().parallelForRangesDynamic( n, minChunk, evalRange, requestedThreads );
	return invalidCount.load( std::memory_order_relaxed );
}

} // namespace engine::materials::frontier
