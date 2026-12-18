// ============================================================================
// Live Apple M5 Max 40-Core Metal GPU + 18-Core ARM64 CPU Verification Suite:
// Wave B Lane 4 — Materials, Seepage, Decay & Spectral Optics Unification
//
// Proves end-to-end across CPU (C++20) and live Metal 3.1 GPU (-Werror):
//   0. Critical ABI invariants (`sizeof(GpuMaterialRecord) == 64` untouched,
//      `sizeof(GpuLiquidStainRecord) == 64` opt-in zero-cost sideband),
//      zero duplicated Airy functions left in SubstrateMaterial.h &
//      ThermomechanicalPhase.h, mirrored `substrate_material_config.json` +
//      positive/negative overrides, and strict `-Werror` Metal 3.1 compilation
//      of all 5 edited shaders.
//   1. `SpectralEngine` delegation & Airy oil iridescence / steel temper parity
//      with `SpectralOptics.h` (CPU + Metal `spectralOpticsBatchKernel`).
//   2. `LiquidProperties` <-> `LiquidSpecies` bidirectional bridge preserving
//      existing IAPWS/DIPPR profiles and validating all 14 built-in species
//      plus non-Newtonian Carreau-Yasuda & coagulation rheology.
//   3. White-Furnace energy conservation (`E <= 1.005`, `minRad >= 0`, 0 NaN/Inf)
//      across full roughness x wetness x stain x oil x decay sweep on CPU and
//      Metal GPU (`substrateWhiteFurnaceLiquidStainKernel`, buffer 4) +
//      `E_reflect + T_transmit <= 1.005` on oiled linen.
//   4. Optical physics proofs: Lekner-Dorf darkening on porous stone vs
//      refractive-index-matched oil translucency on linen; Beer-Lambert thick
//      film absorption; Kubelka-Munk blood/wine/ink stain shift & Bremmer aging.
//   5. `StratifiedInterior` multi-species anisotropic Washburn seepage, drying
//      front retreat, salt efflorescence stratum deposition, and live
//      `DecayAndAgingDeformation` exposed-stratum query (CPU + Metal GPU).
//   6. `ThermomechanicalPhase` sub-boiling Penman evaporation ordering &
//      evaporative cooling, coagulation gelation, salt efflorescence crust,
//      and corrosive acid-etch transitions (CPU + Metal GPU).
//   7. `WeatheringField` live `SurfaceLiquidOpticalState` (including
//      `PhysicalFieldBus::SurfaceLiquidSample` bridge) + `DecayDeformationEval`
//      composition on 512 surfaces (CPU + Metal GPU buffers 5..6, 0 NaN/Inf).
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Color/SpectralEngine.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Materials/Frontier/StratifiedInterior.hpp"
#include "Engine/Materials/Frontier/ThermomechanicalPhase.hpp"
#include "Engine/Materials/SubstrateMaterial.hpp"
#include "Engine/Materials/WeatheringField.hpp"
#include "Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.hpp"
#include "Engine/Physics/Thermo/LiquidProperties.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

namespace core = engine::core;
namespace fields = engine::core::fields;
namespace color = engine::color;
namespace optics = engine::color::optics;
namespace mats = engine::materials;
namespace frontier = engine::materials::frontier;
namespace thermo = engine::physics::thermo;
namespace decay = engine::physics::deformation::multiscale;

// Critical compile-time ABI invariants.
static_assert( sizeof( mats::GpuMaterialRecord ) == 64u, "GpuMaterialRecord MUST remain strictly 64 bytes" );
static_assert( offsetof( mats::GpuMaterialRecord, albedoR ) == 0u, "GpuMaterialRecord layout untouched" );
static_assert( offsetof( mats::GpuMaterialRecord, flagsAndPreset ) == 30u,
			   "GpuMaterialRecord layout untouched" );
static_assert( offsetof( mats::GpuMaterialRecord, dynamicFriction ) == 32u,
			   "GpuMaterialRecord layout untouched" );
static_assert( offsetof( mats::GpuMaterialRecord, depositThicknessMm ) == 62u,
			   "GpuMaterialRecord layout untouched" );
static_assert( sizeof( mats::GpuLiquidStainRecord ) == 64u, "GpuLiquidStainRecord MUST be strictly 64 bytes" );
static_assert( sizeof( mats::SurfaceLiquidOpticalState ) == 64u, "SurfaceLiquidOpticalState MUST be 64 bytes" );
static_assert( sizeof( mats::WeatheringLiveLiquidDecayInput ) == 160u, "WeatheringLiveLiquidDecayInput ABI" );
static_assert( sizeof( mats::WeatheringResolvedMaterialPair ) == 128u, "WeatheringResolvedMaterialPair ABI" );
static_assert( sizeof( mats::WeatheringLiquidDecayUniforms ) == 208u, "WeatheringLiquidDecayUniforms ABI" );
static_assert( sizeof( color::SpectralOpticsBatchQuery ) == 96u, "SpectralOpticsBatchQuery ABI" );
static_assert( sizeof( color::SpectralOpticsBatchResult ) == 64u, "SpectralOpticsBatchResult ABI" );
static_assert( sizeof( frontier::StratifiedSeepageDecayQuery ) == 64u, "StratifiedSeepageDecayQuery ABI" );
static_assert( sizeof( frontier::StratifiedSeepageDecayEval ) == 64u, "StratifiedSeepageDecayEval ABI" );
static_assert( sizeof( frontier::StratifiedSeepageBatchParams ) == 32u, "StratifiedSeepageBatchParams ABI" );
static_assert( sizeof( frontier::ThermoPhaseState ) == 16u, "ThermoPhaseState ABI untouched" );
static_assert( sizeof( frontier::ThermoChemicalPhaseState ) == 32u, "ThermoChemicalPhaseState ABI" );
static_assert( sizeof( frontier::ThermoSpeciesEnvForcing ) == 64u, "ThermoSpeciesEnvForcing ABI" );
static_assert( sizeof( frontier::ThermoSpeciesCoupledOutput ) == 96u, "ThermoSpeciesCoupledOutput ABI" );
static_assert( sizeof( frontier::ThermoSpeciesBatchParams ) == 32u, "ThermoSpeciesBatchParams ABI" );

void need( bool ok, const std::string& msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = msg;
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

bool isFinite3( float x, float y, float z ) noexcept {
	return std::isfinite( x ) && std::isfinite( y ) && std::isfinite( z );
}

bool isFinite4( float x, float y, float z, float w ) noexcept {
	return std::isfinite( x ) && std::isfinite( y ) && std::isfinite( z ) && std::isfinite( w );
}

std::string resolveOrraPrefix() {
	std::ifstream probe( "OrraMetal/Engine/Color/SpectralOptics.h" );
	if ( probe.good() ) {
		return "OrraMetal/";
	}
	std::ifstream probeLocal( "Engine/Color/SpectralOptics.h" );
	need( probeLocal.good(), "Run test from workspace root or OrraMetal/ directory" );
	return "";
}

std::string readTextFile( const std::string& path ) {
	std::ifstream file( path );
	need( bool( file ), "Unable to open file: " + path );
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

std::string concatMetalUnits( const std::string& prefix, const std::vector<std::string>& relPaths ) {
	std::string out;
	for ( const std::string& rel : relPaths ) {
		out += "\n// === BEGIN " + rel + " ===\n";
		out += stripPragmaOnce( readTextFile( prefix + rel ) );
		out += "\n// === END " + rel + " ===\n";
	}
	return out;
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

// Evaluates a single live decay stamp over a small tangent grid and selects the point maximizing a criterion,
// guaranteeing deterministic sampling inside craters, perforations, or bioluminescent mycelial plaques.
decay::DecayDeformationEval samplePeakDecayEval( const decay::DecayMechanismCatalog& catalog,
												 decay::DecayMechanismKind kind, float ageSec,
												 decay::DecayEnvironmentCatalyst env,
												 uint32_t featureFlags = decay::DecayEvalFlagDefaultAll ) {
	const decay::SurfaceDecayStampGpu stamp = decay::packSurfaceDecayStamp(
		decay::DecayF3{ 0.0f, 0.0f, 0.0f }, decay::DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.30f,
		catalog.get( kind ), ageSec, 1.0f, 1.0f, env, 77u, decay::DecayStampFlagDynamicCatalyst );
	decay::DecayEvalParams params{};
	params.sampleCount = 1u;
	params.stampCount = 1u;
	params.mechanismCount = catalog.count();
	params.featureFlags = featureFlags;
	params.maxDisplacementMm = 64.0f;
	params.maxStructuralKtCap = 16.0f;

	decay::DecayDeformationEval best{};
	float bestScore = -1.0f;
	for ( int iy = -3; iy <= 3; ++iy ) {
		for ( int ix = -3; ix <= 3; ++ix ) {
			decay::DecayQueryInput q{};
			q.posX = float( ix ) * 0.032f;
			q.posY = float( iy ) * 0.032f;
			q.posZ = 0.0f;
			q.normalX = 0.0f;
			q.normalY = 0.0f;
			q.normalZ = 1.0f;
			q.spatialScale = 1.0f;
			const decay::DecayDeformationEval ev =
				decay::evaluateDecayPoint( q, &stamp, catalog.mechanisms().data(), params );
			float score = ev.exposedStratumDepthMm + ev.albedoBlend01 * 2.0f +
						  decay::decayEvalPerforationCutout( ev ) * 10.0f +
						  ( ev.emissiveR + ev.emissiveG + ev.emissiveB ) * 5.0f +
						  std::max( 0.0f, 1.0f - ev.frictionMultiplier ) * 8.0f;
			if ( score > bestScore ) {
				bestScore = score;
				best = ev;
			}
		}
	}
	return best;
}

// ============================================================================
// Suite 0: ABI, Opt-In Sideband, Zero Duplicate Airy Audit, Mirrored Configs,
//          and Strict -Werror Compilation of All 5 Edited Metal Shaders
// ============================================================================
struct CompiledLibraries {
	id<MTLLibrary> spectral = nil;
	id<MTLLibrary> stratified = nil;
	id<MTLLibrary> thermoPhase = nil;
	id<MTLLibrary> substrate = nil;
	id<MTLLibrary> weathering = nil;
};

void testSuite0AbiConfigAndShaders( const std::string& prefix, id<MTLDevice> gpu,
									mats::SubstrateMaterialConfig& outSubCfg,
									mats::WeatheringFieldConfig& outWthCfg, CompiledLibraries& outLibs ) {
	// 1. Source audit: zero duplicated Airy implementations left in SubstrateMaterial.h &
	// ThermomechanicalPhase.h.
	const std::string subSrc = readTextFile( prefix + "Engine/Materials/SubstrateMaterial.h" );
	const std::string tpSrc = readTextFile( prefix + "Engine/Materials/Frontier/ThermomechanicalPhase.h" );
	need( subSrc.find( "airySpectralReflectance" ) == std::string::npos,
		  "Duplicate Airy function airySpectralReflectance must be retired from SubstrateMaterial.h" );
	need( subSrc.find( "struct ComplexF" ) == std::string::npos,
		  "Duplicate ComplexF must be retired from SubstrateMaterial.h" );
	need( tpSrc.find( "evalAiryReflectanceLambda" ) == std::string::npos,
		  "Duplicate Airy function evalAiryReflectanceLambda must be retired from ThermomechanicalPhase.h" );
	need( tpSrc.find( "struct TpComplex" ) == std::string::npos,
		  "Duplicate TpComplex must be retired from ThermomechanicalPhase.h" );

	// 2. Mirrored config loading + positive/negative overrides on liquid_stain_decay.
	core::ConfigRegistry reg;
	auto subRes = mats::SubstrateMaterialConfig::loadDefaultConfig( reg );
	need( bool( subRes ), "Failed loading substrate_material_config.json: " +
							  ( subRes ? std::string{} : subRes.error().format() ) );
	outSubCfg = *subRes.value();
	need( outSubCfg.liquidStainDecay.enableSidebandRecords,
		  "liquid_stain_decay.enable_sideband_records default" );
	need( std::fabs( outSubCfg.liquidStainDecay.defaultSubstrateSolidIor - 1.54f ) < 1e-5f,
		  "default_substrate_solid_ior must be 1.54" );
	need( std::fabs( outSubCfg.liquidStainDecay.maxOilTranslucencyFraction - 0.65f ) < 1e-5f,
		  "max_oil_translucency_fraction must be 0.65" );
	need( std::fabs( outSubCfg.liquidStainDecay.whiteFurnaceSidebandMaxAlbedo - 1.005f ) < 1e-5f,
		  "white_furnace_sideband_max_albedo must be 1.005" );

	auto wthRes = mats::WeatheringFieldConfig::loadDefaultConfig( reg );
	need( bool( wthRes ), "Failed loading weathering_field_config.json" );
	outWthCfg = *wthRes.value();

	// Positive override: modify liquid_stain_decay fields and verify consumer sees overridden values.
	const std::string baseJson =
		readTextFile( prefix + "Engine/Config/Materials/substrate_material_config.json" );
	auto replaceOnce = []( std::string text, const std::string& from, const std::string& to ) {
		const size_t p = text.find( from );
		need( p != std::string::npos, "Expected JSON token not found: " + from );
		text.replace( p, from.size(), to );
		return text;
	};
	const std::string customJson =
		replaceOnce( replaceOnce( baseJson, "\"max_oil_translucency_fraction\": 0.65",
								  "\"max_oil_translucency_fraction\": 0.78" ),
					 "\"default_substrate_solid_ior\": 1.54", "\"default_substrate_solid_ior\": 1.60" );
	auto customRes = reg.loadFromMemory<mats::SubstrateMaterialConfig>( "Test/CustomSubstrate", customJson );
	need( bool( customRes ), "Valid substrate_material_config override must succeed" );
	need( std::fabs( customRes.value()->liquidStainDecay.maxOilTranslucencyFraction - 0.78f ) < 1e-5f,
		  "Overridden max_oil_translucency_fraction must reach consumer" );
	need( std::fabs( customRes.value()->liquidStainDecay.defaultSubstrateSolidIor - 1.60f ) < 1e-5f,
		  "Overridden default_substrate_solid_ior must reach consumer" );

	// Negative override 1: unknown key in liquid_stain_decay rejected loudly.
	const std::string badUnknownJson =
		replaceOnce( baseJson, "\"max_sideband_records\": 65536",
					 "\"max_sideband_records\": 65536, \"unknown_stain_knob\": 123" );
	auto badUnknown = reg.loadFromMemory<mats::SubstrateMaterialConfig>( "Test/BadSubUnknown", badUnknownJson );
	need( !badUnknown && badUnknown.error().code == core::ConfigErrorCode::UnknownKey,
		  "Unknown key in liquid_stain_decay must fail with UnknownKey" );

	// Negative override 2: max_oil_translucency_fraction out of range (> 0.90).
	const std::string badOilJson = replaceOnce( baseJson, "\"max_oil_translucency_fraction\": 0.65",
												"\"max_oil_translucency_fraction\": 0.99" );
	auto badOil = reg.loadFromMemory<mats::SubstrateMaterialConfig>( "Test/BadSubOil", badOilJson );
	need( !badOil && badOil.error().code == core::ConfigErrorCode::RangeViolation,
		  "max_oil_translucency_fraction=0.99 must fail with RangeViolation" );

	// Negative override 3: white_furnace_sideband_max_albedo out of range (> 1.005).
	const std::string badWfJson = replaceOnce( baseJson, "\"white_furnace_sideband_max_albedo\": 1.005",
											   "\"white_furnace_sideband_max_albedo\": 1.20" );
	auto badWf = reg.loadFromMemory<mats::SubstrateMaterialConfig>( "Test/BadSubWf", badWfJson );
	need( !badWf && badWf.error().code == core::ConfigErrorCode::RangeViolation,
		  "white_furnace_sideband_max_albedo=1.20 must fail with RangeViolation" );

	// Negative override 4: default_substrate_solid_ior < 1.05.
	const std::string badIorJson = replaceOnce( baseJson, "\"default_substrate_solid_ior\": 1.54",
												"\"default_substrate_solid_ior\": 0.90" );
	auto badIor = reg.loadFromMemory<mats::SubstrateMaterialConfig>( "Test/BadSubIor", badIorJson );
	need( !badIor && badIor.error().code == core::ConfigErrorCode::RangeViolation,
		  "default_substrate_solid_ior=0.90 must fail with RangeViolation" );

	// 3. Opt-in zero-cost sideband table proof: dry materials allocate ZERO sideband bytes.
	mats::SubstrateMaterialTable table( outSubCfg );
	need( table.size() == mats::kSubstratePresetCount, "Default table must hold 16 presets" );
	need( table.sidebandCount() == 0u && table.sidebandMemoryBytes() == 0u,
		  "Dry unstained table must have 0 sideband records and 0 sideband bytes" );
	need( table.memoryBytes() == mats::kSubstratePresetCount * 64u,
		  "Dry table memory must equal exact 64 B * presetCount" );
	const mats::GpuLiquidStainRecord drySideband = mats::makeDryCleanLiquidStainRecord();
	need( !mats::isLiquidStainRecordActive( drySideband ), "Dry clean sideband must be inactive" );
	const uint32_t dryIdx = table.attachLiquidStainRecord( 0u, drySideband );
	need( dryIdx == mats::kInvalidSidebandIndex && table.sidebandCount() == 0u,
		  "Attaching inactive dry sideband must allocate 0 sideband entries" );

	mats::UnpackedLiquidStain activeU{};
	activeU.liquidSpeciesId = thermo::kLiquidSpeciesArterialBlood;
	activeU.flags = mats::kLiquidStainFlagHasStain;
	activeU.liquidIor = 1.39f;
	activeU.stainConcentration = 1.2f;
	activeU.stainK = mats::SubF3{ 0.28f, 3.80f, 5.20f };
	activeU.stainS = mats::SubF3{ 0.22f, 0.14f, 0.10f };
	activeU.decayCavityAo = 1.0f;
	const uint32_t sbIdx = table.attachLiquidStainRecord( 0u, mats::packGpuLiquidStainRecord( activeU ) );
	need( sbIdx == 0u && table.sidebandCount() == 1u && table.sidebandMemoryBytes() == 64u,
		  "Active stained material must attach exactly 1 x 64 B sideband record" );
	need( table.findSidebandForMaterial( 0u ) != nullptr && table.findSidebandForMaterial( 1u ) == nullptr,
		  "Sideband lookup must return record only for attached material" );

	// 4. Strict -Werror Metal 3.1 runtime compilation of all 5 edited .metal shaders.
	outLibs.spectral = compileMetalStrict(
		gpu,
		concatMetalUnits( prefix, { "Engine/Color/ColorManagement.h", "Engine/Color/SpectralOptics.h",
									"Engine/Color/SpectralEngine.h", "Engine/Color/SpectralEngine.metal" } ),
		"SpectralEngine.metal" );
	outLibs.stratified = compileMetalStrict(
		gpu,
		concatMetalUnits( prefix, { "Engine/Color/SpectralOptics.h", "Engine/Physics/Thermo/LiquidSpecies.h",
									"Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.h",
									"Engine/Materials/Frontier/StratifiedInterior.h",
									"Engine/Materials/Frontier/StratifiedInterior.metal" } ),
		"StratifiedInterior.metal" );
	outLibs.thermoPhase = compileMetalStrict(
		gpu,
		concatMetalUnits( prefix, { "Engine/Color/SpectralOptics.h", "Engine/Physics/Thermo/LiquidSpecies.h",
									"Engine/Materials/Frontier/ThermomechanicalPhase.h",
									"Engine/Materials/Frontier/ThermomechanicalPhase.metal" } ),
		"ThermomechanicalPhase.metal" );
	outLibs.substrate = compileMetalStrict(
		gpu,
		concatMetalUnits( prefix, { "Engine/Color/SpectralOptics.h", "Engine/Physics/Thermo/LiquidSpecies.h",
									"Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.h",
									"Engine/Core/PhysicalFieldBus.h", "Engine/Materials/SubstrateMaterial.h",
									"Engine/Materials/SubstrateMaterial.metal" } ),
		"SubstrateMaterial.metal" );
	outLibs.weathering = compileMetalStrict(
		gpu,
		concatMetalUnits( prefix,
						  { "Engine/Color/SpectralOptics.h", "Engine/Physics/Thermo/LiquidSpecies.h",
							"Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.h",
							"Engine/Core/PhysicalFieldBus.h", "Engine/Materials/SubstrateMaterial.h",
							"Engine/Materials/WeatheringField.h", "Engine/Materials/WeatheringField.metal" } ),
		"WeatheringField.metal" );

	std::printf( "[PASS] Suite 0: ABI (GpuMaterialRecord=%zuB, GpuLiquidStainRecord=%zuB), zero-cost sideband, "
				 "0 duplicate Airy, mirrored config + 4 negative controls, 5 Metal 3.1 shaders (-Werror)\n",
				 sizeof( mats::GpuMaterialRecord ), sizeof( mats::GpuLiquidStainRecord ) );
}

// ============================================================================
// Suite 1: SpectralEngine Delegation & Airy Oil Iridescence Parity (CPU + GPU)
// ============================================================================
void testSuite1SpectralOpticsUnification( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
										  id<MTLLibrary> specLib ) {
	// 1. Exact delegation parity across SpectralOptics.h, SpectralEngine.h, SubstrateMaterial.h,
	// ThermomechanicalPhase.h.
	const std::array<float, 4> cosAngles = { 1.0f, 0.75f, 0.45f, 0.15f };
	const std::array<float, 4> filmNms = { 28.0f, 40.0f, 52.0f, 350.0f };
	float maxAiryDelta = 0.0f;
	for ( float c0 : cosAngles ) {
		for ( float dNm : filmNms ) {
			const bool isSteel = dNm < 100.0f;
			const float n1 = isSteel ? 2.35f : 1.47f;
			const float n2 = isSteel ? 2.50f : 1.54f;
			const float k2 = isSteel ? 3.40f : 0.0f;
			const optics::OpticsF3 ref = optics::evalAiryThinFilmRgb( c0, dNm, 1.0f, n1, n2, k2 );
			const optics::OpticsF3 viaSpec = color::evalAiryThinFilmRgb( c0, dNm, 1.0f, n1, n2, k2 );
			const mats::SubF3 viaSub = mats::brdf_detail::evalThinFilmAiryRgb( c0, dNm, n1, n2, k2 );
			const frontier::TpVec3 viaTp = frontier::evaluateBelcourThinFilmRgb( dNm, n1, n2, k2, c0 );
			need( isFinite3( ref.x, ref.y, ref.z ), "Airy RGB must be finite" );
			maxAiryDelta = std::max( { maxAiryDelta, std::fabs( ref.x - viaSpec.x ),
									   std::fabs( ref.y - viaSpec.y ), std::fabs( ref.z - viaSpec.z ),
									   std::fabs( ref.x - viaSub.x ), std::fabs( ref.y - viaSub.y ),
									   std::fabs( ref.z - viaSub.z ), std::fabs( ref.x - viaTp.x ),
									   std::fabs( ref.y - viaTp.y ), std::fabs( ref.z - viaTp.z ) } );
		}
	}
	need( maxAiryDelta < 1e-6f, "All thin-film evaluators must delegate identically to SpectralOptics.h" );

	// 2. Physical oil slick iridescence chromatic angle shift (350 nm oil on granite).
	const optics::OpticsF3 oilNorm = optics::evalAiryThinFilmRgb( 1.0f, 350.0f, 1.0f, 1.47f, 1.54f, 0.0f );
	const optics::OpticsF3 oilObliq = optics::evalAiryThinFilmRgb( 0.45f, 350.0f, 1.0f, 1.47f, 1.54f, 0.0f );
	need( oilNorm.y > oilNorm.x && oilNorm.y > oilNorm.z, "350 nm oil at normal incidence peaks in green" );
	need( oilObliq.z > oilObliq.y, "350 nm oil at oblique angle shifts chromatic peak into blue/violet" );

	// 3. Steel Fe3O4 oxide temper color progression under exact Maxwell phase sign.
	const frontier::TpVec3 straw = frontier::evaluateBelcourThinFilmRgb( 28.0f, 2.35f, 2.50f, 3.40f, 1.0f );
	const frontier::TpVec3 violet = frontier::evaluateBelcourThinFilmRgb( 40.0f, 2.35f, 2.50f, 3.40f, 1.0f );
	const frontier::TpVec3 blue = frontier::evaluateBelcourThinFilmRgb( 52.0f, 2.35f, 2.50f, 3.40f, 1.0f );
	need( straw.x > straw.z, "28 nm steel oxide must appear warm straw (R > B)" );
	need( violet.z > violet.y && violet.x > violet.y, "40 nm steel oxide must appear violet (R,B > G)" );
	need( blue.z > blue.x, "52 nm steel oxide must appear cornflower blue (B > R)" );

	// 4. SpectralEngineCpu + SpectralEngineGpu::encodeOpticsBatch CPU <-> Metal GPU parity.
	color::SpectralEngineConfig specCfg{};
	specCfg.seedLutDim = 4u; // fast init for optics batch parity
	color::SpectralEngineCpu cpuEng;
	cpuEng.initialize( specCfg, color::kColorSpaceRec709_sRgb );
	color::SpectralEngineGpu gpuEng;
	std::string errMsg;
	need( gpuEng.initialize( gpu, specLib, cpuEng, 64u, &errMsg ), errMsg );

	std::vector<color::SpectralOpticsBatchQuery> queries( 32u );
	for ( uint32_t i = 0u; i < 32u; ++i ) {
		const float t = float( i ) / 31.0f;
		color::SpectralOpticsBatchQuery q{};
		q.dryAlbedoPorosity =
			color::makeColorF4( 0.25f + 0.55f * t, 0.20f + 0.45f * t, 0.18f + 0.40f * t, 0.35f );
		q.stainKConc = color::makeColorF4( 0.30f + 1.5f * t, 3.2f, 4.8f, 0.5f + 1.5f * t );
		q.stainSWetness = color::makeColorF4( 0.20f, 0.14f, 0.10f, t );
		q.sigmaAPathM = color::makeColorF4( 320.0f, 4500.0f, 9000.0f, 0.0005f + 0.0015f * t );
		q.thinFilmGeom = color::makeColorF4( 0.15f + 0.85f * t, 100.0f + 500.0f * t, 1.47f, 1.54f );
		q.subExtAndSolidIor =
			color::makeColorF4( ( i % 2u == 0u ) ? 0.0f : 3.2f, 1.54f, 1.0f, 0.35f + 0.65f * t );
		queries[i] = q;
	}
	std::vector<color::SpectralOpticsBatchResult> cpuRes( queries.size() );
	cpuEng.evalOpticsBatchCpu( queries, cpuRes );

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	const uint32_t dispatched = gpuEng.encodeOpticsBatch( cmd, queries );
	need( dispatched == uint32_t( queries.size() ), "SpectralEngineGpu::encodeOpticsBatch dispatch failed" );
	[cmd commit];
	[cmd waitUntilCompleted];
	const auto gpuRes = gpuEng.opticsResults( dispatched );

	float maxGpuErr = 0.0f;
	for ( size_t i = 0u; i < queries.size(); ++i ) {
		const auto& c = cpuRes[i];
		const auto& g = gpuRes[i];
		need( isFinite4( g.airyRgbAndRe.x, g.airyRgbAndRe.y, g.airyRgbAndRe.z, g.airyRgbAndRe.w ) &&
				  isFinite4( g.wetAlbedoAndRi.x, g.wetAlbedoAndRi.y, g.wetAlbedoAndRi.z, g.wetAlbedoAndRi.w ) &&
				  isFinite4( g.stainedAlbedoAndKmR.x, g.stainedAlbedoAndKmR.y, g.stainedAlbedoAndKmR.z,
							 g.stainedAlbedoAndKmR.w ) &&
				  isFinite4( g.twoWayTransAndDirect.x, g.twoWayTransAndDirect.y, g.twoWayTransAndDirect.z,
							 g.twoWayTransAndDirect.w ),
			  "SpectralOpticsBatch GPU produced non-finite value" );
		maxGpuErr = std::max( { maxGpuErr, std::fabs( c.airyRgbAndRe.x - g.airyRgbAndRe.x ),
								std::fabs( c.airyRgbAndRe.y - g.airyRgbAndRe.y ),
								std::fabs( c.airyRgbAndRe.z - g.airyRgbAndRe.z ),
								std::fabs( c.airyRgbAndRe.w - g.airyRgbAndRe.w ),
								std::fabs( c.wetAlbedoAndRi.x - g.wetAlbedoAndRi.x ),
								std::fabs( c.wetAlbedoAndRi.w - g.wetAlbedoAndRi.w ),
								std::fabs( c.stainedAlbedoAndKmR.x - g.stainedAlbedoAndKmR.x ),
								std::fabs( c.twoWayTransAndDirect.x - g.twoWayTransAndDirect.x ),
								std::fabs( c.twoWayTransAndDirect.w - g.twoWayTransAndDirect.w ) } );
	}
	need( maxGpuErr < 1e-4f, "SpectralEngineGpu optics batch CPU<->GPU parity exceeded 1e-4" );

	std::printf( "[PASS] Suite 1: SpectralEngine unification | Airy delegation delta=%.2e | "
				 "GPU optics parity=%.2e | oil shift G(%.3f)->B(%.3f)\n",
				 double( maxAiryDelta ), double( maxGpuErr ), double( oilNorm.y ), double( oilObliq.z ) );
}

// ============================================================================
// Suite 2: LiquidProperties <-> LiquidSpecies Bidirectional Bridge
// ============================================================================
void testSuite2LiquidPropertiesSpeciesBridge() {
	// 1. Existing IAPWS/DIPPR catalog profiles preserve exact behavior & map cleanly to LiquidSpeciesGpu.
	need( thermo::trySpeciesKindForProfileUuid( thermo::catalog::FreshWater.uuid ) ==
			  thermo::kLiquidSpeciesFreshWater,
		  "FreshWater UUID must map to kLiquidSpeciesFreshWater" );
	need( thermo::trySpeciesKindForProfileUuid( thermo::catalog::Seawater.uuid ) ==
			  thermo::kLiquidSpeciesSeawaterBrine,
		  "Seawater UUID must map to kLiquidSpeciesSeawaterBrine" );
	need( thermo::trySpeciesKindForProfileUuid( thermo::catalog::Ethanol.uuid ) ==
			  thermo::kLiquidSpeciesEthanolSolvent,
		  "Ethanol UUID must map to kLiquidSpeciesEthanolSolvent" );
	need( !thermo::trySpeciesKindForProfileUuid( thermo::catalog::Glycerol.uuid ).has_value(),
		  "Glycerol has no built-in LiquidSpeciesKind enum slot" );

	for ( size_t i = 0u; i < thermo::catalog::all.size(); ++i ) {
		const thermo::Profile& prof = thermo::catalog::all[i];
		need( thermo::valid( prof.data ), "Existing LiquidProperties catalog profile must remain valid" );
		const thermo::Properties p = thermo::evaluate( prof, 293.15, thermo::atmospherePa );
		need( p.densityKgM3 > 0.0 && p.viscosityPaS > 0.0 && std::isfinite( p.tensionNm ),
			  "Existing LiquidProperties evaluate must produce finite positive outputs" );
		const thermo::LiquidSpeciesGpu sp =
			thermo::makeLiquidSpeciesFromProfile( prof, thermo::kLiquidSpeciesBuiltinCount + uint32_t( i ) );
		std::string reason;
		need( thermo::validateLiquidSpeciesGpu( sp, &reason ),
			  "makeLiquidSpeciesFromProfile failed validation: " + reason );
	}

	// 2. All 14 built-in LiquidSpeciesGpu convert cleanly to valid LiquidProperties::Data & evaluate cleanly.
	for ( uint32_t id = 0u; id < thermo::kLiquidSpeciesBuiltinCount; ++id ) {
		const thermo::LiquidSpeciesGpu sp = thermo::makeBuiltinLiquidSpecies( id );
		const thermo::Data d = thermo::makeThermoDataFromSpecies( sp );
		need( thermo::valid( d ),
			  "makeThermoDataFromSpecies must satisfy valid(d) for species " + std::to_string( id ) );
		const thermo::Properties props =
			thermo::evaluateSpeciesProperties( sp, 293.15, thermo::atmospherePa, 10.0f, 0.0f );
		need( props.densityKgM3 > 0.0 && props.viscosityPaS > 0.0 && props.tensionNm > 0.0 &&
				  std::isfinite( props.densityKgM3 + props.viscosityPaS + props.vaporPa ),
			  "evaluateSpeciesProperties must be finite & positive for all 14 species" );
	}

	// 3. Non-Newtonian blood shear-thinning & coagulation viscosity spike through evaluateSpeciesProperties.
	const thermo::LiquidSpeciesGpu blood =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesArterialBlood );
	const thermo::Properties bloodRest =
		thermo::evaluateSpeciesProperties( blood, 295.15, thermo::atmospherePa, 0.1f, 0.0f );
	const thermo::Properties bloodFast =
		thermo::evaluateSpeciesProperties( blood, 295.15, thermo::atmospherePa, 200.0f, 0.0f );
	const thermo::Properties bloodClot =
		thermo::evaluateSpeciesProperties( blood, 295.15, thermo::atmospherePa, 10.0f, 0.85f );
	need( bloodRest.viscosityPaS > bloodFast.viscosityPaS * 5.0,
		  "Arterial blood must shear-thin strongly between 0.1/s and 200/s" );
	need( bloodClot.viscosityPaS > bloodFast.viscosityPaS * 20.0,
		  "Coagulated blood (gel=0.85) must exhibit dramatic viscosity spike" );

	std::printf( "[PASS] Suite 2: LiquidProperties <-> LiquidSpecies bridge | 6 profiles + 14 builtins valid | "
				 "blood mu(0.1/s)=%.4f > mu(200/s)=%.4f, clotted=%.3f Pa*s\n",
				 bloodRest.viscosityPaS, bloodFast.viscosityPaS, bloodClot.viscosityPaS );
}

// ============================================================================
// Suite 3: White-Furnace Energy Conservation (CPU + Metal GPU, <= 1.005)
// ============================================================================
void testSuite3WhiteFurnaceLiquidStainDecay( const mats::SubstrateMaterialConfig& cfg,
											 mats::SubstrateMaterialGpuEngine& subGpu,
											 id<MTLCommandQueue> queue,
											 const decay::DecayMechanismCatalog& catalog ) {
	const std::array<float, 5> roughSweep = { 0.0f, 0.25f, 0.50f, 0.75f, 1.0f };
	const std::array<float, 3> wetSweep = { 0.0f, 0.50f, 1.0f };
	const std::array<float, 5> cosAngles = { 0.08f, 0.25f, 0.50f, 0.78f, 1.0f };

	decay::DecayEnvironmentCatalyst decayEnv{};
	decayEnv.wetness01 = 0.85f;
	decayEnv.shadeMoisture01 = 0.85f;
	decayEnv.temperatureC = 18.0f;
	const decay::DecayDeformationEval spallEv =
		samplePeakDecayEval( catalog, decay::LimePlasterSpallAndLathExpose, 86400.0f * 180.0f, decayEnv );

	std::vector<mats::GpuMaterialRecord> records;
	std::vector<mats::GpuLiquidStainRecord> sidebands;
	std::vector<std::string> labels;

	auto addCase = [&]( const std::string& label, const mats::EvaluatedSubstrate& evalSub,
						const mats::SurfaceLiquidOpticalState& liq, const thermo::LiquidSpeciesGpu& sp,
						bool hasLiq, bool hasDec ) {
		records.push_back( mats::packGpuMaterialRecord( evalSub ) );
		sidebands.push_back( mats::composeLiquidStainRecord(
			evalSub, liq, sp, spallEv, hasLiq, hasDec, cfg.liquidStainDecay.maxOilTranslucencyFraction ) );
		labels.push_back( label );
	};

	const thermo::LiquidSpeciesGpu spWater =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesFreshWater );
	const thermo::LiquidSpeciesGpu spOil =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesCrudeMotorOil );
	const thermo::LiquidSpeciesGpu spBlood =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesArterialBlood );
	const thermo::LiquidSpeciesGpu spBrine =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesSeawaterBrine );

	// Sweep full roughness x wetness across granite, silk linen, tempered steel, and ideal white controls!
	for ( float r : roughSweep ) {
		for ( float w : wetSweep ) {
			// 1. Porous granite + rainwater / brine
			{
				mats::SubstrateStack s = mats::makePresetStack( mats::kSubstrateGranite );
				s.base.roughnessOverride = r;
				mats::EvaluatedSubstrate e = mats::evaluateSubstrateStack( s, cfg.physics );
				e.porosity = 0.28f;
				mats::SurfaceLiquidOpticalState liq = mats::makeDrySurfaceLiquidOpticalState();
				liq.primarySpeciesId = thermo::kLiquidSpeciesFreshWater;
				liq.filmThicknessMm = 0.4f * w;
				liq.poreSaturation01 = w;
				liq.liquidCoverage01 = w;
				addCase( "GraniteWater", e, liq, spWater, w > 0.0f, false );
			}
			// 2. Oiled linen (thin film + translucency + roughness sweep)
			{
				mats::SubstrateStack s = mats::makePresetStack( mats::kSubstrateSilkBrocade );
				s.base.roughnessOverride = r;
				mats::EvaluatedSubstrate e = mats::evaluateSubstrateStack( s, cfg.physics );
				e.albedo = mats::SubF3{ 0.90f, 0.88f, 0.84f };
				e.porosity = 0.55f;
				mats::SurfaceLiquidOpticalState liq = mats::makeDrySurfaceLiquidOpticalState();
				liq.primarySpeciesId = thermo::kLiquidSpeciesCrudeMotorOil;
				liq.filmThicknessMm = 0.08f * w;
				liq.thinFilmNm = ( w > 0.0f ) ? 350.0f : 0.0f;
				liq.poreSaturation01 = w;
				liq.liquidCoverage01 = w;
				liq.oilTranslucencyScale01 = 0.90f;
				addCase( "LinenOil", e, liq, spOil, w > 0.0f, false );
			}
			// 3. Ideal white dielectric + blood stain + Beer-Lambert film + decay
			{
				mats::EvaluatedSubstrate e = mats::evaluateSubstrateStack(
					mats::makePresetStack( mats::kSubstrateGranite ), cfg.physics );
				e.albedo = mats::SubF3{ 0.985f, 0.985f, 0.985f };
				e.f0 = mats::SubF3{ 0.04f, 0.04f, 0.04f };
				e.metallic = 0.0f;
				e.roughness = r;
				e.porosity = 0.35f;
				mats::SurfaceLiquidOpticalState liq = mats::makeDrySurfaceLiquidOpticalState();
				liq.primarySpeciesId = thermo::kLiquidSpeciesArterialBlood;
				liq.filmThicknessMm = 1.2f * w;
				liq.poreSaturation01 = w;
				liq.stainConcentration01 = 0.8f * w;
				liq.liquidCoverage01 = w;
				liq.ageSec = 1800.0f;
				addCase( "IdealWhiteDielBloodDecay", e, liq, spBlood, w > 0.0f, true );
			}
			// 4. Ideal white conductor + 350 nm oil slick + salt efflorescence
			{
				mats::EvaluatedSubstrate e =
					mats::evaluateSubstrateStack( mats::makePresetStack( mats::kSubstrateGold ), cfg.physics );
				e.albedo = mats::SubF3{ 0.985f, 0.985f, 0.985f };
				e.f0 = mats::SubF3{ 0.985f, 0.985f, 0.985f };
				e.metallic = 1.0f;
				e.roughness = r;
				mats::SurfaceLiquidOpticalState liq = mats::makeDrySurfaceLiquidOpticalState();
				liq.primarySpeciesId = thermo::kLiquidSpeciesCrudeMotorOil;
				liq.filmThicknessMm = 0.05f * w;
				liq.thinFilmNm = ( w > 0.0f ) ? 350.0f : 0.0f;
				liq.liquidCoverage01 = w;
				addCase( "IdealWhiteCondOilThinFilm", e, liq, spOil, w > 0.0f, false );
			}
			// 5. Brine efflorescence crust
			{
				mats::SubstrateStack s = mats::makePresetStack( mats::kSubstrateBasalt );
				s.base.roughnessOverride = r;
				mats::EvaluatedSubstrate e = mats::evaluateSubstrateStack( s, cfg.physics );
				e.porosity = 0.25f;
				mats::SurfaceLiquidOpticalState liq = mats::makeDrySurfaceLiquidOpticalState();
				liq.primarySpeciesId = thermo::kLiquidSpeciesSeawaterBrine;
				liq.filmThicknessMm = 0.1f * ( 1.0f - w );
				liq.poreSaturation01 = 0.15f * w;
				liq.stainConcentration01 = 0.6f;
				liq.liquidCoverage01 = 0.15f * w;
				liq.ageSec = 7200.0f;
				addCase( "BrineEfflorescence", e, liq, spBrine, true, false );
			}
		}
	}

	const uint32_t wfSamples = 512u;
	const size_t nRecs = records.size();
	const size_t nAngs = cosAngles.size();
	std::vector<mats::WhiteFurnaceSampleResult> cpuOut( nRecs * nAngs );
	std::vector<mats::WhiteFurnaceSampleResult> gpuOut( nRecs * nAngs );

	for ( size_t r = 0u; r < nRecs; ++r ) {
		for ( size_t a = 0u; a < nAngs; ++a ) {
			cpuOut[r * nAngs + a] =
				mats::integrateWhiteFurnaceWithLiquidStain( records[r], sidebands[r], cosAngles[a], wfSamples );
		}
	}
	const double gpuUs =
		subGpu.runWhiteFurnaceLiquidStainGpu( queue, records, sidebands, cosAngles, gpuOut, wfSamples );
	need( gpuUs >= 0.0, "White-Furnace sideband GPU dispatch must succeed" );

	float maxE = 0.0f;
	float maxReflPlusTrans = 0.0f;
	float minRad = 1e9f;
	float maxParity = 0.0f;
	for ( size_t r = 0u; r < nRecs; ++r ) {
		const mats::EvaluatedSubstrate unpackedBase = mats::unpackGpuMaterialRecord( records[r] );
		for ( size_t a = 0u; a < nAngs; ++a ) {
			const auto& c = cpuOut[r * nAngs + a].albedoRgbAndMin;
			const auto& g = gpuOut[r * nAngs + a].albedoRgbAndMin;
			need( isFinite4( c.x, c.y, c.z, c.w ) && isFinite4( g.x, g.y, g.z, g.w ),
				  "Non-finite White-Furnace result on " + labels[r] );
			const float cMax = std::max( { c.x, c.y, c.z } );
			const float gMax = std::max( { g.x, g.y, g.z } );
			maxE = std::max( { maxE, cMax, gMax } );
			minRad = std::min( { minRad, c.w, g.w, c.x, c.y, c.z, g.x, g.y, g.z } );
			maxParity = std::max(
				{ maxParity, std::fabs( c.x - g.x ), std::fabs( c.y - g.y ), std::fabs( c.z - g.z ) } );

			const mats::SubF3 tRgb =
				mats::evaluateSubstrateWithLiquidStainTransmittance( unpackedBase, sidebands[r], cosAngles[a] );
			need( isFinite3( tRgb.x, tRgb.y, tRgb.z ) && tRgb.x >= 0.0f && tRgb.y >= 0.0f && tRgb.z >= 0.0f,
				  "Transmittance must be finite and >= 0" );
			maxReflPlusTrans = std::max( { maxReflPlusTrans, c.x + tRgb.x, c.y + tRgb.y, c.z + tRgb.z } );

			need( cMax <= cfg.liquidStainDecay.whiteFurnaceSidebandMaxAlbedo &&
					  gMax <= cfg.liquidStainDecay.whiteFurnaceSidebandMaxAlbedo,
				  "White-Furnace energy gain violation on " + labels[r] +
					  " E=" + std::to_string( std::max( cMax, gMax ) ) );
		}
	}
	need( minRad >= 0.0f, "White-Furnace BRDF must never emit negative radiance" );
	need( maxReflPlusTrans <= cfg.liquidStainDecay.whiteFurnaceSidebandMaxAlbedo,
		  "Reflectance + oil transmittance exceeded 1.005: " + std::to_string( maxReflPlusTrans ) );
	need( maxParity < 5e-4f,
		  "White-Furnace sideband CPU<->GPU parity exceeded 5e-4: " + std::to_string( maxParity ) );

	std::printf( "[PASS] Suite 3: White-Furnace liquid/stain/decay (%zu cases x %zu angles, CPU+GPU) | "
				 "maxE=%.5f <= 1.005 | max(R+T)=%.5f | minRad=%.5f | parity=%.2e | gpu=%.1f us\n",
				 nRecs, nAngs, double( maxE ), double( maxReflPlusTrans ), double( minRad ),
				 double( maxParity ), gpuUs );
}

// ============================================================================
// Suite 4: Lekner-Dorf Stone vs Oiled Linen, Beer-Lambert, Kubelka-Munk & Bremmer
// ============================================================================
void testSuite4OpticalPhysicsProofs( const mats::SubstrateMaterialConfig& cfg ) {
	const mats::SubF3 vNorm{ 0.0f, 0.0f, 1.0f };
	const mats::SubF3 lDiff{ 0.45f, 0.0f, std::sqrt( 1.0f - 0.45f * 0.45f ) };
	const decay::DecayDeformationEval noDecay{};
	const thermo::LiquidSpeciesGpu spWater =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesFreshWater );
	const thermo::LiquidSpeciesGpu spOil =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesCrudeMotorOil );
	const thermo::LiquidSpeciesGpu spBlood =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesArterialBlood );
	const thermo::LiquidSpeciesGpu spWine =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesRedWineTannin );
	const thermo::LiquidSpeciesGpu spInk =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesIronGallInk );

	// 1. Lekner-Dorf darkening on porous stone (wet < dry, T == 0).
	mats::EvaluatedSubstrate stone =
		mats::evaluateSubstrateStack( mats::makePresetStack( mats::kSubstrateGranite ), cfg.physics );
	stone.albedo = mats::SubF3{ 0.42f, 0.40f, 0.37f };
	stone.porosity = 0.32f;
	stone.roughness = 0.78f;
	mats::SurfaceLiquidOpticalState wetStoneLiq = mats::makeDrySurfaceLiquidOpticalState();
	wetStoneLiq.primarySpeciesId = thermo::kLiquidSpeciesFreshWater;
	wetStoneLiq.filmThicknessMm = 0.15f;
	wetStoneLiq.poreSaturation01 = 0.95f;
	wetStoneLiq.liquidCoverage01 = 0.65f;
	const mats::GpuLiquidStainRecord dryRec = mats::makeDryCleanLiquidStainRecord();
	const mats::GpuLiquidStainRecord wetStoneRec =
		mats::composeLiquidStainRecord( stone, wetStoneLiq, spWater, noDecay, true, false );
	const mats::SubF3 stoneDryBrdf = mats::evaluateSubstrateWithLiquidStainBrdf( stone, dryRec, vNorm, lDiff );
	const mats::SubF3 stoneWetBrdf =
		mats::evaluateSubstrateWithLiquidStainBrdf( stone, wetStoneRec, vNorm, lDiff );
	const mats::SubF3 stoneTrans =
		mats::evaluateSubstrateWithLiquidStainTransmittance( stone, wetStoneRec, 1.0f );
	need( stoneWetBrdf.x < stoneDryBrdf.x * 0.80f && stoneWetBrdf.y < stoneDryBrdf.y * 0.80f,
		  "Lekner-Dorf wetting must visibly darken porous stone" );
	need( stoneTrans.x == 0.0f && stoneTrans.y == 0.0f && stoneTrans.z == 0.0f,
		  "Opaque porous stone must have zero oil-textile translucency" );

	// 2. Refractive-index-matched oil translucency on linen (T_oil > T_water > T_dry == 0).
	mats::EvaluatedSubstrate linen =
		mats::evaluateSubstrateStack( mats::makePresetStack( mats::kSubstrateSilkBrocade ), cfg.physics );
	linen.albedo = mats::SubF3{ 0.84f, 0.82f, 0.78f };
	linen.porosity = 0.58f;
	linen.roughness = 0.72f;
	mats::SurfaceLiquidOpticalState linenWaterLiq = mats::makeDrySurfaceLiquidOpticalState();
	linenWaterLiq.primarySpeciesId = thermo::kLiquidSpeciesFreshWater;
	linenWaterLiq.filmThicknessMm = 0.05f;
	linenWaterLiq.poreSaturation01 = 0.95f;
	linenWaterLiq.liquidCoverage01 = 0.60f;
	linenWaterLiq.substrateSolidIor = 1.54f;
	linenWaterLiq.oilTranslucencyScale01 = 0.90f;

	mats::SurfaceLiquidOpticalState linenOilLiq = linenWaterLiq;
	linenOilLiq.primarySpeciesId = thermo::kLiquidSpeciesCrudeMotorOil;
	const mats::GpuLiquidStainRecord linenWaterRec =
		mats::composeLiquidStainRecord( linen, linenWaterLiq, spWater, noDecay, true, false );
	const mats::GpuLiquidStainRecord linenOilRec =
		mats::composeLiquidStainRecord( linen, linenOilLiq, spOil, noDecay, true, false );
	const mats::SubF3 tDry = mats::evaluateSubstrateWithLiquidStainTransmittance( linen, dryRec, 1.0f );
	const mats::SubF3 tWater =
		mats::evaluateSubstrateWithLiquidStainTransmittance( linen, linenWaterRec, 1.0f );
	const mats::SubF3 tOil = mats::evaluateSubstrateWithLiquidStainTransmittance( linen, linenOilRec, 1.0f );
	need( tDry.x == 0.0f && tWater.x > 0.05f && tOil.x > tWater.x * 1.15f,
		  "Refractive-index matching on linen must satisfy T_oil > T_water > T_dry == 0" );

	// 3. Beer-Lambert thick film absorption (2.0 mm vs 0.2 mm arterial blood & red wine on white tile).
	mats::EvaluatedSubstrate tile =
		mats::evaluateSubstrateStack( mats::makePresetStack( mats::kSubstrateGranite ), cfg.physics );
	tile.albedo = mats::SubF3{ 0.88f, 0.88f, 0.88f };
	tile.porosity = 0.02f;
	tile.roughness = 0.65f;
	mats::SurfaceLiquidOpticalState thinBloodLiq = mats::makeDrySurfaceLiquidOpticalState();
	thinBloodLiq.primarySpeciesId = thermo::kLiquidSpeciesArterialBlood;
	thinBloodLiq.filmThicknessMm = 0.20f;
	thinBloodLiq.liquidCoverage01 = 1.0f;
	mats::SurfaceLiquidOpticalState thickBloodLiq = thinBloodLiq;
	thickBloodLiq.filmThicknessMm = 2.00f;
	const mats::SubF3 brdfThinBlood = mats::evaluateSubstrateWithLiquidStainBrdf(
		tile, mats::composeLiquidStainRecord( tile, thinBloodLiq, spBlood, noDecay, true, false ), vNorm,
		lDiff );
	const mats::SubF3 brdfThickBlood = mats::evaluateSubstrateWithLiquidStainBrdf(
		tile, mats::composeLiquidStainRecord( tile, thickBloodLiq, spBlood, noDecay, true, false ), vNorm,
		lDiff );
	need( brdfThinBlood.x > brdfThickBlood.x * 2.0f,
		  "Beer-Lambert 2.0 mm blood film must absorb significantly more red than 0.2 mm film" );
	need( brdfThinBlood.x > brdfThinBlood.y * 5.0f && brdfThinBlood.x > brdfThinBlood.z * 5.0f,
		  "Fresh arterial blood Beer-Lambert transmission must be strongly red-dominant (R >> G, B)" );

	// 4. Kubelka-Munk blood / wine / ink stains & Bremmer hemoglobin aging.
	mats::SurfaceLiquidOpticalState stainBloodFresh = mats::makeDrySurfaceLiquidOpticalState();
	stainBloodFresh.primarySpeciesId = thermo::kLiquidSpeciesArterialBlood;
	stainBloodFresh.stainConcentration01 = 1.4f;
	stainBloodFresh.ageSec = 0.0f;
	stainBloodFresh.tempC = 22.0f;
	stainBloodFresh.relativeHumidity01 = 0.65f;

	mats::SurfaceLiquidOpticalState stainBloodAged = stainBloodFresh;
	stainBloodAged.ageSec = 24.0f * 3600.0f;
	const mats::SubF3 bloodFreshBrdf = mats::evaluateSubstrateWithLiquidStainBrdf(
		linen, mats::composeLiquidStainRecord( linen, stainBloodFresh, spBlood, noDecay, true, false ), vNorm,
		lDiff );
	const mats::SubF3 bloodAgedBrdf = mats::evaluateSubstrateWithLiquidStainBrdf(
		linen, mats::composeLiquidStainRecord( linen, stainBloodAged, spBlood, noDecay, true, false ), vNorm,
		lDiff );
	need( bloodFreshBrdf.x > bloodFreshBrdf.y * 2.2f && bloodFreshBrdf.x > bloodFreshBrdf.z * 2.2f,
		  "Fresh blood Kubelka-Munk stain on linen must be bright arterial crimson" );
	need( bloodAgedBrdf.x < bloodFreshBrdf.x * 0.45f,
		  "24 h Bremmer-aged blood stain must darken strongly into burgundy-brown" );

	mats::SurfaceLiquidOpticalState stainWine = stainBloodFresh;
	stainWine.primarySpeciesId = thermo::kLiquidSpeciesRedWineTannin;
	const mats::SubF3 wineBrdf = mats::evaluateSubstrateWithLiquidStainBrdf(
		linen, mats::composeLiquidStainRecord( linen, stainWine, spWine, noDecay, true, false ), vNorm, lDiff );
	need( wineBrdf.x > wineBrdf.y * 1.8f, "Red wine tannin stain must depress green relative to red" );

	mats::SurfaceLiquidOpticalState stainInkFresh = stainBloodFresh;
	stainInkFresh.primarySpeciesId = thermo::kLiquidSpeciesIronGallInk;
	mats::SurfaceLiquidOpticalState stainInkAged = stainInkFresh;
	stainInkAged.ageSec = 12.0f * 3600.0f;
	const mats::SubF3 inkFreshBrdf = mats::evaluateSubstrateWithLiquidStainBrdf(
		linen, mats::composeLiquidStainRecord( linen, stainInkFresh, spInk, noDecay, true, false ), vNorm,
		lDiff );
	const mats::SubF3 inkAgedBrdf = mats::evaluateSubstrateWithLiquidStainBrdf(
		linen, mats::composeLiquidStainRecord( linen, stainInkAged, spInk, noDecay, true, false ), vNorm,
		lDiff );
	need( inkFreshBrdf.z > inkFreshBrdf.x, "Fresh iron gall ink must read slate-blue (B > R)" );
	need( inkAgedBrdf.z < inkFreshBrdf.z * 0.45f && inkAgedBrdf.x < inkFreshBrdf.x * 0.48f,
		  "Oxidized iron gall ink must darken sharply toward permanent black" );

	std::printf( "[PASS] Suite 4: Optics proofs | Stone wet/dry=%.2f | Linen T_oil=%.3f > T_water=%.3f | "
				 "Blood 0.2mm/2mm=%.2f | Blood 0h->24h R: %.3f->%.3f | Ink 0h->12h B: %.3f->%.3f\n",
				 double( stoneWetBrdf.x / stoneDryBrdf.x ), double( tOil.x ), double( tWater.x ),
				 double( brdfThinBlood.x / std::max( brdfThickBlood.x, 1e-6f ) ), double( bloodFreshBrdf.x ),
				 double( bloodAgedBrdf.x ), double( inkFreshBrdf.z ), double( inkAgedBrdf.z ) );
}

// ============================================================================
// Suite 5: StratifiedInterior Multi-Species Washburn, Drying, Efflorescence & Decay
// ============================================================================
void testSuite5StratifiedSeepageAndDecay( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> stratLib,
										  const decay::DecayMechanismCatalog& catalog ) {
	const frontier::StratifiedMaterialProfile masonry = frontier::makeMasonryWallStratifiedProfile( 0.0f );
	const frontier::StratifiedMaterialProfile timber = frontier::makeCharredTimberStratifiedProfile( 0.0f );
	const frontier::StratifiedMaterialProfile steel = frontier::makeRustedSteelStratifiedProfile( 0.0f );
	const std::array<frontier::StratifiedMaterialProfile, 3> profiles = { masonry, timber, steel };

	std::vector<thermo::LiquidSpeciesGpu> speciesTable( thermo::kLiquidSpeciesBuiltinCount );
	for ( uint32_t i = 0u; i < thermo::kLiquidSpeciesBuiltinCount; ++i ) {
		speciesTable[i] = thermo::makeBuiltinLiquidSpecies( i );
	}

	// 1. Multi-species Washburn wicking ordering on masonry: Water > Ethanol >> Motor Oil & Coagulated Blood.
	auto makeQuery = []( uint32_t profIdx, uint32_t spId, float depthMm, float wetS, float dryS, float ageS,
						 float grainAlign, float anisoRatio ) {
		frontier::StratifiedSeepageDecayQuery q{};
		q.posAndBaseDepthMm = frontier::SiVec4{ 10.0f, 12.0f, 5.0f, depthMm };
		q.wetDryAgeTempC = frontier::SiVec4{ wetS, dryS, ageS, 22.0f };
		q.rhWindAnisoDir = frontier::SiVec4{ 0.35f, 3.0f, grainAlign, anisoRatio };
		q.profileIndex = profIdx;
		q.speciesId = spId;
		q.supplyFlux = 0.60f;
		q.decayExposedDepthMm = 0.0f;
		return q;
	};

	const auto qWater =
		makeQuery( 0u, thermo::kLiquidSpeciesFreshWater, 1.0f, 180.0f, 0.0f, 180.0f, 0.5f, 1.0f );
	const auto qEthanol =
		makeQuery( 0u, thermo::kLiquidSpeciesEthanolSolvent, 1.0f, 180.0f, 0.0f, 180.0f, 0.5f, 1.0f );
	const auto qOil =
		makeQuery( 0u, thermo::kLiquidSpeciesCrudeMotorOil, 1.0f, 180.0f, 0.0f, 180.0f, 0.5f, 1.0f );
	const auto qBloodClot =
		makeQuery( 0u, thermo::kLiquidSpeciesArterialBlood, 1.0f, 180.0f, 0.0f, 1200.0f, 0.5f, 1.0f );

	const auto evWater = frontier::evaluateStratifiedSeepage( masonry, speciesTable[qWater.speciesId], qWater );
	const auto evEthanol =
		frontier::evaluateStratifiedSeepage( masonry, speciesTable[qEthanol.speciesId], qEthanol );
	const auto evOil = frontier::evaluateStratifiedSeepage( masonry, speciesTable[qOil.speciesId], qOil );
	const auto evBloodClot =
		frontier::evaluateStratifiedSeepage( masonry, speciesTable[qBloodClot.speciesId], qBloodClot );
	need( evWater.seepageMetrics.x > evEthanol.seepageMetrics.x &&
			  evEthanol.seepageMetrics.x > evOil.seepageMetrics.x * 3.0f,
		  "Washburn seepage depth must satisfy Water > Ethanol >> Motor Oil" );
	need( evWater.seepageMetrics.x > evBloodClot.seepageMetrics.x * 2.5f,
		  "Coagulated blood must seep far shallower than fresh water" );

	// 2. Anisotropic timber grain wicking (along-grain > cross-grain) & impermeable steel barrier.
	const auto qWoodAlong =
		makeQuery( 1u, thermo::kLiquidSpeciesFreshWater, 4.0f, 120.0f, 0.0f, 120.0f, 1.0f, 4.0f );
	const auto qWoodCross =
		makeQuery( 1u, thermo::kLiquidSpeciesFreshWater, 4.0f, 120.0f, 0.0f, 120.0f, 0.0f, 4.0f );
	const auto evWoodAlong =
		frontier::evaluateStratifiedSeepage( timber, speciesTable[qWoodAlong.speciesId], qWoodAlong );
	const auto evWoodCross =
		frontier::evaluateStratifiedSeepage( timber, speciesTable[qWoodCross.speciesId], qWoodCross );
	need( evWoodAlong.seepageMetrics.x > evWoodCross.seepageMetrics.x * 2.5f,
		  "Timber Washburn seepage along-grain must greatly exceed cross-grain" );

	const auto qSteelCore =
		makeQuery( 2u, thermo::kLiquidSpeciesFreshWater, 2.0f, 600.0f, 0.0f, 600.0f, 0.5f, 1.0f );
	const auto evSteelCore =
		frontier::evaluateStratifiedSeepage( steel, speciesTable[qSteelCore.speciesId], qSteelCore );
	need( evSteelCore.baseEval.f0MetalSatStratum.z == 0.0f && evSteelCore.seepageMetrics.x <= 0.45f,
		  "Impermeable forged steel core must block capillary seepage past 0.4 mm rust skin" );

	// 3. Drying-front retreat (outer stratum dries while interior stays damp; Ethanol > Water > Oil).
	const auto qDryOuter =
		makeQuery( 0u, thermo::kLiquidSpeciesFreshWater, 0.1f, 300.0f, 900.0f, 1200.0f, 0.5f, 1.0f );
	const auto qDryInner =
		makeQuery( 0u, thermo::kLiquidSpeciesFreshWater, 6.0f, 300.0f, 900.0f, 1200.0f, 0.5f, 1.0f );
	const auto qDryEth =
		makeQuery( 0u, thermo::kLiquidSpeciesEthanolSolvent, 0.1f, 300.0f, 900.0f, 1200.0f, 0.5f, 1.0f );
	const auto qDryOil =
		makeQuery( 0u, thermo::kLiquidSpeciesCrudeMotorOil, 0.1f, 300.0f, 900.0f, 1200.0f, 0.5f, 1.0f );
	const auto evDryOuter =
		frontier::evaluateStratifiedSeepage( masonry, speciesTable[qDryOuter.speciesId], qDryOuter );
	const auto evDryInner =
		frontier::evaluateStratifiedSeepage( masonry, speciesTable[qDryInner.speciesId], qDryInner );
	const auto evDryEth =
		frontier::evaluateStratifiedSeepage( masonry, speciesTable[qDryEth.speciesId], qDryEth );
	const auto evDryOil =
		frontier::evaluateStratifiedSeepage( masonry, speciesTable[qDryOil.speciesId], qDryOil );
	need( evDryOuter.seepageMetrics.y > 0.5f &&
			  evDryOuter.baseEval.f0MetalSatStratum.z < evDryInner.baseEval.f0MetalSatStratum.z * 0.45f,
		  "Drying front retreat must desiccate outer stratum while interior stays damp" );
	need( evDryEth.seepageMetrics.y > evDryOuter.seepageMetrics.y &&
			  evDryOuter.seepageMetrics.y > evDryOil.seepageMetrics.y * 5.0f,
		  "Drying retreat depth must follow volatility: Ethanol > Water >> Motor Oil" );

	// 4. Salt efflorescence stratum deposition (SeawaterBrine vs FreshWater).
	const auto qBrineDry =
		makeQuery( 0u, thermo::kLiquidSpeciesSeawaterBrine, 0.2f, 300.0f, 1800.0f, 2100.0f, 0.5f, 1.0f );
	const auto qFreshDry =
		makeQuery( 0u, thermo::kLiquidSpeciesFreshWater, 0.2f, 300.0f, 1800.0f, 2100.0f, 0.5f, 1.0f );
	const auto evBrineDry =
		frontier::evaluateStratifiedSeepage( masonry, speciesTable[qBrineDry.speciesId], qBrineDry );
	const auto evFreshDry =
		frontier::evaluateStratifiedSeepage( masonry, speciesTable[qFreshDry.speciesId], qFreshDry );
	need( evBrineDry.seepageMetrics.z > 0.25f && evFreshDry.seepageMetrics.z == 0.0f,
		  "Evaporating brine must deposit salt efflorescence stratum (> 0.25) while freshwater deposits 0" );
	need( evBrineDry.baseEval.albedoAndRoughness.x > evFreshDry.baseEval.albedoAndRoughness.x,
		  "Salt efflorescence crust must brighten outer stratum albedo" );

	// 5. Decay-exposed stratum query using live DecayMechanismCatalog (LimePlasterSpallAndLathExpose).
	decay::DecayEnvironmentCatalyst spallEnv{};
	spallEnv.wetness01 = 0.90f;
	spallEnv.freezeThawCycles = 40.0f;
	spallEnv.temperatureC = -4.0f;
	const decay::DecayDeformationEval spallEv =
		samplePeakDecayEval( catalog, decay::LimePlasterSpallAndLathExpose, 86400.0f * 240.0f, spallEnv );
	need( spallEv.exposedStratumDepthMm > 3.0f,
		  "LimePlasterSpallAndLathExpose must expose > 3 mm interior stratum" );

	const auto qSurface = makeQuery( 0u, thermo::kLiquidSpeciesFreshWater, 0.2f, 0.0f, 0.0f, 0.0f, 0.5f, 1.0f );
	const auto evIntact = frontier::evaluateStratifiedSeepageWithDecay( masonry, speciesTable[0], qSurface,
																		decay::DecayDeformationEval{}, false );
	const auto evSpalled =
		frontier::evaluateStratifiedSeepageWithDecay( masonry, speciesTable[0], qSurface, spallEv, true );
	need( evSpalled.baseEval.f0MetalSatStratum.w > evIntact.baseEval.f0MetalSatStratum.w,
		  "Spalling decay must advance dominantStratumIndex past outer limewash into mortar/brick" );
	need( evSpalled.baseEval.mechAcousticParams.w > evIntact.baseEval.mechAcousticParams.w + 3.0f,
		  "Spalling decay must increase effective exposed depth" );

	// 6. Metal GPU kernel `evaluateStratifiedSeepageDecayBatchGpu` CPU <-> GPU parity.
	const std::vector<frontier::StratifiedSeepageDecayQuery> batchQueries = {
		qWater,		qEthanol,	qOil,	   qBloodClot, qWoodAlong,
		qWoodCross, qSteelCore, qDryOuter, qBrineDry,  qSurface };
	std::vector<decay::DecayDeformationEval> batchDecays( batchQueries.size() );
	batchDecays.back() = spallEv;

	frontier::StratifiedInteriorConfig siCfg{};
	std::vector<frontier::StratifiedSeepageDecayEval> cpuBatch( batchQueries.size() );
	const uint32_t invalidCpu = frontier::evaluateStratifiedSeepageDecayBatchCpu(
		profiles, speciesTable, batchQueries, batchDecays, cpuBatch, siCfg, 1u );
	need( invalidCpu == 0u, "Stratified seepage CPU batch must have 0 invalid samples" );

	NSError* err = nil;
	id<MTLFunction> fn = [stratLib newFunctionWithName:@"evaluateStratifiedSeepageDecayBatchGpu"];
	need( fn != nil, "Missing Metal kernel evaluateStratifiedSeepageDecayBatchGpu" );
	id<MTLComputePipelineState> pso = [gpu newComputePipelineStateWithFunction:fn error:&err];
	need( pso != nil, "Failed compiling evaluateStratifiedSeepageDecayBatchGpu PSO", err );

	const MTLResourceOptions shared = MTLResourceStorageModeShared;
	id<MTLBuffer> bProf = [gpu newBufferWithBytes:profiles.data() length:sizeof( profiles ) options:shared];
	id<MTLBuffer> bSpec = [gpu newBufferWithBytes:speciesTable.data()
										   length:speciesTable.size() * sizeof( thermo::LiquidSpeciesGpu )
										  options:shared];
	id<MTLBuffer> bQ =
		[gpu newBufferWithBytes:batchQueries.data()
						 length:batchQueries.size() * sizeof( frontier::StratifiedSeepageDecayQuery )
						options:shared];
	id<MTLBuffer> bDec = [gpu newBufferWithBytes:batchDecays.data()
										  length:batchDecays.size() * sizeof( decay::DecayDeformationEval )
										 options:shared];
	id<MTLBuffer> bOut =
		[gpu newBufferWithLength:batchQueries.size() * sizeof( frontier::StratifiedSeepageDecayEval )
						 options:shared];

	frontier::StratifiedSeepageBatchParams params{};
	params.sampleCount = uint32_t( batchQueries.size() );
	params.profileCount = uint32_t( profiles.size() );
	params.speciesCount = uint32_t( speciesTable.size() );
	params.hasDecayEvals = 1u;
	params.rainHalfSaturation = siCfg.rainHalfSaturation;
	params.wetRoughnessFloor = siCfg.wetRoughnessFloor;
	params.wetRoughnessScale = siCfg.wetRoughnessScale;
	params.moistureImpedanceGain = siCfg.moistureImpedanceGain;

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
	[enc setComputePipelineState:pso];
	[enc setBuffer:bProf offset:0 atIndex:0];
	[enc setBuffer:bSpec offset:0 atIndex:1];
	[enc setBuffer:bQ offset:0 atIndex:2];
	[enc setBuffer:bDec offset:0 atIndex:3];
	[enc setBuffer:bOut offset:0 atIndex:4];
	[enc setBytes:&params length:sizeof( params ) atIndex:5];
	[enc dispatchThreads:MTLSizeMake( params.sampleCount, 1u, 1u )
		threadsPerThreadgroup:MTLSizeMake( std::min<NSUInteger>( params.sampleCount, 32u ), 1u, 1u )];
	[enc endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];

	const auto* gpuBatch = static_cast<const frontier::StratifiedSeepageDecayEval*>( bOut.contents );
	float maxErr = 0.0f;
	for ( size_t i = 0u; i < batchQueries.size(); ++i ) {
		const auto& c = cpuBatch[i];
		const auto& g = gpuBatch[i];
		need( isFinite4( g.seepageMetrics.x, g.seepageMetrics.y, g.seepageMetrics.z, g.seepageMetrics.w ) &&
				  isFinite4( g.baseEval.albedoAndRoughness.x, g.baseEval.albedoAndRoughness.y,
							 g.baseEval.albedoAndRoughness.z, g.baseEval.albedoAndRoughness.w ),
			  "StratifiedSeepageDecay GPU produced non-finite value" );
		maxErr = std::max( { maxErr, std::fabs( c.seepageMetrics.x - g.seepageMetrics.x ),
							 std::fabs( c.seepageMetrics.y - g.seepageMetrics.y ),
							 std::fabs( c.seepageMetrics.z - g.seepageMetrics.z ),
							 std::fabs( c.seepageMetrics.w - g.seepageMetrics.w ),
							 std::fabs( c.baseEval.albedoAndRoughness.x - g.baseEval.albedoAndRoughness.x ),
							 std::fabs( c.baseEval.f0MetalSatStratum.w - g.baseEval.f0MetalSatStratum.w ) } );
	}
	need( maxErr < 1e-4f,
		  "StratifiedSeepageDecay CPU<->GPU parity exceeded 1e-4: " + std::to_string( maxErr ) );

	std::printf( "[PASS] Suite 5: StratifiedInterior seepage+decay | H2O=%.1fmm > EtOH=%.1fmm > Oil=%.2fmm | "
				 "Timber aniso=%.1f/%.1fmm | Brine efflor=%.2f | Decay stratum %.0f->%.0f | GPU parity=%.2e\n",
				 double( evWater.seepageMetrics.x ), double( evEthanol.seepageMetrics.x ),
				 double( evOil.seepageMetrics.x ), double( evWoodAlong.seepageMetrics.x ),
				 double( evWoodCross.seepageMetrics.x ), double( evBrineDry.seepageMetrics.z ),
				 double( evIntact.baseEval.f0MetalSatStratum.w ),
				 double( evSpalled.baseEval.f0MetalSatStratum.w ), double( maxErr ) );
}

// ============================================================================
// Suite 6: ThermomechanicalPhase Penman Evaporation, Coagulation, Efflorescence & Acid Etch
// ============================================================================
void testSuite6ThermoPenmanAndChemicalPhases( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
											  id<MTLLibrary> tpLib ) {
	const thermo::LiquidSpeciesGpu spWater =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesFreshWater );
	const thermo::LiquidSpeciesGpu spEthanol =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesEthanolSolvent );
	const thermo::LiquidSpeciesGpu spOil =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesCrudeMotorOil );
	const thermo::LiquidSpeciesGpu spBlood =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesArterialBlood );
	const thermo::LiquidSpeciesGpu spBrine =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesSeawaterBrine );
	const thermo::LiquidSpeciesGpu spAcid =
		thermo::makeBuiltinLiquidSpecies( thermo::kLiquidSpeciesCorrosiveAcid );

	// 1. Sub-boiling Penman evaporation ordering.
	const float eEth =
		frontier::computePenmanEvaporationRateKgM2S( 293.15f, 293.15f, 0.50f, 2.0f, 0.0f, spEthanol );
	const float eHotWater =
		frontier::computePenmanEvaporationRateKgM2S( 333.15f, 293.15f, 0.50f, 2.0f, 0.0f, spWater );
	const float eDryWind =
		frontier::computePenmanEvaporationRateKgM2S( 293.15f, 293.15f, 0.25f, 6.0f, 0.0f, spWater );
	const float eHumidStill =
		frontier::computePenmanEvaporationRateKgM2S( 293.15f, 293.15f, 0.85f, 0.5f, 0.0f, spWater );
	const float eSaturated =
		frontier::computePenmanEvaporationRateKgM2S( 293.15f, 293.15f, 1.00f, 2.0f, 0.0f, spWater );
	const float eOil =
		frontier::computePenmanEvaporationRateKgM2S( 293.15f, 293.15f, 0.25f, 6.0f, 0.0f, spOil );
	need( eEth > eHotWater && eHotWater > eDryWind && eDryWind > eHumidStill && eHumidStill > 0.0f,
		  "Penman evaporation must satisfy Ethanol > HotWater > DryWindWater > HumidStillWater > 0" );
	need( eSaturated == 0.0f, "Saturated RH=1.0 isothermal water with zero radiation must have 0 evaporation" );
	need( eDryWind > eOil * 100.0f, "Water Penman evaporation must dwarf non-volatile motor oil" );

	// 2. Coupled transitions: evaporative cooling, blood coagulation gelation, brine efflorescence, acid etch.
	frontier::ThermomechanicalPhaseConfig tpCfg{};
	const std::array<frontier::ThermoMaterialDesc, 2> matsDesc = {
		frontier::makeWetStoneThermoDesc( tpCfg ), frontier::makeForgedSteelThermoDesc( tpCfg ) };
	std::vector<thermo::LiquidSpeciesGpu> speciesTable( thermo::kLiquidSpeciesBuiltinCount );
	for ( uint32_t i = 0u; i < thermo::kLiquidSpeciesBuiltinCount; ++i ) {
		speciesTable[i] = thermo::makeBuiltinLiquidSpecies( i );
	}

	auto makeEnv = []( float ambK, float extHeatWm2, float hConvWm2K, float matIdx, float dtS, float rh,
					   float wind, float rad ) {
		frontier::ThermoSpeciesEnvForcing e{};
		e.baseEnv.tempHeatRainQuench = frontier::TpVec4{ ambK, extHeatWm2, 0.0f, 0.0f };
		e.baseEnv.convViewMatDt = frontier::TpVec4{ hConvWm2K, 0.8f, matIdx, dtS };
		e.rhWindRadSolute = frontier::TpVec4{ rh, wind, rad, -1.0f };
		e.supplyShearPressPad = frontier::TpVec4{ 0.0f, 1.0f, 101325.0f, 0.0f };
		return e;
	};

	// Case A: Sub-boiling evaporative cooling (isolated from ambient convection, hConv=0).
	frontier::ThermoPhaseState stCool =
		frontier::packThermoPhaseState( 305.15f, 0.8f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f );
	frontier::ThermoChemicalPhaseState chCool{};
	chCool.speciesId = thermo::kLiquidSpeciesFreshWater;
	chCool.filmMassKgM2 = 0.50f;
	const auto outCool = frontier::stepThermoSpeciesPhaseElement(
		stCool, chCool, matsDesc[0], spWater, makeEnv( 305.15f, 0.0f, 0.0f, 0.0f, 60.0f, 0.15f, 6.0f, 0.0f ) );
	need( outCool.baseOut.steamSmokeHeatTemp.w < 305.0f && outCool.evapCoagEfflorEtch.x > 0.0f &&
			  chCool.evaporatedMassKgM2 > 0.0f,
		  "Sub-boiling Penman evaporation must remove film mass and cool surface" );

	// Case B: Arterial blood coagulation gelation & viscosity surge.
	frontier::ThermoPhaseState stBlood =
		frontier::packThermoPhaseState( 295.15f, 0.7f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f );
	frontier::ThermoChemicalPhaseState chBlood{};
	chBlood.speciesId = thermo::kLiquidSpeciesArterialBlood;
	chBlood.filmMassKgM2 = 0.40f;
	const auto outBlood0 = frontier::stepThermoSpeciesPhaseElement(
		stBlood, chBlood, matsDesc[0], spBlood,
		makeEnv( 295.15f, 0.0f, 12.0f, 0.0f, 1.0f, 0.60f, 0.5f, 0.0f ) );
	const auto outBlood600 = frontier::stepThermoSpeciesPhaseElement(
		stBlood, chBlood, matsDesc[0], spBlood,
		makeEnv( 295.15f, 0.0f, 12.0f, 0.0f, 600.0f, 0.60f, 0.5f, 0.0f ) );
	need( outBlood600.evapCoagEfflorEtch.y > 0.85f &&
			  outBlood600.viscRoughCrackIor.x > outBlood0.viscRoughCrackIor.x * 15.0f,
		  "Blood must coagulate (gel > 0.85) with sharp viscosity rise over 600 s" );

	// Case C: Brine evaporation on sun-warmed stone -> salt efflorescence crust.
	frontier::ThermoPhaseState stBrine =
		frontier::packThermoPhaseState( 308.15f, 0.5f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f );
	frontier::ThermoChemicalPhaseState chBrine{};
	chBrine.speciesId = thermo::kLiquidSpeciesSeawaterBrine;
	chBrine.filmMassKgM2 = 0.25f;
	frontier::ThermoSpeciesCoupledOutput outBrine{};
	for ( int step = 0; step < 12; ++step ) {
		outBrine = frontier::stepThermoSpeciesPhaseElement(
			stBrine, chBrine, matsDesc[0], spBrine,
			makeEnv( 308.15f, 350.0f, 25.0f, 0.0f, 180.0f, 0.15f, 6.0f, 350.0f ) );
	}
	need( outBrine.evapCoagEfflorEtch.z > 0.60f,
		  "Evaporating brine must precipitate strong salt efflorescence crust" );

	// Case D: Corrosive acid etching on steel -> irreversible etch damage, roughness increase & yield loss.
	frontier::ThermoPhaseState stAcid =
		frontier::packThermoPhaseState( 303.15f, 0.9f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f );
	frontier::ThermoChemicalPhaseState chAcid{};
	chAcid.speciesId = thermo::kLiquidSpeciesCorrosiveAcid;
	chAcid.filmMassKgM2 = 0.60f;
	const auto outAcidBefore = frontier::stepThermoSpeciesPhaseElement(
		stAcid, chAcid, matsDesc[1], spAcid, makeEnv( 303.15f, 0.0f, 12.0f, 1.0f, 0.0f, 0.80f, 0.2f, 0.0f ) );
	const auto outAcidAfter = frontier::stepThermoSpeciesPhaseElement(
		stAcid, chAcid, matsDesc[1], spAcid,
		makeEnv( 303.15f, 0.0f, 12.0f, 1.0f, 1800.0f, 0.80f, 0.2f, 0.0f ) );
	need( outAcidAfter.evapCoagEfflorEtch.w > 0.30f &&
			  outAcidAfter.baseOut.thinFilmF0AndRoughness.w >
				  outAcidBefore.baseOut.thinFilmF0AndRoughness.w + 0.10f &&
			  outAcidAfter.baseOut.yieldFricBritCond.x < outAcidBefore.baseOut.yieldFricBritCond.x * 0.92f,
		  "Corrosive acid must etch steel, increasing roughness and reducing yield stress" );

	// 3. Metal GPU `stepThermoSpeciesPhaseBatchGpu` CPU <-> GPU parity.
	std::vector<frontier::ThermoPhaseState> cpuStates( 4u );
	std::vector<frontier::ThermoChemicalPhaseState> cpuChem( 4u );
	std::vector<frontier::ThermoSpeciesEnvForcing> forcings( 4u );
	cpuStates[0] = frontier::packThermoPhaseState( 305.15f, 0.8f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f );
	cpuChem[0] = { thermo::kLiquidSpeciesFreshWater, 0.50f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f };
	forcings[0] = makeEnv( 305.15f, 0.0f, 0.0f, 0.0f, 60.0f, 0.20f, 5.0f, 120.0f );

	cpuStates[1] = frontier::packThermoPhaseState( 295.15f, 0.7f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f );
	cpuChem[1] = { thermo::kLiquidSpeciesArterialBlood, 0.40f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f };
	forcings[1] = makeEnv( 295.15f, 0.0f, 12.0f, 0.0f, 450.0f, 0.55f, 1.0f, 0.0f );

	cpuStates[2] = frontier::packThermoPhaseState( 308.15f, 0.5f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f );
	cpuChem[2] = { thermo::kLiquidSpeciesSeawaterBrine, 0.25f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f };
	forcings[2] = makeEnv( 308.15f, 300.0f, 25.0f, 0.0f, 300.0f, 0.15f, 6.0f, 300.0f );

	cpuStates[3] = frontier::packThermoPhaseState( 303.15f, 0.9f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f );
	cpuChem[3] = { thermo::kLiquidSpeciesCorrosiveAcid, 0.60f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f };
	forcings[3] = makeEnv( 303.15f, 0.0f, 12.0f, 1.0f, 900.0f, 0.75f, 0.5f, 0.0f );

	auto gpuStates = cpuStates;
	auto gpuChem = cpuChem;
	std::vector<frontier::ThermoSpeciesCoupledOutput> cpuOut( 4u );
	frontier::stepThermoSpeciesPhaseBatchCpu( cpuStates, cpuChem, matsDesc, speciesTable, forcings, cpuOut,
											  tpCfg, 1u );

	NSError* err = nil;
	id<MTLFunction> fn = [tpLib newFunctionWithName:@"stepThermoSpeciesPhaseBatchGpu"];
	need( fn != nil, "Missing Metal kernel stepThermoSpeciesPhaseBatchGpu" );
	id<MTLComputePipelineState> pso = [gpu newComputePipelineStateWithFunction:fn error:&err];
	need( pso != nil, "Failed compiling stepThermoSpeciesPhaseBatchGpu PSO", err );

	const MTLResourceOptions shared = MTLResourceStorageModeShared;
	id<MTLBuffer> bSt = [gpu newBufferWithBytes:gpuStates.data()
										 length:gpuStates.size() * sizeof( frontier::ThermoPhaseState )
										options:shared];
	id<MTLBuffer> bCh = [gpu newBufferWithBytes:gpuChem.data()
										 length:gpuChem.size() * sizeof( frontier::ThermoChemicalPhaseState )
										options:shared];
	id<MTLBuffer> bMat = [gpu newBufferWithBytes:matsDesc.data() length:sizeof( matsDesc ) options:shared];
	id<MTLBuffer> bSp = [gpu newBufferWithBytes:speciesTable.data()
										 length:speciesTable.size() * sizeof( thermo::LiquidSpeciesGpu )
										options:shared];
	id<MTLBuffer> bEnv = [gpu newBufferWithBytes:forcings.data()
										  length:forcings.size() * sizeof( frontier::ThermoSpeciesEnvForcing )
										 options:shared];
	id<MTLBuffer> bOut = [gpu newBufferWithLength:4u * sizeof( frontier::ThermoSpeciesCoupledOutput )
										  options:shared];

	frontier::ThermoSpeciesBatchParams params{};
	params.elementCount = 4u;
	params.materialCount = uint32_t( matsDesc.size() );
	params.speciesCount = uint32_t( speciesTable.size() );
	params.globalDtScale = tpCfg.globalDtScale;
	params.blackbodyRadianceScale = tpCfg.blackbodyRadianceScale;

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
	[enc setComputePipelineState:pso];
	[enc setBuffer:bSt offset:0 atIndex:0];
	[enc setBuffer:bCh offset:0 atIndex:1];
	[enc setBuffer:bMat offset:0 atIndex:2];
	[enc setBuffer:bSp offset:0 atIndex:3];
	[enc setBuffer:bEnv offset:0 atIndex:4];
	[enc setBuffer:bOut offset:0 atIndex:5];
	[enc setBytes:&params length:sizeof( params ) atIndex:6];
	[enc dispatchThreads:MTLSizeMake( 4u, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 4u, 1u, 1u )];
	[enc endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];

	const auto* gpuOut = static_cast<const frontier::ThermoSpeciesCoupledOutput*>( bOut.contents );
	float maxErr = 0.0f;
	for ( size_t i = 0u; i < 4u; ++i ) {
		const auto& c = cpuOut[i];
		const auto& g = gpuOut[i];
		need( isFinite4( g.evapCoagEfflorEtch.x, g.evapCoagEfflorEtch.y, g.evapCoagEfflorEtch.z,
						 g.evapCoagEfflorEtch.w ) &&
				  isFinite4( g.viscRoughCrackIor.x, g.viscRoughCrackIor.y, g.viscRoughCrackIor.z,
							 g.viscRoughCrackIor.w ),
			  "ThermoSpeciesPhase GPU produced non-finite value" );
		maxErr = std::max(
			{ maxErr, std::fabs( c.evapCoagEfflorEtch.x - g.evapCoagEfflorEtch.x ),
			  std::fabs( c.evapCoagEfflorEtch.y - g.evapCoagEfflorEtch.y ),
			  std::fabs( c.evapCoagEfflorEtch.z - g.evapCoagEfflorEtch.z ),
			  std::fabs( c.evapCoagEfflorEtch.w - g.evapCoagEfflorEtch.w ),
			  std::fabs( c.baseOut.steamSmokeHeatTemp.w - g.baseOut.steamSmokeHeatTemp.w ),
			  std::fabs( c.baseOut.thinFilmF0AndRoughness.w - g.baseOut.thinFilmF0AndRoughness.w ) } );
	}
	need( maxErr < 1e-4f, "ThermoSpeciesPhase CPU<->GPU parity exceeded 1e-4: " + std::to_string( maxErr ) );

	std::printf( "[PASS] Suite 6: ThermomechanicalPhase Penman+Chem | EtOH=%.2e > H2O=%.2e > Oil=%.2e kg/m2s | "
				 "gel=%.2f | efflor=%.2f | acidEtch=%.2f | GPU parity=%.2e\n",
				 double( eEth ), double( eDryWind ), double( eOil ), double( outBlood600.evapCoagEfflorEtch.y ),
				 double( outBrine.evapCoagEfflorEtch.z ), double( outAcidAfter.evapCoagEfflorEtch.w ),
				 double( maxErr ) );
}

// ============================================================================
// Suite 7: WeatheringField Live SurfaceLiquidOpticalState + DecayDeformationEval
// ============================================================================
void testSuite7WeatheringLiveLiquidAndDecay( const mats::SubstrateMaterialConfig& subCfg,
											 const mats::WeatheringFieldConfig& wthCfg, id<MTLDevice> gpu,
											 id<MTLCommandQueue> queue, id<MTLLibrary> wthLib,
											 const decay::DecayMechanismCatalog& catalog ) {
	mats::WeatheringFieldEngine eng( wthCfg, subCfg.physics );
	std::string errMsg;
	need( eng.initializeGpu( gpu, wthLib, 512u, &errMsg ), errMsg );

	decay::DecayEnvironmentCatalyst bioEnv{};
	bioEnv.wetness01 = 0.92f;
	bioEnv.shadeMoisture01 = 0.95f;
	bioEnv.temperatureC = 16.0f;
	const decay::DecayDeformationEval biolumEv =
		samplePeakDecayEval( catalog, decay::BioluminescentMycelialDecay, 86400.0f * 120.0f, bioEnv );
	const decay::DecayDeformationEval mothEv =
		samplePeakDecayEval( catalog, decay::MothEatenPerforation, 86400.0f * 240.0f, bioEnv );
	const decay::DecayDeformationEval algaeEv =
		samplePeakDecayEval( catalog, decay::AlgaeSlipperyBiofilm, 86400.0f * 90.0f, bioEnv );

	need( biolumEv.emissiveG > 0.05f, "BioluminescentMycelialDecay must emit visible green radiance" );
	need( decay::decayEvalPerforationCutout( mothEv ) > 0.25f,
		  "MothEatenPerforation must produce cutout > 0.25" );
	need( algaeEv.frictionMultiplier < 0.70f, "AlgaeSlipperyBiofilm must sharply reduce friction multiplier" );

	// Exercise PhysicalFieldBus::SurfaceLiquidSample -> SurfaceLiquidOpticalState species ID mapping!
	fields::SurfaceLiquidSample busBlood{};
	busBlood.primarySpeciesId = fields::kLiquidSpeciesArterialBlood;
	busBlood.filmThicknessMm = 0.45f;
	busBlood.poreSaturation01 = 0.85f;
	busBlood.seepageDepthMm = 1.8f;
	busBlood.ageSec = 120.0f;
	busBlood.surfaceFlags = fields::kSurfFlagStandingPuddle;
	const mats::SurfaceLiquidOpticalState mappedBlood =
		mats::makeSurfaceLiquidOpticalStateFromBusSample( busBlood, 22.0f, 0.55f, 1.3f );
	need( mappedBlood.primarySpeciesId == thermo::kLiquidSpeciesArterialBlood,
		  "PhysicalFieldBus ArterialBlood (3) must map to LiquidSpeciesKind ArterialBlood (2)" );

	constexpr size_t kN = 512u;
	std::vector<mats::LocationContext> contexts( kN );
	std::vector<mats::WeatheringLiveLiquidDecayInput> liveIn( kN );
	mats::WeatheringEnvironment env = wthCfg.defaults;
	env.rainIntensityMmHr = 0.0f; // dry ambient so dry-clean control stays strictly dry!

	for ( size_t i = 0u; i < kN; ++i ) {
		mats::LocationContext ctx{};
		ctx.worldPosM = mats::SubVec3{ float( i % 32u ) * 0.5f, float( i / 32u ) * 0.5f, 0.0f };
		ctx.elapsedExposureHours = 48.0f;
		ctx.surfaceNormal = mats::SubVec3{ 0.0f, 0.0f, 1.0f };
		ctx.skyAccessibility01 = 0.5f;
		ctx.sunExposure01 = 0.4f;
		ctx.ambientOcclusion01 = 0.8f;
		ctx.drainageFlow01 = 0.1f;
		ctx.biomeTag = mats::kBiomeTemperate;
		ctx.basePresetId = mats::kSubstrateGranite;
		contexts[i] = ctx;

		liveIn[i].liquidState = mats::makeDrySurfaceLiquidOpticalState();
		liveIn[i].decayEval = decay::DecayDeformationEval{};

		const size_t bucket = i % 4u;
		if ( bucket == 0u ) {
			// Dry clean control -> sideband MUST remain inactive!
		} else if ( bucket == 1u ) {
			liveIn[i].liquidState = mappedBlood;
			liveIn[i].decayEval = algaeEv;
		} else if ( bucket == 2u ) {
			liveIn[i].decayEval = biolumEv;
		} else {
			contexts[i].basePresetId = mats::kSubstrateSilkBrocade;
			liveIn[i].decayEval = mothEv;
		}
	}

	std::vector<mats::GpuMaterialRecord> cpuRecs( kN );
	std::vector<mats::GpuLiquidStainRecord> cpuSide( kN );
	std::vector<mats::GpuMaterialRecord> gpuRecs( kN );
	std::vector<mats::GpuLiquidStainRecord> gpuSide( kN );

	eng.evaluateBatchWithLiquidDecayCpu( contexts, {}, liveIn, env, cpuRecs, cpuSide, {}, true, true,
										 subCfg.liquidStainDecay.maxOilTranslucencyFraction, 1u );
	const double gpuUs =
		eng.evaluateBatchWithLiquidDecayGpu( queue, contexts, {}, liveIn, env, gpuRecs, gpuSide, {}, true, true,
											 subCfg.liquidStainDecay.maxOilTranslucencyFraction );
	need( gpuUs >= 0.0, "WeatheringField live liquid+decay GPU dispatch failed" );

	// Verify semantic behavior per bucket & exact CPU <-> Metal GPU parity.
	need( !mats::isLiquidStainRecordActive( cpuSide[0] ), "Dry clean surface must keep sideband inactive" );
	need( ( cpuSide[1].flags & ( mats::kLiquidStainFlagHasStain | mats::kLiquidStainFlagHasDecay ) ) ==
			  ( mats::kLiquidStainFlagHasStain | mats::kLiquidStainFlagHasDecay ),
		  "Blood + algae surface must set both HasStain and HasDecay flags" );
	const float dryFric = mats::unpackGpuMaterialRecord( cpuRecs[0] ).dynamicFriction;
	const float algaeFric = mats::unpackGpuMaterialRecord( cpuRecs[1] ).dynamicFriction;
	need( algaeFric < dryFric * 0.65f, "Algae biofilm decay + blood film must drop resolved dynamicFriction" );
	need( ( cpuSide[2].flags & mats::kLiquidStainFlagHasEmissive ) != 0u &&
			  mats::evaluateLiquidStainEmissive( cpuSide[2] ).y > 0.05f,
		  "Bioluminescent mycelial decay must propagate HDR emissive radiance into GpuLiquidStainRecord" );
	need( ( cpuSide[3].flags & mats::kLiquidStainFlagHasPerforation ) != 0u &&
			  mats::unpackGpuLiquidStainRecord( cpuSide[3] ).decayPerforation01 > 0.25f,
		  "MothEatenPerforation must propagate perforation cutout into GpuLiquidStainRecord" );

	const mats::WeatheringLiquidDecaySummary sum =
		mats::WeatheringFieldEngine::summarizeLiquidStains( cpuSide );
	need( sum.totalCount == kN && sum.activeSidebandCount == 384u && sum.stainedCount == 128u &&
			  sum.emissiveDecayCount == 128u && sum.perforatedCount == 128u,
		  "Unexpected WeatheringLiquidDecaySummary counts" );

	uint32_t maxU16Diff = 0u;
	for ( size_t i = 0u; i < kN; ++i ) {
		need( cpuSide[i].flags == gpuSide[i].flags && cpuSide[i].liquidSpeciesId == gpuSide[i].liquidSpeciesId,
			  "WeatheringField GPU sideband flags/species mismatch at index " + std::to_string( i ) );
		const auto cU = mats::unpackGpuLiquidStainRecord( cpuSide[i] );
		const auto gU = mats::unpackGpuLiquidStainRecord( gpuSide[i] );
		need( isFinite3( cU.stainK.x, cU.stainK.y, cU.stainK.z ) &&
				  isFinite3( gU.stainK.x, gU.stainK.y, gU.stainK.z ) &&
				  isFinite3( gU.decayEmissiveRgb.x, gU.decayEmissiveRgb.y, gU.decayEmissiveRgb.z ) &&
				  std::isfinite( cU.decayDisplacementMm ) && std::isfinite( gU.decayDisplacementMm ) &&
				  std::isfinite( gU.decayCavityAo ) &&
				  std::fabs( cU.decayDisplacementMm - gU.decayDisplacementMm ) < 5e-3f,
			  "WeatheringField GPU sideband contains NaN/Inf or displacement mismatch" );
		auto diff16 = []( uint16_t a, uint16_t b ) -> uint32_t {
			return uint32_t( a > b ? ( a - b ) : ( b - a ) );
		};
		maxU16Diff = std::max( { maxU16Diff, diff16( cpuRecs[i].albedoR, gpuRecs[i].albedoR ),
								 diff16( cpuRecs[i].dynamicFriction, gpuRecs[i].dynamicFriction ),
								 diff16( cpuSide[i].stainKRQ, gpuSide[i].stainKRQ ),
								 diff16( cpuSide[i].decayEmissiveGQ, gpuSide[i].decayEmissiveGQ ),
								 diff16( cpuSide[i].decayPerforation01Q, gpuSide[i].decayPerforation01Q ) } );
	}
	need( maxU16Diff <= 2u, "WeatheringField live liquid+decay CPU<->GPU quantization parity exceeded 2 LSB: " +
								std::to_string( maxU16Diff ) );

	std::printf(
		"[PASS] Suite 7: WeatheringField live liquid+decay (512 surfaces, buffers 5..6) | "
		"active=%u/512 | stained=%u | emissive=%u | perf=%u | fric %.2f->%.2f | maxDiff=%u LSB | gpu=%.1f us\n",
		sum.activeSidebandCount, sum.stainedCount, sum.emissiveDecayCount, sum.perforatedCount,
		double( dryFric ), double( algaeFric ), maxU16Diff, gpuUs );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const std::string prefix = resolveOrraPrefix();
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "No Metal GPU device available" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			need( queue != nil, "Failed creating Metal command queue" );

			std::printf(
				"=== OrraMetal Wave B Lane 4: Materials, Seepage, Decay & Spectral Optics Verification ===\n"
				"Device: %s\n",
				gpu.name.UTF8String );

			mats::SubstrateMaterialConfig subCfg{};
			mats::WeatheringFieldConfig wthCfg{};
			CompiledLibraries libs{};
			testSuite0AbiConfigAndShaders( prefix, gpu, subCfg, wthCfg, libs );

			testSuite1SpectralOpticsUnification( gpu, queue, libs.spectral );
			testSuite2LiquidPropertiesSpeciesBridge();

			mats::SubstrateMaterialGpuEngine subGpu{};
			std::string errMsg;
			need( subGpu.initialize( gpu, libs.substrate, subCfg, 512u, &errMsg ), errMsg );
			const decay::DecayMechanismCatalog decayCatalog;

			testSuite3WhiteFurnaceLiquidStainDecay( subCfg, subGpu, queue, decayCatalog );
			testSuite4OpticalPhysicsProofs( subCfg );
			testSuite5StratifiedSeepageAndDecay( gpu, queue, libs.stratified, decayCatalog );
			testSuite6ThermoPenmanAndChemicalPhases( gpu, queue, libs.thermoPhase );
			testSuite7WeatheringLiveLiquidAndDecay( subCfg, wthCfg, gpu, queue, libs.weathering, decayCatalog );

			std::printf( "=== ALL 8 WAVE B LANE 4 SUITES PASSED (0 NaN/Inf, 100%% CPU<->GPU PARITY) ===\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "[FAIL] %s\n", ex.what() );
			return 1;
		}
	}
}
