#pragma once
// Host C++20 Controller, Strict Config Loader, Physically-Calibrated Impact/Gouge
// Stamp Builder, Zero-Allocation Per-Object Stamp Pool & Batch Evaluator.

#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Deformation/MultiScale/SurfaceDentGouge.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace engine::physics::deformation::multiscale {

struct SurfaceDentGougeConfig {
	uint32_t maxStampsPerObject = kMaxSurfaceDentStampsPerObject;
	uint32_t maxTrackedObjects = 512u;
	float defaultRimWidthScale = 0.65f;
	float maxDentDepthMm = 120.0f;
	float maxStressConcentrationKt = 24.0f;
	float steelRimRatio = 0.55f;
	float timberRimRatio = 0.28f;
	float stoneRimRatio = 0.08f;
	float tissueRimRatio = 0.42f;
	float steelHardnessMpa = 1800.0f;
	float timberHardnessMpa = 65.0f;
	float stoneHardnessMpa = 420.0f;
	float tissueHardnessMpa = 2.5f;
	float plasticStrainDepthRefMm = 8.0f;
	uint32_t cpuParallelChunk = 128u;

	[[nodiscard]] static engine::core::ConfigResult<SurfaceDentGougeConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SurfaceDentGougeConfig c{};
		c.maxStampsPerObject = r.requireUint( "max_stamps_per_object", 1u, kMaxSurfaceDentStampsPerObject );
		c.maxTrackedObjects = r.requireUint( "max_tracked_objects", 1u, 16384u );
		c.defaultRimWidthScale = r.requireFloat( "default_rim_width_scale", 0.2f, 3.0f );
		c.maxDentDepthMm = r.requireFloat( "max_dent_depth_mm", 1.0f, 500.0f );
		c.maxStressConcentrationKt = r.requireFloat( "max_stress_concentration_kt", 1.5f, 100.0f );
		c.steelRimRatio = r.requireFloat( "steel_rim_ratio", 0.0f, kDentRimRatioMax );
		c.timberRimRatio = r.requireFloat( "timber_rim_ratio", 0.0f, kDentRimRatioMax );
		c.stoneRimRatio = r.requireFloat( "stone_rim_ratio", 0.0f, kDentRimRatioMax );
		c.tissueRimRatio = r.requireFloat( "tissue_rim_ratio", 0.0f, kDentRimRatioMax );
		c.steelHardnessMpa = r.requireFloat( "steel_hardness_mpa", 10.0f, 20000.0f );
		c.timberHardnessMpa = r.requireFloat( "timber_hardness_mpa", 1.0f, 5000.0f );
		c.stoneHardnessMpa = r.requireFloat( "stone_hardness_mpa", 10.0f, 10000.0f );
		c.tissueHardnessMpa = r.requireFloat( "tissue_hardness_mpa", 0.05f, 500.0f );
		c.plasticStrainDepthRefMm = r.requireFloat( "plastic_strain_depth_ref_mm", 0.5f, 100.0f );
		c.cpuParallelChunk = r.requireUint( "cpu_parallel_chunk", 16u, 4096u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<SurfaceDentGougeConfig>( std::move( st ).error() );
		return engine::core::configOk<SurfaceDentGougeConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SurfaceDentGougeConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SurfaceDentGougeConfig>( "Physics/Deformation/MultiScale/SurfaceDentGouge" );
	}
};

// Fixed-capacity zero-steady-state-allocation dent/gouge field attached to ANY 3D object
// (shield, armor breastplate, wooden door, timber beam, stone pillar, masonry wall).
class ObjectSurfaceDentField {
	SurfaceDentGougeConfig cfg_{};
	std::array<SurfaceDentStamp, kMaxSurfaceDentStampsPerObject> stamps_{};
	uint32_t stampCount_ = 0u;
	uint32_t writeCursor_ = 0u;

	[[nodiscard]] float archetypeRimRatio( SurfaceDentArchetype a ) const noexcept {
		switch ( a ) {
			case DentArchetypeSteelArmor:
				return cfg_.steelRimRatio;
			case DentArchetypeWoodTimber:
				return cfg_.timberRimRatio;
			case DentArchetypeStoneMasonry:
				return cfg_.stoneRimRatio;
			case DentArchetypeSoftTissue:
				return cfg_.tissueRimRatio;
		}
		return cfg_.steelRimRatio;
	}

	[[nodiscard]] float archetypeHardnessMpa( SurfaceDentArchetype a ) const noexcept {
		switch ( a ) {
			case DentArchetypeSteelArmor:
				return cfg_.steelHardnessMpa;
			case DentArchetypeWoodTimber:
				return cfg_.timberHardnessMpa;
			case DentArchetypeStoneMasonry:
				return cfg_.stoneHardnessMpa;
			case DentArchetypeSoftTissue:
				return cfg_.tissueHardnessMpa;
		}
		return cfg_.steelHardnessMpa;
	}

public:
	ObjectSurfaceDentField() = default;
	explicit ObjectSurfaceDentField( const SurfaceDentGougeConfig& cfg ) noexcept : cfg_( cfg ) {}

	void reset( const SurfaceDentGougeConfig& cfg ) noexcept {
		cfg_ = cfg;
		stampCount_ = 0u;
		writeCursor_ = 0u;
	}

	void clear() noexcept {
		stampCount_ = 0u;
		writeCursor_ = 0u;
	}

	[[nodiscard]] uint32_t stampCount() const noexcept { return stampCount_; }
	[[nodiscard]] std::span<const SurfaceDentStamp> stamps() const noexcept {
		return std::span<const SurfaceDentStamp>( stamps_.data(), stampCount_ );
	}

	// Appends a pre-packed 32 B stamp with 0 heap allocations (ring overwrite when full).
	void addStamp( SurfaceDentStamp stamp ) noexcept {
		const uint32_t cap = std::clamp( cfg_.maxStampsPerObject, 1u, kMaxSurfaceDentStampsPerObject );
		stamps_[writeCursor_] = stamp;
		writeCursor_ = ( writeCursor_ + 1u ) % cap;
		if ( stampCount_ < cap )
			++stampCount_;
	}

	// Physically derives indentation depth, exposed interior stratum depth, and Inglis-Neuber
	// notch stress concentration K_t = 1 + 2 * sqrt(a / rho) from impact energy and geometry.
	SurfaceDentStamp recordStrike( DentF3 posLocalCm, DentF3 impactAxisLocal, DentF3 strikeTangentLocal,
								   float impactEnergyJ, float gougeLengthMm, float gougeWidthMm,
								   SurfaceDentArchetype archetype, SurfaceDentShape shape,
								   float preExistingDepthMm = 0.0f ) noexcept {
		const float hardnessPa = std::max( 1e5f, archetypeHardnessMpa( archetype ) * 1e6f );
		// Displaced groove volume V (m^3) ~ 0.65 * E_impact / H_tabor, divided by groove plan area.
		const float lenM = std::max( 2e-3f, gougeLengthMm * 1e-3f );
		const float widM = std::max( 1e-3f, gougeWidthMm * 1e-3f );
		const float planAreaM2 =
			( shape == DentShapeSwordGouge ) ? ( lenM * widM * 0.67f ) : ( 0.78539816f * lenM * widM );
		const float depthM =
			( 0.65f * std::max( 0.0f, impactEnergyJ ) / hardnessPa ) / std::max( 1e-7f, planAreaM2 );
		const float rawDepthMm = std::clamp( depthM * 1000.0f, 0.0f, cfg_.maxDentDepthMm );
		// Sub-half-LSB (<5 um) or zero-energy elastic taps produce no permanent plastic dent stamp.
		const float depthMm = ( rawDepthMm >= 0.005f ) ? rawDepthMm : 0.0f;

		// Sharp sword edge yields small root radius rho -> strong Inglis-Neuber K_t concentration!
		const float rootRadiusMm = ( shape == DentShapeSwordGouge )
									   ? std::clamp( gougeWidthMm * 0.22f, 0.30f, 4.0f )
									   : std::clamp( gougeWidthMm * 0.75f, 1.50f, 25.0f );
		const float kt = ( depthMm > 0.0f )
							 ? std::clamp( 1.0f + 2.0f * std::sqrt( depthMm / rootRadiusMm ), 1.0f,
										   cfg_.maxStressConcentrationKt )
							 : 1.0f;
		const float exposedStratumMm = std::min( cfg_.maxDentDepthMm, preExistingDepthMm + depthMm * 1.10f );

		const SurfaceDentStamp stamp = packSurfaceDentStamp(
			posLocalCm, impactAxisLocal, strikeTangentLocal, depthMm, gougeLengthMm, gougeWidthMm,
			archetypeRimRatio( archetype ), exposedStratumMm, kt, archetype, shape );
		if ( stamp.dentDepth10um > 0u )
			addStamp( stamp );
		return stamp;
	}

	[[nodiscard]] SurfaceDentEvalParams makeEvalParams( uint32_t sampleCount ) const noexcept {
		SurfaceDentEvalParams p{};
		p.sampleCount = sampleCount;
		p.stampCount = stampCount_;
		p.rimWidthScale = cfg_.defaultRimWidthScale;
		p.maxStressConcentrationKt = cfg_.maxStressConcentrationKt;
		p.plasticStrainDepthRefMm = cfg_.plasticStrainDepthRefMm;
		p.maxDentDepthMm = cfg_.maxDentDepthMm;
		return p;
	}

	[[nodiscard]] SurfaceDentEvalOutput evaluatePointCpu( SurfaceDentQueryInput query ) const noexcept {
		const SurfaceDentEvalParams p = makeEvalParams( 1u );
		return evaluateSurfaceDentField( query, stamps_.data(), p );
	}

	// Each probe writes one output. Join through the session's worker policy.
	void evaluateBatchCpu( std::span<const SurfaceDentQueryInput> inputs,
						   std::span<SurfaceDentEvalOutput> outputs ) const {
		const size_t n = std::min( inputs.size(), outputs.size() );
		if ( n == 0u )
			return;
		const SurfaceDentEvalParams p = makeEvalParams( uint32_t( n ) );
		::engine::jobs::parallelForGranted( n, cfg_.cpuParallelChunk, 0u, [&]( size_t i ) {
			outputs[i] = evaluateSurfaceDentField( inputs[i], stamps_.data(), p );
		} );
	}
};

} // namespace engine::physics::deformation::multiscale
