// Live Apple Silicon Metal 3.1 GPU + C++20 CPU Verification Suite for OrraMetal
// Unified Spectral Optics (`SpectralOptics.h`) & Multi-Species Fluid Physics,
// Rheology, Chemistry & Aging Catalog (`LiquidSpecies.{h,hpp}`):
//   Suite 0: Exact GPU ABI (192 B, 16 B align), Strict Mirrored Config Loading,
//            Negative Controls, Unbounded Custom Species Registration & 0 Steady-State Allocs
//   Suite 1: Dense Energy Conservation (0 <= R, T <= 1), Exact Fresnel/Cauchy/Sellmeier/
//            Airy/Kubelka-Munk Mathematical Identities & White-Furnace Bounds
//   Suite 2: Physical Law Proofs — Lekner-Dorf Oil vs Water Darkening & Chroma Boost,
//            Blood Carreau-Yasuda Shear-Thinning, Fibrin Clotting & Bremmer (2011)
//            HbO2 -> met-Hb -> Hemichrome (T & RH kinetics), Oil Thin-Film Iridescence,
//            Iron-Gall Ink Oxidation & Washout Resistance, Brine Efflorescence,
//            Mud Yield Stress & Desiccation Cracks, Pine Resin Curing & Acid Etching
//   Suite 3: Strict -Werror Metal 3.1 Shader Compilation & Live CPU == GPU Parity (< 1e-4)

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Color/SpectralOptics.h"
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
std::atomic<uint64_t> gHeapAllocCount{ 0u };
} // namespace

void* operator new( std::size_t sz ) {
	const std::size_t req = sz > 0u ? sz : 1u;
	void* p = std::malloc( req );
	if ( !p ) {
		throw std::bad_alloc();
	}
	gHeapAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	return p;
}

void operator delete( void* p ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::core;
using namespace engine::color::optics;
using namespace engine::physics::thermo;

void need( bool ok, std::string_view msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full( msg );
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::filesystem::path resolveOrraRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::exists( cur / "OrraMetal/Engine/Color/SpectralOptics.h", ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::exists( cur / "Engine/Color/SpectralOptics.h", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return std::filesystem::path( "OrraMetal" );
}

std::string readTextFile( const std::filesystem::path& path ) {
	std::ifstream file( path );
	need( bool( file ), "Unable to open file: " + path.string() );
	return std::string{ std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
}

std::string stripPragmaOnce( std::string s ) {
	const std::string tag = "#pragma once";
	size_t pos = s.find( tag );
	while ( pos != std::string::npos ) {
		const size_t eol = s.find( '\n', pos );
		s.erase( pos, ( eol == std::string::npos ) ? ( s.size() - pos ) : ( eol - pos + 1u ) );
		pos = s.find( tag );
	}
	return s;
}

id<MTLLibrary> compileMetalStrict( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, std::string( "Metal shader compile failed for " ) + label, err );
	need( err == nil, std::string( "Metal shader emitted compiler warning (-Werror) for " ) + label, err );
	return lib;
}

bool inUnit01( float x ) noexcept {
	return std::isfinite( x ) && x >= 0.0f && x <= 1.0f;
}

bool inUnit01F3( OpticsF3 v ) noexcept {
	return inUnit01( v.x ) && inUnit01( v.y ) && inUnit01( v.z );
}

float relOrAbsErr( float a, float b ) noexcept {
	return std::fabs( a - b ) / std::max( 1.0f, std::fabs( b ) );
}

// ----------------------------------------------------------------------------
// Suite 0: ABI, Mirrored Config Validation, Negative Controls & Unbounded Catalog
// ----------------------------------------------------------------------------
void testAbiConfigAndCatalog( id<MTLDevice> gpu ) {
	static_assert( sizeof( LiquidSpeciesGpu ) == 192u, "LiquidSpeciesGpu must be 192 bytes" );
	static_assert( alignof( LiquidSpeciesGpu ) == 16u, "LiquidSpeciesGpu must be 16-byte aligned" );
	static_assert( sizeof( HemoglobinFractions ) == 16u, "HemoglobinFractions must be 16 bytes" );

	ConfigRegistry reg;
	auto cfgRes = LiquidSpeciesConfig::loadDefaultConfig( reg );
	need( bool( cfgRes ), "Failed loading liquid_species_config.json: " +
							  ( cfgRes ? std::string{} : cfgRes.error().format() ) );
	const LiquidSpeciesConfig& cfg = *cfgRes.value();
	need( std::fabs( cfg.defaultAmbientTempC - 20.0f ) < 1e-4f, "Unexpected default_ambient_temp_c" );
	need( std::fabs( cfg.defaultRelativeHumidity - 0.55f ) < 1e-4f, "Unexpected default_relative_humidity" );
	need( cfg.maxCustomSpeciesHint == 0u, "Expected unbounded max_custom_species_hint == 0" );
	need( cfg.enableHemoglobinBiphasicKinetics && cfg.enableCarreauYasudaRheology &&
			  cfg.enableSpectralAiryThinFilm && cfg.enableCoffeeRingOutflow &&
			  cfg.enableLeknerDorfIndexMatching,
		  "Expected all physics toggles enabled in default config" );

	// Negative control 1: unknown key rejected loudly
	auto badKey = reg.loadFromMemory<LiquidSpeciesConfig>(
		"Test/BadSpeciesKey",
		R"({"schema_version":1,"default_ambient_temp_c":20.0,"default_relative_humidity":0.55,
		"default_substrate_solid_ior":1.52,"max_custom_species_hint":0,
		"enable_hemoglobin_biphasic_kinetics":true,"enable_carreau_yasuda_rheology":true,
		"enable_spectral_airy_thin_film":true,"enable_coffee_ring_outflow":true,
		"enable_lekner_dorf_index_matching":true,"custom_species":[],"extra_typo_key":1})" );
	need( !badKey && badKey.error().code == ConfigErrorCode::UnknownKey,
		  "LiquidSpeciesConfig failed to reject unknown key" );

	// Negative control 2: schema_version mismatch rejected loudly
	auto badSchema = reg.loadFromMemory<LiquidSpeciesConfig>(
		"Test/BadSpeciesSchema",
		R"({"schema_version":99,"default_ambient_temp_c":20.0,"default_relative_humidity":0.55,
		"default_substrate_solid_ior":1.52,"max_custom_species_hint":0,
		"enable_hemoglobin_biphasic_kinetics":true,"enable_carreau_yasuda_rheology":true,
		"enable_spectral_airy_thin_film":true,"enable_coffee_ring_outflow":true,
		"enable_lekner_dorf_index_matching":true,"custom_species":[]})" );
	need( !badSchema && badSchema.error().code == ConfigErrorCode::SchemaVersionMismatch,
		  "LiquidSpeciesConfig failed to reject wrong schema_version" );

	// Negative control 3: out-of-range humidity rejected loudly
	auto badRh = reg.loadFromMemory<LiquidSpeciesConfig>(
		"Test/BadSpeciesRh",
		R"({"schema_version":1,"default_ambient_temp_c":20.0,"default_relative_humidity":1.5,
		"default_substrate_solid_ior":1.52,"max_custom_species_hint":0,
		"enable_hemoglobin_biphasic_kinetics":true,"enable_carreau_yasuda_rheology":true,
		"enable_spectral_airy_thin_film":true,"enable_coffee_ring_outflow":true,
		"enable_lekner_dorf_index_matching":true,"custom_species":[]})" );
	need( !badRh && badRh.error().code == ConfigErrorCode::RangeViolation,
		  "LiquidSpeciesConfig failed to reject humidity > 1.0" );

	// Negative control 4: unknown flag in custom_species rejected loudly
	auto badFlag = reg.loadFromMemory<LiquidSpeciesConfig>(
		"Test/BadCustomFlag",
		R"({"schema_version":1,"default_ambient_temp_c":20.0,"default_relative_humidity":0.55,
		"default_substrate_solid_ior":1.52,"max_custom_species_hint":0,
		"enable_hemoglobin_biphasic_kinetics":true,"enable_carreau_yasuda_rheology":true,
		"enable_spectral_airy_thin_film":true,"enable_coffee_ring_outflow":true,
		"enable_lekner_dorf_index_matching":true,"custom_species":[{
		"name":"mystery_fluid","flags":["not_a_real_flag"],"density_kg_m3":1000.0,
		"base_viscosity_pa_s":0.001,"zero_shear_viscosity_pa_s":0.001,"yield_stress_pa":0.0,
		"power_law_index_n":1.0,"relaxation_time_sec":0.0,"surface_tension_n_m":0.07,
		"d_sigma_dt_n_m_k":-0.0001,"contact_angle_adv_deg":35.0,"contact_angle_rec_deg":15.0,
		"vapor_pressure_20c_pa":2000.0,"volatility_scale":1.0,"boiling_temp_k":373.0,
		"freezing_temp_k":273.0,"ior_589":1.33,"abbe_number":55.0,"turbidity_scatter_m":0.0,
		"thin_film_max_nm":0.0,"absorption_fresh_rgb":[1,1,1],"chromophore_load":0.1,
		"absorption_aged_rgb":[1,1,1],"aged_ior":1.33,"stain_k_rgb":[0,0,0],
		"sorption_affinity":0.0,"stain_s_rgb":[0,0,0],"water_washout_solubility":1.0,
		"dried_crust_rgb":[1,1,1],"dried_crust_roughness":0.2,"chroma_retardation_rf":1.0,
		"coagulation_rate_per_s":0.0,"oxidation_rate_per_hr":0.0,"viscosity_activation_k":1800.0,
		"efflorescence_solute_frac":0.0,"desiccation_shrinkage":0.0,"corrosive_etch_rate_per_hr":0.0,
		"coffee_ring_affinity":0.0}]})" );
	need( !badFlag && badFlag.error().code == ConfigErrorCode::RangeViolation,
		  "LiquidSpeciesConfig failed to reject invalid custom species flag" );

	// Negative control 5: colliding built-in name rejected loudly
	auto dupName = reg.loadFromMemory<LiquidSpeciesConfig>(
		"Test/DupBuiltinName",
		R"({"schema_version":1,"default_ambient_temp_c":20.0,"default_relative_humidity":0.55,
		"default_substrate_solid_ior":1.52,"max_custom_species_hint":0,
		"enable_hemoglobin_biphasic_kinetics":true,"enable_carreau_yasuda_rheology":true,
		"enable_spectral_airy_thin_film":true,"enable_coffee_ring_outflow":true,
		"enable_lekner_dorf_index_matching":true,"custom_species":[{
		"name":"fresh_water","flags":[],"density_kg_m3":1000.0,
		"base_viscosity_pa_s":0.001,"zero_shear_viscosity_pa_s":0.001,"yield_stress_pa":0.0,
		"power_law_index_n":1.0,"relaxation_time_sec":0.0,"surface_tension_n_m":0.07,
		"d_sigma_dt_n_m_k":-0.0001,"contact_angle_adv_deg":35.0,"contact_angle_rec_deg":15.0,
		"vapor_pressure_20c_pa":2000.0,"volatility_scale":1.0,"boiling_temp_k":373.0,
		"freezing_temp_k":273.0,"ior_589":1.33,"abbe_number":55.0,"turbidity_scatter_m":0.0,
		"thin_film_max_nm":0.0,"absorption_fresh_rgb":[1,1,1],"chromophore_load":0.1,
		"absorption_aged_rgb":[1,1,1],"aged_ior":1.33,"stain_k_rgb":[0,0,0],
		"sorption_affinity":0.0,"stain_s_rgb":[0,0,0],"water_washout_solubility":1.0,
		"dried_crust_rgb":[1,1,1],"dried_crust_roughness":0.2,"chroma_retardation_rf":1.0,
		"coagulation_rate_per_s":0.0,"oxidation_rate_per_hr":0.0,"viscosity_activation_k":1800.0,
		"efflorescence_solute_frac":0.0,"desiccation_shrinkage":0.0,"corrosive_etch_rate_per_hr":0.0,
		"coffee_ring_affinity":0.0}]})" );
	need( !dupName && dupName.error().code == ConfigErrorCode::RangeViolation,
		  "LiquidSpeciesConfig failed to reject built-in name collision" );

	// Positive JSON custom species registration (liquid mercury)
	auto customCfg = reg.loadFromMemory<LiquidSpeciesConfig>(
		"Test/CustomMercury",
		R"({"schema_version":1,"default_ambient_temp_c":20.0,"default_relative_humidity":0.50,
		"default_substrate_solid_ior":1.54,"max_custom_species_hint":64,
		"enable_hemoglobin_biphasic_kinetics":true,"enable_carreau_yasuda_rheology":true,
		"enable_spectral_airy_thin_film":true,"enable_coffee_ring_outflow":true,
		"enable_lekner_dorf_index_matching":true,"custom_species":[{
		"name":"liquid_mercury","flags":["hydrophobic_oil"],"density_kg_m3":13534.0,
		"base_viscosity_pa_s":0.001526,"zero_shear_viscosity_pa_s":0.001526,"yield_stress_pa":0.0,
		"power_law_index_n":1.0,"relaxation_time_sec":0.0,"surface_tension_n_m":0.4865,
		"d_sigma_dt_n_m_k":-0.000205,"contact_angle_adv_deg":142.0,"contact_angle_rec_deg":128.0,
		"vapor_pressure_20c_pa":0.16,"volatility_scale":0.0001,"boiling_temp_k":629.88,
		"freezing_temp_k":234.32,"ior_589":1.73,"abbe_number":25.0,"turbidity_scatter_m":0.0,
		"thin_film_max_nm":0.0,"absorption_fresh_rgb":[9000,9000,9000],"chromophore_load":0.0,
		"absorption_aged_rgb":[9000,9000,9000],"aged_ior":1.73,"stain_k_rgb":[0,0,0],
		"sorption_affinity":0.0,"stain_s_rgb":[0,0,0],"water_washout_solubility":0.0,
		"dried_crust_rgb":[0.78,0.79,0.80],"dried_crust_roughness":0.05,"chroma_retardation_rf":1.0,
		"coagulation_rate_per_s":0.0,"oxidation_rate_per_hr":0.0,"viscosity_activation_k":310.0,
		"efflorescence_solute_frac":0.0,"desiccation_shrinkage":0.0,"corrosive_etch_rate_per_hr":0.0,
		"coffee_ring_affinity":0.0}]})" );
	need( bool( customCfg ), "Failed parsing custom liquid_mercury species JSON: " +
								 ( customCfg ? std::string{} : customCfg.error().format() ) );

	LiquidSpeciesCatalog catalog;
	catalog.initializeFromConfig( *customCfg.value() );
	need( catalog.count() == kLiquidSpeciesBuiltinCount + 1u, "Expected 14 builtins + 1 JSON custom species" );
	const LiquidSpeciesGpu* hg = catalog.findByName( "liquid_mercury" );
	need( hg != nullptr && std::fabs( hg->densityKgM3 - 13534.0f ) < 1e-2f && hg->contactAngleAdvDeg > 140.0f,
		  "Custom JSON species liquid_mercury lookup/data mismatch" );

	// Validate all 14 built-in presets pass physical invariant checks
	for ( uint32_t i = 0u; i < kLiquidSpeciesBuiltinCount; ++i ) {
		std::string reason;
		need( validateLiquidSpeciesGpu( catalog.byId( i ), &reason ),
			  "Built-in species failed validation: " + reason );
		need( catalog.byId( i ).speciesId == i, "Built-in speciesId index mismatch" );
	}

	// Prove unbounded custom species registration (> 64 custom species dynamically!)
	for ( uint32_t c = 0u; c < 80u; ++c ) {
		LiquidSpeciesGpu custom = makeBuiltinLiquidSpecies( kLiquidSpeciesFreshWater );
		custom.densityKgM3 = 900.0f + static_cast<float>( c ) * 5.0f;
		custom.ior589 = 1.33f + static_cast<float>( c ) * 0.002f;
		const uint32_t id = catalog.registerSpecies( "custom_dye_" + std::to_string( c ), custom );
		need( id == kLiquidSpeciesBuiltinCount + 1u + c, "Unexpected assigned custom speciesId" );
	}
	need( catalog.count() == kLiquidSpeciesBuiltinCount + 81u,
		  "Unbounded species registration count mismatch" );

	// Negative boundary test: invalid species rejected loudly by registerSpecies
	bool threwInvalid = false;
	try {
		LiquidSpeciesGpu bad = makeBuiltinLiquidSpecies( kLiquidSpeciesFreshWater );
		bad.densityKgM3 = -10.0f;
		(void)catalog.registerSpecies( "negative_density_fluid", bad );
	} catch ( const std::invalid_argument& ) {
		threwInvalid = true;
	}
	need( threwInvalid, "registerSpecies failed to reject negative density" );

	// GPU sync + zero steady-state heap allocation proof
	std::string gpuErr;
	need( catalog.syncGpuBuffer( gpu, &gpuErr ), "Initial syncGpuBuffer failed: " + gpuErr );
	need( catalog.gpuBuffer() != nil, "syncGpuBuffer returned nil buffer" );

	const uint64_t allocsBefore = gHeapAllocCount.load( std::memory_order_relaxed );
	for ( int iter = 0; iter < 500; ++iter ) {
		const LiquidSpeciesGpu* b = catalog.findByName( "arterial_blood" );
		const LiquidSpeciesGpu* o = catalog.findByName( "crude_motor_oil" );
		const LiquidSpeciesGpu* m = catalog.findByName( "liquid_mercury" );
		need( b != nullptr && o != nullptr && m != nullptr, "Steady-state name lookup failed" );
		need( catalog.syncGpuBuffer( gpu, &gpuErr ), "Steady-state syncGpuBuffer failed" );
	}
	LiquidSpeciesGpu updated = *catalog.findByName( "custom_dye_0" );
	updated.ior589 = 1.41f;
	catalog.updateSpecies( updated.speciesId, updated );
	need( catalog.syncGpuBuffer( gpu, &gpuErr ), "In-place update syncGpuBuffer failed" );
	const uint64_t allocsAfter = gHeapAllocCount.load( std::memory_order_relaxed );
	need( allocsAfter == allocsBefore,
		  "Expected 0 steady-state heap allocations, got " + std::to_string( allocsAfter - allocsBefore ) );

	// Lean memory check: 14 built-ins = 2,688 B vs UE 5.9 fluid/material parameter tables (> 64 KiB)
	const size_t builtinBytes = kLiquidSpeciesBuiltinCount * sizeof( LiquidSpeciesGpu );
	need( builtinBytes == 2688u && builtinBytes < 4096u, "Unexpected built-in catalog GPU footprint" );

	std::printf( "[PASS] Suite 0: LiquidSpeciesGpu=%zu B (align %zu B), 14 builtins=%zu B (< 3 KiB), "
				 "strict mirrored JSON + 5 negative controls + 81 unbounded custom species + 0 steady allocs\n",
				 sizeof( LiquidSpeciesGpu ), alignof( LiquidSpeciesGpu ), builtinBytes );
}

// ----------------------------------------------------------------------------
// Suite 1: Energy Conservation & Optical Mathematical Oracles
// ----------------------------------------------------------------------------
void testOpticsConservationAndOracles() {
	// 1A. Fresnel exact independent oracles
	const float f0Glass = fresnelDielectricScalar( 1.0f, 1.0f, 1.5f );
	need( std::fabs( f0Glass - 0.04f ) < 1e-6f, "Fresnel normal incidence glass F0 != 0.04" );
	need( fresnelDielectricScalar( 0.7f, 1.4f, 1.4f ) < 1e-6f, "Fresnel matched IOR must be 0" );
	need( std::fabs( fresnelDielectricScalar( 0.0f, 1.0f, 1.333f ) - 1.0f ) < 1e-6f,
		  "Fresnel grazing incidence must be 1" );
	need( std::fabs( fresnelDielectricScalar( 0.5f, 1.5f, 1.0f ) - 1.0f ) < 1e-6f,
		  "Fresnel beyond critical angle must exhibit exact TIR == 1" );

	// 1B. Sellmeier & Cauchy dispersion physical checks
	const float waterBlue = evalSellmeierIor( 450.0f, 0.75831f, 0.01007f, 0.08495f, 8.91377f );
	const float waterYellow = evalSellmeierIor( 589.29f, 0.75831f, 0.01007f, 0.08495f, 8.91377f );
	const float waterRed = evalSellmeierIor( 656.27f, 0.75831f, 0.01007f, 0.08495f, 8.91377f );
	need( waterBlue > waterYellow && waterYellow > waterRed, "Water Sellmeier normal dispersion violated" );
	need( std::fabs( waterYellow - 1.3332f ) < 0.001f, "Water Sellmeier n(589 nm) mismatch" );

	const float diamondD = evalSellmeierIor( 589.29f, 4.3356f, 0.011236f, 0.3306f, 0.030625f );
	need( std::fabs( diamondD - 2.4173f ) < 0.002f, "Diamond Sellmeier n(589 nm) mismatch" );

	const float cD = evalCauchyIor( 589.29f, 1.333f, 55.7f );
	const float cF = evalCauchyIor( 486.1327f, 1.333f, 55.7f );
	const float cC = evalCauchyIor( 656.2725f, 1.333f, 55.7f );
	const float abbeRecovered = ( cD - 1.0f ) / ( cF - cC );
	need( std::fabs( cD - 1.333f ) < 1e-6f, "Cauchy calibration at 589.29 nm failed" );
	need( std::fabs( abbeRecovered - 55.7f ) < 1e-3f, "Cauchy Abbe number round-trip failed" );

	// 1C. Airy wave-optics analytical identities: bare limit + Newton black soap bubble + quarter-wave peak
	const float bareAiry = evalAiryReflectanceWavelength( 550.0f, 0.65f, 0.0f, 1.0f, 1.485f, 1.52f, 0.0f );
	const float bareFresnel = fresnelDielectricScalar( 0.65f, 1.0f, 1.52f );
	need( std::fabs( bareAiry - bareFresnel ) < 1e-5f,
		  "Airy thin film at d=0 failed to reduce identically to bare 0->2 Fresnel" );

	const float soapBlack = evalAiryReflectanceWavelength( 550.0f, 1.0f, 0.0f, 1.0f, 1.333f, 1.0f, 0.0f );
	need( soapBlack < 1e-6f, "Soap bubble Newton black film (d=0) must have R == 0" );
	const float soapQuarterWaveNm = 550.0f / ( 4.0f * 1.333f );
	const float soapPeak =
		evalAiryReflectanceWavelength( 550.0f, 1.0f, soapQuarterWaveNm, 1.0f, 1.333f, 1.0f, 0.0f );
	const float r01Soap = ( 1.0f - 1.333f ) / ( 1.0f + 1.333f );
	const float expectedSoapPeak =
		( 2.0f * r01Soap / ( 1.0f + r01Soap * r01Soap ) ) * ( 2.0f * r01Soap / ( 1.0f + r01Soap * r01Soap ) );
	need( std::fabs( soapPeak - expectedSoapPeak ) < 1e-4f,
		  "Soap bubble quarter-wave constructive peak disagrees with Born & Wolf oracle" );

	// White-furnace flat spectrum preservation: matched film=substrate (n1 == n2 == 1.5) -> constant 0.04 RGB
	const OpticsF3 flatRgb = evalAiryThinFilmRgb( 1.0f, 400.0f, 1.0f, 1.5f, 1.5f, 0.0f );
	need( std::fabs( flatRgb.x - 0.04f ) < 1e-4f && std::fabs( flatRgb.y - 0.04f ) < 1e-4f &&
			  std::fabs( flatRgb.z - 0.04f ) < 1e-4f,
		  "16-pt CIE Airy RGB failed flat-spectrum equal-energy normalization" );

	// 1D. Dense energy conservation sweeps across Airy, Belcour-Barla, Beer-Lambert, KM & Lekner-Dorf
	uint64_t sweepCount = 0u;
	for ( int ai = 0; ai < 12; ++ai ) {
		const float cosT = 0.01f + ( 0.99f * static_cast<float>( ai ) ) / 11.0f;
		for ( int di = 0; di < 15; ++di ) {
			const float dNm = static_cast<float>( di ) * 140.0f;
			for ( float k2 : { 0.0f, 1.5f, 3.5f } ) {
				for ( float lam : { 380.0f, 460.0f, 550.0f, 650.0f, 780.0f } ) {
					const float rLam = evalAiryReflectanceWavelength( lam, cosT, dNm, 1.0f, 1.485f, 1.52f, k2 );
					need( inUnit01( rLam ), "Airy spectral reflectance left [0, 1]" );
					++sweepCount;
				}
				const OpticsF3 rAiry = evalAiryThinFilmRgb( cosT, dNm, 1.0f, 1.485f, 1.52f, k2 );
				need( inUnit01F3( rAiry ), "Airy RGB reflectance left [0, 1]^3" );
				++sweepCount;
			}
			for ( OpticsF3 f0 : { OpticsF3{ 0.02f, 0.02f, 0.02f }, OpticsF3{ 0.04f, 0.04f, 0.04f },
								  OpticsF3{ 0.56f, 0.57f, 0.58f }, OpticsF3{ 0.95f, 0.78f, 0.34f } } ) {
				const OpticsF3 rBb = evalBelcourBarlaThinFilmRgb( cosT, dNm, 1.485f, f0 );
				need( inUnit01F3( rBb ), "Belcour-Barla thin-film RGB left [0, 1]^3" );
				++sweepCount;
			}
		}
	}

	// 1E. Two-way Beer-Lambert Snell oblique grazing darkening proof
	const OpticsF3 bloodSigma{ 320.0f, 11500.0f, 18500.0f };
	const OpticsF3 tNormal = evalTwoWayFilmTransmittance( bloodSigma, 0.0004f, 1.0f, 1.0f, 1.39f );
	const OpticsF3 tGrazing = evalTwoWayFilmTransmittance( bloodSigma, 0.0004f, 0.15f, 0.15f, 1.39f );
	need( inUnit01F3( tNormal ) && inUnit01F3( tGrazing ), "Beer-Lambert transmittance left [0, 1]^3" );
	need( tGrazing.x < tNormal.x && tGrazing.y <= tNormal.y && tGrazing.z <= tNormal.z,
		  "Oblique grazing two-way film path failed to darken relative to normal incidence" );

	// 1F. Kubelka-Munk exact round-trip & extreme K/S stability (no float32 cancellation)
	for ( int i = 1; i <= 19; ++i ) {
		const float rVal = static_cast<float>( i ) * 0.05f;
		const OpticsF3 rIn{ rVal, rVal * 0.6f, rVal * 0.25f };
		const OpticsF3 ks = kubelkaMunkFromAlbedo( rIn );
		const OpticsF3 rOut = kubelkaMunkReflectance( ks, OpticsF3{ 1.0f, 1.0f, 1.0f } );
		need( std::fabs( rOut.x - rIn.x ) < 1e-4f && std::fabs( rOut.y - rIn.y ) < 1e-4f &&
				  std::fabs( rOut.z - rIn.z ) < 1e-4f,
			  "Kubelka-Munk inverse/forward round-trip exceeded 1e-4" );
	}
	const OpticsF3 extremeBlack =
		kubelkaMunkReflectance( OpticsF3{ 1e5f, 1e5f, 1e5f }, OpticsF3{ 1.0f, 1.0f, 1.0f } );
	need( inUnit01F3( extremeBlack ) && extremeBlack.x > 0.0f && extremeBlack.x < 1e-4f,
		  "Kubelka-Munk large K/S cancellation guard failed" );

	std::printf( "[PASS] Suite 1: %llu energy-conservation sweeps in [0,1], Fresnel/Sellmeier/Cauchy/Airy/"
				 "Kubelka-Munk analytical oracles & White-Furnace verified\n",
				 static_cast<unsigned long long>( sweepCount ) );
}

// ----------------------------------------------------------------------------
// Suite 2: Physical Law Proofs Across Species & Spectral Aging
// ----------------------------------------------------------------------------
void testPhysicalLawsAndSpecies() {
	// 2A. Stern (1964) / Lekner & Dorf (1988) porous wet darkening: Oil > Water + Chroma Boost
	const float riAir = evalLeknerDorfInternalReflection( 1.0f );
	const float riWater = evalLeknerDorfInternalReflection( 1.333f );
	const float riOil = evalLeknerDorfInternalReflection( 1.485f );
	const float riGlass = evalLeknerDorfInternalReflection( 1.50f );
	need( riAir < 1e-6f, "R_i(1.0) must be 0" );
	need( std::fabs( riWater - 0.4746f ) < 0.002f, "R_i(water=1.333) disagrees with Stern/Lekner-Dorf 0.4746" );
	need( std::fabs( riOil - 0.5871f ) < 0.002f, "R_i(oil=1.485) disagrees with Stern/Lekner-Dorf 0.5871" );
	need( std::fabs( riGlass - 0.5963f ) < 0.002f, "R_i(1.50) disagrees with Saunderson 0.5963" );
	need( riOil > riWater, "Oil must exhibit higher internal TIR probability than water" );

	const OpticsF3 sandstoneDry{ 0.55f, 0.42f, 0.28f };
	const OpticsF3 unchangedDry = evalLeknerDorfWetAlbedo( sandstoneDry, 0.0f, 0.22f, 1.485f, 1.54f );
	need( std::fabs( unchangedDry.x - sandstoneDry.x ) < 1e-6f &&
			  std::fabs( unchangedDry.y - sandstoneDry.y ) < 1e-6f &&
			  std::fabs( unchangedDry.z - sandstoneDry.z ) < 1e-6f,
		  "Zero pore saturation must leave dry albedo untouched" );

	const OpticsF3 wetWater = evalLeknerDorfWetAlbedo( sandstoneDry, 1.0f, 0.22f, 1.333f, 1.54f );
	const OpticsF3 wetOil = evalLeknerDorfWetAlbedo( sandstoneDry, 1.0f, 0.22f, 1.485f, 1.54f );
	need( inUnit01F3( wetWater ) && inUnit01F3( wetOil ), "Wet albedos left [0, 1]^3" );
	need( wetOil.x < wetWater.x && wetWater.x < sandstoneDry.x && wetOil.y < wetWater.y &&
			  wetWater.y < sandstoneDry.y && wetOil.z < wetWater.z && wetWater.z < sandstoneDry.z,
		  "Oil (n=1.485) must darken porous sandstone (n=1.54) strictly MORE than water (n=1.333)" );
	const float chromaDry = sandstoneDry.x / sandstoneDry.z;
	const float chromaWater = wetWater.x / wetWater.z;
	const float chromaOil = wetOil.x / wetOil.z;
	need( chromaOil > chromaWater && chromaWater > chromaDry,
		  "Lekner-Dorf multi-bounce TIR must elevate chroma naturally (oil > water > dry)" );

	// 2B. Arterial & Venous Blood: Carreau-Yasuda Shear-Thinning, Coagulation & Bremmer (2011) Aging
	const LiquidSpeciesGpu artBlood = makeBuiltinLiquidSpecies( kLiquidSpeciesArterialBlood );
	const LiquidSpeciesGpu venBlood = makeBuiltinLiquidSpecies( kLiquidSpeciesVenousBlood );

	const float muLowShear = evalEffectiveViscosityPaS( artBlood, 0.1f, 0.0f, 25.0f );
	const float muHighShear = evalEffectiveViscosityPaS( artBlood, 1000.0f, 0.0f, 25.0f );
	need( muLowShear / muHighShear > 5.0f,
		  "ArterialBlood Carreau-Yasuda shear-thinning ratio (0.1/s -> 1000/s) must exceed 5x" );

	const SpeciesAgeOptics bloodT0 = evalSpeciesAgeOptics( artBlood, 0.0f, 25.0f, 0.50f, 1.0f );
	const SpeciesAgeOptics bloodClot15m = evalSpeciesAgeOptics( artBlood, 900.0f, 25.0f, 0.50f, 0.85f );
	const float muClotted = evalEffectiveViscosityPaS( artBlood, 10.0f, bloodClot15m.gelFrac01, 25.0f );
	const float muFresh10 = evalEffectiveViscosityPaS( artBlood, 10.0f, 0.0f, 25.0f );
	const float yieldClotted = evalYieldStressPa( artBlood, bloodClot15m.gelFrac01 );
	need( bloodT0.gelFrac01 < 1e-5f && bloodClot15m.gelFrac01 > 0.90f,
		  "Blood fibrin gelation kinetics failed" );
	need( muClotted / muFresh10 > 50.0f && yieldClotted > 15.0f,
		  "Coagulated blood viscosity spike (>50x) or clot yield stress (>15 Pa) failed" );

	// Spectral trajectory: bright crimson (t=0) -> dark burgundy (t=2h @ 25C) -> near-black crust (t=48h @ 65%
	// RH)
	const SpeciesAgeOptics blood2h = evalSpeciesAgeOptics( artBlood, 7200.0f, 25.0f, 0.50f, 0.50f );
	const SpeciesAgeOptics blood48h = evalSpeciesAgeOptics( artBlood, 172800.0f, 25.0f, 0.65f, 0.0f );
	const OpticsF3 transFresh = evalTwoWayFilmTransmittance( bloodT0.sigmaAMPerM, 0.00035f, 1.0f, 1.0f, 1.39f );
	const OpticsF3 trans2h = evalTwoWayFilmTransmittance( blood2h.sigmaAMPerM, 0.00035f, 1.0f, 1.0f, 1.39f );
	const OpticsF3 trans48h = evalTwoWayFilmTransmittance( blood48h.sigmaAMPerM, 0.00035f, 1.0f, 1.0f, 1.39f );
	need( transFresh.x > 0.70f && transFresh.x > 50.0f * transFresh.y && transFresh.x > 100.0f * transFresh.z,
		  "Fresh arterial blood must transmit bright crimson (R >> G, B)" );
	need( trans2h.x < 0.55f * transFresh.x && trans2h.x > trans48h.x,
		  "2-hour aged blood must darken to burgundy below fresh crimson" );
	need( trans48h.x < 0.03f && blood48h.sigmaAMPerM.x > 14.0f * bloodT0.sigmaAMPerM.x,
		  "48-hour aged blood hemichrome crust must darken to brown/near-black" );
	need( blood48h.desiccationCrack01 > 0.50f, "Dried blood crust must exhibit desiccation cracking" );

	// Bremmer et al. (2011) temperature & humidity laws:
	//   - Higher T accelerates HbO2 -> met-Hb
	//   - Higher RH accelerates met-Hb -> hemichrome while leaving HbO2 invariant
	const HemoglobinFractions hb2hCold = evalHemoglobinAging( 7200.0f, 10.0f, 0.50f );
	const HemoglobinFractions hb2hWarm = evalHemoglobinAging( 7200.0f, 25.0f, 0.50f );
	const HemoglobinFractions hb2hHot = evalHemoglobinAging( 7200.0f, 37.0f, 0.50f );
	need( hb2hHot.hbo2 < hb2hWarm.hbo2 && hb2hWarm.hbo2 < hb2hCold.hbo2,
		  "Temperature must accelerate HbO2 -> met-Hb oxidation" );

	const HemoglobinFractions hb24hDry = evalHemoglobinAging( 86400.0f, 25.0f, 0.20f );
	const HemoglobinFractions hb24hHumid = evalHemoglobinAging( 86400.0f, 25.0f, 0.85f );
	need( std::fabs( hb24hDry.hbo2 - hb24hHumid.hbo2 ) < 1e-5f,
		  "Bremmer (2011) law: HbO2 oxidation must be independent of relative humidity" );
	need( hb24hHumid.hemichrome > 2.0f * hb24hDry.hemichrome,
		  "Bremmer (2011) law: higher humidity must strongly accelerate met-Hb -> hemichrome" );
	for ( HemoglobinFractions h : { hb2hCold, hb2hWarm, hb2hHot, hb24hDry, hb24hHumid } ) {
		need( std::fabs( ( h.hbo2 + h.metHb + h.hemichrome ) - 1.0f ) < 1e-5f,
			  "Hemoglobin derivative mass conservation (sum == 1) violated" );
	}

	const SpeciesAgeOptics venT0 = evalSpeciesAgeOptics( venBlood, 0.0f, 25.0f, 0.50f, 1.0f );
	need( venT0.sigmaAMPerM.x > 3.0f * bloodT0.sigmaAMPerM.x,
		  "Fresh venous blood must start darker crimson-maroon than arterial blood" );

	// 2C. Oil Slick Thin-Film Airy Iridescence (100..900 nm)
	const LiquidSpeciesGpu oil = makeBuiltinLiquidSpecies( kLiquidSpeciesCrudeMotorOil );
	const OpticsF3 oil320 = evalAiryThinFilmRgb( 0.85f, 320.0f, 1.0f, oil.ior589, 1.333f, 0.0f );
	const OpticsF3 oil500 = evalAiryThinFilmRgb( 0.85f, 500.0f, 1.0f, oil.ior589, 1.333f, 0.0f );
	const OpticsF3 oil700 = evalAiryThinFilmRgb( 0.85f, 700.0f, 1.0f, oil.ior589, 1.333f, 0.0f );
	need( oil320.x > oil320.y && oil320.y > oil320.z, "320 nm oil slick should peak warm gold/red" );
	need( oil500.y > oil500.x && oil500.y > oil500.z, "500 nm oil slick should peak emerald green" );
	need( oil700.z > 1.8f * oil320.z, "700 nm oil slick should shift strongly into cyan/blue" );
	const OpticsF3 bb500 =
		evalBelcourBarlaThinFilmRgb( 0.85f, 500.0f, oil.ior589, OpticsF3{ 0.0204f, 0.0204f, 0.0204f } );
	need( std::fabs( bb500.x - oil500.x ) < 0.015f && std::fabs( bb500.y - oil500.y ) < 0.015f &&
			  std::fabs( bb500.z - oil500.z ) < 0.015f,
		  "3-harmonic Belcour-Barla deviated from 16-pt Airy on 500 nm oil-on-water film" );

	// 2D. Iron-Gall Ink oxidation & washout resistance
	const LiquidSpeciesGpu ink = makeBuiltinLiquidSpecies( kLiquidSpeciesIronGallInk );
	const SpeciesAgeOptics inkFresh = evalSpeciesAgeOptics( ink, 0.0f, 22.0f, 0.50f, 0.50f );
	const SpeciesAgeOptics inkAged = evalSpeciesAgeOptics( ink, 86400.0f, 22.0f, 0.50f, 0.0f );
	const OpticsF3 parchment{ 0.82f, 0.78f, 0.68f };
	const OpticsF3 inkFreshStain =
		evalPorousStainAlbedo( parchment, inkFresh.stainK, inkFresh.stainS, 1.0f, 0.0f, ink.ior589, 0.25f );
	const OpticsF3 inkAgedStain =
		evalPorousStainAlbedo( parchment, inkAged.stainK, inkAged.stainS, 1.0f, 0.0f, ink.ior589, 0.25f );
	need( inkFreshStain.z > inkFreshStain.x * 0.90f, "Fresh iron-gall ink should carry slate/blue character" );
	need( inkAgedStain.x < 0.14f && inkAgedStain.y < 0.14f && inkAgedStain.z < 0.14f,
		  "Oxidized iron-gall ink must darken into permanent jet-black stain" );
	need( speciesWashoutSolubility( ink ) < 0.10f && speciesSorptionAffinity( ink ) > 0.90f,
		  "Iron-gall ink must strongly resist water washout" );

	// 2E. Seawater Brine white high-roughness efflorescence
	const LiquidSpeciesGpu brine = makeBuiltinLiquidSpecies( kLiquidSpeciesSeawaterBrine );
	const SpeciesAgeOptics brineDry = evalSpeciesAgeOptics( brine, 7200.0f, 22.0f, 0.45f, 0.0f );
	const OpticsF3 darkBasalt{ 0.12f, 0.12f, 0.13f };
	const OpticsF3 saltedBasalt =
		evalPorousStainAlbedo( darkBasalt, brineDry.stainK, brineDry.stainS, 1.0f, 0.0f, brine.ior589, 0.15f );
	need( brineDry.efflorescenceCover01 > 0.95f && brineDry.crustRoughness > 0.80f,
		  "Dried seawater brine must form high-roughness halite efflorescence" );
	need( saltedBasalt.x > darkBasalt.x * 2.0f && saltedBasalt.y > darkBasalt.y * 2.0f &&
			  saltedBasalt.z > darkBasalt.z * 2.0f,
		  "White halite salt crust must visibly lighten dark basalt via Kubelka-Munk scattering" );

	// 2F. Mud Silt Slurry, Volcanic Ash, Pine Resin, Corrosive Acid, Ethanol & Surfactant Soap
	const LiquidSpeciesGpu mud = makeBuiltinLiquidSpecies( kLiquidSpeciesMudSiltSlurry );
	const SpeciesAgeOptics mudDry = evalSpeciesAgeOptics( mud, 14400.0f, 24.0f, 0.40f, 0.0f );
	need( evalYieldStressPa( mud, 0.0f ) >= 6.0f && mud.chromaRetardationRf < 0.20f &&
			  mudDry.desiccationCrack01 > 0.85f && mudDry.crustRoughness > 0.90f,
		  "MudSiltSlurry Herschel-Bulkley yield stress, low Rf, or desiccation cracks failed" );

	const LiquidSpeciesGpu resin = makeBuiltinLiquidSpecies( kLiquidSpeciesPineResinSap );
	const SpeciesAgeOptics resinCured = evalSpeciesAgeOptics( resin, 172800.0f, 22.0f, 0.50f, 0.0f );
	need( resin.baseViscosityPaS >= 2.0f && resinCured.gelFrac01 > 0.95f &&
			  resinCured.crustRoughness <= 0.15f && resinCured.effectiveIor > 1.53f,
		  "PineResinSap must cure into glossy high-IOR amber solid" );

	const LiquidSpeciesGpu acid = makeBuiltinLiquidSpecies( kLiquidSpeciesCorrosiveAcid );
	const SpeciesAgeOptics acid2h = evalSpeciesAgeOptics( acid, 7200.0f, 22.0f, 0.50f, 1.0f );
	need( acid2h.corrosiveEtchDeltaRough > 0.30f, "CorrosiveAcid must etch substrate roughness upward" );

	const LiquidSpeciesGpu ethanol = makeBuiltinLiquidSpecies( kLiquidSpeciesEthanolSolvent );
	const LiquidSpeciesGpu soap = makeBuiltinLiquidSpecies( kLiquidSpeciesSurfactantSoap );
	need( ethanol.volatilityScale > 2.0f && ethanol.surfaceTensionNm < 0.025f &&
			  ( ethanol.flags & kLiquidFlagSolventDegreaser ) != 0u,
		  "EthanolSolvent volatility/surface-tension/degreaser check failed" );
	need( soap.surfaceTensionNm < 0.030f && ( soap.flags & kLiquidFlagThinFilmIridescent ) != 0u &&
			  ( soap.flags & kLiquidFlagSolventDegreaser ) != 0u,
		  "SurfactantSoap thin-film/degreaser check failed" );

	std::printf(
		"[PASS] Suite 2: Lekner-Dorf oil>water darkening (%.3f < %.3f < %.3f, R/B %.2f>%.2f>%.2f), "
		"Blood shear=%.1fx / clot=%.0fx / Bremmer T+RH, Oil iridescence, Ink/Brine/Mud/Resin/Acid verified\n",
		wetOil.x, wetWater.x, sandstoneDry.x, chromaOil, chromaWater, chromaDry, muLowShear / muHighShear,
		muClotted / muFresh10 );
}

// ----------------------------------------------------------------------------
// Suite 3: Live Metal 3.1 Compute Shader CPU == GPU Parity (< 1e-4)
// ----------------------------------------------------------------------------
struct ParityQuery {
	uint32_t speciesId;
	float cosTheta;
	float thicknessNm;
	float shearRatePerS;
	float ageSec;
	float tempC;
	float rh01;
	float wetness01;
	simd_float4 dryAlbedoAndPorosity; // xyz = dry albedo, w = porosity
};
static_assert( sizeof( ParityQuery ) == 48u, "ParityQuery ABI must be 48 bytes" );

struct ParityOutput {
	simd_float4 airyRgbAndFresnel;	  // xyz = Airy RGB, w = Fresnel scalar
	simd_float4 belcourRgbAndCauchy;  // xyz = Belcour-Barla RGB, w = Cauchy IOR(486nm)
	simd_float4 wetAlbedoAndRi;		  // xyz = Lekner-Dorf wet albedo, w = R_i
	simd_float4 stainAlbedoAndTransR; // xyz = porous stain albedo, w = 2-way transmittance R
	simd_float4 sigmaAAndViscosity;	  // xyz = aged sigmaA, w = effective viscosity
	simd_float4 stainKAndYield;		  // xyz = aged stainK, w = yield stress
	simd_float4 ageScalars;			  // x = gelFrac, y = oxFrac, z = crustRough, w = effectiveIor
	simd_float4 surfaceFlagsScalars; // x = efflorescence, y = desiccation, z = corrosiveEtch, w = airyLambda550
};
static_assert( sizeof( ParityOutput ) == 128u, "ParityOutput ABI must be 128 bytes" );

void testMetalGpuParity( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const std::filesystem::path& orraRoot ) {
	const std::string opticsSrc = stripPragmaOnce( readTextFile( orraRoot / "Engine/Color/SpectralOptics.h" ) );
	const std::string speciesSrc =
		stripPragmaOnce( readTextFile( orraRoot / "Engine/Physics/Thermo/LiquidSpecies.h" ) );

	const std::string kernelSrc = R"METAL(
using namespace metal;
using namespace engine::color::optics;
using namespace engine::physics::thermo;

struct ParityQuery {
	uint32_t speciesId;
	float cosTheta;
	float thicknessNm;
	float shearRatePerS;
	float ageSec;
	float tempC;
	float rh01;
	float wetness01;
	float4 dryAlbedoAndPorosity;
};

struct ParityOutput {
	float4 airyRgbAndFresnel;
	float4 belcourRgbAndCauchy;
	float4 wetAlbedoAndRi;
	float4 stainAlbedoAndTransR;
	float4 sigmaAAndViscosity;
	float4 stainKAndYield;
	float4 ageScalars;
	float4 surfaceFlagsScalars;
};

kernel void verifySpectralAndSpeciesParityKernel(
	device const LiquidSpeciesGpu* speciesTable [[buffer( 0 )]],
	device const ParityQuery* queries [[buffer( 1 )]],
	device ParityOutput* outputs [[buffer( 2 )]],
	constant uint32_t& count [[buffer( 3 )]],
	uint gid [[thread_position_in_grid]] ) {
	if ( gid >= count ) {
		return;
	}
	const ParityQuery q = queries[gid];
	const LiquidSpeciesGpu sp = speciesTable[q.speciesId];
	const float3 dry = float3( q.dryAlbedoAndPorosity.x, q.dryAlbedoAndPorosity.y, q.dryAlbedoAndPorosity.z );
	const float por = q.dryAlbedoAndPorosity.w;

	const float fres = fresnelDielectricScalar( q.cosTheta, 1.0f, sp.ior589 );
	const float cauchy486 = evalCauchyIor( 486.1327f, sp.ior589, sp.abbeNumber );
	const float airy550 = evalAiryReflectanceWavelength( 550.0f, q.cosTheta, q.thicknessNm, 1.0f, sp.ior589, 1.52f, 0.0f );
	const float3 airyRgb = evalAiryThinFilmRgb( q.cosTheta, q.thicknessNm, 1.0f, sp.ior589, 1.52f, 0.0f );
	const float3 belcourRgb = evalBelcourBarlaThinFilmRgb( q.cosTheta, q.thicknessNm, sp.ior589, float3( 0.04f, 0.04f, 0.04f ) );

	const float ri = evalLeknerDorfInternalReflection( sp.ior589 );
	const float3 wetAlb = evalLeknerDorfWetAlbedo( dry, q.wetness01, por, sp.ior589, 1.54f );

	// Exercise both device-address-space and thread-local Metal overloads.
	const SpeciesAgeOptics aged = evalSpeciesAgeOptics( speciesTable[q.speciesId], q.ageSec, q.tempC, q.rh01, q.wetness01 );
	const float effVisc = evalEffectiveViscosityPaS( speciesTable[q.speciesId], q.shearRatePerS, aged.gelFrac01, q.tempC );
	const float effYield = evalYieldStressPa( sp, aged.gelFrac01 );

	const float3 stainAlb = evalPorousStainAlbedo( dry, aged.stainK, aged.stainS, 0.85f, q.wetness01, sp.ior589, por );
	const float3 trans = evalTwoWayFilmTransmittance( aged.sigmaAMPerM, 0.0003f, q.cosTheta, q.cosTheta, sp.ior589 );

	ParityOutput o;
	o.airyRgbAndFresnel = float4( airyRgb.x, airyRgb.y, airyRgb.z, fres );
	o.belcourRgbAndCauchy = float4( belcourRgb.x, belcourRgb.y, belcourRgb.z, cauchy486 );
	o.wetAlbedoAndRi = float4( wetAlb.x, wetAlb.y, wetAlb.z, ri );
	o.stainAlbedoAndTransR = float4( stainAlb.x, stainAlb.y, stainAlb.z, trans.x );
	o.sigmaAAndViscosity = float4( aged.sigmaAMPerM.x, aged.sigmaAMPerM.y, aged.sigmaAMPerM.z, effVisc );
	o.stainKAndYield = float4( aged.stainK.x, aged.stainK.y, aged.stainK.z, effYield );
	o.ageScalars = float4( aged.gelFrac01, aged.oxidationFrac01, aged.crustRoughness, aged.effectiveIor );
	o.surfaceFlagsScalars = float4( aged.efflorescenceCover01, aged.desiccationCrack01, aged.corrosiveEtchDeltaRough, airy550 );
	outputs[gid] = o;
}
)METAL";

	const std::string combined = opticsSrc + "\n" + speciesSrc + "\n" + kernelSrc;
	id<MTLLibrary> lib = compileMetalStrict( gpu, combined, "SpectralOptics+LiquidSpecies" );
	id<MTLFunction> fn = [lib newFunctionWithName:@"verifySpectralAndSpeciesParityKernel"];
	need( fn != nil, "Failed locating verifySpectralAndSpeciesParityKernel" );

	NSError* err = nil;
	id<MTLComputePipelineState> pso = [gpu newComputePipelineStateWithFunction:fn error:&err];
	need( pso != nil, "Failed building parity compute pipeline", err );

	LiquidSpeciesCatalog catalog;
	catalog.initializeDefaults();
	std::string syncErr;
	need( catalog.syncGpuBuffer( gpu, &syncErr ), "syncGpuBuffer failed: " + syncErr );

	constexpr uint32_t kQueryCount = 256u;
	std::vector<ParityQuery> queries( kQueryCount );
	for ( uint32_t i = 0u; i < kQueryCount; ++i ) {
		const float t = static_cast<float>( i ) / static_cast<float>( kQueryCount - 1u );
		ParityQuery q{};
		q.speciesId = i % kLiquidSpeciesBuiltinCount;
		q.cosTheta = 0.08f + 0.92f * std::fmod( t * 7.3f, 1.0f );
		q.thicknessNm = 50.0f + 1200.0f * std::fmod( t * 11.7f, 1.0f );
		q.shearRatePerS = 0.1f + 800.0f * ( t * t );
		q.ageSec = ( i % 5u == 0u ) ? 0.0f : ( 60.0f + 180000.0f * ( t * t ) );
		q.tempC = -5.0f + 45.0f * std::fmod( t * 5.1f, 1.0f );
		q.rh01 = 0.10f + 0.85f * std::fmod( t * 3.7f, 1.0f );
		q.wetness01 = ( i % 4u == 0u ) ? 0.0f : std::fmod( t * 9.1f, 1.0f );
		q.dryAlbedoAndPorosity = simd_make_float4( 0.15f + 0.65f * t, 0.12f + 0.55f * ( 1.0f - t ),
												   0.10f + 0.45f * std::fmod( t * 3.0f, 1.0f ),
												   0.05f + 0.35f * std::fmod( t * 4.3f, 1.0f ) );
		queries[i] = q;
	}

	id<MTLBuffer> qBuf = [gpu newBufferWithBytes:queries.data()
										  length:queries.size() * sizeof( ParityQuery )
										 options:MTLResourceStorageModeShared];
	id<MTLBuffer> outBuf = [gpu newBufferWithLength:kQueryCount * sizeof( ParityOutput )
											options:MTLResourceStorageModeShared];
	need( qBuf != nil && outBuf != nil, "Failed allocating parity Metal buffers" );

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
	[enc setComputePipelineState:pso];
	[enc setBuffer:catalog.gpuBuffer() offset:0 atIndex:0];
	[enc setBuffer:qBuf offset:0 atIndex:1];
	[enc setBuffer:outBuf offset:0 atIndex:2];
	uint32_t countVal = kQueryCount;
	[enc setBytes:&countVal length:sizeof( countVal ) atIndex:3];
	const NSUInteger tg = std::min<NSUInteger>( 64u, pso.maxTotalThreadsPerThreadgroup );
	[enc dispatchThreads:MTLSizeMake( kQueryCount, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
	[enc endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "Metal parity command buffer failed", cmd.error );

	const auto* gpuOut = static_cast<const ParityOutput*>( outBuf.contents );
	float maxErr = 0.0f;
	for ( uint32_t i = 0u; i < kQueryCount; ++i ) {
		const ParityQuery& q = queries[i];
		const LiquidSpeciesGpu& sp = catalog.byId( q.speciesId );
		const OpticsF3 dry{ q.dryAlbedoAndPorosity.x, q.dryAlbedoAndPorosity.y, q.dryAlbedoAndPorosity.z };
		const float por = q.dryAlbedoAndPorosity.w;

		const float fres = fresnelDielectricScalar( q.cosTheta, 1.0f, sp.ior589 );
		const float cauchy486 = evalCauchyIor( 486.1327f, sp.ior589, sp.abbeNumber );
		const float airy550 =
			evalAiryReflectanceWavelength( 550.0f, q.cosTheta, q.thicknessNm, 1.0f, sp.ior589, 1.52f, 0.0f );
		const OpticsF3 airyRgb = evalAiryThinFilmRgb( q.cosTheta, q.thicknessNm, 1.0f, sp.ior589, 1.52f, 0.0f );
		const OpticsF3 belcourRgb = evalBelcourBarlaThinFilmRgb( q.cosTheta, q.thicknessNm, sp.ior589,
																 OpticsF3{ 0.04f, 0.04f, 0.04f } );
		const float ri = evalLeknerDorfInternalReflection( sp.ior589 );
		const OpticsF3 wetAlb = evalLeknerDorfWetAlbedo( dry, q.wetness01, por, sp.ior589, 1.54f );
		const SpeciesAgeOptics aged = evalSpeciesAgeOptics( sp, q.ageSec, q.tempC, q.rh01, q.wetness01 );
		const float effVisc = evalEffectiveViscosityPaS( sp, q.shearRatePerS, aged.gelFrac01, q.tempC );
		const float effYield = evalYieldStressPa( sp, aged.gelFrac01 );
		const OpticsF3 stainAlb =
			evalPorousStainAlbedo( dry, aged.stainK, aged.stainS, 0.85f, q.wetness01, sp.ior589, por );
		const OpticsF3 trans =
			evalTwoWayFilmTransmittance( aged.sigmaAMPerM, 0.0003f, q.cosTheta, q.cosTheta, sp.ior589 );

		const ParityOutput& g = gpuOut[i];
		const std::array<std::pair<float, float>, 32> pairs{ {
			{ g.airyRgbAndFresnel.x, airyRgb.x },
			{ g.airyRgbAndFresnel.y, airyRgb.y },
			{ g.airyRgbAndFresnel.z, airyRgb.z },
			{ g.airyRgbAndFresnel.w, fres },
			{ g.belcourRgbAndCauchy.x, belcourRgb.x },
			{ g.belcourRgbAndCauchy.y, belcourRgb.y },
			{ g.belcourRgbAndCauchy.z, belcourRgb.z },
			{ g.belcourRgbAndCauchy.w, cauchy486 },
			{ g.wetAlbedoAndRi.x, wetAlb.x },
			{ g.wetAlbedoAndRi.y, wetAlb.y },
			{ g.wetAlbedoAndRi.z, wetAlb.z },
			{ g.wetAlbedoAndRi.w, ri },
			{ g.stainAlbedoAndTransR.x, stainAlb.x },
			{ g.stainAlbedoAndTransR.y, stainAlb.y },
			{ g.stainAlbedoAndTransR.z, stainAlb.z },
			{ g.stainAlbedoAndTransR.w, trans.x },
			{ g.sigmaAAndViscosity.x, aged.sigmaAMPerM.x },
			{ g.sigmaAAndViscosity.y, aged.sigmaAMPerM.y },
			{ g.sigmaAAndViscosity.z, aged.sigmaAMPerM.z },
			{ g.sigmaAAndViscosity.w, effVisc },
			{ g.stainKAndYield.x, aged.stainK.x },
			{ g.stainKAndYield.y, aged.stainK.y },
			{ g.stainKAndYield.z, aged.stainK.z },
			{ g.stainKAndYield.w, effYield },
			{ g.ageScalars.x, aged.gelFrac01 },
			{ g.ageScalars.y, aged.oxidationFrac01 },
			{ g.ageScalars.z, aged.crustRoughness },
			{ g.ageScalars.w, aged.effectiveIor },
			{ g.surfaceFlagsScalars.x, aged.efflorescenceCover01 },
			{ g.surfaceFlagsScalars.y, aged.desiccationCrack01 },
			{ g.surfaceFlagsScalars.z, aged.corrosiveEtchDeltaRough },
			{ g.surfaceFlagsScalars.w, airy550 },
		} };

		for ( size_t ch = 0u; ch < pairs.size(); ++ch ) {
			const float gpuVal = pairs[ch].first;
			const float cpuVal = pairs[ch].second;
			need( std::isfinite( gpuVal ) && std::isfinite( cpuVal ),
				  "Non-finite CPU/GPU parity output at query " + std::to_string( i ) + " ch " +
					  std::to_string( ch ) );
			const float errVal = relOrAbsErr( gpuVal, cpuVal );
			maxErr = std::max( maxErr, errVal );
			need( errVal < 1e-4f, "CPU vs Metal GPU mismatch at query " + std::to_string( i ) + " ch " +
									  std::to_string( ch ) + ": gpu=" + std::to_string( gpuVal ) +
									  " cpu=" + std::to_string( cpuVal ) + " err=" + std::to_string( errVal ) );
		}
	}

	std::printf( "[PASS] Suite 3: Metal 3.1 strict -Werror compile + %u queries x 32 channels CPU==GPU "
				 "parity verified (max err = %.2e < 1e-4)\n",
				 kQueryCount, maxErr );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "Metal GPU device unavailable" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			need( queue != nil, "Metal command queue unavailable" );

			const std::filesystem::path orraRoot = resolveOrraRoot();
			std::printf( "=== OrraMetal Unified Spectral Optics & Multi-Species Fluid Suite (%s) ===\n",
						 gpu.name.UTF8String );

			testAbiConfigAndCatalog( gpu );
			testOpticsConservationAndOracles();
			testPhysicalLawsAndSpecies();
			testMetalGpuParity( gpu, queue, orraRoot );

			std::printf( "ALL SPECTRAL OPTICS & MULTI-SPECIES FLUID PROOFS PASSED!\n" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "[FAIL] %s\n", e.what() );
			return 1;
		}
	}
}
