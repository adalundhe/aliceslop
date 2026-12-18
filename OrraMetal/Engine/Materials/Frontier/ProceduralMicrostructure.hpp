#pragma once
// Host C++20 Controller, Strict Config Schema, Presets & 18-Core Batch Evaluator
// for Multi-Scale Analytic Procedural Microstructure.

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Materials/Frontier/ProceduralMicrostructure.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace engine::materials::frontier {

struct ProceduralMicrostructureConfig {
	float closeFootprintMm = 0.30f;
	float farFootprintMm = 20.0f;
	float globalLodScale = 1.0f;
	float glintGainScale = 1.0f;
	float slopeVarianceCap = 0.42f;
	uint32_t maxDescriptors = 1024u;
	uint32_t cpuParallelChunk = 256u;

	[[nodiscard]] static engine::core::ConfigResult<ProceduralMicrostructureConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ProceduralMicrostructureConfig c{};
		c.closeFootprintMm = r.requireFloat( "close_footprint_mm", 0.02f, 5.0f );
		c.farFootprintMm = r.requireFloat( "far_footprint_mm", 2.0f, 250.0f );
		c.globalLodScale = r.requireFloat( "global_lod_scale", 0.1f, 8.0f );
		c.glintGainScale = r.requireFloat( "glint_gain_scale", 0.0f, 4.0f );
		c.slopeVarianceCap = r.requireFloat( "slope_variance_cap", 0.05f, 1.0f );
		c.maxDescriptors = r.requireUint( "max_descriptors", 16u, 65536u );
		c.cpuParallelChunk = r.requireUint( "cpu_parallel_chunk", 16u, 8192u );
		if ( r.ok() && c.farFootprintMm <= c.closeFootprintMm * 4.f ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "far_footprint_mm",
					"far_footprint_mm must be > 4x close_footprint_mm" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ProceduralMicrostructureConfig>( std::move( st ).error() );
		return engine::core::configOk<ProceduralMicrostructureConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ProceduralMicrostructureConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ProceduralMicrostructureConfig>(
			"Materials/Frontier/ProceduralMicrostructure" );
	}
};

// ============================================================================
// Physical Microstructure Descriptor Builders (32 B each)
// ============================================================================
[[nodiscard]] inline MicrostructureDesc
makeMicrostructureDesc( MicrostructureKind kind, uint32_t subPattern, uint32_t seed24, float primaryPitchMm,
						float secondaryPitchMm, float reliefDepthMm, float orientationRad,
						float twistOrAspect01, float contrast01, float featureDensity01, float baseRoughness01,
						FmVec3 secondaryTintRgb, float sheenOrGlint01, float closeFootprintMm = 0.30f,
						float farFootprintMm = 20.0f ) noexcept {
	MicrostructureDesc d{};
	d.kindAndFlags = packMicrostructureFlags( kind, subPattern, seed24 );
	d.primaryPitchMm = std::max( 0.015f, primaryPitchMm );
	d.secondaryPitchMm = std::max( 0.015f, secondaryPitchMm );
	d.reliefDepthMm = std::max( 0.f, reliefDepthMm );
	d.orientationRad = orientationRad;
	d.packedOptical0 = detail::fmPackU8x4( twistOrAspect01, contrast01, featureDensity01, baseRoughness01 );
	d.packedOptical1 =
		detail::fmPackU8x4( secondaryTintRgb.x, secondaryTintRgb.y, secondaryTintRgb.z, sheenOrGlint01 );
	d.packedLodBounds = detail::fmPackLodBounds( closeFootprintMm, farFootprintMm );
	return d;
}

[[nodiscard]] inline MicrostructureDesc
makeSilkBrocadeMicrostructure( const ProceduralMicrostructureConfig& cfg = {} ) noexcept {
	return makeMicrostructureDesc( MicroWovenTextile, TextileSatinBrocade, 0x104A21u, 0.20f, 0.34f, 0.085f,
								   0.18f, 0.62f, 0.58f, 0.72f, 0.24f, FmVec3{ 0.78f, 0.64f, 0.42f }, 0.80f,
								   cfg.closeFootprintMm, cfg.farFootprintMm );
}

[[nodiscard]] inline MicrostructureDesc
makeOakWoodMicrostructure( const ProceduralMicrostructureConfig& cfg = {} ) noexcept {
	return makeMicrostructureDesc( MicroWoodGrain, 0u, 0x227B19u, 1.85f, 0.42f, 0.14f, 0.0f, 0.45f, 0.65f,
								   0.58f, 0.48f, FmVec3{ 0.58f, 0.40f, 0.24f }, 0.25f, cfg.closeFootprintMm,
								   cfg.farFootprintMm );
}

[[nodiscard]] inline MicrostructureDesc
makeDamascusSteelMicrostructure( const ProceduralMicrostructureConfig& cfg = {} ) noexcept {
	return makeMicrostructureDesc( MicroForgedMetal, MetalDamascus, 0x339C07u, 0.38f, 0.12f, 0.055f, 0.35f,
								   0.68f, 0.52f, 0.60f, 0.20f, FmVec3{ 0.66f, 0.69f, 0.74f }, 0.85f,
								   cfg.closeFootprintMm, cfg.farFootprintMm );
}

[[nodiscard]] inline MicrostructureDesc
makeBrushedMetalMicrostructure( const ProceduralMicrostructureConfig& cfg = {} ) noexcept {
	return makeMicrostructureDesc( MicroForgedMetal, MetalBrushed, 0x389D41u, 0.09f, 0.90f, 0.022f, 0.0f, 0.25f,
								   0.32f, 0.82f, 0.16f, FmVec3{ 0.86f, 0.86f, 0.88f }, 0.90f,
								   cfg.closeFootprintMm, cfg.farFootprintMm );
}

[[nodiscard]] inline MicrostructureDesc
makeQuartzStoneMicrostructure( const ProceduralMicrostructureConfig& cfg = {} ) noexcept {
	return makeMicrostructureDesc( MicroCrystallineStone, StoneQuartzGranite, 0x44C12Fu, 0.42f, 6.0f, 0.16f,
								   0.0f, 0.72f, 0.55f, 0.88f, 0.44f, FmVec3{ 0.62f, 0.60f, 0.56f }, 0.92f,
								   cfg.closeFootprintMm, cfg.farFootprintMm );
}

[[nodiscard]] inline MicrostructureDesc
makeOrganicDermalMicrostructure( const ProceduralMicrostructureConfig& cfg = {} ) noexcept {
	return makeMicrostructureDesc( MicroOrganicDermal, 0u, 0x55E312u, 0.28f, 0.85f, 0.050f, 0.42f, 0.60f, 0.38f,
								   0.52f, 0.36f, FmVec3{ 0.88f, 0.76f, 0.72f }, 0.65f, cfg.closeFootprintMm,
								   cfg.farFootprintMm );
}

// ============================================================================
// Zero-Allocation 18-Core CPU Batch Microstructure Evaluator
// ============================================================================
inline void evaluateMicrostructureBatchCpu( std::span<const MicrostructureDesc> descs,
											std::span<const MicrostructureSampleInput> inputs,
											std::span<MicrostructureEval> outputs,
											const ProceduralMicrostructureConfig& cfg,
											uint32_t requestedThreads = 0u ) {
	const size_t n = std::min( inputs.size(), outputs.size() );
	if ( n == 0u || descs.empty() )
		return;
	const uint32_t maxAllowed =
		cfg.maxDescriptors > 0u ? cfg.maxDescriptors : static_cast<uint32_t>( descs.size() );
	const uint32_t descCount = static_cast<uint32_t>( std::min<size_t>( descs.size(), maxAllowed ) );
	const float lodScale = cfg.globalLodScale;
	const float glintGain = cfg.glintGainScale;
	const float varCap = cfg.slopeVarianceCap;
	const size_t minChunk = std::max<size_t>( 16u, cfg.cpuParallelChunk );

	auto evalRange = [&]( size_t start, size_t end, uint32_t ) noexcept {
		for ( size_t i = start; i < end; ++i ) {
			const MicrostructureSampleInput& in = inputs[i];
			const uint32_t rawIdx = static_cast<uint32_t>( std::max( 0.f, in.uvFootprintDesc.w ) );
			const uint32_t descIdx = rawIdx < descCount ? rawIdx : 0u;
			const FmVec3 h{ in.halfVecTS.x, in.halfVecTS.y, in.halfVecTS.z };
			outputs[i] = evaluateMicrostructure( descs[descIdx], in.uvFootprintDesc.x, in.uvFootprintDesc.y,
												 in.uvFootprintDesc.z, h, lodScale, glintGain, varCap );
		}
	};

	if ( requestedThreads == 1u || n < minChunk * 2u ) {
		evalRange( 0u, n, 0u );
		return;
	}
	engine::core::allCoreTeam().parallelForRangesDynamic( n, minChunk, evalRange, requestedThreads );
}

} // namespace engine::materials::frontier
