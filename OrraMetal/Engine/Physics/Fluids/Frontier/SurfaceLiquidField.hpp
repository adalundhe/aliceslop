#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FLUIDS_FRONTIER_SURFACE_LIQUID_FIELD_HPP
#define ORRA_ENGINE_PHYSICS_FLUIDS_FRONTIER_SURFACE_LIQUID_FIELD_HPP

// Host C++20 CPU Reference Simulator, Strict Mirrored Configuration,
// PhysicalFieldBus Publisher/Subscriber Integration & Optional Metal 3.1 GPU Runner
// for OrraMetal's 3D SurfaceLiquidField.

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Fluids/Frontier/SurfaceLiquidField.h"
#include "Engine/Physics/Thermo/LiquidSpecies.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Render/MetalEncoding.hpp"
#endif

namespace engine::physics::fluids::frontier {

// UE 5.9 fluid surface + deferred wetness/stain decal atlas baseline (~128 MiB).
inline constexpr size_t kUeSurfaceLiquidBaselineBytes = 128u * 1024u * 1024u;

// Bidirectional mapping between LiquidSpeciesCatalog IDs and PhysicalFieldBus::LiquidSpeciesId.
[[nodiscard]] inline constexpr uint32_t toBusLiquidSpeciesId( uint32_t thermoSpeciesId ) noexcept {
	namespace thermo = engine::physics::thermo;
	namespace fields = engine::core::fields;
	if ( thermoSpeciesId == kSurfaceLiquidSpeciesNone ) {
		return fields::kLiquidSpeciesNone;
	}
	switch ( thermoSpeciesId ) {
		case thermo::kLiquidSpeciesFreshWater:
			return fields::kLiquidSpeciesFreshWater;
		case thermo::kLiquidSpeciesSeawaterBrine:
			return fields::kLiquidSpeciesSaltBrine;
		case thermo::kLiquidSpeciesArterialBlood:
			return fields::kLiquidSpeciesArterialBlood;
		case thermo::kLiquidSpeciesVenousBlood:
			return fields::kLiquidSpeciesVenousBlood;
		case thermo::kLiquidSpeciesCrudeMotorOil:
			return fields::kLiquidSpeciesLampOil;
		case thermo::kLiquidSpeciesCorrosiveAcid:
			return fields::kLiquidSpeciesAcidCorrosive;
		case thermo::kLiquidSpeciesMudSiltSlurry:
			return fields::kLiquidSpeciesMudSlurry;
		case thermo::kLiquidSpeciesPineResinSap:
			return fields::kLiquidSpeciesPlantResin;
		case thermo::kLiquidSpeciesIronGallInk:
			return fields::kLiquidSpeciesInkDye;
		default:
			return fields::kLiquidSpeciesCustomBase + thermoSpeciesId;
	}
}

[[nodiscard]] inline constexpr uint32_t fromBusLiquidSpeciesId( uint32_t busSpeciesId ) noexcept {
	namespace thermo = engine::physics::thermo;
	namespace fields = engine::core::fields;
	if ( busSpeciesId == fields::kLiquidSpeciesNone ) {
		return kSurfaceLiquidSpeciesNone;
	}
	if ( busSpeciesId >= fields::kLiquidSpeciesCustomBase ) {
		const uint32_t raw = busSpeciesId - fields::kLiquidSpeciesCustomBase;
		return raw <= kSurfaceLiquidMaxSpeciesSlots ? raw : kSurfaceLiquidSpeciesNone;
	}
	switch ( busSpeciesId ) {
		case fields::kLiquidSpeciesFreshWater:
			return thermo::kLiquidSpeciesFreshWater;
		case fields::kLiquidSpeciesSaltBrine:
			return thermo::kLiquidSpeciesSeawaterBrine;
		case fields::kLiquidSpeciesArterialBlood:
			return thermo::kLiquidSpeciesArterialBlood;
		case fields::kLiquidSpeciesVenousBlood:
			return thermo::kLiquidSpeciesVenousBlood;
		case fields::kLiquidSpeciesLampOil:
		case fields::kLiquidSpeciesTarPitch:
			return thermo::kLiquidSpeciesCrudeMotorOil;
		case fields::kLiquidSpeciesAcidCorrosive:
			return thermo::kLiquidSpeciesCorrosiveAcid;
		case fields::kLiquidSpeciesMudSlurry:
			return thermo::kLiquidSpeciesMudSiltSlurry;
		case fields::kLiquidSpeciesPlantResin:
			return thermo::kLiquidSpeciesPineResinSap;
		case fields::kLiquidSpeciesInkDye:
			return thermo::kLiquidSpeciesIronGallInk;
		default:
			return thermo::kLiquidSpeciesFreshWater;
	}
}

// Boundary validator enforcing physical invariants on custom or built-in PorousSubstrateDesc.
[[nodiscard]] inline bool validatePorousSubstrateDesc( const PorousSubstrateDesc& s,
													   std::string* reasonOut = nullptr ) noexcept {
	auto fail = [&]( const char* msg ) noexcept {
		if ( reasonOut != nullptr ) {
			*reasonOut = msg;
		}
		return false;
	};
	if ( !std::isfinite( s.porosity01 ) || s.porosity01 < 0.0f || s.porosity01 > 0.98f ) {
		return fail( "porosity01 must be in [0, 0.98]" );
	}
	if ( !std::isfinite( s.poreRadiusM ) || s.poreRadiusM <= 0.0f ) {
		return fail( "poreRadiusM must be > 0" );
	}
	if ( !std::isfinite( s.maxPenetrationDepthM ) || s.maxPenetrationDepthM < 0.0f ) {
		return fail( "maxPenetrationDepthM must be >= 0" );
	}
	if ( !std::isfinite( s.permeabilityUM2 ) || s.permeabilityUM2 < 0.0f ||
		 !std::isfinite( s.permeabilityVM2 ) || s.permeabilityVM2 < 0.0f ) {
		return fail( "permeabilityUM2 and permeabilityVM2 must be >= 0" );
	}
	if ( !std::isfinite( s.vanGenuchtenAlphaPerM ) || s.vanGenuchtenAlphaPerM <= 0.0f ||
		 !std::isfinite( s.vanGenuchtenN ) || s.vanGenuchtenN <= 1.01f ) {
		return fail( "vanGenuchtenAlphaPerM must be > 0 and vanGenuchtenN > 1.01" );
	}
	if ( !std::isfinite( s.baseContactAngleDeg ) || s.baseContactAngleDeg < 0.0f ||
		 s.baseContactAngleDeg > 180.0f ) {
		return fail( "baseContactAngleDeg must be in [0, 180]" );
	}
	if ( !std::isfinite( s.coatingBarrier01 ) || s.coatingBarrier01 < 0.0f || s.coatingBarrier01 > 1.0f ||
		 !std::isfinite( s.acidReactivity01 ) || s.acidReactivity01 < 0.0f || s.acidReactivity01 > 1.0f ||
		 !std::isfinite( s.clayShrinkSwell01 ) || s.clayShrinkSwell01 < 0.0f || s.clayShrinkSwell01 > 1.0f ) {
		return fail( "coatingBarrier01, acidReactivity01, clayShrinkSwell01 must be in [0, 1]" );
	}
	if ( !std::isfinite( s.solidIor ) || s.solidIor < 1.0f || s.solidIor > 4.0f ||
		 !std::isfinite( s.baseRoughness01 ) || s.baseRoughness01 < 0.01f || s.baseRoughness01 > 1.0f ||
		 !std::isfinite( s.baseFriction ) || s.baseFriction <= 0.0f || !std::isfinite( s.sorptionMultiplier ) ||
		 s.sorptionMultiplier < 0.0f ) {
		return fail( "solidIor, baseRoughness01, baseFriction, or sorptionMultiplier out of physical bounds" );
	}
	return true;
}

// Strict mirrored JSON configuration
// (`Engine/Config/Physics/Fluids/Frontier/surface_liquid_field_config.json`).
struct SurfaceLiquidFieldConfig {
	bool enabled = true;
	uint32_t gridDimX = 256u;
	uint32_t gridDimY = 256u;
	float cellSizeM = 0.01f;
	uint32_t substepsPerFrame = 2u;
	float maxSubstepDtS = 0.05f;
	float gravityMps2 = kSlfStdGravityMps2;
	float maxRivuletSpeedMps = 6.0f;
	float contactPinningScale = 1.0f;
	float capillarySpreadScale = 1.0f;
	float windShearDragCoeff = 0.035f;
	float evaporationRateScale = 1.5e-4f;
	float subsurfaceEvapRatio = 0.35f;
	float boilingEvapBoost = 18.0f;
	float coffeeRingOutflowGain = 1.8f;
	float coffeeRingEdgeEvapBoost = 1.8f;
	float soluteToStainOpticalScale = 1000.0f;
	float sorptionBindingRatePerS = 0.015f;
	float maxAcidEtchDepthMm = 5.0f;
	float defaultAmbientTempC = 20.0f;
	float defaultRelativeHumidity = 0.5f;
	float resolveViewCosTheta = 0.85f;
	bool enableRivuletTransport = true;
	bool enablePorousSeepage = true;
	bool enableEvaporationAndAging = true;
	bool enableCoffeeRing = true;
	bool enableAiryIridescence = true;
	bool enableAcidEtching = true;

	[[nodiscard]] bool operator==( const SurfaceLiquidFieldConfig& ) const noexcept = default;

	[[nodiscard]] uint32_t featureFlags() const noexcept {
		uint32_t flags = kSlfFeatureNone;
		if ( enableRivuletTransport ) {
			flags |= kSlfFeatureRivuletTransport;
		}
		if ( enablePorousSeepage ) {
			flags |= kSlfFeaturePorousSeepage;
		}
		if ( enableEvaporationAndAging ) {
			flags |= kSlfFeatureEvapAndAging;
		}
		if ( enableCoffeeRing ) {
			flags |= kSlfFeatureCoffeeRing;
		}
		if ( enableAiryIridescence ) {
			flags |= kSlfFeatureAiryIridescence;
		}
		if ( enableAcidEtching ) {
			flags |= kSlfFeatureAcidEtching;
		}
		return flags;
	}

	[[nodiscard]] static engine::core::ConfigResult<SurfaceLiquidFieldConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		SurfaceLiquidFieldConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.gridDimX = r.requireUint( "grid_dim_x", 4u, 2048u );
		c.gridDimY = r.requireUint( "grid_dim_y", 4u, 2048u );
		if ( r.ok() && uint64_t( c.gridDimX ) * uint64_t( c.gridDimY ) > ( 1ull << 24u ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "grid_dim_y",
					"surface liquid grid cell count exceeds 16M bound" );
		}
		c.cellSizeM = r.requireFloat( "cell_size_m", 0.0005f, 1.0f );
		c.substepsPerFrame = r.requireUint( "substeps_per_frame", 1u, 32u );
		c.maxSubstepDtS = r.requireFloat( "max_substep_dt_s", 1.0e-4f, 0.5f );
		c.gravityMps2 = r.requireFloat( "gravity_mps2", 0.0f, kSlfMaxGravityMps2 );
		c.maxRivuletSpeedMps = r.requireFloat( "max_rivulet_speed_mps", 0.05f, 50.0f );
		c.contactPinningScale = r.requireFloat( "contact_pinning_scale", 0.0f, 20.0f );
		c.capillarySpreadScale = r.requireFloat( "capillary_spread_scale", 0.0f, 20.0f );
		c.windShearDragCoeff = r.requireFloat( "wind_shear_drag_coeff", 0.0f, 1.0f );
		c.evaporationRateScale = r.requireFloat( "evaporation_rate_scale", 0.0f, 1.0f );
		c.subsurfaceEvapRatio = r.requireFloat( "subsurface_evap_ratio", 0.0f, 1.0f );
		c.boilingEvapBoost = r.requireFloat( "boiling_evap_boost", 0.0f, 200.0f );
		c.coffeeRingOutflowGain = r.requireFloat( "coffee_ring_outflow_gain", 0.0f, 20.0f );
		c.coffeeRingEdgeEvapBoost = r.requireFloat( "coffee_ring_edge_evap_boost", 0.0f, 10.0f );
		c.soluteToStainOpticalScale = r.requireFloat( "solute_to_stain_optical_scale", 1.0f, 1.0e6f );
		c.sorptionBindingRatePerS = r.requireFloat( "sorption_binding_rate_per_s", 0.0f, 10.0f );
		c.maxAcidEtchDepthMm = r.requireFloat( "max_acid_etch_depth_mm", 0.05f, 50.0f );
		c.defaultAmbientTempC = r.requireFloat( "default_ambient_temp_c", -50.0f, 120.0f );
		c.defaultRelativeHumidity = r.requireFloat( "default_relative_humidity", 0.0f, 1.0f );
		c.resolveViewCosTheta = r.requireFloat( "resolve_view_cos_theta", 0.05f, 1.0f );

		c.enableRivuletTransport = r.requireBool( "enable_rivulet_transport" );
		c.enablePorousSeepage = r.requireBool( "enable_porous_seepage" );
		c.enableEvaporationAndAging = r.requireBool( "enable_evaporation_and_aging" );
		c.enableCoffeeRing = r.requireBool( "enable_coffee_ring" );
		c.enableAiryIridescence = r.requireBool( "enable_airy_iridescence" );
		c.enableAcidEtching = r.requireBool( "enable_acid_etching" );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<SurfaceLiquidFieldConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<SurfaceLiquidFieldConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SurfaceLiquidFieldConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SurfaceLiquidFieldConfig>( "Physics/Fluids/Frontier/SurfaceLiquidField" );
	}
};

struct SurfaceLiquidMemoryFootprint {
	size_t cellBytes = 0u;
	size_t geometryBytes = 0u;
	size_t forcingBytes = 0u;
	size_t opticalBytes = 0u;
	size_t tableBytes = 0u;
	size_t totalGpuBytes = 0u;
	size_t ueBaselineBytes = kUeSurfaceLiquidBaselineBytes;
	double savingsRatioVsUe = 0.0;
};

[[nodiscard]] inline SurfaceLiquidMemoryFootprint
computeSurfaceLiquidMemoryFootprint( const SurfaceLiquidFieldConfig& cfg, uint32_t speciesSlots = 32u,
									 uint32_t substrateSlots = 16u ) noexcept {
	SurfaceLiquidMemoryFootprint m{};
	if ( !cfg.enabled ) {
		return m;
	}
	const size_t n = static_cast<size_t>( cfg.gridDimX ) * static_cast<size_t>( cfg.gridDimY );
	m.cellBytes = 2u * n * sizeof( SurfaceLiquidCell );
	m.geometryBytes = n * sizeof( SurfaceCellGeometry );
	m.forcingBytes = n * sizeof( SurfaceCellForcing );
	m.opticalBytes = n * sizeof( SurfaceLiquidOpticalState );
	m.tableBytes = static_cast<size_t>( speciesSlots ) * sizeof( engine::physics::thermo::LiquidSpeciesGpu ) +
				   static_cast<size_t>( substrateSlots ) * sizeof( PorousSubstrateDesc ) +
				   sizeof( SurfaceLiquidSimParams );
	m.totalGpuBytes = m.cellBytes + m.geometryBytes + m.forcingBytes + m.opticalBytes + m.tableBytes;
	m.savingsRatioVsUe =
		m.totalGpuBytes > 0u
			? ( static_cast<double>( m.ueBaselineBytes ) / static_cast<double>( m.totalGpuBytes ) )
			: 0.0;
	return m;
}

[[nodiscard]] inline SurfaceLiquidSimParams makeSurfaceLiquidSimParams( const SurfaceLiquidFieldConfig& cfg,
																		uint32_t speciesCount,
																		uint32_t substrateCount, float dtS,
																		uint32_t stepIndex ) noexcept {
	SurfaceLiquidSimParams p{};
	p.dimX = cfg.gridDimX;
	p.dimY = cfg.gridDimY;
	p.speciesCount = speciesCount;
	p.substrateCount = substrateCount;
	p.featureFlags = cfg.featureFlags();
	p.stepIndex = stepIndex;
	p.cellSizeM = cfg.cellSizeM;
	p.invCellSizeM = ( cfg.cellSizeM > 0.0f ) ? ( 1.0f / cfg.cellSizeM ) : 0.0f;
	p.dtS = std::max( 0.0f, dtS );
	p.gravityMps2 = cfg.gravityMps2;
	p.maxRivuletSpeedMps = cfg.maxRivuletSpeedMps;
	p.contactPinningScale = cfg.contactPinningScale;
	p.capillarySpreadScale = cfg.capillarySpreadScale;
	p.windShearDragCoeff = cfg.windShearDragCoeff;
	p.evaporationRateScale = cfg.evaporationRateScale;
	p.subsurfaceEvapRatio = cfg.subsurfaceEvapRatio;
	p.boilingEvapBoost = cfg.boilingEvapBoost;
	p.coffeeRingOutflowGain = cfg.coffeeRingOutflowGain;
	p.coffeeRingEdgeEvapBoost = cfg.coffeeRingEdgeEvapBoost;
	p.soluteToStainOpticalScale = cfg.soluteToStainOpticalScale;
	p.sorptionBindingRatePerS = cfg.sorptionBindingRatePerS;
	p.maxAcidEtchDepthMm = cfg.maxAcidEtchDepthMm;
	p.defaultAmbientTempC = cfg.defaultAmbientTempC;
	p.defaultRelativeHumidity = cfg.defaultRelativeHumidity;
	p.resolveViewCosTheta = cfg.resolveViewCosTheta;
	p.airDensityKgM3 = kSlfAirDensityKgM3;
	return p;
}

// Orthonormal 3D world-space coordinate frame for a surface liquid manifold patch.
struct SurfacePatchFrame {
	simd_float3 originM{ 0.0f, 0.0f, 0.0f };
	simd_float3 tangentU{ 1.0f, 0.0f, 0.0f };
	simd_float3 tangentV{ 0.0f, 1.0f, 0.0f };
	simd_float3 normal{ 0.0f, 0.0f, 1.0f };
	float maxQueryHalfThicknessM = 0.15f;

	[[nodiscard]] simd_float3 cellWorldPosition( uint32_t x, uint32_t y, float cellSizeM ) const noexcept {
		const float u = ( static_cast<float>( x ) + 0.5f ) * cellSizeM;
		const float v = ( static_cast<float>( y ) + 0.5f ) * cellSizeM;
		return originM + tangentU * u + tangentV * v;
	}

	[[nodiscard]] bool worldToCell( simd_float3 worldPosM, uint32_t dimX, uint32_t dimY, float cellSizeM,
									uint32_t& outX, uint32_t& outY ) const noexcept {
		if ( cellSizeM <= 0.0f || dimX == 0u || dimY == 0u ) {
			return false;
		}
		const simd_float3 rel = worldPosM - originM;
		const float distN = std::fabs( simd_dot( rel, normal ) );
		if ( distN > maxQueryHalfThicknessM ) {
			return false;
		}
		const float u = simd_dot( rel, tangentU ) / cellSizeM;
		const float v = simd_dot( rel, tangentV ) / cellSizeM;
		if ( !std::isfinite( u ) || !std::isfinite( v ) || u < 0.0f || v < 0.0f ||
			 u >= static_cast<float>( dimX ) || v >= static_cast<float>( dimY ) ) {
			return false;
		}
		outX = std::min<uint32_t>( dimX - 1u, static_cast<uint32_t>( std::floor( u ) ) );
		outY = std::min<uint32_t>( dimY - 1u, static_cast<uint32_t>( std::floor( v ) ) );
		return true;
	}
};

// Pure C++20 3D SurfaceLiquidField simulator (CPU reference + PhysicalFieldBus publisher/subscriber).
// Zero heap allocations when uninitialized or cfg.enabled == false; zero allocations in steady-state stepping.
class SurfaceLiquidField {
	SurfaceLiquidFieldConfig cfg_{};
	bool active_ = false;
	uint32_t stepIndex_ = 0u;
	uint32_t activeCellBuffer_ = 0u;

	SurfacePatchFrame frame_{};
	std::vector<SurfaceLiquidCell> cells_[2]{};
	std::vector<SurfaceCellGeometry> geom_{};
	std::vector<SurfaceCellForcing> forcing_{};
	std::vector<SurfaceLiquidOpticalState> optical_{};
	std::vector<engine::physics::thermo::LiquidSpeciesGpu> species_{};
	std::vector<PorousSubstrateDesc> substrates_{};
	std::vector<float> lastReportedEtch_{};
	std::vector<float> lastReportedStain_{};

	engine::core::fields::PhysicalFieldBus* attachedBus_ = nullptr;
	engine::core::fields::ProducerHandle busProducerHandle_ = engine::core::fields::kInvalidProducerHandle;

	[[nodiscard]] size_t cellIdx( uint32_t x, uint32_t y ) const noexcept {
		return static_cast<size_t>( y ) * static_cast<size_t>( cfg_.gridDimX ) + static_cast<size_t>( x );
	}

	[[nodiscard]] engine::physics::thermo::LiquidSpeciesGpu fetchSpecies( uint32_t speciesId ) const noexcept {
		if ( species_.empty() || speciesId >= species_.size() || speciesId == kSurfaceLiquidSpeciesNone ) {
			return engine::physics::thermo::makeBuiltinLiquidSpecies(
				engine::physics::thermo::kLiquidSpeciesFreshWater );
		}
		return species_[speciesId];
	}

	[[nodiscard]] PorousSubstrateDesc fetchSubstrate( uint32_t substrateId ) const noexcept {
		if ( substrates_.empty() || substrateId >= substrates_.size() ) {
			return makeBuiltinPorousSubstrate( kSubstrateImpermeableGlass );
		}
		return substrates_[substrateId];
	}

	[[nodiscard]] float dryNeighborFracCpu( uint32_t x, uint32_t y,
											const std::vector<SurfaceLiquidCell>& src ) const noexcept {
		uint32_t dryCount = 0u;
		if ( x > 0u && src[cellIdx( x - 1u, y )].hFilmM <= kSlfMinActiveDepthM ) {
			++dryCount;
		}
		if ( x + 1u < cfg_.gridDimX && src[cellIdx( x + 1u, y )].hFilmM <= kSlfMinActiveDepthM ) {
			++dryCount;
		}
		if ( y > 0u && src[cellIdx( x, y - 1u )].hFilmM <= kSlfMinActiveDepthM ) {
			++dryCount;
		}
		if ( y + 1u < cfg_.gridDimY && src[cellIdx( x, y + 1u )].hFilmM <= kSlfMinActiveDepthM ) {
			++dryCount;
		}
		return static_cast<float>( dryCount ) * 0.25f;
	}

	static bool busSampleCallback( void* ctx, simd_float3 worldPosM,
								   engine::core::fields::SurfaceLiquidSample& outSample ) noexcept {
		const auto* self = static_cast<const SurfaceLiquidField*>( ctx );
		return self != nullptr && self->sampleSurfaceLiquidWorld( worldPosM, outSample );
	}

public:
	SurfaceLiquidField() noexcept = default;
	SurfaceLiquidField( const SurfaceLiquidField& ) = delete;
	SurfaceLiquidField& operator=( const SurfaceLiquidField& ) = delete;
	SurfaceLiquidField( SurfaceLiquidField&& ) = delete;
	SurfaceLiquidField& operator=( SurfaceLiquidField&& ) = delete;

	~SurfaceLiquidField() noexcept { shutdown(); }

	void initialize( const SurfaceLiquidFieldConfig& cfg,
					 const engine::physics::thermo::LiquidSpeciesCatalog* catalog = nullptr ) {
		detachFromBus();
		cfg_ = cfg;
		stepIndex_ = 0u;
		activeCellBuffer_ = 0u;

		if ( !cfg.enabled ) {
			shutdown();
			return;
		}
		if ( cfg.gridDimX < 4u || cfg.gridDimY < 4u || cfg.cellSizeM <= 0.0f ) {
			throw std::invalid_argument(
				"SurfaceLiquidField::initialize: invalid grid dimensions or cellSizeM" );
		}

		const size_t n = static_cast<size_t>( cfg.gridDimX ) * static_cast<size_t>( cfg.gridDimY );
		const SurfaceLiquidCell emptyCell = makeEmptySurfaceLiquidCell();
		cells_[0].assign( n, emptyCell );
		cells_[1].assign( n, emptyCell );

		const SurfaceCellGeometry defaultGeom =
			makeSurfaceCellGeometry( SlfF3{ 0.5f, 0.5f, 0.5f }, kSubstratePolishedStone, 0.0f, 0.0f,
									 -cfg.gravityMps2, 0.0f, 0.0f, 1.0f, kSlfGeomActive );
		geom_.assign( n, defaultGeom );

		const SurfaceCellForcing defaultForcing{ 0.0f, 0.0f, cfg.defaultAmbientTempC,
												 cfg.defaultRelativeHumidity };
		forcing_.assign( n, defaultForcing );
		optical_.assign( n, SurfaceLiquidOpticalState{} );
		lastReportedEtch_.assign( n, 0.0f );
		lastReportedStain_.assign( n, 0.0f );

		species_.clear();
		if ( catalog != nullptr && catalog->count() > 0u ) {
			species_.assign( catalog->data(), catalog->data() + catalog->count() );
		} else {
			species_.reserve( engine::physics::thermo::kLiquidSpeciesBuiltinCount );
			for ( uint32_t i = 0u; i < engine::physics::thermo::kLiquidSpeciesBuiltinCount; ++i ) {
				species_.push_back( engine::physics::thermo::makeBuiltinLiquidSpecies( i ) );
			}
		}

		substrates_.clear();
		substrates_.reserve( kSubstrateBuiltinCount );
		for ( uint32_t i = 0u; i < kSubstrateBuiltinCount; ++i ) {
			substrates_.push_back( makeBuiltinPorousSubstrate( i ) );
		}

		active_ = true;
		resolveOpticsCpu();
	}

	void shutdown() noexcept {
		detachFromBus();
		active_ = false;
		stepIndex_ = 0u;
		activeCellBuffer_ = 0u;
		std::vector<SurfaceLiquidCell>().swap( cells_[0] );
		std::vector<SurfaceLiquidCell>().swap( cells_[1] );
		std::vector<SurfaceCellGeometry>().swap( geom_ );
		std::vector<SurfaceCellForcing>().swap( forcing_ );
		std::vector<SurfaceLiquidOpticalState>().swap( optical_ );
		std::vector<engine::physics::thermo::LiquidSpeciesGpu>().swap( species_ );
		std::vector<PorousSubstrateDesc>().swap( substrates_ );
		std::vector<float>().swap( lastReportedEtch_ );
		std::vector<float>().swap( lastReportedStain_ );
	}

	[[nodiscard]] bool isActive() const noexcept { return active_; }
	[[nodiscard]] const SurfaceLiquidFieldConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] SurfaceLiquidFieldConfig& mutableConfig() noexcept { return cfg_; }
	[[nodiscard]] uint32_t dimX() const noexcept { return active_ ? cfg_.gridDimX : 0u; }
	[[nodiscard]] uint32_t dimY() const noexcept { return active_ ? cfg_.gridDimY : 0u; }
	[[nodiscard]] size_t cellCount() const noexcept { return active_ ? cells_[0].size() : 0u; }
	[[nodiscard]] uint32_t stepIndex() const noexcept { return stepIndex_; }
	[[nodiscard]] const SurfacePatchFrame& patchFrame() const noexcept { return frame_; }

	[[nodiscard]] size_t residentCpuBytes() const noexcept {
		if ( !active_ ) {
			return 0u;
		}
		return ( cells_[0].capacity() + cells_[1].capacity() ) * sizeof( SurfaceLiquidCell ) +
			   geom_.capacity() * sizeof( SurfaceCellGeometry ) +
			   forcing_.capacity() * sizeof( SurfaceCellForcing ) +
			   optical_.capacity() * sizeof( SurfaceLiquidOpticalState ) +
			   species_.capacity() * sizeof( engine::physics::thermo::LiquidSpeciesGpu ) +
			   substrates_.capacity() * sizeof( PorousSubstrateDesc ) +
			   ( lastReportedEtch_.capacity() + lastReportedStain_.capacity() ) * sizeof( float );
	}

	[[nodiscard]] std::span<const SurfaceLiquidCell> cells() const noexcept {
		return cells_[activeCellBuffer_];
	}
	[[nodiscard]] std::span<SurfaceLiquidCell> mutableCells() noexcept { return cells_[activeCellBuffer_]; }
	[[nodiscard]] std::span<const SurfaceCellGeometry> geometry() const noexcept { return geom_; }
	[[nodiscard]] std::span<const SurfaceCellForcing> forcing() const noexcept { return forcing_; }
	[[nodiscard]] std::span<const SurfaceLiquidOpticalState> optical() const noexcept { return optical_; }
	[[nodiscard]] std::span<SurfaceLiquidOpticalState> mutableOptical() noexcept { return optical_; }
	[[nodiscard]] std::span<const engine::physics::thermo::LiquidSpeciesGpu> speciesTable() const noexcept {
		return species_;
	}
	[[nodiscard]] std::span<const PorousSubstrateDesc> substrateTable() const noexcept { return substrates_; }

	[[nodiscard]] const SurfaceLiquidCell& cellAt( uint32_t x, uint32_t y ) const noexcept {
		return cells_[activeCellBuffer_][cellIdx( x, y )];
	}

	[[nodiscard]] SurfaceLiquidCell& cellAtMutable( uint32_t x, uint32_t y ) noexcept {
		return cells_[activeCellBuffer_][cellIdx( x, y )];
	}

	[[nodiscard]] const SurfaceLiquidOpticalState& opticalAt( uint32_t x, uint32_t y ) const noexcept {
		return optical_[cellIdx( x, y )];
	}

	[[nodiscard]] uint32_t registerSubstrate( PorousSubstrateDesc desc ) {
		std::string reason;
		if ( !validatePorousSubstrateDesc( desc, &reason ) ) {
			throw std::invalid_argument( "SurfaceLiquidField::registerSubstrate: " + reason );
		}
		if ( substrates_.size() >= 256u ) {
			throw std::length_error( "SurfaceLiquidField::registerSubstrate: exceeds 8-bit substrate index" );
		}
		const uint32_t id = static_cast<uint32_t>( substrates_.size() );
		desc.substrateId = id;
		substrates_.push_back( desc );
		return id;
	}

	void clearCells() noexcept {
		if ( !active_ ) {
			return;
		}
		const SurfaceLiquidCell emptyCell = makeEmptySurfaceLiquidCell();
		std::fill( cells_[0].begin(), cells_[0].end(), emptyCell );
		std::fill( cells_[1].begin(), cells_[1].end(), emptyCell );
		std::fill( lastReportedEtch_.begin(), lastReportedEtch_.end(), 0.0f );
		std::fill( lastReportedStain_.begin(), lastReportedStain_.end(), 0.0f );
		stepIndex_ = 0u;
		activeCellBuffer_ = 0u;
		resolveOpticsCpu();
	}

	// Configures an arbitrary planar 3D patch (flat floor, tilted slope, vertical wall, overhang).
	void configurePlanarSurface( simd_float3 originM, simd_float3 rawTangentU, simd_float3 rawTangentV,
								 uint32_t substrateId, SlfF3 dryAlbedoRgb = SlfF3{ 0.55f, 0.52f, 0.48f },
								 float grainAngleRad = 0.0f ) {
		configurePlanarSurface( originM, rawTangentU, rawTangentV, substrateId, dryAlbedoRgb, grainAngleRad,
								simd_make_float3( 0.f, 0.f, -cfg_.gravityMps2 ) );
	}

	// Explicit world acceleration takes precedence, including a zero vector.
	void configurePlanarSurface( simd_float3 originM, simd_float3 rawTangentU, simd_float3 rawTangentV,
								 uint32_t substrateId, SlfF3 dryAlbedoRgb, float grainAngleRad,
								 simd_float3 worldGravityMps2 ) {
		if ( !active_ ) {
			return;
		}
		const float lenU = simd_length( rawTangentU );
		if ( lenU <= 1.0e-6f ) {
			throw std::invalid_argument( "SurfaceLiquidField::configurePlanarSurface: degenerate tangentU" );
		}
		const simd_float3 tU = rawTangentU / lenU;
		const simd_float3 orthV = rawTangentV - tU * simd_dot( rawTangentV, tU );
		const float lenV = simd_length( orthV );
		if ( lenV <= 1.0e-6f ) {
			throw std::invalid_argument( "SurfaceLiquidField::configurePlanarSurface: degenerate tangentV" );
		}
		const simd_float3 tV = orthV / lenV;
		const simd_float3 nrm = simd_normalize( simd_cross( tU, tV ) );

		frame_.originM = originM;
		frame_.tangentU = tU;
		frame_.tangentV = tV;
		frame_.normal = nrm;

		const float gTanU = simd_dot( worldGravityMps2, tU );
		const float gTanV = simd_dot( worldGravityMps2, tV );
		const float gNorm = simd_dot( worldGravityMps2, nrm );
		const uint32_t gFlags = kSlfGeomActive | ( gNorm > 0.1f ? kSlfGeomCeiling : 0u );

		const SurfaceCellGeometry g = makeSurfaceCellGeometry( dryAlbedoRgb, substrateId, gTanU, gTanV, gNorm,
															   grainAngleRad, 0.0f, 1.0f, gFlags );
		std::fill( geom_.begin(), geom_.end(), g );
	}

	void setCellGeometry( uint32_t x, uint32_t y, SurfaceCellGeometry g ) noexcept {
		if ( active_ && x < cfg_.gridDimX && y < cfg_.gridDimY ) {
			geom_[cellIdx( x, y )] = g;
		}
	}

	void setUniformForcing( float windTanUMps, float windTanVMps, float tempC,
							float relativeHumidity01 ) noexcept {
		if ( !active_ ) {
			return;
		}
		const SurfaceCellForcing f{
			slf_detail::sFiniteOr( windTanUMps, 0.0f ),
			slf_detail::sFiniteOr( windTanVMps, 0.0f ),
			slf_detail::sClamp( slf_detail::sFiniteOr( tempC, cfg_.defaultAmbientTempC ), -50.0f, 250.0f ),
			slf_detail::sSaturate( slf_detail::sFiniteOr( relativeHumidity01, cfg_.defaultRelativeHumidity ) ),
		};
		std::fill( forcing_.begin(), forcing_.end(), f );
	}

	void setCellForcing( uint32_t x, uint32_t y, SurfaceCellForcing f ) noexcept {
		if ( active_ && x < cfg_.gridDimX && y < cfg_.gridDimY ) {
			forcing_[cellIdx( x, y )] = f;
		}
	}

	// Deposits liquid onto cell (x, y) with exact mass-weighted age and two-species coexistence.
	// Pass soluteConc01 < 0 to auto-populate from species chromophore load.
	void depositCell( uint32_t x, uint32_t y, uint32_t speciesId, float thicknessM, float soluteConc01 = -1.0f,
					  float ageSec = 0.0f ) noexcept {
		if ( !active_ || x >= cfg_.gridDimX || y >= cfg_.gridDimY || thicknessM <= 0.0f ||
			 !std::isfinite( thicknessM ) || speciesId >= species_.size() ) {
			return;
		}
		SurfaceLiquidCell& c = cells_[activeCellBuffer_][cellIdx( x, y )];
		const float oldMass = std::max( 0.0f, c.hFilmM + c.hSubM );
		const float addMass = thicknessM;
		const float newMass = oldMass + addMass;
		const float addAge = std::max( 0.0f, slf_detail::sFiniteOr( ageSec, 0.0f ) );

		const engine::physics::thermo::LiquidSpeciesGpu sp = fetchSpecies( speciesId );
		const float conc = ( soluteConc01 < 0.0f )
							   ? engine::physics::thermo::speciesChromophoreLoad( sp )
							   : std::clamp( slf_detail::sFiniteOr( soluteConc01, 0.0f ), 0.0f, 3.0f );

		c.hFilmM += addMass;
		c.soluteMassM += conc * addMass;
		c.ageSec = ( newMass > 1.0e-12f ) ? ( ( c.ageSec * oldMass + addAge * addMass ) / newMass ) : addAge;
		const float existingStainM = cellStainDeposit( c ) / std::max( cfg_.soluteToStainOpticalScale, 1.0f );
		const float prevSpeciesWeight = ( oldMass > 1.0e-12f ) ? oldMass : existingStainM;
		const uint32_t addPack = packCellSpecies( speciesId, kSurfaceLiquidSpeciesNone, 0.0f );
		c.speciesPack = mergeSpeciesPack( c.speciesPack, prevSpeciesWeight, addPack, addMass );
		if ( c.ageSec > 0.0f && ( sp.flags & engine::physics::thermo::kLiquidFlagCoagulates ) != 0u ) {
			const auto aged = engine::physics::thermo::evalSpeciesAgeOptics(
				sp, c.ageSec, cfg_.defaultAmbientTempC, cfg_.defaultRelativeHumidity, 1.0f );
			const float curCrust = cellCrustProgress( c );
			if ( aged.gelFrac01 > curCrust ) {
				packCellResidues( c, cellStainDeposit( c ), aged.gelFrac01, cellAcidEtch01( c ) );
			}
		}
	}

	void depositCircle( float centerX, float centerY, float radiusCells, uint32_t speciesId, float thicknessM,
						float soluteConc01 = -1.0f, float ageSec = 0.0f ) noexcept {
		if ( !active_ || cfg_.gridDimX == 0u || cfg_.gridDimY == 0u || !std::isfinite( centerX ) ||
			 !std::isfinite( centerY ) || !std::isfinite( radiusCells ) || !std::isfinite( thicknessM ) ||
			 radiusCells < 0.0f || thicknessM <= 0.0f ) {
			return;
		}
		if ( centerX + radiusCells < 0.0f || centerY + radiusCells < 0.0f ||
			 centerX - radiusCells >= static_cast<float>( cfg_.gridDimX ) ||
			 centerY - radiusCells >= static_cast<float>( cfg_.gridDimY ) ) {
			return;
		}
		const float maxX = static_cast<float>( cfg_.gridDimX - 1u );
		const float maxY = static_cast<float>( cfg_.gridDimY - 1u );
		const float r2 = radiusCells * radiusCells;
		const uint32_t x0 =
			static_cast<uint32_t>( std::clamp( std::floor( centerX - radiusCells ), 0.0f, maxX ) );
		const uint32_t x1 =
			static_cast<uint32_t>( std::clamp( std::ceil( centerX + radiusCells ), 0.0f, maxX ) );
		const uint32_t y0 =
			static_cast<uint32_t>( std::clamp( std::floor( centerY - radiusCells ), 0.0f, maxY ) );
		const uint32_t y1 =
			static_cast<uint32_t>( std::clamp( std::ceil( centerY + radiusCells ), 0.0f, maxY ) );

		for ( uint32_t y = y0; y <= y1; ++y ) {
			for ( uint32_t x = x0; x <= x1; ++x ) {
				const float dx = static_cast<float>( x ) - centerX;
				const float dy = static_cast<float>( y ) - centerY;
				if ( dx * dx + dy * dy <= r2 + 1.0e-5f ) {
					depositCell( x, y, speciesId, thicknessM, soluteConc01, ageSec );
				}
			}
		}
	}

	// ------------------------------------------------------------------------
	// PhysicalFieldBus Publisher & Subscriber Hooks (Zero Steady-State Allocs)
	// ------------------------------------------------------------------------

	[[nodiscard]] bool attachToBus( engine::core::fields::PhysicalFieldBus& bus ) noexcept {
		detachFromBus();
		if ( !active_ || !bus.surfaceLiquid().isEnabled() ) {
			return false;
		}
		const engine::core::fields::ProducerHandle h =
			bus.surfaceLiquid().registerProducer( &SurfaceLiquidField::busSampleCallback, this );
		if ( h == engine::core::fields::kInvalidProducerHandle ) {
			return false;
		}
		attachedBus_ = &bus;
		busProducerHandle_ = h;
		return true;
	}

	void detachFromBus() noexcept {
		if ( attachedBus_ != nullptr && busProducerHandle_ != engine::core::fields::kInvalidProducerHandle ) {
			(void)attachedBus_->surfaceLiquid().unregisterProducer( busProducerHandle_ );
		}
		attachedBus_ = nullptr;
		busProducerHandle_ = engine::core::fields::kInvalidProducerHandle;
	}

	[[nodiscard]] bool isAttachedToBus() const noexcept {
		return attachedBus_ != nullptr && busProducerHandle_ != engine::core::fields::kInvalidProducerHandle;
	}

	// Samples VelocityAndPressurePort (wind/blast shear) and ThermalAndPhasePort (temp/RH) into forcing_.
	void syncForcingFromBus( const engine::core::fields::PhysicalFieldBus& bus ) noexcept {
		if ( !active_ ) {
			return;
		}
		const bool hasWind = bus.velocityPressure().hasProducers();
		const bool hasThermal = bus.thermalPhase().hasProducers();
		if ( !hasWind && !hasThermal ) {
			return;
		}
		for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
				const size_t idx = cellIdx( x, y );
				const simd_float3 wp = frame_.cellWorldPosition( x, y, cfg_.cellSizeM );
				SurfaceCellForcing& f = forcing_[idx];
				if ( hasWind ) {
					const engine::core::fields::VelocityPressureSample vp =
						bus.velocityPressure().sampleVelocityPressure( wp );
					const simd_float3 vel = simd_make_float3( vp.velX, vp.velY, vp.velZ );
					f.windTanUMps = slf_detail::sFiniteOr( simd_dot( vel, frame_.tangentU ), 0.0f );
					f.windTanVMps = slf_detail::sFiniteOr( simd_dot( vel, frame_.tangentV ), 0.0f );
				}
				if ( hasThermal ) {
					const engine::core::fields::ThermalSample th = bus.thermalPhase().sampleThermal( wp );
					f.tempC = slf_detail::sClamp(
						slf_detail::sFiniteOr( th.temperatureK - kSlfZeroCelsiusK, cfg_.defaultAmbientTempC ),
						-50.0f, 250.0f );
					f.relativeHumidity01 = slf_detail::sSaturate(
						slf_detail::sFiniteOr( th.relativeHumidity01, cfg_.defaultRelativeHumidity ) );
				}
			}
		}
	}

	// Drains SurfaceDepositEventGpu events from PhysicalFieldBus with 0 heap allocations.
	uint32_t ingestBusDeposits( engine::core::fields::PhysicalFieldBus& bus ) noexcept {
		if ( !active_ || !bus.surfaceLiquid().isEnabled() ) {
			return 0u;
		}
		const float cellAreaM2 = cfg_.cellSizeM * cfg_.cellSizeM;
		if ( cellAreaM2 <= 0.0f ) {
			return 0u;
		}
		uint32_t applied = 0u;
		(void)bus.surfaceLiquid().forEachSurfaceDeposit(
			[&]( const engine::core::fields::SurfaceDepositEventGpu& ev ) noexcept {
				const simd_float3 wp = simd_make_float3( ev.worldX, ev.worldY, ev.worldZ );
				uint32_t cx = 0u;
				uint32_t cy = 0u;
				if ( !frame_.worldToCell( wp, cfg_.gridDimX, cfg_.gridDimY, cfg_.cellSizeM, cx, cy ) ) {
					return;
				}
				if ( !std::isfinite( ev.volumeMl ) || ev.volumeMl <= 0.0f ) {
					return;
				}
				const uint32_t busSp = engine::core::fields::unpackDepositSpeciesId( ev.speciesAndFlags );
				const uint32_t thermoSp = fromBusLiquidSpeciesId( busSp );
				if ( thermoSp == kSurfaceLiquidSpeciesNone || thermoSp >= species_.size() ) {
					return;
				}
				const float volumeM3 = ev.volumeMl * 1.0e-6f;
				const float dhM = volumeM3 / cellAreaM2;
				const float conc = ( ev.soluteConcentration01 > 0.0f ) ? ev.soluteConcentration01 : -1.0f;
				depositCell( cx, cy, thermoSp, dhM, conc, 0.0f );
				++applied;
			} );
		return applied;
	}

	// Emits irreversible acid-etch and permanent-stain deltas to PorousSubstratePort feedback receivers.
	uint32_t emitBusSubstrateFeedback( const engine::core::fields::PhysicalFieldBus& bus ) noexcept {
		if ( !active_ || !bus.porousSubstrate().hasFeedbackReceivers() ) {
			return 0u;
		}
		uint32_t emitted = 0u;
		const auto& cur = cells_[activeCellBuffer_];
		for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
				const size_t idx = cellIdx( x, y );
				const float etchNow = cellAcidEtch01( cur[idx] );
				const float stainNow = cellStainDeposit( cur[idx] );
				const float dEtch = std::max( 0.0f, etchNow - lastReportedEtch_[idx] );
				const float dStain = std::max( 0.0f, stainNow - lastReportedStain_[idx] );
				if ( dEtch > 1.0e-5f || dStain > 1.0e-4f ) {
					lastReportedEtch_[idx] = etchNow;
					lastReportedStain_[idx] = stainNow;
					(void)bus.porousSubstrate().applySurfaceFeedback(
						frame_.cellWorldPosition( x, y, cfg_.cellSizeM ), dEtch, 0.0f, dStain );
					++emitted;
				}
			}
		}
		return emitted;
	}

	// World-space query feeding PhysicalFieldBus::SurfaceDepositAndLiquidPort consumers.
	[[nodiscard]] bool
	sampleSurfaceLiquidWorld( simd_float3 worldPosM,
							  engine::core::fields::SurfaceLiquidSample& outSample ) const noexcept {
		namespace thermo = engine::physics::thermo;
		namespace fields = engine::core::fields;
		if ( !active_ ) {
			return false;
		}
		uint32_t cx = 0u;
		uint32_t cy = 0u;
		if ( !frame_.worldToCell( worldPosM, cfg_.gridDimX, cfg_.gridDimY, cfg_.cellSizeM, cx, cy ) ) {
			return false;
		}
		const size_t idx = cellIdx( cx, cy );
		const SurfaceLiquidCell c = cells_[activeCellBuffer_][idx];
		const SurfaceCellGeometry g = geom_[idx];
		const SurfaceCellForcing f = forcing_[idx];
		const SurfaceLiquidOpticalState opt = optical_[idx];
		const PorousSubstrateDesc sub = fetchSubstrate( geomSubstrateId( g ) );

		const uint32_t primId = cellPrimarySpecies( c );
		const uint32_t secId = cellSecondarySpecies( c );
		const bool hasPrimary = ( primId != kSurfaceLiquidSpeciesNone && primId < species_.size() );
		const float stain = cellStainDeposit( c );
		const float crust = cellCrustProgress( c );
		const float etch = cellAcidEtch01( c );

		const float phi = sub.porosity01 * geomPorosityScale( g ) * ( 1.0f - sub.coatingBarrier01 );
		const float hSubCap = phi * sub.maxPenetrationDepthM;
		const float poreSat = ( hSubCap > 1.0e-6f ) ? slf_detail::sSaturate( c.hSubM / hSubCap ) : 0.0f;
		const float zPenM = ( phi > 1.0e-4f ) ? ( c.hSubM / phi ) : 0.0f;

		outSample = fields::SurfaceLiquidSample{};
		outSample.filmThicknessMm = c.hFilmM * 1000.0f;
		outSample.poreSaturation01 = poreSat;
		outSample.seepageDepthMm = zPenM * 1000.0f;
		outSample.ageSec = c.ageSec;
		outSample.frictionMultiplier = opt.frictionMultiplier;
		outSample.acousticAbsorptionShift = -0.20f * poreSat + 0.12f * crust;
		outSample.primarySpeciesId = hasPrimary ? toBusLiquidSpeciesId( primId ) : fields::kLiquidSpeciesNone;
		outSample.secondarySpeciesId = ( secId != kSurfaceLiquidSpeciesNone && secId < species_.size() )
										   ? toBusLiquidSpeciesId( secId )
										   : fields::kLiquidSpeciesNone;
		outSample.speciesMixFrac =
			( outSample.secondarySpeciesId != fields::kLiquidSpeciesNone ) ? cellSecondaryFrac( c ) : 0.0f;

		const SlfF3 dryAlb = geomDryAlbedo( g );
		const float lumaDry = 0.2126f * dryAlb.x + 0.7152f * dryAlb.y + 0.0722f * dryAlb.z;
		const float lumaNow = 0.2126f * opt.albedoR + 0.7152f * opt.albedoG + 0.0722f * opt.albedoB;
		outSample.visualTrailContrast01 =
			slf_detail::sSaturate( std::fabs( lumaDry - lumaNow ) * 2.5f + stain * 0.35f + etch * 0.40f );

		uint32_t sFlags = fields::kSurfFlagNone;
		if ( c.hFilmM >= 0.0005f ) {
			sFlags |= fields::kSurfFlagStandingPuddle;
		}
		if ( hasPrimary ) {
			const thermo::LiquidSpeciesGpu sp = fetchSpecies( primId );
			const float volRaw = slf_detail::sSaturate(
				( sp.volatilityScale * 0.45f +
				  ( ( sp.flags & thermo::kLiquidFlagHemoglobinAging ) != 0u ? 0.65f : 0.0f ) +
				  ( ( sp.flags & thermo::kLiquidFlagHydrophobicOil ) != 0u ? 0.55f : 0.0f ) +
				  ( ( sp.flags & thermo::kLiquidFlagCorrosiveEtch ) != 0u ? 0.70f : 0.0f ) ) *
				slf_detail::sSaturate( ( c.hFilmM + c.hSubM ) * 2000.0f + stain * 0.4f ) );
			outSample.scentVolatility01 = volRaw;

			if ( ( sp.flags & thermo::kLiquidFlagCoagulates ) != 0u && crust >= 0.65f ) {
				sFlags |= fields::kSurfFlagCoagulated;
			}
			if ( ( sp.flags & thermo::kLiquidFlagEfflorescent ) != 0u && crust >= 0.35f ) {
				sFlags |= fields::kSurfFlagEfflorescent;
			}
			if ( ( sp.flags & thermo::kLiquidFlagDesiccationCracks ) != 0u && crust >= 0.40f ) {
				sFlags |= fields::kSurfFlagCracked;
			}
			if ( ( sp.flags & thermo::kLiquidFlagHydrophobicOil ) != 0u &&
				 ( sp.flags & thermo::kLiquidFlagCoagulates ) == 0u ) {
				sFlags |= fields::kSurfFlagFlammableOil;
			}
			if ( ( sp.flags & thermo::kLiquidFlagCorrosiveEtch ) != 0u ) {
				sFlags |= fields::kSurfFlagCorrosive;
			}
			if ( ( sp.flags & thermo::kLiquidFlagCoagulates ) != 0u &&
				 ( sp.flags & thermo::kLiquidFlagHydrophobicOil ) != 0u ) {
				sFlags |= fields::kSurfFlagStickyResin;
			}
			if ( ( sp.flags & thermo::kLiquidFlagDesiccationCracks ) != 0u && c.hFilmM > 5.0e-5f &&
				 ( sp.flags & thermo::kLiquidFlagHemoglobinAging ) == 0u ) {
				sFlags |= fields::kSurfFlagSlurryMud;
			}
			if ( f.tempC + kSlfZeroCelsiusK < sp.freezingTempK && ( c.hFilmM > 1.0e-6f || poreSat > 0.1f ) ) {
				sFlags |= fields::kSurfFlagFrozenIce;
			}
		}
		outSample.surfaceFlags = sFlags;
		return true;
	}

	// ------------------------------------------------------------------------
	// Pure C++20 4-Pass Reference Solver (Single-Source Parity with Metal 3.1)
	// ------------------------------------------------------------------------

	void stepTransportCpu( float dtS ) noexcept {
		if ( !active_ || dtS <= 0.0f ) {
			return;
		}
		const auto& src = cells_[activeCellBuffer_];
		auto& dst = cells_[1u - activeCellBuffer_];
		const SurfaceLiquidSimParams p =
			makeSurfaceLiquidSimParams( cfg_, static_cast<uint32_t>( species_.size() ),
										static_cast<uint32_t>( substrates_.size() ), dtS, stepIndex_ );

		if ( ( p.featureFlags & kSlfFeatureRivuletTransport ) == 0u ) {
			std::copy( src.begin(), src.end(), dst.begin() );
			activeCellBuffer_ = 1u - activeCellBuffer_;
			return;
		}

		for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
				const size_t idx = cellIdx( x, y );
				const SurfaceLiquidCell cC = src[idx];
				const SurfaceCellGeometry gC = geom_[idx];
				const SurfaceCellForcing fC = forcing_[idx];
				const auto spC = fetchSpecies( cellPrimarySpecies( cC ) );
				const auto subC = fetchSubstrate( geomSubstrateId( gC ) );

				ThinFilmFaceFlux fW{ 0.0f, 0.0f, 0.0f };
				ThinFilmFaceFlux fE{ 0.0f, 0.0f, 0.0f };
				ThinFilmFaceFlux fS{ 0.0f, 0.0f, 0.0f };
				ThinFilmFaceFlux fN{ 0.0f, 0.0f, 0.0f };

				SurfaceLiquidCell cW = cC;
				SurfaceLiquidCell cE = cC;
				SurfaceLiquidCell cS = cC;
				SurfaceLiquidCell cN = cC;

				if ( x > 0u ) {
					const size_t iW = cellIdx( x - 1u, y );
					cW = src[iW];
					const SurfaceCellGeometry gW = geom_[iW];
					fW = computeThinFilmFaceFlux( cW, cC, gW, gC, forcing_[iW], fC,
												  fetchSpecies( cellPrimarySpecies( cW ) ), spC,
												  fetchSubstrate( geomSubstrateId( gW ) ), subC, 0u, p );
				}
				if ( x + 1u < cfg_.gridDimX ) {
					const size_t iE = cellIdx( x + 1u, y );
					cE = src[iE];
					const SurfaceCellGeometry gE = geom_[iE];
					fE = computeThinFilmFaceFlux( cC, cE, gC, gE, fC, forcing_[iE], spC,
												  fetchSpecies( cellPrimarySpecies( cE ) ), subC,
												  fetchSubstrate( geomSubstrateId( gE ) ), 0u, p );
				}
				if ( y > 0u ) {
					const size_t iS = cellIdx( x, y - 1u );
					cS = src[iS];
					const SurfaceCellGeometry gS = geom_[iS];
					fS = computeThinFilmFaceFlux( cS, cC, gS, gC, forcing_[iS], fC,
												  fetchSpecies( cellPrimarySpecies( cS ) ), spC,
												  fetchSubstrate( geomSubstrateId( gS ) ), subC, 1u, p );
				}
				if ( y + 1u < cfg_.gridDimY ) {
					const size_t iN = cellIdx( x, y + 1u );
					cN = src[iN];
					const SurfaceCellGeometry gN = geom_[iN];
					fN = computeThinFilmFaceFlux( cC, cN, gC, gN, fC, forcing_[iN], spC,
												  fetchSpecies( cellPrimarySpecies( cN ) ), subC,
												  fetchSubstrate( geomSubstrateId( gN ) ), 1u, p );
				}

				const float netVol = ( fW.volM - fE.volM ) + ( fS.volM - fN.volM );
				const float netSol = ( fW.soluteM - fE.soluteM ) + ( fS.soluteM - fN.soluteM );

				const float inW = std::max( fW.volM, 0.0f );
				const float outW = std::max( -fW.volM, 0.0f );
				const float inE = std::max( -fE.volM, 0.0f );
				const float outE = std::max( fE.volM, 0.0f );
				const float inS = std::max( fS.volM, 0.0f );
				const float outS = std::max( -fS.volM, 0.0f );
				const float inN = std::max( -fN.volM, 0.0f );
				const float outN = std::max( fN.volM, 0.0f );

				const float volIn = inW + inE + inS + inN;
				const float volOut = outW + outE + outS + outN;
				const float remainMass = std::max( 0.0f, ( cC.hFilmM - volOut ) + cC.hSubM );
				const float hFilmNew = std::max( 0.0f, cC.hFilmM + netVol );
				const float solNew = std::max( 0.0f, cC.soluteMassM + netSol );
				const float totalNew = hFilmNew + cC.hSubM;

				const float ageMomIn = inW * cW.ageSec + inE * cE.ageSec + inS * cS.ageSec + inN * cN.ageSec;
				float ageNew = cC.ageSec;
				if ( totalNew > 1.0e-10f ) {
					ageNew = ( cC.ageSec * remainMass + ageMomIn ) / std::max( remainMass + volIn, 1.0e-10f );
				}

				uint32_t spPack = cC.speciesPack;
				float massAcc = remainMass;
				if ( inW > 1.0e-12f ) {
					spPack = mergeSpeciesPack( spPack, massAcc, cW.speciesPack, inW );
					massAcc += inW;
				}
				if ( inE > 1.0e-12f ) {
					spPack = mergeSpeciesPack( spPack, massAcc, cE.speciesPack, inE );
					massAcc += inE;
				}
				if ( inS > 1.0e-12f ) {
					spPack = mergeSpeciesPack( spPack, massAcc, cS.speciesPack, inS );
					massAcc += inS;
				}
				if ( inN > 1.0e-12f ) {
					spPack = mergeSpeciesPack( spPack, massAcc, cN.speciesPack, inN );
				}

				float vxAcc = 0.0f;
				float vxW = 0.0f;
				if ( std::fabs( fW.velMps ) > 0.0f ) {
					vxAcc += fW.velMps;
					vxW += 1.0f;
				}
				if ( std::fabs( fE.velMps ) > 0.0f ) {
					vxAcc += fE.velMps;
					vxW += 1.0f;
				}
				float vyAcc = 0.0f;
				float vyW = 0.0f;
				if ( std::fabs( fS.velMps ) > 0.0f ) {
					vyAcc += fS.velMps;
					vyW += 1.0f;
				}
				if ( std::fabs( fN.velMps ) > 0.0f ) {
					vyAcc += fN.velMps;
					vyW += 1.0f;
				}
				const float newVx = ( hFilmNew > kSlfMinActiveDepthM && vxW > 0.0f ) ? ( vxAcc / vxW ) : 0.0f;
				const float newVy = ( hFilmNew > kSlfMinActiveDepthM && vyW > 0.0f ) ? ( vyAcc / vyW ) : 0.0f;

				SurfaceLiquidCell out = cC;
				out.hFilmM = hFilmNew;
				out.ageSec = ageNew;
				out.soluteMassM = solNew;
				out.speciesPack = spPack;
				out.velPack = packCellVelocity( newVx, newVy );
				dst[idx] = out;
			}
		}
		activeCellBuffer_ = 1u - activeCellBuffer_;
	}

	void stepSeepageCpu( float dtS ) noexcept {
		if ( !active_ || dtS <= 0.0f ) {
			return;
		}
		const auto& src = cells_[activeCellBuffer_];
		auto& dst = cells_[1u - activeCellBuffer_];
		const SurfaceLiquidSimParams p =
			makeSurfaceLiquidSimParams( cfg_, static_cast<uint32_t>( species_.size() ),
										static_cast<uint32_t>( substrates_.size() ), dtS, stepIndex_ );

		if ( ( p.featureFlags & kSlfFeaturePorousSeepage ) == 0u ) {
			std::copy( src.begin(), src.end(), dst.begin() );
			activeCellBuffer_ = 1u - activeCellBuffer_;
			return;
		}

		for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
				const size_t idx = cellIdx( x, y );
				const SurfaceLiquidCell cC = src[idx];
				const SurfaceCellGeometry gC = geom_[idx];
				const SurfaceCellForcing fC = forcing_[idx];
				const auto spC = fetchSpecies( cellPrimarySpecies( cC ) );
				const auto subC = fetchSubstrate( geomSubstrateId( gC ) );

				const float dhImb = computeVerticalImbibitionM( cC, gC, fC, spC, subC, p );

				PorousWickFaceFlux fW{ 0.0f, 0.0f };
				PorousWickFaceFlux fE{ 0.0f, 0.0f };
				PorousWickFaceFlux fS{ 0.0f, 0.0f };
				PorousWickFaceFlux fN{ 0.0f, 0.0f };

				SurfaceLiquidCell cW = cC;
				SurfaceLiquidCell cE = cC;
				SurfaceLiquidCell cS = cC;
				SurfaceLiquidCell cN = cC;

				if ( x > 0u ) {
					const size_t iW = cellIdx( x - 1u, y );
					cW = src[iW];
					const SurfaceCellGeometry gW = geom_[iW];
					fW = computePorousWickFaceFlux( cW, cC, gW, gC, forcing_[iW], fC,
													fetchSpecies( cellPrimarySpecies( cW ) ), spC,
													fetchSubstrate( geomSubstrateId( gW ) ), subC, 0u, p );
				}
				if ( x + 1u < cfg_.gridDimX ) {
					const size_t iE = cellIdx( x + 1u, y );
					cE = src[iE];
					const SurfaceCellGeometry gE = geom_[iE];
					fE = computePorousWickFaceFlux( cC, cE, gC, gE, fC, forcing_[iE], spC,
													fetchSpecies( cellPrimarySpecies( cE ) ), subC,
													fetchSubstrate( geomSubstrateId( gE ) ), 0u, p );
				}
				if ( y > 0u ) {
					const size_t iS = cellIdx( x, y - 1u );
					cS = src[iS];
					const SurfaceCellGeometry gS = geom_[iS];
					fS = computePorousWickFaceFlux( cS, cC, gS, gC, forcing_[iS], fC,
													fetchSpecies( cellPrimarySpecies( cS ) ), spC,
													fetchSubstrate( geomSubstrateId( gS ) ), subC, 1u, p );
				}
				if ( y + 1u < cfg_.gridDimY ) {
					const size_t iN = cellIdx( x, y + 1u );
					cN = src[iN];
					const SurfaceCellGeometry gN = geom_[iN];
					fN = computePorousWickFaceFlux( cC, cN, gC, gN, fC, forcing_[iN], spC,
													fetchSpecies( cellPrimarySpecies( cN ) ), subC,
													fetchSubstrate( geomSubstrateId( gN ) ), 1u, p );
				}

				const float netSub = ( fW.volM - fE.volM ) + ( fS.volM - fN.volM );
				const float netSol = ( fW.soluteM - fE.soluteM ) + ( fS.soluteM - fN.soluteM );

				const float inW = std::max( fW.volM, 0.0f );
				const float outW = std::max( -fW.volM, 0.0f );
				const float inE = std::max( -fE.volM, 0.0f );
				const float outE = std::max( fE.volM, 0.0f );
				const float inS = std::max( fS.volM, 0.0f );
				const float outS = std::max( -fS.volM, 0.0f );
				const float inN = std::max( -fN.volM, 0.0f );
				const float outN = std::max( fN.volM, 0.0f );

				const float volIn = inW + inE + inS + inN;
				const float volOut = outW + outE + outS + outN;
				const float hFilmNew = std::max( 0.0f, cC.hFilmM - dhImb );
				const float hSubNew = std::max( 0.0f, cC.hSubM + dhImb + netSub );
				const float solNew = std::max( 0.0f, cC.soluteMassM + netSol );

				const float remainMass = std::max( 0.0f, cC.hFilmM + ( cC.hSubM - volOut ) );
				const float totalNew = hFilmNew + hSubNew;
				const float ageMomIn = inW * cW.ageSec + inE * cE.ageSec + inS * cS.ageSec + inN * cN.ageSec;
				float ageNew = cC.ageSec;
				if ( totalNew > 1.0e-10f ) {
					ageNew = ( cC.ageSec * remainMass + ageMomIn ) / std::max( remainMass + volIn, 1.0e-10f );
				}

				uint32_t spPack = cC.speciesPack;
				float massAcc = remainMass;
				if ( inW > 1.0e-12f ) {
					spPack = mergeSpeciesPack( spPack, massAcc, cW.speciesPack, inW );
					massAcc += inW;
				}
				if ( inE > 1.0e-12f ) {
					spPack = mergeSpeciesPack( spPack, massAcc, cE.speciesPack, inE );
					massAcc += inE;
				}
				if ( inS > 1.0e-12f ) {
					spPack = mergeSpeciesPack( spPack, massAcc, cS.speciesPack, inS );
					massAcc += inS;
				}
				if ( inN > 1.0e-12f ) {
					spPack = mergeSpeciesPack( spPack, massAcc, cN.speciesPack, inN );
				}

				SurfaceLiquidCell out = cC;
				out.hFilmM = hFilmNew;
				out.hSubM = hSubNew;
				out.ageSec = ageNew;
				out.soluteMassM = solNew;
				out.speciesPack = spPack;
				dst[idx] = out;
			}
		}
		activeCellBuffer_ = 1u - activeCellBuffer_;
	}

	void stepDryAgeCpu( float dtS ) noexcept {
		if ( !active_ || dtS <= 0.0f ) {
			return;
		}
		const auto& src = cells_[activeCellBuffer_];
		auto& dst = cells_[1u - activeCellBuffer_];
		const SurfaceLiquidSimParams p =
			makeSurfaceLiquidSimParams( cfg_, static_cast<uint32_t>( species_.size() ),
										static_cast<uint32_t>( substrates_.size() ), dtS, stepIndex_ );

		for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
				const size_t idx = cellIdx( x, y );
				const SurfaceLiquidCell cC = src[idx];
				const SurfaceCellGeometry gC = geom_[idx];
				const SurfaceCellForcing fC = forcing_[idx];
				const uint32_t primId = cellPrimarySpecies( cC );
				const bool hasPrimary = ( primId != kSurfaceLiquidSpeciesNone && primId < species_.size() );
				const auto spC = fetchSpecies( primId );
				const auto subC = fetchSubstrate( geomSubstrateId( gC ) );

				const float dryC = dryNeighborFracCpu( x, y, src );
				const float windC =
					std::sqrt( fC.windTanUMps * fC.windTanUMps + fC.windTanVMps * fC.windTanVMps );
				const float evapC =
					( ( p.featureFlags & kSlfFeatureEvapAndAging ) != 0u && hasPrimary )
						? evalSpeciesEvapRateMps( spC, fC.tempC, fC.relativeHumidity01, windC, p )
						: 0.0f;

				CoffeeRingFaceFlux crW{ 0.0f, 0.0f };
				CoffeeRingFaceFlux crE{ 0.0f, 0.0f };
				CoffeeRingFaceFlux crS{ 0.0f, 0.0f };
				CoffeeRingFaceFlux crN{ 0.0f, 0.0f };

				SurfaceLiquidCell cW = cC;
				SurfaceLiquidCell cE = cC;
				SurfaceLiquidCell cS = cC;
				SurfaceLiquidCell cN = cC;

				if ( ( p.featureFlags & kSlfFeatureCoffeeRing ) != 0u &&
					 ( p.featureFlags & kSlfFeatureEvapAndAging ) != 0u ) {
					if ( x > 0u ) {
						const size_t iW = cellIdx( x - 1u, y );
						cW = src[iW];
						const SurfaceCellForcing forW = forcing_[iW];
						const uint32_t idW = cellPrimarySpecies( cW );
						const auto spW = fetchSpecies( idW );
						const float wW = std::sqrt( forW.windTanUMps * forW.windTanUMps +
													forW.windTanVMps * forW.windTanVMps );
						const float eW =
							( idW != kSurfaceLiquidSpeciesNone && idW < species_.size() )
								? evalSpeciesEvapRateMps( spW, forW.tempC, forW.relativeHumidity01, wW, p )
								: 0.0f;
						crW = computeCoffeeRingFaceFlux( cW, cC, dryNeighborFracCpu( x - 1u, y, src ), dryC, eW,
														 evapC, spW, spC, p );
					}
					if ( x + 1u < cfg_.gridDimX ) {
						const size_t iE = cellIdx( x + 1u, y );
						cE = src[iE];
						const SurfaceCellForcing forE = forcing_[iE];
						const uint32_t idE = cellPrimarySpecies( cE );
						const auto spE = fetchSpecies( idE );
						const float wE = std::sqrt( forE.windTanUMps * forE.windTanUMps +
													forE.windTanVMps * forE.windTanVMps );
						const float eE =
							( idE != kSurfaceLiquidSpeciesNone && idE < species_.size() )
								? evalSpeciesEvapRateMps( spE, forE.tempC, forE.relativeHumidity01, wE, p )
								: 0.0f;
						crE = computeCoffeeRingFaceFlux( cC, cE, dryC, dryNeighborFracCpu( x + 1u, y, src ),
														 evapC, eE, spC, spE, p );
					}
					if ( y > 0u ) {
						const size_t iS = cellIdx( x, y - 1u );
						cS = src[iS];
						const SurfaceCellForcing forS = forcing_[iS];
						const uint32_t idS = cellPrimarySpecies( cS );
						const auto spS = fetchSpecies( idS );
						const float wS = std::sqrt( forS.windTanUMps * forS.windTanUMps +
													forS.windTanVMps * forS.windTanVMps );
						const float eS =
							( idS != kSurfaceLiquidSpeciesNone && idS < species_.size() )
								? evalSpeciesEvapRateMps( spS, forS.tempC, forS.relativeHumidity01, wS, p )
								: 0.0f;
						crS = computeCoffeeRingFaceFlux( cS, cC, dryNeighborFracCpu( x, y - 1u, src ), dryC, eS,
														 evapC, spS, spC, p );
					}
					if ( y + 1u < cfg_.gridDimY ) {
						const size_t iN = cellIdx( x, y + 1u );
						cN = src[iN];
						const SurfaceCellForcing forN = forcing_[iN];
						const uint32_t idN = cellPrimarySpecies( cN );
						const auto spN = fetchSpecies( idN );
						const float wN = std::sqrt( forN.windTanUMps * forN.windTanUMps +
													forN.windTanVMps * forN.windTanVMps );
						const float eN =
							( idN != kSurfaceLiquidSpeciesNone && idN < species_.size() )
								? evalSpeciesEvapRateMps( spN, forN.tempC, forN.relativeHumidity01, wN, p )
								: 0.0f;
						crN = computeCoffeeRingFaceFlux( cC, cN, dryC, dryNeighborFracCpu( x, y + 1u, src ),
														 evapC, eN, spC, spN, p );
					}
				}

				const float netFilm = ( crW.volM - crE.volM ) + ( crS.volM - crN.volM );
				const float netSol = ( crW.soluteM - crE.soluteM ) + ( crS.soluteM - crN.soluteM );

				const float inW = std::max( crW.volM, 0.0f );
				const float outW = std::max( -crW.volM, 0.0f );
				const float inE = std::max( -crE.volM, 0.0f );
				const float outE = std::max( crE.volM, 0.0f );
				const float inS = std::max( crS.volM, 0.0f );
				const float outS = std::max( -crS.volM, 0.0f );
				const float inN = std::max( -crN.volM, 0.0f );
				const float outN = std::max( crN.volM, 0.0f );

				const float volIn = inW + inE + inS + inN;
				const float volOut = outW + outE + outS + outN;
				const float ageMomIn = inW * cW.ageSec + inE * cE.ageSec + inS * cS.ageSec + inN * cN.ageSec;

				uint32_t inSpPack =
					packCellSpecies( kSurfaceLiquidSpeciesNone, kSurfaceLiquidSpeciesNone, 0.0f );
				float inMassAcc = 0.0f;
				if ( inW > 1.0e-12f ) {
					inSpPack = mergeSpeciesPack( inSpPack, inMassAcc, cW.speciesPack, inW );
					inMassAcc += inW;
				}
				if ( inE > 1.0e-12f ) {
					inSpPack = mergeSpeciesPack( inSpPack, inMassAcc, cE.speciesPack, inE );
					inMassAcc += inE;
				}
				if ( inS > 1.0e-12f ) {
					inSpPack = mergeSpeciesPack( inSpPack, inMassAcc, cS.speciesPack, inS );
					inMassAcc += inS;
				}
				if ( inN > 1.0e-12f ) {
					inSpPack = mergeSpeciesPack( inSpPack, inMassAcc, cN.speciesPack, inN );
				}

				const uint32_t secId = cellSecondarySpecies( cC );
				const bool hasSecondary = ( secId != kSurfaceLiquidSpeciesNone && secId < species_.size() );
				const float stainWashSol =
					hasSecondary ? std::min( spC.stainSRgbWashout.w, fetchSpecies( secId ).stainSRgbWashout.w )
								 : spC.stainSRgbWashout.w;

				dst[idx] = evalSurfaceLiquidDryAgeCell( cC, gC, fC, spC, hasPrimary, stainWashSol, subC, dryC,
														netFilm, netSol, ageMomIn, volIn, volOut, inSpPack, p );
			}
		}
		activeCellBuffer_ = 1u - activeCellBuffer_;
	}

	void resolveOpticsCpu() noexcept {
		if ( !active_ ) {
			return;
		}
		const auto& src = cells_[activeCellBuffer_];
		const SurfaceLiquidSimParams p =
			makeSurfaceLiquidSimParams( cfg_, static_cast<uint32_t>( species_.size() ),
										static_cast<uint32_t>( substrates_.size() ), 0.0f, stepIndex_ );

		for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
				const size_t idx = cellIdx( x, y );
				const SurfaceLiquidCell cC = src[idx];
				const SurfaceCellGeometry gC = geom_[idx];
				const SurfaceCellForcing fC = forcing_[idx];

				const uint32_t primId = cellPrimarySpecies( cC );
				const uint32_t secId = cellSecondarySpecies( cC );
				const bool hasPrimary = ( primId != kSurfaceLiquidSpeciesNone && primId < species_.size() );
				const bool hasSecondary = ( secId != kSurfaceLiquidSpeciesNone && secId < species_.size() );
				const auto sp0 = fetchSpecies( primId );
				const auto sp1 = fetchSpecies( secId );
				const auto subC = fetchSubstrate( geomSubstrateId( gC ) );

				const float hW = ( x > 0u ) ? src[cellIdx( x - 1u, y )].hFilmM : cC.hFilmM;
				const float hE = ( x + 1u < cfg_.gridDimX ) ? src[cellIdx( x + 1u, y )].hFilmM : cC.hFilmM;
				const float hS = ( y > 0u ) ? src[cellIdx( x, y - 1u )].hFilmM : cC.hFilmM;
				const float hN = ( y + 1u < cfg_.gridDimY ) ? src[cellIdx( x, y + 1u )].hFilmM : cC.hFilmM;

				const float spanU =
					( x > 0u && x + 1u < cfg_.gridDimX ) ? ( 2.0f * cfg_.cellSizeM ) : cfg_.cellSizeM;
				const float spanV =
					( y > 0u && y + 1u < cfg_.gridDimY ) ? ( 2.0f * cfg_.cellSizeM ) : cfg_.cellSizeM;
				const float slopeU = ( hE - hW ) / std::max( spanU, 1.0e-5f );
				const float slopeV = ( hN - hS ) / std::max( spanV, 1.0e-5f );

				optical_[idx] = evalSurfaceLiquidOpticalCell( cC, gC, fC, sp0, sp1, hasPrimary, hasSecondary,
															  subC, slopeU, slopeV, p );
			}
		}
	}

	void stepSubstepCpu( float dtS ) noexcept {
		if ( !active_ || dtS <= 0.0f ) {
			return;
		}
		stepTransportCpu( dtS );
		stepSeepageCpu( dtS );
		stepDryAgeCpu( dtS );
		++stepIndex_;
	}

	void stepCpu( float frameDtS ) noexcept {
		if ( !active_ || frameDtS <= 0.0f || !std::isfinite( frameDtS ) ) {
			return;
		}
		const uint32_t substeps = std::max( 1u, cfg_.substepsPerFrame );
		const float subDt = std::min( frameDtS / static_cast<float>( substeps ), cfg_.maxSubstepDtS );
		for ( uint32_t s = 0u; s < substeps; ++s ) {
			stepSubstepCpu( subDt );
		}
		resolveOpticsCpu();
	}

	// ------------------------------------------------------------------------
	// Zero-Allocation Conservation & Physical Field Metrics
	// ------------------------------------------------------------------------

	[[nodiscard]] double totalFilmColumnM() const noexcept {
		if ( !active_ ) {
			return 0.0;
		}
		double sum = 0.0;
		for ( const SurfaceLiquidCell& c : cells_[activeCellBuffer_] ) {
			sum += static_cast<double>( c.hFilmM );
		}
		return sum;
	}

	[[nodiscard]] double totalSubsurfaceColumnM() const noexcept {
		if ( !active_ ) {
			return 0.0;
		}
		double sum = 0.0;
		for ( const SurfaceLiquidCell& c : cells_[activeCellBuffer_] ) {
			sum += static_cast<double>( c.hSubM );
		}
		return sum;
	}

	[[nodiscard]] double totalLiquidColumnM() const noexcept {
		return totalFilmColumnM() + totalSubsurfaceColumnM();
	}

	[[nodiscard]] double totalSoluteColumnM() const noexcept {
		if ( !active_ ) {
			return 0.0;
		}
		const double invScaleOpt =
			1.0 / static_cast<double>( std::max( cfg_.soluteToStainOpticalScale, 1.0f ) );
		double sum = 0.0;
		for ( const SurfaceLiquidCell& c : cells_[activeCellBuffer_] ) {
			sum += static_cast<double>( c.soluteMassM ) +
				   static_cast<double>( cellStainDeposit( c ) ) * invScaleOpt;
		}
		return sum;
	}

	[[nodiscard]] double centerOfMassU( bool includeSubsurface = true ) const noexcept {
		if ( !active_ ) {
			return 0.0;
		}
		const auto& cur = cells_[activeCellBuffer_];
		double massSum = 0.0;
		double posSum = 0.0;
		for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
				const SurfaceLiquidCell& c = cur[cellIdx( x, y )];
				const double m = static_cast<double>( c.hFilmM ) +
								 ( includeSubsurface ? static_cast<double>( c.hSubM ) : 0.0 );
				massSum += m;
				posSum += m * static_cast<double>( x );
			}
		}
		return massSum > 1.0e-12 ? ( posSum / massSum ) : 0.0;
	}

	[[nodiscard]] double centerOfMassV( bool includeSubsurface = true ) const noexcept {
		if ( !active_ ) {
			return 0.0;
		}
		const auto& cur = cells_[activeCellBuffer_];
		double massSum = 0.0;
		double posSum = 0.0;
		for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
				const SurfaceLiquidCell& c = cur[cellIdx( x, y )];
				const double m = static_cast<double>( c.hFilmM ) +
								 ( includeSubsurface ? static_cast<double>( c.hSubM ) : 0.0 );
				massSum += m;
				posSum += m * static_cast<double>( y );
			}
		}
		return massSum > 1.0e-12 ? ( posSum / massSum ) : 0.0;
	}

	[[nodiscard]] bool hasAnyNonFinite() const noexcept {
		if ( !active_ ) {
			return false;
		}
		for ( const SurfaceLiquidCell& c : cells_[activeCellBuffer_] ) {
			const SlfF2 v = unpackCellVelocity( c );
			if ( !std::isfinite( c.hFilmM ) || !std::isfinite( c.hSubM ) || !std::isfinite( c.ageSec ) ||
				 !std::isfinite( c.soluteMassM ) || !std::isfinite( v.x ) || !std::isfinite( v.y ) ||
				 c.hFilmM < 0.0f || c.hSubM < 0.0f || c.ageSec < 0.0f || c.soluteMassM < 0.0f ) {
				return true;
			}
		}
		for ( const SurfaceLiquidOpticalState& o : optical_ ) {
			if ( !std::isfinite( o.albedoR ) || !std::isfinite( o.albedoG ) || !std::isfinite( o.albedoB ) ||
				 !std::isfinite( o.clearcoatWeight01 ) || !std::isfinite( o.iridescenceSpecR ) ||
				 !std::isfinite( o.iridescenceSpecG ) || !std::isfinite( o.iridescenceSpecB ) ||
				 !std::isfinite( o.roughness01 ) || !std::isfinite( o.effectiveIor ) ||
				 !std::isfinite( o.meniscusSlopeU ) || !std::isfinite( o.meniscusSlopeV ) ||
				 !std::isfinite( o.frictionMultiplier ) ) {
				return true;
			}
		}
		return false;
	}
};

// ----------------------------------------------------------------------------
// Metal 3.1 GPU Host Controller (Strictly Isolated Under __OBJC__ && __APPLE__)
// ----------------------------------------------------------------------------
#if defined( __OBJC__ ) && defined( __APPLE__ )

[[nodiscard]] inline std::string loadMergedSurfaceLiquidMetalSource( const std::filesystem::path& orraRoot ) {
	auto readClean = []( const std::filesystem::path& p ) {
		std::ifstream f( p );
		if ( !f.good() ) {
			throw std::runtime_error( "SurfaceLiquidField: unable to open Metal source " + p.string() );
		}
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line.find( "#pragma once" ) != std::string::npos ) {
				continue;
			}
			out += line;
			out.push_back( '\n' );
		}
		return out;
	};
	std::string merged;
	merged += readClean( orraRoot / "Engine/Color/SpectralOptics.h" );
	merged += "\n";
	merged += readClean( orraRoot / "Engine/Physics/Thermo/LiquidSpecies.h" );
	merged += "\n";
	merged += readClean( orraRoot / "Engine/Physics/Fluids/Frontier/SurfaceLiquidField.h" );
	merged += "\n";
	merged += readClean( orraRoot / "Engine/Physics/Fluids/Frontier/SurfaceLiquidField.metal" );
	return merged;
}

class SurfaceLiquidFieldGpuRunner {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pTransport_ = nil;
	id<MTLComputePipelineState> pSeepage_ = nil;
	id<MTLComputePipelineState> pDryAge_ = nil;
	id<MTLComputePipelineState> pResolveOptics_ = nil;

	id<MTLBuffer> bufCells_[2] = { nil, nil };
	id<MTLBuffer> bufGeom_ = nil;
	id<MTLBuffer> bufForcing_ = nil;
	id<MTLBuffer> bufOptical_ = nil;
	id<MTLBuffer> bufSpecies_ = nil;
	id<MTLBuffer> bufSubstrates_ = nil;

	SurfaceLiquidFieldConfig cfg_{};
	uint32_t speciesCap_ = 0u;
	uint32_t substrateCap_ = 0u;
	uint32_t loadedSpecies_ = 0u;
	uint32_t loadedSubstrates_ = 0u;
	uint32_t activeIdx_ = 0u;
	uint32_t stepIndex_ = 0u;
	bool initialized_ = false;

	static id<MTLComputePipelineState> makePipe( id<MTLDevice> dev, id<MTLLibrary> lib, const char* name ) {
		id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:name]];
		if ( fn == nil ) {
			throw std::runtime_error( std::string( "SurfaceLiquidFieldGpuRunner: missing Metal kernel " ) +
									  name );
		}
		NSError* err = nil;
		id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
		if ( pso == nil ) {
			throw std::runtime_error( err != nil ? err.localizedDescription.UTF8String : name );
		}
		return pso;
	}

	static MTLSize makeThreadgroup2D( id<MTLComputePipelineState> pso ) noexcept {
		const NSUInteger side = ( pso != nil && pso.maxTotalThreadsPerThreadgroup >= 256u ) ? 16u : 8u;
		return MTLSizeMake( side, side, 1u );
	}

public:
	SurfaceLiquidFieldGpuRunner() noexcept = default;
	SurfaceLiquidFieldGpuRunner( const SurfaceLiquidFieldGpuRunner& ) = delete;
	SurfaceLiquidFieldGpuRunner& operator=( const SurfaceLiquidFieldGpuRunner& ) = delete;

	[[nodiscard]] id<MTLDevice> device() const noexcept { return gpu_; }

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const SurfaceLiquidFieldConfig& cfg, uint32_t speciesCapacity = 32u,
			   uint32_t substrateCapacity = 16u ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg.enabled ) {
			return;
		}
		if ( dev == nil || q == nil || lib == nil ) {
			throw std::invalid_argument( "SurfaceLiquidFieldGpuRunner::init: nil Metal device/queue/library" );
		}

		gpu_ = dev;
		queue_ = q;
		pTransport_ = makePipe( dev, lib, "surfaceLiquidTransportKernel" );
		pSeepage_ = makePipe( dev, lib, "surfaceLiquidSeepageKernel" );
		pDryAge_ = makePipe( dev, lib, "surfaceLiquidDryAgeKernel" );
		pResolveOptics_ = makePipe( dev, lib, "surfaceLiquidResolveOpticsKernel" );

		speciesCap_ =
			std::max<uint32_t>( speciesCapacity, engine::physics::thermo::kLiquidSpeciesBuiltinCount );
		substrateCap_ = std::max<uint32_t>( substrateCapacity, kSubstrateBuiltinCount );
		const size_t n = static_cast<size_t>( cfg.gridDimX ) * static_cast<size_t>( cfg.gridDimY );
		const MTLResourceOptions shrd = MTLResourceStorageModeShared;

		bufCells_[0] = [dev newBufferWithLength:n * sizeof( SurfaceLiquidCell ) options:shrd];
		bufCells_[1] = [dev newBufferWithLength:n * sizeof( SurfaceLiquidCell ) options:shrd];
		bufGeom_ = [dev newBufferWithLength:n * sizeof( SurfaceCellGeometry ) options:shrd];
		bufForcing_ = [dev newBufferWithLength:n * sizeof( SurfaceCellForcing ) options:shrd];
		bufOptical_ = [dev newBufferWithLength:n * sizeof( SurfaceLiquidOpticalState ) options:shrd];
		bufSpecies_ = [dev newBufferWithLength:speciesCap_ * sizeof( engine::physics::thermo::LiquidSpeciesGpu )
									   options:shrd];
		bufSubstrates_ = [dev newBufferWithLength:substrateCap_ * sizeof( PorousSubstrateDesc ) options:shrd];

		if ( bufCells_[0] == nil || bufCells_[1] == nil || bufGeom_ == nil || bufForcing_ == nil ||
			 bufOptical_ == nil || bufSpecies_ == nil || bufSubstrates_ == nil ) {
			shutdown();
			throw std::runtime_error( "SurfaceLiquidFieldGpuRunner::init: MTLBuffer allocation failed" );
		}

		bufCells_[0].label = @"OrraMetal.SurfaceLiquidField.CellsA";
		bufCells_[1].label = @"OrraMetal.SurfaceLiquidField.CellsB";
		bufGeom_.label = @"OrraMetal.SurfaceLiquidField.Geometry";
		bufForcing_.label = @"OrraMetal.SurfaceLiquidField.Forcing";
		bufOptical_.label = @"OrraMetal.SurfaceLiquidField.Optical";
		bufSpecies_.label = @"OrraMetal.SurfaceLiquidField.Species";
		bufSubstrates_.label = @"OrraMetal.SurfaceLiquidField.Substrates";

		activeIdx_ = 0u;
		stepIndex_ = 0u;
		initialized_ = true;
	}

	void shutdown() noexcept {
		gpu_ = nil;
		queue_ = nil;
		pTransport_ = nil;
		pSeepage_ = nil;
		pDryAge_ = nil;
		pResolveOptics_ = nil;
		bufCells_[0] = nil;
		bufCells_[1] = nil;
		bufGeom_ = nil;
		bufForcing_ = nil;
		bufOptical_ = nil;
		bufSpecies_ = nil;
		bufSubstrates_ = nil;
		speciesCap_ = 0u;
		substrateCap_ = 0u;
		loadedSpecies_ = 0u;
		loadedSubstrates_ = 0u;
		activeIdx_ = 0u;
		stepIndex_ = 0u;
		initialized_ = false;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

	[[nodiscard]] size_t residentGpuBytes() const noexcept {
		if ( !initialized_ ) {
			return 0u;
		}
		return static_cast<size_t>( bufCells_[0].length + bufCells_[1].length + bufGeom_.length +
									bufForcing_.length + bufOptical_.length + bufSpecies_.length +
									bufSubstrates_.length );
	}

	[[nodiscard]] id<MTLBuffer> activeCellBuffer() const noexcept {
		return initialized_ ? bufCells_[activeIdx_] : nil;
	}
	[[nodiscard]] id<MTLBuffer> opticalBuffer() const noexcept { return bufOptical_; }
	[[nodiscard]] id<MTLBuffer> speciesBuffer() const noexcept { return bufSpecies_; }

	void publishGpuViewToBus( engine::core::fields::SurfaceDepositAndLiquidPort& port ) const noexcept {
		if ( !initialized_ ) {
			return;
		}
		engine::core::fields::SurfaceLiquidGpuView view = engine::core::fields::getGpuView( port );
		view.liquidSpeciesTable = bufSpecies_;
		engine::core::fields::setGpuView( port, view );
	}

	void uploadFromField( const SurfaceLiquidField& field ) {
		if ( !initialized_ || !field.isActive() ) {
			return;
		}
		const size_t n = field.cellCount();
		const size_t expectedN = static_cast<size_t>( cfg_.gridDimX ) * static_cast<size_t>( cfg_.gridDimY );
		if ( n != expectedN ) {
			throw std::invalid_argument(
				"SurfaceLiquidFieldGpuRunner::uploadFromField: grid dimension mismatch" );
		}
		if ( field.speciesTable().size() > speciesCap_ || field.substrateTable().size() > substrateCap_ ) {
			throw std::invalid_argument(
				"SurfaceLiquidFieldGpuRunner::uploadFromField: table capacity exceeded" );
		}
		cfg_ = field.config();
		activeIdx_ = 0u;
		stepIndex_ = field.stepIndex();
		loadedSpecies_ = static_cast<uint32_t>( field.speciesTable().size() );
		loadedSubstrates_ = static_cast<uint32_t>( field.substrateTable().size() );

		std::memcpy( bufCells_[0].contents, field.cells().data(), n * sizeof( SurfaceLiquidCell ) );
		std::memcpy( bufGeom_.contents, field.geometry().data(), n * sizeof( SurfaceCellGeometry ) );
		std::memcpy( bufForcing_.contents, field.forcing().data(), n * sizeof( SurfaceCellForcing ) );
		std::memcpy( bufSpecies_.contents, field.speciesTable().data(),
					 loadedSpecies_ * sizeof( engine::physics::thermo::LiquidSpeciesGpu ) );
		std::memcpy( bufSubstrates_.contents, field.substrateTable().data(),
					 loadedSubstrates_ * sizeof( PorousSubstrateDesc ) );
	}

	void uploadForcingFromField( const SurfaceLiquidField& field ) noexcept {
		if ( !initialized_ || !field.isActive() ) {
			return;
		}
		const size_t n = field.cellCount();
		if ( n * sizeof( SurfaceCellForcing ) <= static_cast<size_t>( bufForcing_.length ) ) {
			std::memcpy( bufForcing_.contents, field.forcing().data(), n * sizeof( SurfaceCellForcing ) );
		}
	}

	void downloadToField( SurfaceLiquidField& field ) const {
		if ( !initialized_ || !field.isActive() ) {
			return;
		}
		const size_t n = field.cellCount();
		const size_t expectedN = static_cast<size_t>( cfg_.gridDimX ) * static_cast<size_t>( cfg_.gridDimY );
		if ( n != expectedN ) {
			throw std::invalid_argument(
				"SurfaceLiquidFieldGpuRunner::downloadToField: grid dimension mismatch" );
		}
		std::memcpy( field.mutableCells().data(), bufCells_[activeIdx_].contents,
					 n * sizeof( SurfaceLiquidCell ) );
		std::memcpy( field.mutableOptical().data(), bufOptical_.contents,
					 n * sizeof( SurfaceLiquidOpticalState ) );
	}

	// Zero-heap-allocation Metal compute encoding for one physical substep (Transport -> Seepage -> DryAge).
	void encodeSubstep( id<MTLComputeCommandEncoder> enc, float dtS ) noexcept {
		if ( !initialized_ || enc == nil || dtS <= 0.0f ) {
			return;
		}
		const SurfaceLiquidSimParams p =
			makeSurfaceLiquidSimParams( cfg_, loadedSpecies_, loadedSubstrates_, dtS, stepIndex_ );
		const MTLSize grid = MTLSizeMake( cfg_.gridDimX, cfg_.gridDimY, 1u );

		// Pass 1: Thin-film & rivulet transport
		[enc setComputePipelineState:pTransport_];
		[enc setBuffer:bufCells_[activeIdx_] offset:0 atIndex:0];
		[enc setBuffer:bufCells_[1u - activeIdx_] offset:0 atIndex:1];
		[enc setBuffer:bufGeom_ offset:0 atIndex:2];
		[enc setBuffer:bufForcing_ offset:0 atIndex:3];
		[enc setBuffer:bufSpecies_ offset:0 atIndex:4];
		[enc setBuffer:bufSubstrates_ offset:0 atIndex:5];
		[enc setBytes:&p length:sizeof( p ) atIndex:6];
		[enc dispatchThreads:grid threadsPerThreadgroup:makeThreadgroup2D( pTransport_ )];
		activeIdx_ = 1u - activeIdx_;

		// Pass 2: Porous seepage, anisotropic wicking & chromatography
		[enc setComputePipelineState:pSeepage_];
		[enc setBuffer:bufCells_[activeIdx_] offset:0 atIndex:0];
		[enc setBuffer:bufCells_[1u - activeIdx_] offset:0 atIndex:1];
		[enc setBuffer:bufGeom_ offset:0 atIndex:2];
		[enc setBuffer:bufForcing_ offset:0 atIndex:3];
		[enc setBuffer:bufSpecies_ offset:0 atIndex:4];
		[enc setBuffer:bufSubstrates_ offset:0 atIndex:5];
		[enc setBytes:&p length:sizeof( p ) atIndex:6];
		[enc dispatchThreads:grid threadsPerThreadgroup:makeThreadgroup2D( pSeepage_ )];
		activeIdx_ = 1u - activeIdx_;

		// Pass 3: Penman evaporation, Deegan coffee-ring, aging, crust & acid etching
		[enc setComputePipelineState:pDryAge_];
		[enc setBuffer:bufCells_[activeIdx_] offset:0 atIndex:0];
		[enc setBuffer:bufCells_[1u - activeIdx_] offset:0 atIndex:1];
		[enc setBuffer:bufGeom_ offset:0 atIndex:2];
		[enc setBuffer:bufForcing_ offset:0 atIndex:3];
		[enc setBuffer:bufSpecies_ offset:0 atIndex:4];
		[enc setBuffer:bufSubstrates_ offset:0 atIndex:5];
		[enc setBytes:&p length:sizeof( p ) atIndex:6];
		[enc dispatchThreads:grid threadsPerThreadgroup:makeThreadgroup2D( pDryAge_ )];
		activeIdx_ = 1u - activeIdx_;

		++stepIndex_;
	}

	void encodeResolveOptics( id<MTLComputeCommandEncoder> enc ) const noexcept {
		if ( !initialized_ || enc == nil ) {
			return;
		}
		const SurfaceLiquidSimParams p =
			makeSurfaceLiquidSimParams( cfg_, loadedSpecies_, loadedSubstrates_, 0.0f, stepIndex_ );
		const MTLSize grid = MTLSizeMake( cfg_.gridDimX, cfg_.gridDimY, 1u );

		[enc setComputePipelineState:pResolveOptics_];
		[enc setBuffer:bufCells_[activeIdx_] offset:0 atIndex:0];
		[enc setBuffer:bufOptical_ offset:0 atIndex:1];
		[enc setBuffer:bufGeom_ offset:0 atIndex:2];
		[enc setBuffer:bufForcing_ offset:0 atIndex:3];
		[enc setBuffer:bufSpecies_ offset:0 atIndex:4];
		[enc setBuffer:bufSubstrates_ offset:0 atIndex:5];
		[enc setBytes:&p length:sizeof( p ) atIndex:6];
		[enc dispatchThreads:grid threadsPerThreadgroup:makeThreadgroup2D( pResolveOptics_ )];
	}

	double stepSubstepGpu( float dtS, bool resolveOptics = true ) {
		if ( !initialized_ || dtS <= 0.0f ) {
			return 0.0;
		}
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			encodeSubstep( enc, dtS );
			if ( resolveOptics ) {
				encodeResolveOptics( enc );
			}
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			throw std::runtime_error( cmd.error != nil ? cmd.error.localizedDescription.UTF8String
													   : "SurfaceLiquidFieldGpuRunner: command buffer failed" );
		}
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	double stepFrameGpu( float frameDtS ) {
		if ( !initialized_ || frameDtS <= 0.0f || !std::isfinite( frameDtS ) ) {
			return 0.0;
		}
		const uint32_t substeps = std::max( 1u, cfg_.substepsPerFrame );
		const float subDt = std::min( frameDtS / static_cast<float>( substeps ), cfg_.maxSubstepDtS );
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			for ( uint32_t s = 0u; s < substeps; ++s ) {
				encodeSubstep( enc, subDt );
			}
			encodeResolveOptics( enc );
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			throw std::runtime_error( cmd.error != nil ? cmd.error.localizedDescription.UTF8String
													   : "SurfaceLiquidFieldGpuRunner: frame command failed" );
		}
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}
};

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

} // namespace engine::physics::fluids::frontier

#endif // ORRA_ENGINE_PHYSICS_FLUIDS_FRONTIER_SURFACE_LIQUID_FIELD_HPP
