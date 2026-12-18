#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::physics::thermo {

[[nodiscard]] inline constexpr std::string_view builtinLiquidSpeciesName( uint32_t kind ) noexcept {
	switch ( kind ) {
		case kLiquidSpeciesFreshWater:
			return "fresh_water";
		case kLiquidSpeciesSeawaterBrine:
			return "seawater_brine";
		case kLiquidSpeciesArterialBlood:
			return "arterial_blood";
		case kLiquidSpeciesVenousBlood:
			return "venous_blood";
		case kLiquidSpeciesCrudeMotorOil:
			return "crude_motor_oil";
		case kLiquidSpeciesRedWineTannin:
			return "red_wine_tannin";
		case kLiquidSpeciesCoffeeTannin:
			return "coffee_tannin";
		case kLiquidSpeciesIronGallInk:
			return "iron_gall_ink";
		case kLiquidSpeciesMudSiltSlurry:
			return "mud_silt_slurry";
		case kLiquidSpeciesVolcanicAshSlurry:
			return "volcanic_ash_slurry";
		case kLiquidSpeciesPineResinSap:
			return "pine_resin_sap";
		case kLiquidSpeciesCorrosiveAcid:
			return "corrosive_acid";
		case kLiquidSpeciesEthanolSolvent:
			return "ethanol_solvent";
		case kLiquidSpeciesSurfactantSoap:
			return "surfactant_soap";
		default:
			return "fresh_water";
	}
}

[[nodiscard]] inline bool parseLiquidSpeciesFlag( std::string_view name, uint32_t& outBit ) noexcept {
	if ( name == "non_newtonian" ) {
		outBit = kLiquidFlagNonNewtonian;
		return true;
	}
	if ( name == "coagulates" ) {
		outBit = kLiquidFlagCoagulates;
		return true;
	}
	if ( name == "hemoglobin_aging" ) {
		outBit = kLiquidFlagHemoglobinAging;
		return true;
	}
	if ( name == "thin_film_iridescent" ) {
		outBit = kLiquidFlagThinFilmIridescent;
		return true;
	}
	if ( name == "efflorescent" ) {
		outBit = kLiquidFlagEfflorescent;
		return true;
	}
	if ( name == "desiccation_cracks" ) {
		outBit = kLiquidFlagDesiccationCracks;
		return true;
	}
	if ( name == "corrosive_etch" ) {
		outBit = kLiquidFlagCorrosiveEtch;
		return true;
	}
	if ( name == "hydrophobic_oil" ) {
		outBit = kLiquidFlagHydrophobicOil;
		return true;
	}
	if ( name == "washable_soluble" ) {
		outBit = kLiquidFlagWashableSoluble;
		return true;
	}
	if ( name == "oxidizes_dark" ) {
		outBit = kLiquidFlagOxidizesDark;
		return true;
	}
	if ( name == "solvent_degreaser" ) {
		outBit = kLiquidFlagSolventDegreaser;
		return true;
	}
	return false;
}

// Boundary validator enforcing physical invariants on any built-in or user-registered species.
[[nodiscard]] inline bool validateLiquidSpeciesGpu( const LiquidSpeciesGpu& sp,
													std::string* reasonOut = nullptr ) noexcept {
	auto fail = [&]( const char* msg ) noexcept {
		if ( reasonOut != nullptr ) {
			*reasonOut = msg;
		}
		return false;
	};
	auto finite3 = []( LsF4 v ) noexcept {
		return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z ) && std::isfinite( v.w );
	};

	if ( !std::isfinite( sp.densityKgM3 ) || sp.densityKgM3 <= 0.0f ) {
		return fail( "densityKgM3 must be finite and > 0" );
	}
	if ( !std::isfinite( sp.baseViscosityPaS ) || sp.baseViscosityPaS <= 0.0f ) {
		return fail( "baseViscosityPaS must be finite and > 0" );
	}
	if ( !std::isfinite( sp.zeroShearViscosityPaS ) || sp.zeroShearViscosityPaS < sp.baseViscosityPaS ) {
		return fail( "zeroShearViscosityPaS must be finite and >= baseViscosityPaS" );
	}
	if ( !std::isfinite( sp.yieldStressPa ) || sp.yieldStressPa < 0.0f ) {
		return fail( "yieldStressPa must be finite and >= 0" );
	}
	if ( !std::isfinite( sp.powerLawIndexN ) || sp.powerLawIndexN <= 0.0f ) {
		return fail( "powerLawIndexN must be finite and > 0" );
	}
	if ( !std::isfinite( sp.relaxationTimeSec ) || sp.relaxationTimeSec < 0.0f ) {
		return fail( "relaxationTimeSec must be finite and >= 0" );
	}
	if ( !std::isfinite( sp.surfaceTensionNm ) || sp.surfaceTensionNm <= 0.0f ) {
		return fail( "surfaceTensionNm must be finite and > 0" );
	}
	if ( !std::isfinite( sp.dSigmaDtNmK ) ) {
		return fail( "dSigmaDtNmK must be finite" );
	}
	if ( !std::isfinite( sp.contactAngleAdvDeg ) || !std::isfinite( sp.contactAngleRecDeg ) ||
		 sp.contactAngleRecDeg < 0.0f || sp.contactAngleAdvDeg > 180.0f ||
		 sp.contactAngleRecDeg > sp.contactAngleAdvDeg ) {
		return fail( "contact angles must satisfy 0 <= rec <= adv <= 180" );
	}
	if ( !std::isfinite( sp.vaporPressure20CPa ) || sp.vaporPressure20CPa < 0.0f ||
		 !std::isfinite( sp.volatilityScale ) || sp.volatilityScale < 0.0f ) {
		return fail( "vaporPressure20CPa and volatilityScale must be finite and >= 0" );
	}
	if ( !std::isfinite( sp.freezingTempK ) || !std::isfinite( sp.boilingTempK ) || sp.freezingTempK <= 0.0f ||
		 sp.boilingTempK <= sp.freezingTempK ) {
		return fail( "freezingTempK must be > 0 and < boilingTempK" );
	}
	if ( !std::isfinite( sp.ior589 ) || sp.ior589 < 1.0f || !std::isfinite( sp.abbeNumber ) ||
		 sp.abbeNumber < 0.0f ) {
		return fail( "ior589 must be >= 1.0 and abbeNumber >= 0" );
	}
	if ( !std::isfinite( sp.turbidityScatterM ) || sp.turbidityScatterM < 0.0f ||
		 !std::isfinite( sp.thinFilmMaxNm ) || sp.thinFilmMaxNm < 0.0f ) {
		return fail( "turbidityScatterM and thinFilmMaxNm must be finite and >= 0" );
	}
	if ( !finite3( sp.absorptionFreshRgbLoad ) || !finite3( sp.absorptionAgedRgbIor ) ||
		 !finite3( sp.stainKRgbSorption ) || !finite3( sp.stainSRgbWashout ) ||
		 !finite3( sp.driedCrustRgbRough ) ) {
		return fail( "optical float4 parameters must be finite" );
	}
	if ( sp.absorptionFreshRgbLoad.x < 0.0f || sp.absorptionFreshRgbLoad.y < 0.0f ||
		 sp.absorptionFreshRgbLoad.z < 0.0f || sp.absorptionAgedRgbIor.x < 0.0f ||
		 sp.absorptionAgedRgbIor.y < 0.0f || sp.absorptionAgedRgbIor.z < 0.0f ||
		 sp.absorptionAgedRgbIor.w < 1.0f ) {
		return fail( "absorption RGB must be >= 0 and aged IOR >= 1.0" );
	}
	if ( sp.stainKRgbSorption.x < 0.0f || sp.stainKRgbSorption.y < 0.0f || sp.stainKRgbSorption.z < 0.0f ||
		 sp.stainKRgbSorption.w < 0.0f || sp.stainKRgbSorption.w > 1.0f || sp.stainSRgbWashout.x < 0.0f ||
		 sp.stainSRgbWashout.y < 0.0f || sp.stainSRgbWashout.z < 0.0f || sp.stainSRgbWashout.w < 0.0f ||
		 sp.stainSRgbWashout.w > 1.0f ) {
		return fail( "Kubelka-Munk K/S must be >= 0 and sorption/washout in [0, 1]" );
	}
	if ( sp.driedCrustRgbRough.x < 0.0f || sp.driedCrustRgbRough.x > 1.0f || sp.driedCrustRgbRough.y < 0.0f ||
		 sp.driedCrustRgbRough.y > 1.0f || sp.driedCrustRgbRough.z < 0.0f || sp.driedCrustRgbRough.z > 1.0f ||
		 sp.driedCrustRgbRough.w < 0.0f || sp.driedCrustRgbRough.w > 1.0f ) {
		return fail( "driedCrustRgb and driedCrustRoughness must be in [0, 1]" );
	}
	if ( !std::isfinite( sp.chromaRetardationRf ) || sp.chromaRetardationRf <= 0.0f ||
		 sp.chromaRetardationRf > 1.0f ) {
		return fail( "chromaRetardationRf must be in (0, 1]" );
	}
	if ( !std::isfinite( sp.coagulationRatePerS ) || sp.coagulationRatePerS < 0.0f ||
		 !std::isfinite( sp.oxidationRatePerHr ) || sp.oxidationRatePerHr < 0.0f ||
		 !std::isfinite( sp.viscosityActivationK ) || sp.viscosityActivationK < 0.0f ) {
		return fail( "kinetics rates and viscosityActivationK must be finite and >= 0" );
	}
	if ( !std::isfinite( sp.efflorescenceSoluteFrac ) || sp.efflorescenceSoluteFrac < 0.0f ||
		 sp.efflorescenceSoluteFrac > 1.0f || !std::isfinite( sp.desiccationShrinkage01 ) ||
		 sp.desiccationShrinkage01 < 0.0f || sp.desiccationShrinkage01 > 1.0f ||
		 !std::isfinite( sp.corrosiveEtchRatePerHr ) || sp.corrosiveEtchRatePerHr < 0.0f ||
		 !std::isfinite( sp.coffeeRingAffinity01 ) || sp.coffeeRingAffinity01 < 0.0f ||
		 sp.coffeeRingAffinity01 > 1.0f ) {
		return fail( "efflorescence, desiccation, etch, and coffee-ring parameters out of bounds" );
	}
	return true;
}

struct CustomLiquidSpeciesEntry {
	std::string name{};
	LiquidSpeciesGpu gpu{};
};

// Strict mirrored JSON configuration (`Engine/Config/Physics/Thermo/liquid_species_config.json`).
struct LiquidSpeciesConfig {
	float defaultAmbientTempC = 20.0f;
	float defaultRelativeHumidity = 0.55f;
	float defaultSubstrateSolidIor = 1.52f;
	uint32_t maxCustomSpeciesHint = 0u; // 0 = unbounded pre-reservation hint
	bool enableHemoglobinBiphasicKinetics = true;
	bool enableCarreauYasudaRheology = true;
	bool enableSpectralAiryThinFilm = true;
	bool enableCoffeeRingOutflow = true;
	bool enableLeknerDorfIndexMatching = true;
	std::vector<CustomLiquidSpeciesEntry> customSpecies{};

	[[nodiscard]] static engine::core::ConfigResult<LiquidSpeciesConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		LiquidSpeciesConfig out{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		out.defaultAmbientTempC = r.requireFloat( "default_ambient_temp_c", -50.0f, 120.0f );
		out.defaultRelativeHumidity = r.requireFloat( "default_relative_humidity", 0.0f, 1.0f );
		out.defaultSubstrateSolidIor = r.requireFloat( "default_substrate_solid_ior", 1.05f, 3.0f );
		out.maxCustomSpeciesHint = r.requireUintAtLeast( "max_custom_species_hint", 0u );
		out.enableHemoglobinBiphasicKinetics = r.requireBool( "enable_hemoglobin_biphasic_kinetics" );
		out.enableCarreauYasudaRheology = r.requireBool( "enable_carreau_yasuda_rheology" );
		out.enableSpectralAiryThinFilm = r.requireBool( "enable_spectral_airy_thin_film" );
		out.enableCoffeeRingOutflow = r.requireBool( "enable_coffee_ring_outflow" );
		out.enableLeknerDorfIndexMatching = r.requireBool( "enable_lekner_dorf_index_matching" );

		// Unbounded custom species registration via JSON config (zero hardcoded cap).
		r.requireObjectArray(
			"custom_species", 0u, std::numeric_limits<size_t>::max(),
			[&]( size_t idx, engine::core::ConfigReader& s ) {
				CustomLiquidSpeciesEntry entry{};
				entry.name = s.requireString( "name" );
				if ( s.ok() ) {
					for ( uint32_t bi = 0u; bi < kLiquidSpeciesBuiltinCount; ++bi ) {
						if ( entry.name == builtinLiquidSpeciesName( bi ) ) {
							s.fail( engine::core::ConfigErrorCode::RangeViolation, "name",
									"custom species name collides with built-in species '" + entry.name + "'" );
							break;
						}
					}
				}
				if ( s.ok() ) {
					for ( const CustomLiquidSpeciesEntry& prev : out.customSpecies ) {
						if ( prev.name == entry.name ) {
							s.fail( engine::core::ConfigErrorCode::RangeViolation, "name",
									"duplicate custom species name '" + entry.name + "'" );
							break;
						}
					}
				}

				const std::vector<std::string> flagNames = s.requireStringVector( "flags", 0u, 32u );
				uint32_t flagMask = kLiquidFlagNone;
				for ( const std::string& fn : flagNames ) {
					uint32_t bit = 0u;
					if ( !parseLiquidSpeciesFlag( fn, bit ) ) {
						s.fail( engine::core::ConfigErrorCode::RangeViolation, "flags",
								"unknown liquid species flag '" + fn + "'" );
						break;
					}
					flagMask |= bit;
				}

				LiquidSpeciesGpu g = makeBuiltinLiquidSpecies( kLiquidSpeciesFreshWater );
				g.speciesId = kLiquidSpeciesBuiltinCount + static_cast<uint32_t>( idx );
				g.flags = flagMask;
				g.densityKgM3 = s.requireFloat( "density_kg_m3", 10.0f, 25000.0f );
				g.baseViscosityPaS = s.requireFloat( "base_viscosity_pa_s", 1e-6f, 1e6f );
				g.zeroShearViscosityPaS = s.requireFloat( "zero_shear_viscosity_pa_s", 1e-6f, 1e7f );
				if ( s.ok() && g.zeroShearViscosityPaS < g.baseViscosityPaS ) {
					s.fail( engine::core::ConfigErrorCode::RangeViolation, "zero_shear_viscosity_pa_s",
							"zero_shear_viscosity_pa_s must be >= base_viscosity_pa_s" );
				}
				g.yieldStressPa = s.requireFloat( "yield_stress_pa", 0.0f, 1e6f );
				g.powerLawIndexN = s.requireFloat( "power_law_index_n", 0.05f, 3.0f );
				g.relaxationTimeSec = s.requireFloat( "relaxation_time_sec", 0.0f, 1e4f );
				g.surfaceTensionNm = s.requireFloat( "surface_tension_n_m", 1e-4f, 2.0f );
				g.dSigmaDtNmK = s.requireFloat( "d_sigma_dt_n_m_k", -0.05f, 0.05f );
				g.contactAngleAdvDeg = s.requireFloat( "contact_angle_adv_deg", 0.0f, 180.0f );
				g.contactAngleRecDeg = s.requireFloat( "contact_angle_rec_deg", 0.0f, 180.0f );
				if ( s.ok() && g.contactAngleRecDeg > g.contactAngleAdvDeg ) {
					s.fail( engine::core::ConfigErrorCode::RangeViolation, "contact_angle_rec_deg",
							"contact_angle_rec_deg must be <= contact_angle_adv_deg" );
				}
				g.vaporPressure20CPa = s.requireFloat( "vapor_pressure_20c_pa", 0.0f, 1e7f );
				g.volatilityScale = s.requireFloat( "volatility_scale", 0.0f, 100.0f );
				g.boilingTempK = s.requireFloat( "boiling_temp_k", 50.0f, 5000.0f );
				g.freezingTempK = s.requireFloat( "freezing_temp_k", 10.0f, 4000.0f );
				if ( s.ok() && g.freezingTempK >= g.boilingTempK ) {
					s.fail( engine::core::ConfigErrorCode::RangeViolation, "freezing_temp_k",
							"freezing_temp_k must be < boiling_temp_k" );
				}
				g.ior589 = s.requireFloat( "ior_589", 1.0f, 4.0f );
				g.abbeNumber = s.requireFloat( "abbe_number", 0.0f, 200.0f );
				g.turbidityScatterM = s.requireFloat( "turbidity_scatter_m", 0.0f, 1e6f );
				g.thinFilmMaxNm = s.requireFloat( "thin_film_max_nm", 0.0f, 5000.0f );

				const engine::core::ConfigVec3 absFresh = s.requireVec3( "absorption_fresh_rgb", 0.0f, 1e6f );
				const float load = s.requireFloat( "chromophore_load", 0.0f, 1.0f );
				g.absorptionFreshRgbLoad = LsF4{ absFresh.x, absFresh.y, absFresh.z, load };

				const engine::core::ConfigVec3 absAged = s.requireVec3( "absorption_aged_rgb", 0.0f, 1e6f );
				const float agedIor = s.requireFloat( "aged_ior", 1.0f, 4.0f );
				g.absorptionAgedRgbIor = LsF4{ absAged.x, absAged.y, absAged.z, agedIor };

				const engine::core::ConfigVec3 stK = s.requireVec3( "stain_k_rgb", 0.0f, 1e4f );
				const float sorption = s.requireFloat( "sorption_affinity", 0.0f, 1.0f );
				g.stainKRgbSorption = LsF4{ stK.x, stK.y, stK.z, sorption };

				const engine::core::ConfigVec3 stS = s.requireVec3( "stain_s_rgb", 0.0f, 1e4f );
				const float washout = s.requireFloat( "water_washout_solubility", 0.0f, 1.0f );
				g.stainSRgbWashout = LsF4{ stS.x, stS.y, stS.z, washout };

				const engine::core::ConfigVec3 crustRgb = s.requireVec3( "dried_crust_rgb", 0.0f, 1.0f );
				const float crustRough = s.requireFloat( "dried_crust_roughness", 0.01f, 1.0f );
				g.driedCrustRgbRough = LsF4{ crustRgb.x, crustRgb.y, crustRgb.z, crustRough };

				g.chromaRetardationRf = s.requireFloat( "chroma_retardation_rf", 0.01f, 1.0f );
				g.coagulationRatePerS = s.requireFloat( "coagulation_rate_per_s", 0.0f, 10.0f );
				g.oxidationRatePerHr = s.requireFloat( "oxidation_rate_per_hr", 0.0f, 1000.0f );
				g.viscosityActivationK = s.requireFloat( "viscosity_activation_k", 0.0f, 50000.0f );
				g.efflorescenceSoluteFrac = s.requireFloat( "efflorescence_solute_frac", 0.0f, 1.0f );
				g.desiccationShrinkage01 = s.requireFloat( "desiccation_shrinkage", 0.0f, 1.0f );
				g.corrosiveEtchRatePerHr = s.requireFloat( "corrosive_etch_rate_per_hr", 0.0f, 100.0f );
				g.coffeeRingAffinity01 = s.requireFloat( "coffee_ring_affinity", 0.0f, 1.0f );

				std::string reason;
				if ( s.ok() && !validateLiquidSpeciesGpu( g, &reason ) ) {
					s.fail( engine::core::ConfigErrorCode::RangeViolation, "name", reason );
				}
				entry.gpu = g;
				out.customSpecies.push_back( std::move( entry ) );
			} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<LiquidSpeciesConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<LiquidSpeciesConfig>( std::move( out ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const LiquidSpeciesConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<LiquidSpeciesConfig>( "Physics/Thermo/LiquidSpecies" );
	}
};

// Runtime multi-species catalog supporting unbounded custom species registration and
// zero-steady-state-allocation CPU queries + Metal shared GPU buffer synchronization.
class LiquidSpeciesCatalog {
	LiquidSpeciesConfig config_{};
	std::vector<LiquidSpeciesGpu> species_{};
	std::vector<std::string> names_{};
	engine::core::FlatHashMap<uint64_t, uint32_t> nameHashToId_{};
	uint64_t cpuRevision_ = 0ull;

#ifdef __OBJC__
	id<MTLBuffer> gpuBuffer_ = nil;
	size_t gpuBufferCapacityCount_ = 0u;
	uint64_t gpuRevision_ = 0ull;
#endif

	[[nodiscard]] static uint64_t hashName64( std::string_view name ) noexcept {
		return engine::core::detail::hashConfigKey64( name );
	}

	void appendValidatedUnchecked( std::string name, LiquidSpeciesGpu desc ) {
		const uint32_t id = static_cast<uint32_t>( species_.size() );
		desc.speciesId = id;
		const uint64_t h = hashName64( name );
		species_.push_back( desc );
		names_.push_back( std::move( name ) );
		if ( !nameHashToId_.contains( h ) ) {
			(void)nameHashToId_.emplace( h, id );
		}
		++cpuRevision_;
	}

public:
	LiquidSpeciesCatalog() { initializeDefaults(); }

	void initializeDefaults() {
		species_.clear();
		names_.clear();
		nameHashToId_.clear();
		species_.reserve( kLiquidSpeciesBuiltinCount );
		names_.reserve( kLiquidSpeciesBuiltinCount );
		nameHashToId_.reserve( kLiquidSpeciesBuiltinCount * 2u );

		for ( uint32_t i = 0u; i < kLiquidSpeciesBuiltinCount; ++i ) {
			appendValidatedUnchecked( std::string( builtinLiquidSpeciesName( i ) ),
									  makeBuiltinLiquidSpecies( i ) );
		}
	}

	void initializeFromConfig( const LiquidSpeciesConfig& cfg ) {
		config_ = cfg;
		species_.clear();
		names_.clear();
		nameHashToId_.clear();

		const size_t reserveCount =
			static_cast<size_t>( kLiquidSpeciesBuiltinCount ) +
			std::max<size_t>( static_cast<size_t>( cfg.maxCustomSpeciesHint ), cfg.customSpecies.size() );
		species_.reserve( reserveCount );
		names_.reserve( reserveCount );
		nameHashToId_.reserve( std::max<size_t>( 32u, reserveCount * 2u ) );

		for ( uint32_t i = 0u; i < kLiquidSpeciesBuiltinCount; ++i ) {
			appendValidatedUnchecked( std::string( builtinLiquidSpeciesName( i ) ),
									  makeBuiltinLiquidSpecies( i ) );
		}
		for ( const CustomLiquidSpeciesEntry& entry : cfg.customSpecies ) {
			(void)registerSpecies( entry.name, entry.gpu );
		}
	}

	// Registers a new custom physical liquid species (unbounded count) and returns its assigned speciesId.
	[[nodiscard]] uint32_t registerSpecies( std::string_view name, LiquidSpeciesGpu desc ) {
		if ( name.empty() ) {
			throw std::invalid_argument( "LiquidSpeciesCatalog::registerSpecies: name must not be empty" );
		}
		if ( findIdByName( name ).has_value() ) {
			throw std::invalid_argument( "LiquidSpeciesCatalog::registerSpecies: duplicate species name '" +
										 std::string( name ) + "'" );
		}
		if ( desc.zeroShearViscosityPaS < desc.baseViscosityPaS ) {
			desc.zeroShearViscosityPaS = desc.baseViscosityPaS;
		}
		std::string reason;
		if ( !validateLiquidSpeciesGpu( desc, &reason ) ) {
			throw std::invalid_argument( "LiquidSpeciesCatalog::registerSpecies: " + reason );
		}
		const uint32_t assignedId = static_cast<uint32_t>( species_.size() );
		appendValidatedUnchecked( std::string( name ), desc );
		return assignedId;
	}

	// Updates an existing species slot in-place with zero heap allocations.
	void updateSpecies( uint32_t speciesId, LiquidSpeciesGpu desc ) {
		if ( speciesId >= species_.size() ) {
			throw std::out_of_range( "LiquidSpeciesCatalog::updateSpecies: speciesId out of range" );
		}
		std::string reason;
		if ( !validateLiquidSpeciesGpu( desc, &reason ) ) {
			throw std::invalid_argument( "LiquidSpeciesCatalog::updateSpecies: " + reason );
		}
		desc.speciesId = speciesId;
		species_[speciesId] = desc;
		++cpuRevision_;
	}

	[[nodiscard]] size_t count() const noexcept { return species_.size(); }
	[[nodiscard]] size_t builtinCount() const noexcept { return kLiquidSpeciesBuiltinCount; }
	[[nodiscard]] size_t customCount() const noexcept {
		return species_.size() > kLiquidSpeciesBuiltinCount ? ( species_.size() - kLiquidSpeciesBuiltinCount )
															: 0u;
	}
	[[nodiscard]] const LiquidSpeciesGpu* data() const noexcept { return species_.data(); }
	[[nodiscard]] std::span<const LiquidSpeciesGpu> span() const noexcept { return species_; }
	[[nodiscard]] const LiquidSpeciesConfig& config() const noexcept { return config_; }
	[[nodiscard]] uint64_t cpuRevision() const noexcept { return cpuRevision_; }
	[[nodiscard]] size_t residentGpuBytes() const noexcept {
		return species_.size() * sizeof( LiquidSpeciesGpu );
	}

	[[nodiscard]] const LiquidSpeciesGpu& byId( uint32_t speciesId ) const {
		if ( speciesId >= species_.size() ) {
			throw std::out_of_range( "LiquidSpeciesCatalog::byId: speciesId out of range" );
		}
		return species_[speciesId];
	}

	[[nodiscard]] const LiquidSpeciesGpu* findById( uint32_t speciesId ) const noexcept {
		return speciesId < species_.size() ? &species_[speciesId] : nullptr;
	}

	// Zero-allocation O(1) lookup by species name with collision-safe string verification.
	[[nodiscard]] std::optional<uint32_t> findIdByName( std::string_view name ) const noexcept {
		const uint64_t h = hashName64( name );
		if ( const auto it = nameHashToId_.find( h ); it != nameHashToId_.end() ) {
			const uint32_t idx = it->second;
			if ( idx < names_.size() && names_[idx] == name ) {
				return idx;
			}
			for ( size_t i = 0u; i < names_.size(); ++i ) {
				if ( names_[i] == name ) {
					return static_cast<uint32_t>( i );
				}
			}
		}
		return std::nullopt;
	}

	[[nodiscard]] const LiquidSpeciesGpu* findByName( std::string_view name ) const noexcept {
		const auto id = findIdByName( name );
		return id.has_value() ? &species_[*id] : nullptr;
	}

	[[nodiscard]] std::string_view nameOf( uint32_t speciesId ) const noexcept {
		return speciesId < names_.size() ? std::string_view( names_[speciesId] ) : std::string_view{};
	}

#ifdef __OBJC__
	// Synchronizes the shared Apple Silicon Metal buffer. Steady-state syncs perform zero allocations.
	[[nodiscard]] bool syncGpuBuffer( id<MTLDevice> device, std::string* errOut = nullptr ) {
		if ( device == nil ) {
			if ( errOut != nullptr ) {
				*errOut = "LiquidSpeciesCatalog::syncGpuBuffer: nil MTLDevice";
			}
			return false;
		}
		if ( species_.empty() ) {
			if ( errOut != nullptr ) {
				*errOut = "LiquidSpeciesCatalog::syncGpuBuffer: empty species catalog";
			}
			return false;
		}
		if ( gpuBuffer_ == nil || species_.size() > gpuBufferCapacityCount_ ) {
			const size_t newCap = std::max<size_t>( species_.size(), gpuBufferCapacityCount_ * 2u );
			const size_t bytes = newCap * sizeof( LiquidSpeciesGpu );
			id<MTLBuffer> buf = [device newBufferWithLength:bytes options:MTLResourceStorageModeShared];
			if ( buf == nil ) {
				if ( errOut != nullptr ) {
					*errOut = "LiquidSpeciesCatalog::syncGpuBuffer: MTLBuffer allocation failed";
				}
				return false;
			}
			buf.label = @"OrraMetal.LiquidSpeciesCatalog";
			gpuBuffer_ = buf;
			gpuBufferCapacityCount_ = newCap;
			gpuRevision_ = 0ull;
		}
		if ( gpuRevision_ != cpuRevision_ ) {
			std::memcpy( gpuBuffer_.contents, species_.data(), species_.size() * sizeof( LiquidSpeciesGpu ) );
			gpuRevision_ = cpuRevision_;
		}
		return true;
	}

	[[nodiscard]] id<MTLBuffer> gpuBuffer() const noexcept { return gpuBuffer_; }
	[[nodiscard]] size_t gpuBufferCapacityCount() const noexcept { return gpuBufferCapacityCount_; }
	[[nodiscard]] uint64_t gpuRevision() const noexcept { return gpuRevision_; }

	void resetGpuBuffer() noexcept {
		gpuBuffer_ = nil;
		gpuBufferCapacityCount_ = 0u;
		gpuRevision_ = 0ull;
	}
#endif
};

} // namespace engine::physics::thermo
