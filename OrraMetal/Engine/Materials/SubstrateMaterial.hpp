#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Materials/SubstrateMaterial.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <memory>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::materials {

// ============================================================================
// SubstrateMaterialConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct WhiteFurnaceConfig {
	float maxAllowedAlbedo = 1.0f;
	float minAllowedAlbedo = 0.0f;
	uint32_t roughnessSteps = 11u;
	float cosThetaMin = 0.05f;
	uint32_t cosThetaSteps = 10u;
	uint32_t hemisphereSamples = 1024u;
	float idealWhiteMinAlbedo = 0.94f;
	uint32_t maxGpuRecords = 512u;
	uint32_t maxGpuAngles = 64u;
};

struct MaterialCompilerConfig {
	bool rejectOslNodes = true;
	uint32_t maxSubgraphDepth = 16u;
	uint32_t maxBytecodeOps = kMaterialBytecodeDefaultOps;
	uint32_t maxRegisters = kMaterialBytecodeDefaultRegs;
};

struct LiquidStainDecayConfig {
	bool enableSidebandRecords = true;
	bool enableLeknerDorfWetDarkening = true;
	bool enableOilTextileTranslucency = true;
	bool enableBeerLambertFilmAbsorption = true;
	bool enableKubelkaMunkStains = true;
	bool enableDecayCoupling = true;
	float defaultSubstrateSolidIor = 1.54f;
	float maxOilTranslucencyFraction = 0.65f;
	float whiteFurnaceSidebandMaxAlbedo = 1.005f;
	uint32_t maxSidebandRecords = 65536u; // 0 = unbounded
};

struct SubstrateMaterialConfig {
	bool enabledByDefault = true;
	uint32_t initialTableCapacity = 256u;
	uint32_t maxBindlessRecords = 65536u; // 0 = unbounded
	bool allowUnboundedTableGrowth = true;
	uint32_t gpuThreadgroupSize = 256u;
	uint32_t cpuParallelMinBatch = 256u;
	uint32_t cpuParallelChunkSize = 64u;
	WhiteFurnaceConfig whiteFurnace{};
	SubstratePhysicsParams physics = defaultSubstratePhysicsParams();
	MaterialCompilerConfig compiler{};
	LiquidStainDecayConfig liquidStainDecay{};

	[[nodiscard]] static engine::core::ConfigResult<SubstrateMaterialConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		SubstrateMaterialConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.enabledByDefault = r.requireBool( "enabled_by_default" );
		cfg.initialTableCapacity = r.requireUint( "initial_table_capacity", 16u, 16777216u );
		cfg.maxBindlessRecords = r.requireUint( "max_bindless_records", 0u, 16777216u );
		cfg.allowUnboundedTableGrowth = r.requireBool( "allow_unbounded_table_growth" );
		cfg.gpuThreadgroupSize = r.requireUint( "gpu_threadgroup_size", 32u, 1024u );
		cfg.cpuParallelMinBatch = r.requireUint( "cpu_parallel_min_batch", 1u, 16777216u );
		cfg.cpuParallelChunkSize = r.requireUint( "cpu_parallel_chunk_size", 1u, 65536u );

		r.requireObject( "white_furnace", [&]( engine::core::ConfigReader& wf ) {
			cfg.whiteFurnace.maxAllowedAlbedo = wf.requireFloat( "max_allowed_albedo", 0.5f, 1.001f );
			cfg.whiteFurnace.minAllowedAlbedo = wf.requireFloat( "min_allowed_albedo", 0.0f, 0.5f );
			cfg.whiteFurnace.roughnessSteps = wf.requireUint( "roughness_steps", 2u, 1025u );
			cfg.whiteFurnace.cosThetaMin = wf.requireFloat( "cos_theta_min", 0.01f, 0.5f );
			cfg.whiteFurnace.cosThetaSteps = wf.requireUint( "cos_theta_steps", 2u, 1025u );
			cfg.whiteFurnace.hemisphereSamples = wf.requireUint( "hemisphere_samples", 32u, 65536u );
			cfg.whiteFurnace.idealWhiteMinAlbedo = wf.requireFloat( "ideal_white_min_albedo", 0.5f, 1.0f );
			cfg.whiteFurnace.maxGpuRecords = wf.requireUint( "max_gpu_records", 16u, 1048576u );
			cfg.whiteFurnace.maxGpuAngles = wf.requireUint( "max_gpu_angles", 2u, 1025u );
		} );

		r.requireObject( "physics", [&]( engine::core::ConfigReader& p ) {
			cfg.physics.washburnSkinDepthM = p.requireFloat( "washburn_skin_depth_m", 0.001f, 0.25f );
			cfg.physics.waterDensityKgM3 = p.requireFloat( "water_density_kg_m3", 900.0f, 1100.0f );
			cfg.physics.waterViscosityPaS = p.requireFloat( "water_viscosity_pa_s", 0.0001f, 0.1f );
			cfg.physics.waterSurfaceTensionNm = p.requireFloat( "water_surface_tension_n_m", 0.01f, 0.2f );
			cfg.physics.waterIor = p.requireFloat( "water_ior", 1.2f, 1.5f );
			cfg.physics.waterElectricalCondSm =
				p.requireFloat( "water_electrical_conductivity_s_m", 1e-5f, 10.0f );
			cfg.physics.brineElectricalCondSm =
				p.requireFloat( "brine_electrical_conductivity_s_m", 0.1f, 50.0f );
			cfg.physics.oilDefaultIor = p.requireFloat( "oil_default_ior", 1.3f, 1.8f );
			cfg.physics.oilDefaultThicknessNm = p.requireFloat( "oil_default_thickness_nm", 10.0f, 2000.0f );
			cfg.physics.iceIor = p.requireFloat( "ice_ior", 1.2f, 1.5f );
			cfg.physics.porousDarkenPower = p.requireFloat( "porous_darken_power", 0.1f, 4.0f );
			cfg.physics.hydroplaneFilmScaleMm = p.requireFloat( "hydroplane_film_scale_mm", 0.05f, 5.0f );
			cfg.physics.freezeRampUpperK = p.requireFloat( "freeze_ramp_upper_k", 0.05f, 5.0f );
			cfg.physics.freezeRampLowerK = p.requireFloat( "freeze_ramp_lower_k", 0.05f, 10.0f );
			cfg.physics.frostGlazeFriction = p.requireFloat( "frost_glaze_friction", 0.02f, 0.4f );
			cfg.physics.frostRimeFriction = p.requireFloat( "frost_rime_friction", 0.05f, 0.8f );
			cfg.physics.frostCrustToughnessJm2 = p.requireFloat( "frost_crust_toughness_j_m2", 0.2f, 25.0f );
			cfg.physics.glintMaxWeight = p.requireFloat( "glint_max_weight", 0.0f, 0.35f );
		} );

		r.requireObject( "compiler", [&]( engine::core::ConfigReader& c ) {
			cfg.compiler.rejectOslNodes = c.requireBool( "reject_osl_nodes" );
			cfg.compiler.maxSubgraphDepth = c.requireUint( "max_subgraph_depth", 1u, 1024u );
			cfg.compiler.maxBytecodeOps = c.requireUint( "max_bytecode_ops", 8u, kMaterialBytecodeMaxOps );
			cfg.compiler.maxRegisters = c.requireUint( "max_registers", 4u, kMaterialBytecodeMaxRegs );
		} );

		r.requireObject( "liquid_stain_decay", [&]( engine::core::ConfigReader& ls ) {
			cfg.liquidStainDecay.enableSidebandRecords = ls.requireBool( "enable_sideband_records" );
			cfg.liquidStainDecay.enableLeknerDorfWetDarkening =
				ls.requireBool( "enable_lekner_dorf_wet_darkening" );
			cfg.liquidStainDecay.enableOilTextileTranslucency =
				ls.requireBool( "enable_oil_textile_translucency" );
			cfg.liquidStainDecay.enableBeerLambertFilmAbsorption =
				ls.requireBool( "enable_beer_lambert_film_absorption" );
			cfg.liquidStainDecay.enableKubelkaMunkStains = ls.requireBool( "enable_kubelka_munk_stains" );
			cfg.liquidStainDecay.enableDecayCoupling = ls.requireBool( "enable_decay_coupling" );
			cfg.liquidStainDecay.defaultSubstrateSolidIor =
				ls.requireFloat( "default_substrate_solid_ior", 1.05f, 3.0f );
			cfg.liquidStainDecay.maxOilTranslucencyFraction =
				ls.requireFloat( "max_oil_translucency_fraction", 0.0f, 0.90f );
			cfg.liquidStainDecay.whiteFurnaceSidebandMaxAlbedo =
				ls.requireFloat( "white_furnace_sideband_max_albedo", 0.5f, 1.005f );
			cfg.liquidStainDecay.maxSidebandRecords = ls.requireUint( "max_sideband_records", 0u, 16777216u );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<SubstrateMaterialConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<SubstrateMaterialConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SubstrateMaterialConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SubstrateMaterialConfig>( "Materials/SubstrateMaterial" );
	}
};

// ============================================================================
// Config-Driven Liquid / Stain / Decay Sideband Composition & BRDF Helpers
// ============================================================================
[[nodiscard]] inline GpuLiquidStainRecord
filterLiquidStainRecordByConfig( GpuLiquidStainRecord sideband, const LiquidStainDecayConfig& cfg ) noexcept {
	if ( !cfg.enableSidebandRecords || !isLiquidStainRecordActive( sideband ) ) {
		return makeDryCleanLiquidStainRecord();
	}
	const float maxTrans =
		cfg.enableOilTextileTranslucency ? std::clamp( cfg.maxOilTranslucencyFraction, 0.0f, 0.90f ) : 0.0f;
	const bool allEnabled = cfg.enableLeknerDorfWetDarkening && cfg.enableOilTextileTranslucency &&
							cfg.enableBeerLambertFilmAbsorption && cfg.enableKubelkaMunkStains &&
							cfg.enableDecayCoupling;
	UnpackedLiquidStain ls = unpackGpuLiquidStainRecord( sideband );
	if ( allEnabled && ls.translucencyGain01 <= maxTrans + 1e-4f ) {
		return sideband;
	}
	if ( !cfg.enableLeknerDorfWetDarkening ) {
		ls.poreSaturation01 = 0.0f;
	}
	if ( !cfg.enableOilTextileTranslucency ) {
		ls.translucencyGain01 = 0.0f;
		ls.flags &= ~kLiquidStainFlagTextileTranslucency;
	} else if ( ls.translucencyGain01 > maxTrans ) {
		ls.translucencyGain01 = maxTrans;
		if ( ls.translucencyGain01 <= 1e-3f ) {
			ls.flags &= ~kLiquidStainFlagTextileTranslucency;
		}
	}
	if ( !cfg.enableBeerLambertFilmAbsorption ) {
		ls.sigmaA = sub_detail::sF3( 0.0f, 0.0f, 0.0f );
	}
	if ( !cfg.enableKubelkaMunkStains ) {
		ls.stainConcentration = 0.0f;
		ls.flags &= ~kLiquidStainFlagHasStain;
	}
	if ( !cfg.enableDecayCoupling ) {
		ls.flags &= ~( kLiquidStainFlagHasDecay | kLiquidStainFlagHasEmissive | kLiquidStainFlagHasPerforation );
		ls.decayRoughDelta = 0.0f;
		ls.decayMetallicDelta = 0.0f;
		ls.decayAlbedoBlend01 = 0.0f;
		ls.decayDisplacementMm = 0.0f;
		ls.decayCavityAo = 1.0f;
		ls.decayPerforation01 = 0.0f;
		ls.decayEmissiveRgb = sub_detail::sF3( 0.0f, 0.0f, 0.0f );
		ls.decayTintRgb = sub_detail::sF3( 1.0f, 1.0f, 1.0f );
		ls.dominantDecayMechanismId = 255u;
	}
	if ( ls.filmThicknessMm <= 1e-4f && ls.liquidCoverage01 <= 1e-4f && ls.poreSaturation01 <= 1e-4f ) {
		ls.flags &= ~kLiquidStainFlagHasLiquidFilm;
	}
	if ( ls.flags == kLiquidStainFlagNone ) {
		return makeDryCleanLiquidStainRecord();
	}
	return packGpuLiquidStainRecord( ls );
}

[[nodiscard]] inline GpuLiquidStainRecord composeLiquidStainRecord(
	const EvaluatedSubstrate& baseMat, const SurfaceLiquidOpticalState& liq,
	const engine::physics::thermo::LiquidSpeciesGpu& sp,
	const engine::physics::deformation::multiscale::DecayDeformationEval& decayEval,
	const LiquidStainDecayConfig& cfg, bool hasLiquid = true, bool hasDecay = true ) noexcept {
	if ( !cfg.enableSidebandRecords ) {
		return makeDryCleanLiquidStainRecord();
	}
	SurfaceLiquidOpticalState effLiq = liq;
	if ( effLiq.substrateSolidIor <= 1.05f ) {
		effLiq.substrateSolidIor = std::clamp( cfg.defaultSubstrateSolidIor, 1.05f, 3.0f );
	}
	if ( !cfg.enableKubelkaMunkStains ) {
		effLiq.stainConcentration01 = 0.0f;
	}
	const bool effDecay = hasDecay && cfg.enableDecayCoupling;
	const float maxOilTrans =
		cfg.enableOilTextileTranslucency ? std::clamp( cfg.maxOilTranslucencyFraction, 0.0f, 0.90f ) : 0.0f;
	const GpuLiquidStainRecord raw =
		composeLiquidStainRecord( baseMat, effLiq, sp, decayEval, hasLiquid, effDecay, maxOilTrans );
	return filterLiquidStainRecordByConfig( raw, cfg );
}

[[nodiscard]] inline SubF3 evaluateSubstrateWithLiquidStainBrdf( const EvaluatedSubstrate& baseMat,
																 GpuLiquidStainRecord sideband, SubF3 v,
																 SubF3 l,
																 const LiquidStainDecayConfig& cfg ) noexcept {
	if ( !cfg.enableSidebandRecords || !isLiquidStainRecordActive( sideband ) ) {
		return evaluateSubstrateBrdf( baseMat, v, l );
	}
	const GpuLiquidStainRecord filtered = filterLiquidStainRecordByConfig( sideband, cfg );
	return evaluateSubstrateWithLiquidStainBrdf( baseMat, filtered, v, l );
}

[[nodiscard]] inline SubF3 evaluateSubstrateWithLiquidStainTransmittance(
	const EvaluatedSubstrate& baseMat, GpuLiquidStainRecord sideband, const LiquidStainDecayConfig& cfg,
	float cosTheta = 1.0f ) noexcept {
	if ( !cfg.enableSidebandRecords || !cfg.enableOilTextileTranslucency ||
		 !isLiquidStainRecordActive( sideband ) ) {
		return sub_detail::sF3( 0.0f, 0.0f, 0.0f );
	}
	const GpuLiquidStainRecord filtered = filterLiquidStainRecordByConfig( sideband, cfg );
	return evaluateSubstrateWithLiquidStainTransmittance( baseMat, filtered, cosTheta );
}

[[nodiscard]] inline bool verifyWhiteFurnaceLiquidStainEnergy( std::span<const WhiteFurnaceSampleResult> results,
															   const LiquidStainDecayConfig& cfg ) noexcept {
	const float limit = std::clamp( cfg.whiteFurnaceSidebandMaxAlbedo, 0.5f, 1.005f );
	for ( const WhiteFurnaceSampleResult& r : results ) {
		const float ax = r.albedoRgbAndMin.x;
		const float ay = r.albedoRgbAndMin.y;
		const float az = r.albedoRgbAndMin.z;
		const float minV = r.albedoRgbAndMin.w;
		if ( !std::isfinite( ax ) || !std::isfinite( ay ) || !std::isfinite( az ) || !std::isfinite( minV ) ) {
			return false;
		}
		if ( minV < -1e-5f || ax > limit || ay > limit || az > limit ) {
			return false;
		}
	}
	return true;
}

// Human-readable preset names for diagnostics & White-Furnace reports
[[nodiscard]] inline constexpr std::string_view substratePresetName( uint32_t presetId ) noexcept {
	switch ( presetId ) {
		case kSubstrateGranite:
			return "Granite";
		case kSubstrateBasalt:
			return "Basalt";
		case kSubstrateWetSlate:
			return "WetSlate";
		case kSubstrateForgedIron:
			return "ForgedIron";
		case kSubstrateTemperedSteel:
			return "TemperedSteel";
		case kSubstrateGold:
			return "Gold";
		case kSubstrateSilkBrocade:
			return "SilkBrocade";
		case kSubstrateWetWool:
			return "WetWool";
		case kSubstrateHumanSkin:
			return "HumanSkin";
		case kSubstrateOakTimber:
			return "OakTimber";
		case kSubstrateMud:
			return "Mud";
		case kSubstrateSnow:
			return "Snow";
		case kSubstrateIce:
			return "Ice";
		case kSubstrateCrownGlass:
			return "CrownGlass";
		case kSubstrateWater:
			return "Water";
		case kSubstrateOilSlick:
			return "OilSlick";
		default:
			return "Unknown";
	}
}

// ============================================================================
// Compiled Native Material NodeGraph Backend (`MaterialGraphCompiler`)
//
// Compiles declarative multi-layer material node graphs into BOTH:
//   1. Compact flat GPU bytecode (`std::vector<MaterialBytecodeOp>`)
//   2. Native Metal Shading Language source (`std::string metalSource`)
// Strictly rejects `ShaderNodeScript` / OSL nodes recursively inside nested
// subgraph groups with `MaterialCompileError::ForbiddenOslNode`!
// ============================================================================
enum class MaterialNodeKind : uint16_t {
	Constant = 0u,
	TextureSample = 1u,
	WorldPos = 2u,
	NormalUp = 3u,
	Curvature = 4u,
	WashburnWetness = 5u,
	SlabLayer = 6u,
	Mix = 7u,
	Multiply = 8u,
	Clamp = 9u,
	Smoothstep = 10u,
	ThinFilm = 11u,
	WeatheringMask = 12u,
	SubgraphGroup = 13u,
	ShaderNodeScript = 14u, // STRICTLY FORBIDDEN (OSL script node!)
};

enum class MaterialCompileError : uint8_t {
	Ok = 0u,
	ForbiddenOslNode = 1u,
	MaxSubgraphDepthExceeded = 2u,
	InvalidRegisterReference = 3u,
	BytecodeCapacityExceeded = 4u,
	EmptyGraph = 5u,
	UnboundTextureSlot = 6u,
};

struct MaterialCompileErrorInfo {
	MaterialCompileError code = MaterialCompileError::Ok;
	std::string nodePath{};
	std::string message{};
};

struct MaterialGraph;

struct MaterialNode {
	std::string name{};
	std::string externalTypeTag{}; // e.g. "ShaderNodeScript" imported from Blender/MaterialX
	MaterialNodeKind kind = MaterialNodeKind::Constant;
	uint16_t dstReg = 0u;
	uint16_t srcA = 0u;
	uint16_t srcB = 0u;
	uint16_t srcC = 0u;
	uint16_t aux = 0u;	 // texture slot, weathering mask channel, or slab slot (0..4)
	uint32_t flags = 0u; // slab kind (OxideKind / DepositKind / LiquidFilmKind)
	std::array<float, 4> params{ 0.0f, 0.0f, 0.0f, 0.0f };
	std::shared_ptr<MaterialGraph> subgraph{};
};

struct MaterialGraph {
	std::string name = "SubstrateGraph";
	uint32_t basePresetId = kSubstrateGranite;
	std::vector<MaterialNode> nodes{};
};

struct CompiledMaterialGraph {
	std::string graphName{};
	uint32_t basePresetId = kSubstrateGranite;
	std::vector<MaterialBytecodeOp> bytecode{};
	std::vector<uint32_t> requiredTextureSlots{};
	bool usesTextures = false;
	std::string metalSource{};
	uint32_t maxRegisterUsed = 0u;
	uint32_t visitedNodeCount = 0u;
};

class MaterialGraphCompiler {
	static bool hasForbiddenOslTag( std::string_view tag ) noexcept {
		if ( tag.empty() ) {
			return false;
		}
		if ( tag.find( "ShaderNodeScript" ) != std::string_view::npos ) {
			return true;
		}
		if ( tag.find( ".osl" ) != std::string_view::npos || tag.find( ".OSL" ) != std::string_view::npos ) {
			return true;
		}
		return false;
	}

	static std::string sanitizeIdentifier( std::string_view raw ) {
		std::string out;
		out.reserve( raw.size() + 4u );
		for ( char ch : raw ) {
			const bool ok = ( ch >= 'a' && ch <= 'z' ) || ( ch >= 'A' && ch <= 'Z' ) ||
							( ch >= '0' && ch <= '9' ) || ch == '_';
			out.push_back( ok ? ch : '_' );
		}
		if ( out.empty() || ( out[0] >= '0' && out[0] <= '9' ) ) {
			out.insert( out.begin(), 'G' );
		}
		return out;
	}

	static std::string fmtFloat( float v ) {
		std::ostringstream oss;
		oss << std::setprecision( 7 ) << std::showpoint << v << 'f';
		return oss.str();
	}

	static engine::fx::Result<engine::fx::Unit, MaterialCompileErrorInfo>
	validateAndFlatten( const MaterialGraph& graph, const std::string& pathPrefix, uint32_t depth,
						const MaterialCompilerConfig& cfg, CompiledMaterialGraph& out ) {
		if ( depth > cfg.maxSubgraphDepth ) {
			return engine::fx::Result<engine::fx::Unit, MaterialCompileErrorInfo>::failure(
				MaterialCompileErrorInfo{ MaterialCompileError::MaxSubgraphDepthExceeded, pathPrefix,
										  "Material subgraph nesting exceeded max_subgraph_depth" } );
		}
		for ( size_t i = 0u; i < graph.nodes.size(); ++i ) {
			const MaterialNode& node = graph.nodes[i];
			const std::string nodeLabel = node.name.empty() ? ( "node_" + std::to_string( i ) ) : node.name;
			const std::string fullPath = pathPrefix.empty() ? nodeLabel : ( pathPrefix + "/" + nodeLabel );
			++out.visitedNodeCount;

			// STRICT OSL REJECTION: recursively rejects ShaderNodeScript anywhere in nested groups
			// whenever MaterialCompilerConfig::rejectOslNodes is enabled (default: true).
			const bool isOslNode = ( node.kind == MaterialNodeKind::ShaderNodeScript ) ||
								   hasForbiddenOslTag( node.externalTypeTag );
			if ( isOslNode ) {
				if ( cfg.rejectOslNodes ) {
					return engine::fx::Result<engine::fx::Unit,
											  MaterialCompileErrorInfo>::failure( MaterialCompileErrorInfo{
						MaterialCompileError::ForbiddenOslNode,
						fullPath,
						"Forbidden OSL ShaderNodeScript detected inside material graph (native Metal nodes only)",
					} );
				}
				if ( node.kind == MaterialNodeKind::ShaderNodeScript ) {
					continue;
				}
			}

			if ( node.kind == MaterialNodeKind::SubgraphGroup ) {
				if ( node.subgraph ) {
					auto subRes = validateAndFlatten( *node.subgraph, fullPath, depth + 1u, cfg, out );
					if ( !subRes ) {
						return subRes;
					}
				}
				continue;
			}

			const uint32_t maxRegs = std::min<uint32_t>( cfg.maxRegisters, kMaterialBytecodeMaxRegs );
			const uint32_t maxOps = std::min<uint32_t>( cfg.maxBytecodeOps, kMaterialBytecodeMaxOps );
			if ( node.dstReg >= maxRegs || node.srcA >= maxRegs || node.srcB >= maxRegs ||
				 node.srcC >= maxRegs ) {
				return engine::fx::Result<engine::fx::Unit, MaterialCompileErrorInfo>::failure(
					MaterialCompileErrorInfo{
						MaterialCompileError::InvalidRegisterReference, fullPath,
						"Material node register index exceeds max_registers / VM limit" } );
			}
			if ( out.bytecode.size() >= maxOps ) {
				return engine::fx::Result<engine::fx::Unit, MaterialCompileErrorInfo>::failure(
					MaterialCompileErrorInfo{
						MaterialCompileError::BytecodeCapacityExceeded, fullPath,
						"Compiled material bytecode exceeds max_bytecode_ops / VM limit" } );
			}

			MaterialBytecodeOp op{};
			op.dstReg = node.dstReg;
			op.srcA = node.srcA;
			op.srcB = node.srcB;
			op.srcC = node.srcC;
			op.aux = node.aux;
			op.flags = node.flags;
			op.imm[0] = node.params[0];
			op.imm[1] = node.params[1];
			op.imm[2] = node.params[2];
			op.imm[3] = node.params[3];

			switch ( node.kind ) {
				case MaterialNodeKind::Constant:
					op.opcode = kMatOpConstant;
					break;
				case MaterialNodeKind::TextureSample:
					op.opcode = kMatOpTextureSample;
					out.usesTextures = true;
					if ( std::find( out.requiredTextureSlots.begin(), out.requiredTextureSlots.end(),
									static_cast<uint32_t>( node.aux ) ) == out.requiredTextureSlots.end() ) {
						out.requiredTextureSlots.push_back( static_cast<uint32_t>( node.aux ) );
					}
					break;
				case MaterialNodeKind::WorldPos:
					op.opcode = kMatOpWorldPos;
					break;
				case MaterialNodeKind::NormalUp:
					op.opcode = kMatOpNormalUp;
					break;
				case MaterialNodeKind::Curvature:
					op.opcode = kMatOpCurvature;
					break;
				case MaterialNodeKind::WashburnWetness:
					op.opcode = kMatOpWashburnWetness;
					break;
				case MaterialNodeKind::SlabLayer:
					op.opcode = kMatOpSlabLayer;
					break;
				case MaterialNodeKind::Mix:
					op.opcode = kMatOpMix;
					break;
				case MaterialNodeKind::Multiply:
					op.opcode = kMatOpMultiply;
					break;
				case MaterialNodeKind::Clamp:
					op.opcode = kMatOpClamp;
					break;
				case MaterialNodeKind::Smoothstep:
					op.opcode = kMatOpSmoothstep;
					break;
				case MaterialNodeKind::ThinFilm:
					op.opcode = kMatOpThinFilm;
					break;
				case MaterialNodeKind::WeatheringMask:
					op.opcode = kMatOpWeatheringMask;
					break;
				case MaterialNodeKind::SubgraphGroup:
				case MaterialNodeKind::ShaderNodeScript:
					break;
			}
			out.maxRegisterUsed = std::max<uint32_t>(
				out.maxRegisterUsed, std::max<uint32_t>( { op.dstReg, op.srcA, op.srcB, op.srcC } ) );
			out.bytecode.push_back( op );
		}
		return engine::fx::Result<engine::fx::Unit, MaterialCompileErrorInfo>::success( engine::fx::Unit{} );
	}

	static std::string emitNativeMetalSource( const CompiledMaterialGraph& compiled,
											  const MaterialCompilerConfig& cfg ) {
		const std::string fnSuffix = sanitizeIdentifier( compiled.graphName );
		const uint32_t emittedRegCount = std::clamp<uint32_t>(
			std::max<uint32_t>( compiled.maxRegisterUsed + 1u,
								std::min<uint32_t>( cfg.maxRegisters, kMaterialBytecodeDefaultRegs ) ),
			1u, kMaterialBytecodeMaxRegs );
		std::ostringstream os;
		os << "// Auto-generated native Metal Material Graph: " << compiled.graphName << "\n";
		os << "// Pure native Metal nodes (OSL ShaderNodeScript strictly forbidden).\n";
		os << "#ifndef ORRA_ENGINE_MATERIALS_SUBSTRATE_MATERIAL_H_INCLUDED\n";
		os << "#include \"SubstrateMaterial.h\"\n";
		os << "#endif\n";
		os << "using namespace metal;\n";
		os << "using namespace engine::materials;\n\n";
		os << "inline SubstrateStack evalCompiledGraph_" << fnSuffix
		   << "( MaterialGraphSampleInput in, SubstratePhysicsParams phys";
		if ( compiled.usesTextures ) {
			os << ", constant MaterialTextureSlotBinding* texBindings, uint32_t texBindingCount, "
			   << "texture2d_array<float, access::sample> materialTextures, bool inputWorldPosInCm, "
			   << "thread uint32_t& outStatus, thread uint32_t& outMissingSlot";
		} else {
			os << ", bool inputWorldPosInCm = false";
		}
		os << " ) {\n";
		os << "\tusing namespace sub_detail;\n";
		if ( compiled.usesTextures ) {
			os << "\toutStatus = kMatEvalOk;\n";
			os << "\toutMissingSlot = 0xFFFFFFFFu;\n";
		}
		os << "\tSubstrateStack stack = makePresetStack( " << compiled.basePresetId << "u );\n";
		os << "\tconst SubVec3 worldPosM = inputWorldPosInCm ? materialWorldPosCmToMeters( in.worldPosM ) : in.worldPosM;\n";
		os << "\t(void)worldPosM;\n";
		os << "\tfloat4 r[" << emittedRegCount << "];\n";
		os << "\tfor ( uint32_t i = 0u; i < " << emittedRegCount << "u; ++i ) {\n";
		os << "\t\tr[i] = float4( 0.0f );\n";
		os << "\t}\n";
		os << "\t(void)in;\n";
		os << "\t(void)phys;\n";

		for ( size_t i = 0u; i < compiled.bytecode.size(); ++i ) {
			const MaterialBytecodeOp& op = compiled.bytecode[i];
			const uint32_t d = op.dstReg;
			const uint32_t a = op.srcA;
			const uint32_t b = op.srcB;
			const uint32_t c = op.srcC;
			os << "\t// op[" << i << "]\n";
			switch ( op.opcode ) {
				case kMatOpConstant:
					os << "\tr[" << d << "] = float4( " << fmtFloat( op.imm[0] ) << ", "
					   << fmtFloat( op.imm[1] ) << ", " << fmtFloat( op.imm[2] ) << ", "
					   << fmtFloat( op.imm[3] ) << " );\n";
					break;
				case kMatOpWorldPos:
					os << "\tr[" << d
					   << "] = float4( worldPosM.x, worldPosM.y, worldPosM.z, 1.0f );\n";
					break;
				case kMatOpNormalUp:
					os << "\tr[" << d << "] = float4( sSaturate( in.surfaceNormal.z ) );\n";
					break;
				case kMatOpCurvature:
					os << "\tr[" << d << "] = float4( sClamp( in.curvature, -1.0f, 1.0f ) );\n";
					break;
				case kMatOpTextureSample:
					os << "\t{\n";
					os << "\t\tconst float u = r[" << a << "].x * " << fmtFloat( op.imm[0] ) << " + "
					   << fmtFloat( op.imm[2] ) << ";\n";
					os << "\t\tconst float v = r[" << a << "].y * " << fmtFloat( op.imm[1] ) << " + "
					   << fmtFloat( op.imm[3] ) << ";\n";
					os << "\t\tuint32_t texSt = kMatEvalOk;\n";
					os << "\t\tuint32_t missSlot = 0xFFFFFFFFu;\n";
					os << "\t\tconst float4 sampled = sampleBoundMaterialTextureSlot( texBindings, "
					   << "texBindingCount, materialTextures, " << op.aux
					   << "u, float2( u, v ), texSt, missSlot );\n";
					os << "\t\tif ( texSt != kMatEvalOk ) {\n";
					os << "\t\t\toutStatus = texSt;\n";
					os << "\t\t\toutMissingSlot = missSlot;\n";
					os << "\t\t\tstack.base.presetId = 0xFFFFFFFFu;\n";
					os << "\t\t\treturn stack;\n";
					os << "\t\t}\n";
					os << "\t\tr[" << d << "] = sampled;\n";
					os << "\t}\n";
					break;
				case kMatOpWashburnWetness:
					os << "\t{\n";
					os << "\t\tconst float por = sClamp( r[" << a << "].x > 0.0f ? r[" << a
					   << "].x : " << fmtFloat( op.imm[0] ) << ", 0.0f, 0.95f );\n";
					os << "\t\tconst float sec = sMax( r[" << b << "].x > 0.0f ? r[" << b
					   << "].x : " << fmtFloat( op.imm[1] ) << ", 0.0f );\n";
					os << "\t\tconst float film = sMax( r[" << c << "].x > 0.0f ? r[" << c
					   << "].x : " << fmtFloat( op.imm[2] ) << ", 0.0f );\n";
					os << "\t\tconst float rPore = sMax( " << fmtFloat( op.imm[3] ) << ", 1e-6f );\n";
					os << "\t\tconst float wC = ( phys.waterSurfaceTensionNm * rPore * 0.5f ) / sMax( "
						  "phys.waterViscosityPaS, 1e-5f );\n";
					os << "\t\tconst float hW = sSqrt( wC * sec );\n";
					os << "\t\tconst float maxS = sMax( phys.washburnSkinDepthM * por * phys.waterDensityKgM3, "
						  "1e-5f );\n";
					os << "\t\tconst float avail = film * 1e-3f * phys.waterDensityKgM3;\n";
					os << "\t\tconst float sat = por > 1e-4f ? sSaturate( sMin( hW * por * "
						  "phys.waterDensityKgM3, "
						  "avail ) / maxS ) : 0.0f;\n";
					os << "\t\tr[" << d << "] = float4( sat, film, hW * 1000.0f, 1.0f );\n";
					os << "\t}\n";
					break;
				case kMatOpMix:
					os << "\tr[" << d << "] = mix( r[" << a << "], r[" << b << "], sSaturate( r[" << c
					   << "].x ) );\n";
					break;
				case kMatOpMultiply:
					os << "\tr[" << d << "] = r[" << a << "] * r[" << b << "];\n";
					break;
				case kMatOpClamp:
					os << "\tr[" << d << "] = clamp( r[" << a << "], float4( " << fmtFloat( op.imm[0] )
					   << " ), float4( " << fmtFloat( op.imm[1] ) << " ) );\n";
					break;
				case kMatOpSmoothstep:
					os << "\tr[" << d << "] = float4( sSmoothstep( " << fmtFloat( op.imm[0] ) << ", "
					   << fmtFloat( op.imm[1] ) << ", r[" << a << "].x ), sSmoothstep( "
					   << fmtFloat( op.imm[0] ) << ", " << fmtFloat( op.imm[1] ) << ", r[" << a
					   << "].y ), sSmoothstep( " << fmtFloat( op.imm[0] ) << ", " << fmtFloat( op.imm[1] )
					   << ", r[" << a << "].z ), sSmoothstep( " << fmtFloat( op.imm[0] ) << ", "
					   << fmtFloat( op.imm[1] ) << ", r[" << a << "].w ) );\n";
					break;
				case kMatOpWeatheringMask:
					os << "\t{\n";
					os << "\t\tconst float tf = 1.0f - sExp( -sMax( in.elapsedHours, 0.0f ) / sMax( "
					   << fmtFloat( op.imm[0] ) << ", 1.0f ) );\n";
					if ( op.aux == 0u ) {
						os << "\t\tconst float msk = sSaturate( in.wetnessHint01 * 0.6f + in.drainageFlow01 * "
							  "0.7f "
							  ");\n";
					} else if ( op.aux == 1u ) {
						os << "\t\tconst float msk = sSaturate( ( 0.25f + 0.75f * in.wetnessHint01 + 0.4f * "
							  "in.drainageFlow01 ) * tf * ( 1.2f - 0.4f * in.ambientOcclusion01 ) );\n";
					} else if ( op.aux == 2u ) {
						os << "\t\tconst float msk = sSaturate( ( 1.0f - in.sunExposure01 ) * in.wetnessHint01 "
							  "* "
							  "( 0.4f + 0.6f * sSaturate( in.surfaceNormal.z ) ) * tf );\n";
					} else {
						os << "\t\tconst float msk = sSaturate( in.sunExposure01 * tf );\n";
					}
					os << "\t\tr[" << d << "] = float4( msk, tf, in.wetnessHint01, in.drainageFlow01 );\n";
					os << "\t}\n";
					break;
				case kMatOpThinFilm:
					os << "\tstack.liquid.kind = kLiquidOilSlick;\n";
					os << "\tstack.liquid.thinFilmNm = sClamp( r[" << a << "].x > 0.0f ? r[" << a
					   << "].x : " << fmtFloat( op.imm[0] ) << ", 0.0f, 2000.0f );\n";
					os << "\tstack.liquid.ior = sClamp( " << fmtFloat( op.imm[1] ) << " > 1.0f ? "
					   << fmtFloat( op.imm[1] ) << " : phys.oilDefaultIor, 1.05f, 3.0f );\n";
					os << "\tstack.liquid.coverage01 = sSaturate( r[" << b << "].x > 0.0f ? r[" << b
					   << "].x : " << fmtFloat( op.imm[2] ) << " );\n";
					os << "\tstack.liquid.thicknessMm = sMax( " << fmtFloat( op.imm[3] ) << ", 0.02f );\n";
					break;
				case kMatOpSlabLayer:
					if ( op.aux == 0u ) {
						os << "\tstack.base.albedoTint[0] = sClamp( r[" << a << "].x, 0.05f, 2.0f );\n";
						os << "\tstack.base.albedoTint[1] = sClamp( r[" << a << "].y, 0.05f, 2.0f );\n";
						os << "\tstack.base.albedoTint[2] = sClamp( r[" << a << "].z, 0.05f, 2.0f );\n";
						if ( op.flags != 0u ) {
							os << "\tstack.base.roughnessOverride = sSaturate( r[" << b << "].x );\n";
						}
					} else if ( op.aux == 1u ) {
						os << "\tstack.oxide.kind = " << ( op.flags != 0u ? op.flags : kOxideRust ) << "u;\n";
						os << "\tstack.oxide.coverage01 = sSaturate( r[" << a << "].x );\n";
						os << "\tstack.oxide.thicknessUm = sMax( r[" << b << "].x > 0.0f ? r[" << b
						   << "].x : " << fmtFloat( op.imm[3] ) << ", 0.0f );\n";
						os << "\tstack.oxide.roughness = sSaturate( "
						   << fmtFloat( op.imm[0] > 0.0f ? op.imm[0] : 0.84f ) << " );\n";
						os << "\tstack.oxide.f0 = 0.045f;\n";
						os << "\tstack.oxide.albedo[0] = " << fmtFloat( op.imm[1] > 0.0f ? op.imm[1] : 0.28f )
						   << ";\n";
						os << "\tstack.oxide.albedo[1] = " << fmtFloat( op.imm[2] > 0.0f ? op.imm[2] : 0.095f )
						   << ";\n";
						os << "\tstack.oxide.albedo[2] = 0.038f;\n";
					} else if ( op.aux == 2u ) {
						os << "\tstack.deposit.kind = " << ( op.flags != 0u ? op.flags : kDepositMud )
						   << "u;\n";
						os << "\tstack.deposit.coverage01 = sSaturate( r[" << a << "].x );\n";
						os << "\tstack.deposit.thicknessMm = sMax( r[" << b << "].x > 0.0f ? r[" << b
						   << "].x : " << fmtFloat( op.imm[0] ) << ", 0.0f );\n";
						os << "\tstack.deposit.moisture01 = sSaturate( r[" << c << "].x );\n";
					} else if ( op.aux == 3u ) {
						os << "\tstack.liquid.kind = " << ( op.flags != 0u ? op.flags : kLiquidRainwater )
						   << "u;\n";
						os << "\tstack.liquid.coverage01 = sSaturate( r[" << a << "].x );\n";
						os << "\tstack.liquid.thicknessMm = sMax( r[" << b << "].x > 0.0f ? r[" << b
						   << "].x : " << fmtFloat( op.imm[0] ) << ", 0.0f );\n";
						os << "\tstack.liquid.ior = "
						   << ( op.imm[1] > 1.0f ? fmtFloat( op.imm[1] ) : std::string( "phys.waterIor" ) )
						   << ";\n";
						os << "\tstack.liquid.contactSeconds = sMax( " << fmtFloat( op.imm[2] )
						   << ", 60.0f );\n";
					} else if ( op.aux == 4u ) {
						os << "\tstack.frost.surfaceTempK = sClamp( r[" << a << "].x > 100.0f ? r[" << a
						   << "].x : " << fmtFloat( op.imm[0] ) << ", 150.0f, 1500.0f );\n";
						os << "\tstack.frost.rimeCover01 = sSaturate( r[" << b << "].x );\n";
						os << "\tstack.frost.thermalChar01 = sSaturate( r[" << c << "].x );\n";
					}
					break;
				default:
					break;
			}
		}
		os << "\treturn stack;\n}\n\n";
		os << "kernel void compiledGraphKernel_" << fnSuffix
		   << "( constant SubstrateBatchUniforms& u [[buffer( 0 )]],\n"
		   << "\tdevice const MaterialGraphSampleInput* inputs [[buffer( 1 )]],\n"
		   << "\tdevice GpuMaterialRecord* outRecords [[buffer( 2 )]]";
		if ( compiled.usesTextures ) {
			os << ",\n\tconstant MaterialTextureSlotBinding* texBindings [[buffer( 3 )]],\n"
			   << "\tdevice uint32_t* outEvalStatuses [[buffer( 4 )]],\n"
			   << "\ttexture2d_array<float, access::sample> materialTextures [[texture( 0 )]]";
		}
		os << ",\n\tuint gid [[thread_position_in_grid]] ) {\n"
		   << "\tif ( gid >= u.count ) { return; }\n"
		   << "\tconst SubstratePhysicsParams phys = u.phys;\n"
		   << "\tconst bool worldPosInCm = ( u.evalFlags & kSubEvalFlagSceneUnitsCm ) != 0u;\n";
		if ( compiled.usesTextures ) {
			os << "\tuint32_t evalStatus = kMatEvalOk;\n"
			   << "\tuint32_t missingSlot = 0xFFFFFFFFu;\n"
			   << "\tconst SubstrateStack st = evalCompiledGraph_" << fnSuffix
			   << "( inputs[gid], phys, texBindings, u.texBindingCount, materialTextures, worldPosInCm, "
			   << "evalStatus, missingSlot );\n"
			   << "\tif ( evalStatus != kMatEvalOk ) {\n"
			   << "\t\toutEvalStatuses[gid] = evalStatus | ( ( missingSlot & 0xFFFFu ) << 8u );\n"
			   << "\t\tGpuMaterialRecord emptyRec{};\n"
			   << "\t\toutRecords[gid] = emptyRec;\n"
			   << "\t\treturn;\n"
			   << "\t}\n"
			   << "\toutEvalStatuses[gid] = kMatEvalOk;\n"
			   << "\toutRecords[gid] = evaluateSubstrateToGpuRecord( st, phys );\n";
		} else {
			os << "\tconst SubstrateStack st = evalCompiledGraph_" << fnSuffix
			   << "( inputs[gid], phys, worldPosInCm );\n"
			   << "\toutRecords[gid] = evaluateSubstrateToGpuRecord( st, phys );\n";
		}
		os << "}\n";
		return os.str();
	}

public:
	[[nodiscard]] static engine::fx::Result<CompiledMaterialGraph, MaterialCompileErrorInfo>
	compile( const MaterialGraph& graph, const MaterialCompilerConfig& cfg = {} ) {
		if ( graph.nodes.empty() ) {
			return engine::fx::Result<CompiledMaterialGraph, MaterialCompileErrorInfo>::failure(
				MaterialCompileErrorInfo{ MaterialCompileError::EmptyGraph, graph.name,
										  "MaterialGraph contains zero nodes" } );
		}
		if ( cfg.maxRegisters == 0u || cfg.maxRegisters > kMaterialBytecodeMaxRegs ) {
			return engine::fx::Result<CompiledMaterialGraph, MaterialCompileErrorInfo>::failure(
				MaterialCompileErrorInfo{ MaterialCompileError::InvalidRegisterReference, graph.name,
										  "MaterialCompilerConfig.maxRegisters exceeds VM register ceiling "
										  "(kMaterialBytecodeMaxRegs)" } );
		}
		if ( cfg.maxBytecodeOps == 0u || cfg.maxBytecodeOps > kMaterialBytecodeMaxOps ) {
			return engine::fx::Result<CompiledMaterialGraph, MaterialCompileErrorInfo>::failure(
				MaterialCompileErrorInfo{ MaterialCompileError::BytecodeCapacityExceeded, graph.name,
										  "MaterialCompilerConfig.maxBytecodeOps exceeds VM bytecode ceiling "
										  "(kMaterialBytecodeMaxOps)" } );
		}
		CompiledMaterialGraph compiled{};
		compiled.graphName = graph.name.empty() ? "UnnamedGraph" : graph.name;
		compiled.basePresetId =
			graph.basePresetId < kSubstratePresetCount ? graph.basePresetId : kSubstrateGranite;

		auto res = validateAndFlatten( graph, compiled.graphName, 0u, cfg, compiled );
		if ( !res ) {
			return engine::fx::Result<CompiledMaterialGraph, MaterialCompileErrorInfo>::failure(
				std::move( res ).error() );
		}
		compiled.metalSource = emitNativeMetalSource( compiled, cfg );
		return engine::fx::Result<CompiledMaterialGraph, MaterialCompileErrorInfo>::success(
			std::move( compiled ) );
	}
};

// ============================================================================
// Automated White-Furnace Energy-Conservation Gate (`runWhiteFurnaceAudit`)
// ============================================================================
struct WhiteFurnaceAuditReport {
	bool passed = false;
	uint32_t materialCases = 0u;
	uint32_t totalEvaluations = 0u;
	uint32_t energyGainViolations = 0u;
	uint32_t negativeRadianceViolations = 0u;
	uint32_t nonFiniteViolations = 0u;
	float maxObservedAlbedo = 0.0f;
	float minObservedRadiance = 1e9f;
	float idealWhiteConductorMinAlbedo = 1.0f;
	float idealWhiteDielectricMinAlbedo = 1.0f;
	std::string firstViolationDetail{};
};

struct WhiteFurnaceTestSuite {
	std::vector<GpuMaterialRecord> records{};
	std::vector<std::string> labels{};
	std::vector<float> cosThetaAngles{};
	uint32_t idealWhiteConductorStart = 0u;
	uint32_t idealWhiteConductorCount = 0u;
	uint32_t idealWhiteDielectricStart = 0u;
	uint32_t idealWhiteDielectricCount = 0u;
};

[[nodiscard]] inline WhiteFurnaceTestSuite buildWhiteFurnaceTestSuite( const SubstrateMaterialConfig& cfg ) {
	WhiteFurnaceTestSuite suite{};
	const uint32_t rSteps = std::max<uint32_t>( 2u, cfg.whiteFurnace.roughnessSteps );
	const uint32_t aSteps = std::max<uint32_t>( 2u, cfg.whiteFurnace.cosThetaSteps );

	suite.cosThetaAngles.resize( aSteps );
	for ( uint32_t a = 0u; a < aSteps; ++a ) {
		const float t = static_cast<float>( a ) / static_cast<float>( aSteps - 1u );
		suite.cosThetaAngles[a] = cfg.whiteFurnace.cosThetaMin + t * ( 1.0f - cfg.whiteFurnace.cosThetaMin );
	}

	// 1. All 16 real-world presets swept across roughnesses [0.0 .. 1.0]
	for ( uint32_t p = 0u; p < kSubstratePresetCount; ++p ) {
		for ( uint32_t ri = 0u; ri < rSteps; ++ri ) {
			const float rough = static_cast<float>( ri ) / static_cast<float>( rSteps - 1u );
			SubstrateStack s = makePresetStack( p );
			s.base.roughnessOverride = rough;
			suite.records.push_back( evaluateSubstrateToGpuRecord( s, cfg.physics ) );
			suite.labels.push_back( std::string( substratePresetName( p ) ) + "_r" + std::to_string( ri ) );
		}
	}

	// 2. Multi-layer physical combinations (wet, oiled, muddy, frosted, charred, patinated, mossy)
	auto pushCombo = [&]( const std::string& label, const SubstrateStack& s ) {
		suite.records.push_back( evaluateSubstrateToGpuRecord( s, cfg.physics ) );
		suite.labels.push_back( label );
	};

	{
		SubstrateStack s = makePresetStack( kSubstrateForgedIron );
		s.oxide.kind = kOxideRust;
		s.oxide.coverage01 = 0.75f;
		s.oxide.thicknessUm = 60.0f;
		s.liquid.kind = kLiquidRainwater;
		s.liquid.thicknessMm = 0.5f;
		s.liquid.coverage01 = 1.0f;
		s.liquid.contactSeconds = 300.0f;
		pushCombo( "WetRustedForgedIron", s );
	}
	{
		SubstrateStack s = makePresetStack( kSubstrateGranite );
		s.liquid.kind = kLiquidOilSlick;
		s.liquid.thinFilmNm = 350.0f;
		s.liquid.ior = 1.47f;
		s.liquid.coverage01 = 1.0f;
		s.liquid.thicknessMm = 0.04f;
		pushCombo( "OilSlick350nmGranite", s );
	}
	{
		SubstrateStack s = makePresetStack( kSubstrateBasalt );
		s.deposit.kind = kDepositMud;
		s.deposit.coverage01 = 0.9f;
		s.deposit.thicknessMm = 2.5f;
		s.deposit.moisture01 = 0.85f;
		s.liquid.kind = kLiquidRainwater;
		s.liquid.thicknessMm = 0.3f;
		s.liquid.coverage01 = 0.8f;
		pushCombo( "MuddyWetBasalt", s );
	}
	{
		SubstrateStack s = makePresetStack( kSubstrateGranite );
		s.liquid.kind = kLiquidRainwater;
		s.liquid.thicknessMm = 0.6f;
		s.liquid.coverage01 = 1.0f;
		s.frost.surfaceTempK = 264.15f;
		s.frost.rimeCover01 = 0.75f;
		s.frost.crystalSizeMm = 1.2f;
		pushCombo( "FrostedGlazedGranite", s );
	}
	{
		SubstrateStack s = makePresetStack( kSubstrateOakTimber );
		s.frost.thermalChar01 = 0.85f;
		s.deposit.kind = kDepositSootChar;
		s.deposit.coverage01 = 0.8f;
		s.deposit.thicknessMm = 1.2f;
		pushCombo( "CharredSootOakTimber", s );
	}
	{
		SubstrateStack s = makePresetStack( kSubstrateSilkBrocade );
		s.liquid.kind = kLiquidRainwater;
		s.liquid.thicknessMm = 0.25f;
		s.liquid.coverage01 = 0.7f;
		pushCombo( "WetSilkBrocade", s );
	}
	{
		SubstrateStack s = makePresetStack( kSubstrateTemperedSteel );
		s.oxide.kind = kOxideTarnish;
		s.oxide.coverage01 = 0.85f;
		s.oxide.thicknessUm = 0.065f; // 65 nm heat-tempered steel oxide thin film!
		pushCombo( "TemperedSteelOxideThinFilm", s );
	}
	{
		SubstrateStack s = makePresetStack( kSubstrateGranite );
		s.deposit.kind = kDepositMossLichen;
		s.deposit.coverage01 = 0.9f;
		s.deposit.thicknessMm = 4.0f;
		s.deposit.moisture01 = 0.9f;
		pushCombo( "DampMossyGranite", s );
	}

	// 3. Ideal White Furnace Controls (Conductor F0=0.985 & Dielectric Albedo=0.985)
	suite.idealWhiteConductorStart = static_cast<uint32_t>( suite.records.size() );
	for ( uint32_t ri = 0u; ri < rSteps; ++ri ) {
		const float rough = static_cast<float>( ri ) / static_cast<float>( rSteps - 1u );
		EvaluatedSubstrate e = evaluateSubstrateStack( makePresetStack( kSubstrateGold ), cfg.physics );
		e.albedo = SubF3{ 0.985f, 0.985f, 0.985f };
		e.f0 = SubF3{ 0.985f, 0.985f, 0.985f };
		e.metallic = 1.0f;
		e.roughness = rough;
		e.anisotropy = 0.0f;
		e.clearcoatWeight = 0.0f;
		e.sheenWeight = 0.0f;
		e.glintWeight01 = 0.0f;
		suite.records.push_back( packGpuMaterialRecord( e ) );
		suite.labels.push_back( "IdealWhiteConductor_r" + std::to_string( ri ) );
	}
	suite.idealWhiteConductorCount = rSteps;

	suite.idealWhiteDielectricStart = static_cast<uint32_t>( suite.records.size() );
	for ( uint32_t ri = 0u; ri < rSteps; ++ri ) {
		const float rough = static_cast<float>( ri ) / static_cast<float>( rSteps - 1u );
		EvaluatedSubstrate e = evaluateSubstrateStack( makePresetStack( kSubstrateGranite ), cfg.physics );
		e.albedo = SubF3{ 0.985f, 0.985f, 0.985f };
		e.f0 = SubF3{ 0.04f, 0.04f, 0.04f };
		e.metallic = 0.0f;
		e.roughness = rough;
		e.anisotropy = 0.0f;
		e.clearcoatWeight = 0.0f;
		e.sheenWeight = 0.0f;
		e.glintWeight01 = 0.0f;
		suite.records.push_back( packGpuMaterialRecord( e ) );
		suite.labels.push_back( "IdealWhiteDielectric_r" + std::to_string( ri ) );
	}
	suite.idealWhiteDielectricCount = rSteps;

	return suite;
}

[[nodiscard]] inline WhiteFurnaceAuditReport
summarizeWhiteFurnaceResults( const WhiteFurnaceTestSuite& suite,
							  std::span<const WhiteFurnaceSampleResult> results,
							  const WhiteFurnaceConfig& wfCfg ) {
	WhiteFurnaceAuditReport rep{};
	const uint32_t nRecs = static_cast<uint32_t>( suite.records.size() );
	const uint32_t nAngs = static_cast<uint32_t>( suite.cosThetaAngles.size() );
	rep.materialCases = nRecs;
	rep.totalEvaluations = nRecs * nAngs;

	for ( uint32_t r = 0u; r < nRecs; ++r ) {
		for ( uint32_t a = 0u; a < nAngs; ++a ) {
			const WhiteFurnaceSampleResult& sr = results[size_t( r ) * nAngs + a];
			const float er = sr.albedoRgbAndMin.x;
			const float eg = sr.albedoRgbAndMin.y;
			const float eb = sr.albedoRgbAndMin.z;
			const float mn = sr.albedoRgbAndMin.w;

			if ( !std::isfinite( er ) || !std::isfinite( eg ) || !std::isfinite( eb ) ||
				 !std::isfinite( mn ) ) {
				++rep.nonFiniteViolations;
				if ( rep.firstViolationDetail.empty() ) {
					rep.firstViolationDetail = "Non-finite White-Furnace result on " + suite.labels[r];
				}
				continue;
			}

			const float maxCh = std::max( { er, eg, eb } );
			const float minCh = std::min( { er, eg, eb } );
			rep.maxObservedAlbedo = std::max( rep.maxObservedAlbedo, maxCh );
			rep.minObservedRadiance = std::min( rep.minObservedRadiance, std::min( mn, minCh ) );

			if ( maxCh > wfCfg.maxAllowedAlbedo ) {
				++rep.energyGainViolations;
				if ( rep.firstViolationDetail.empty() ) {
					std::ostringstream oss;
					oss << "Energy gain E=" << maxCh << " > " << wfCfg.maxAllowedAlbedo << " on "
						<< suite.labels[r] << " at cosTheta=" << suite.cosThetaAngles[a];
					rep.firstViolationDetail = oss.str();
				}
			}
			if ( mn < wfCfg.minAllowedAlbedo || minCh < wfCfg.minAllowedAlbedo ) {
				++rep.negativeRadianceViolations;
				if ( rep.firstViolationDetail.empty() ) {
					std::ostringstream oss;
					oss << "Negative radiance " << std::min( mn, minCh ) << " on " << suite.labels[r]
						<< " at cosTheta=" << suite.cosThetaAngles[a];
					rep.firstViolationDetail = oss.str();
				}
			}

			if ( r >= suite.idealWhiteConductorStart &&
				 r < suite.idealWhiteConductorStart + suite.idealWhiteConductorCount ) {
				rep.idealWhiteConductorMinAlbedo = std::min( rep.idealWhiteConductorMinAlbedo, minCh );
			}
			if ( r >= suite.idealWhiteDielectricStart &&
				 r < suite.idealWhiteDielectricStart + suite.idealWhiteDielectricCount ) {
				rep.idealWhiteDielectricMinAlbedo = std::min( rep.idealWhiteDielectricMinAlbedo, minCh );
			}
		}
	}

	rep.passed = ( rep.energyGainViolations == 0u ) && ( rep.negativeRadianceViolations == 0u ) &&
				 ( rep.nonFiniteViolations == 0u ) &&
				 ( rep.idealWhiteConductorMinAlbedo >= wfCfg.idealWhiteMinAlbedo ) &&
				 ( rep.idealWhiteDielectricMinAlbedo >= wfCfg.idealWhiteMinAlbedo );
	return rep;
}

// CPU 18-core parallel White-Furnace Energy-Conservation Audit (bitwise deterministic 1T == 18T)
[[nodiscard]] inline WhiteFurnaceAuditReport
runWhiteFurnaceAudit( const SubstrateMaterialConfig& cfg,
					  std::vector<WhiteFurnaceSampleResult>* outRawResults = nullptr ) {
	const WhiteFurnaceTestSuite suite = buildWhiteFurnaceTestSuite( cfg );
	const size_t nRecs = suite.records.size();
	const size_t nAngs = suite.cosThetaAngles.size();
	const size_t total = nRecs * nAngs;

	std::vector<WhiteFurnaceSampleResult> localResults( total );
	engine::core::allCoreTeam().parallelForRangesDynamic( total, 8u, [&]( size_t start, size_t end, uint32_t ) {
		for ( size_t idx = start; idx < end; ++idx ) {
			const size_t r = idx / nAngs;
			const size_t a = idx - r * nAngs;
			localResults[idx] = integrateWhiteFurnaceHemisphere( suite.records[r], suite.cosThetaAngles[a],
																 cfg.whiteFurnace.hemisphereSamples );
		}
	} );

	const WhiteFurnaceAuditReport rep = summarizeWhiteFurnaceResults( suite, localResults, cfg.whiteFurnace );
	if ( outRawResults != nullptr ) {
		*outRawResults = std::move( localResults );
	}
	return rep;
}

// ============================================================================
// Bindless CPU Material Table & 18-Core Batch Evaluator (0 steady-state allocs)
// Opt-in zero-cost sideband storage for 64 B GpuLiquidStainRecord!
// ============================================================================
class SubstrateMaterialTable {
	SubstrateMaterialConfig cfg_{};
	std::vector<GpuMaterialRecord> records_{};
	std::vector<GpuLiquidStainRecord> sidebandRecords_{};
	std::vector<uint32_t> recordToSideband_{};

public:
	SubstrateMaterialTable() = default;

	explicit SubstrateMaterialTable( const SubstrateMaterialConfig& cfg, uint32_t initialCapacity = 0u )
		: cfg_( cfg ) {
		const uint32_t cap = initialCapacity > 0u
								 ? initialCapacity
								 : std::max<uint32_t>( cfg_.initialTableCapacity, kSubstratePresetCount );
		records_.reserve( cap );
		resetDefaultPresets();
	}

	void configure( const SubstrateMaterialConfig& cfg ) {
		cfg_ = cfg;
		const uint32_t cap = std::max<uint32_t>( cfg_.initialTableCapacity, kSubstratePresetCount );
		if ( records_.capacity() < cap )
			records_.reserve( cap );
	}

	void resetDefaultPresets() {
		records_.resize( kSubstratePresetCount );
		sidebandRecords_.clear();
		recordToSideband_.clear();
		for ( uint32_t i = 0u; i < kSubstratePresetCount; ++i ) {
			records_[i] = evaluateSubstrateToGpuRecord( makePresetStack( i ), cfg_.physics );
		}
	}

	void reserve( size_t capacity ) { records_.reserve( capacity ); }
	void resize( size_t count ) {
		if ( !cfg_.allowUnboundedTableGrowth && cfg_.maxBindlessRecords > 0u &&
			 count > size_t( cfg_.maxBindlessRecords ) ) {
			throw std::overflow_error(
				"SubstrateMaterialTable::resize exceeds configured max_bindless_records ceiling" );
		}
		records_.resize( count );
	}

	uint32_t appendRecord( const GpuMaterialRecord& rec ) {
		if ( !cfg_.allowUnboundedTableGrowth && cfg_.maxBindlessRecords > 0u &&
			 records_.size() >= size_t( cfg_.maxBindlessRecords ) ) {
			throw std::overflow_error(
				"SubstrateMaterialTable exceeded configured max_bindless_records ceiling (" +
				std::to_string( cfg_.maxBindlessRecords ) +
				"; enable allow_unbounded_table_growth or set max_bindless_records=0)" );
		}
		const uint32_t idx = static_cast<uint32_t>( records_.size() );
		records_.push_back( rec );
		return idx;
	}

	uint32_t appendStack( const SubstrateStack& stack ) {
		return appendRecord( evaluateSubstrateToGpuRecord( stack, cfg_.physics ) );
	}

	[[nodiscard]] bool isEnabledByDefault() const noexcept { return cfg_.enabledByDefault; }
	[[nodiscard]] const SubstrateMaterialConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] size_t size() const noexcept { return records_.size(); }
	[[nodiscard]] size_t capacity() const noexcept { return records_.capacity(); }
	[[nodiscard]] size_t memoryBytes() const noexcept {
		return records_.size() * sizeof( GpuMaterialRecord ) +
			   sidebandRecords_.size() * sizeof( GpuLiquidStainRecord ) +
			   recordToSideband_.size() * sizeof( uint32_t );
	}
	[[nodiscard]] size_t sidebandCount() const noexcept { return sidebandRecords_.size(); }
	[[nodiscard]] size_t sidebandMemoryBytes() const noexcept {
		return sidebandRecords_.size() * sizeof( GpuLiquidStainRecord );
	}
	[[nodiscard]] std::span<const GpuLiquidStainRecord> sidebandRecords() const noexcept {
		return sidebandRecords_;
	}

	// Attaches an opt-in 64 B GpuLiquidStainRecord to an existing material slot.
	// Dry unstained undecayed materials never allocate any sideband entry (zero cost!).
	uint32_t attachLiquidStainRecord( uint32_t materialIdx, const GpuLiquidStainRecord& sideband ) {
		if ( materialIdx >= records_.size() ) {
			throw std::out_of_range(
				"SubstrateMaterialTable::attachLiquidStainRecord: invalid material index" );
		}
		const GpuLiquidStainRecord filtered =
			filterLiquidStainRecordByConfig( sideband, cfg_.liquidStainDecay );
		if ( !cfg_.liquidStainDecay.enableSidebandRecords || !isLiquidStainRecordActive( filtered ) ) {
			if ( materialIdx < recordToSideband_.size() ) {
				recordToSideband_[materialIdx] = kInvalidSidebandIndex;
			}
			return kInvalidSidebandIndex;
		}
		if ( recordToSideband_.size() < records_.size() ) {
			recordToSideband_.resize( records_.size(), kInvalidSidebandIndex );
		}
		if ( recordToSideband_[materialIdx] != kInvalidSidebandIndex ) {
			const uint32_t sbIdx = recordToSideband_[materialIdx];
			sidebandRecords_[sbIdx] = filtered;
			return sbIdx;
		}
		if ( !cfg_.allowUnboundedTableGrowth && cfg_.liquidStainDecay.maxSidebandRecords > 0u &&
			 sidebandRecords_.size() >= size_t( cfg_.liquidStainDecay.maxSidebandRecords ) ) {
			throw std::overflow_error(
				"SubstrateMaterialTable exceeded configured max_sideband_records ceiling" );
		}
		const uint32_t sbIdx = static_cast<uint32_t>( sidebandRecords_.size() );
		sidebandRecords_.push_back( filtered );
		recordToSideband_[materialIdx] = sbIdx;
		return sbIdx;
	}

	[[nodiscard]] const GpuLiquidStainRecord* findSidebandForMaterial( uint32_t materialIdx ) const noexcept {
		if ( materialIdx >= recordToSideband_.size() ) {
			return nullptr;
		}
		const uint32_t sbIdx = recordToSideband_[materialIdx];
		return ( sbIdx < sidebandRecords_.size() ) ? &sidebandRecords_[sbIdx] : nullptr;
	}
	[[nodiscard]] const GpuMaterialRecord& operator[]( size_t idx ) const noexcept { return records_[idx]; }
	[[nodiscard]] GpuMaterialRecord& operator[]( size_t idx ) noexcept { return records_[idx]; }
	[[nodiscard]] std::span<const GpuMaterialRecord> records() const noexcept { return records_; }
	[[nodiscard]] std::span<GpuMaterialRecord> mutableRecords() noexcept { return records_; }

	// Zero-steady-state-allocation 18-core ARM64 parallel batch evaluation (1T == 18T bitwise deterministic).
	static void evaluateBatchCpu( std::span<const SubstrateStack> stacks,
								  std::span<GpuMaterialRecord> outRecords, const SubstratePhysicsParams& phys,
								  uint32_t parallelMinBatch = 256u, uint32_t maxThreads = 0u,
								  uint32_t parallelChunkSize = 64u ) {
		const size_t n = std::min( stacks.size(), outRecords.size() );
		if ( n == 0u ) {
			return;
		}
		if ( n < parallelMinBatch || maxThreads == 1u ) {
			for ( size_t i = 0u; i < n; ++i ) {
				outRecords[i] = evaluateSubstrateToGpuRecord( stacks[i], phys );
			}
			return;
		}
		const size_t chunk = std::max<size_t>( 1u, parallelChunkSize );
		engine::core::allCoreTeam().parallelForRangesDynamic(
			n, chunk,
			[&]( size_t start, size_t end, uint32_t ) {
				for ( size_t i = start; i < end; ++i ) {
					outRecords[i] = evaluateSubstrateToGpuRecord( stacks[i], phys );
				}
			},
			maxThreads );
	}

	static void evaluateBatchCpu( std::span<const SubstrateStack> stacks,
								  std::span<GpuMaterialRecord> outRecords, const SubstrateMaterialConfig& cfg,
								  uint32_t maxThreads = 0u ) {
		evaluateBatchCpu( stacks, outRecords, cfg.physics, cfg.cpuParallelMinBatch, maxThreads,
						  cfg.cpuParallelChunkSize );
	}
};

#ifdef __OBJC__

// ============================================================================
// Zero-Steady-State-Allocation Metal 40-Core GPU Driver (`SubstrateMaterialGpuEngine`)
// ============================================================================
class SubstrateMaterialGpuEngine {
	id<MTLDevice> device_ = nil;
	id<MTLComputePipelineState> psoEvalBatch_ = nil;
	id<MTLComputePipelineState> psoWhiteFurnace_ = nil;
	id<MTLComputePipelineState> psoEvalBytecode_ = nil;
	id<MTLComputePipelineState> psoWhiteFurnaceSideband_ = nil;
	id<MTLComputePipelineState> psoComposeSideband_ = nil;

	id<MTLBuffer> stackBuf_ = nil;
	id<MTLBuffer> recordBuf_ = nil;
	id<MTLBuffer> wfRecordBuf_ = nil;
	id<MTLBuffer> wfSidebandBuf_ = nil;
	id<MTLBuffer> wfAngleBuf_ = nil;
	id<MTLBuffer> wfOutBuf_ = nil;
	id<MTLBuffer> bytecodeBuf_ = nil;
	id<MTLBuffer> graphInputBuf_ = nil;
	id<MTLBuffer> texBindingBuf_ = nil;
	id<MTLBuffer> bytecodeStatusBuf_ = nil;
	id<MTLTexture> unboundGuardTexArray_ = nil; // ONLY bound with texBindingCount=0 for texture-free bytecode
	id<MTLBuffer> composeBaseBuf_ = nil;
	id<MTLBuffer> composeLiquidBuf_ = nil;
	id<MTLBuffer> composeDecayBuf_ = nil;
	id<MTLBuffer> composeSpeciesBuf_ = nil;
	id<MTLBuffer> composeOutSidebandBuf_ = nil;

	SubstrateMaterialConfig cfg_{};
	uint32_t maxSurfaces_ = 0u;
	uint32_t maxWfRecords_ = 0u;
	uint32_t maxWfAngles_ = 0u;
	uint32_t maxWfJobs_ = 0u;
	uint32_t bytecodeBufCapacity_ = 0u;
	uint32_t texBindingBufCapacity_ = 0u;
	uint32_t maxComposeSurfaces_ = 0u;
	uint32_t maxComposeSpecies_ = 0u;
	size_t allocatedGpuBytes_ = 0u;

	bool allocateComposeSidebandBuffers( uint32_t neededSurfaces, uint32_t neededSpecies ) {
		if ( device_ == nil ) {
			return false;
		}
		const uint32_t surfCap = std::max<uint32_t>( neededSurfaces, std::max<uint32_t>( maxComposeSurfaces_, 64u ) );
		const uint32_t spCap = std::max<uint32_t>( neededSpecies, std::max<uint32_t>( maxComposeSpecies_, 16u ) );
		const MTLResourceOptions shared = MTLResourceStorageModeShared;

		if ( surfCap > maxComposeSurfaces_ || composeBaseBuf_ == nil || composeLiquidBuf_ == nil ||
			 composeDecayBuf_ == nil || composeOutSidebandBuf_ == nil ) {
			id<MTLBuffer> nBase =
				[device_ newBufferWithLength:size_t( surfCap ) * sizeof( GpuMaterialRecord ) options:shared];
			id<MTLBuffer> nLiq =
				[device_ newBufferWithLength:size_t( surfCap ) * sizeof( SurfaceLiquidOpticalState )
									 options:shared];
			id<MTLBuffer> nDec =
				[device_ newBufferWithLength:size_t( surfCap ) *
											 sizeof( engine::physics::deformation::multiscale::DecayDeformationEval )
									 options:shared];
			id<MTLBuffer> nOut =
				[device_ newBufferWithLength:size_t( surfCap ) * sizeof( GpuLiquidStainRecord ) options:shared];
			if ( !nBase || !nLiq || !nDec || !nOut ) {
				return false;
			}
			composeBaseBuf_ = nBase;
			composeLiquidBuf_ = nLiq;
			composeDecayBuf_ = nDec;
			composeOutSidebandBuf_ = nOut;
			maxComposeSurfaces_ = surfCap;
		}
		if ( spCap > maxComposeSpecies_ || composeSpeciesBuf_ == nil ) {
			id<MTLBuffer> nSp =
				[device_ newBufferWithLength:size_t( spCap ) * sizeof( engine::physics::thermo::LiquidSpeciesGpu )
									 options:shared];
			if ( !nSp ) {
				return false;
			}
			composeSpeciesBuf_ = nSp;
			maxComposeSpecies_ = spCap;
		}
		return true;
	}

	bool allocateSurfaceBuffers( uint32_t newMaxSurfaces ) {
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		const size_t stackBytes = size_t( newMaxSurfaces ) * sizeof( SubstrateStack );
		const size_t recBytes = size_t( newMaxSurfaces ) * sizeof( GpuMaterialRecord );
		const size_t inBytes = size_t( newMaxSurfaces ) * sizeof( MaterialGraphSampleInput );
		const size_t statusBytes = size_t( newMaxSurfaces ) * sizeof( uint32_t );
		id<MTLBuffer> newStack = [device_ newBufferWithLength:stackBytes options:shared];
		id<MTLBuffer> newRec = [device_ newBufferWithLength:recBytes options:shared];
		id<MTLBuffer> newIn = [device_ newBufferWithLength:inBytes options:shared];
		id<MTLBuffer> newStatus = [device_ newBufferWithLength:statusBytes options:shared];
		if ( !newStack || !newRec || !newIn || !newStatus )
			return false;
		stackBuf_ = newStack;
		recordBuf_ = newRec;
		graphInputBuf_ = newIn;
		bytecodeStatusBuf_ = newStatus;
		maxSurfaces_ = newMaxSurfaces;
		allocatedGpuBytes_ = recBytes;
		return true;
	}

	bool allocateWhiteFurnaceBuffers( uint32_t maxRecs, uint32_t maxAngles ) {
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		const uint32_t jobs = maxRecs * maxAngles;
		id<MTLBuffer> newRec =
			[device_ newBufferWithLength:size_t( maxRecs ) * sizeof( GpuMaterialRecord ) options:shared];
		id<MTLBuffer> newSide =
			[device_ newBufferWithLength:size_t( maxRecs ) * sizeof( GpuLiquidStainRecord ) options:shared];
		id<MTLBuffer> newAng =
			[device_ newBufferWithLength:size_t( maxAngles ) * sizeof( float ) options:shared];
		id<MTLBuffer> newOut =
			[device_ newBufferWithLength:size_t( jobs ) * sizeof( WhiteFurnaceSampleResult ) options:shared];
		if ( !newRec || !newSide || !newAng || !newOut )
			return false;
		wfRecordBuf_ = newRec;
		wfSidebandBuf_ = newSide;
		wfAngleBuf_ = newAng;
		wfOutBuf_ = newOut;
		maxWfRecords_ = maxRecs;
		maxWfAngles_ = maxAngles;
		maxWfJobs_ = jobs;
		return true;
	}

	bool buildPso( id<MTLLibrary> lib, NSString* fnName, id<MTLComputePipelineState> __strong& outPso,
				   std::string* errOut ) {
		id<MTLFunction> fn = [lib newFunctionWithName:fnName];
		if ( fn == nil ) {
			if ( errOut != nullptr ) {
				*errOut = std::string( "Missing Metal kernel: " ) + fnName.UTF8String;
			}
			return false;
		}
		NSError* err = nil;
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			if ( errOut != nullptr ) {
				*errOut = std::string( "Failed to build PSO for " ) + fnName.UTF8String + ": " +
						  ( err ? err.localizedDescription.UTF8String : "unknown" );
			}
			return false;
		}
		return true;
	}

public:
	SubstrateMaterialGpuEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const SubstrateMaterialConfig& cfg,
					 uint32_t maxSurfaces = 0u, std::string* errOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			if ( errOut != nullptr ) {
				*errOut = "SubstrateMaterialGpuEngine requires valid Metal device and library";
			}
			return false;
		}
		device_ = dev;
		cfg_ = cfg;
		const uint32_t seedSurfaces =
			maxSurfaces > 0u
				? maxSurfaces
				: ( cfg_.maxBindlessRecords > 0u ? cfg_.maxBindlessRecords
												 : std::max<uint32_t>( cfg_.initialTableCapacity, 64u ) );
		const uint32_t initSurfaces = std::max<uint32_t>( seedSurfaces, 64u );

		if ( !buildPso( lib, @"substrateEvaluateBatchKernel", psoEvalBatch_, errOut ) ) {
			return false;
		}
		if ( !buildPso( lib, @"substrateWhiteFurnaceKernel", psoWhiteFurnace_, errOut ) ) {
			return false;
		}
		if ( !buildPso( lib, @"substrateEvalBytecodeKernel", psoEvalBytecode_, errOut ) ) {
			return false;
		}
		if ( [lib newFunctionWithName:@"substrateWhiteFurnaceLiquidStainKernel"] != nil ) {
			if ( !buildPso( lib, @"substrateWhiteFurnaceLiquidStainKernel", psoWhiteFurnaceSideband_,
							errOut ) ) {
				return false;
			}
		}
		if ( [lib newFunctionWithName:@"substrateComposeLiquidStainBatchKernel"] != nil ) {
			if ( !buildPso( lib, @"substrateComposeLiquidStainBatchKernel", psoComposeSideband_, errOut ) ) {
				return false;
			}
		}

		const uint32_t maxWfRecs = std::max<uint32_t>( cfg_.whiteFurnace.maxGpuRecords, 16u );
		const uint32_t maxWfAngles = std::max<uint32_t>( cfg_.whiteFurnace.maxGpuAngles, 2u );
		bytecodeBufCapacity_ =
			std::clamp<uint32_t>( cfg_.compiler.maxBytecodeOps, 1u, kMaterialBytecodeMaxOps );
		bytecodeBuf_ =
			[device_ newBufferWithLength:size_t( bytecodeBufCapacity_ ) * sizeof( MaterialBytecodeOp )
								 options:MTLResourceStorageModeShared];
		texBindingBufCapacity_ = 64u;
		texBindingBuf_ =
			[device_ newBufferWithLength:size_t( texBindingBufCapacity_ ) * sizeof( MaterialTextureSlotBinding )
								 options:MTLResourceStorageModeShared];
		{
			MTLTextureDescriptor* td = [MTLTextureDescriptor new];
			td.textureType = MTLTextureType2DArray;
			td.pixelFormat = MTLPixelFormatRGBA8Unorm;
			td.width = 1u;
			td.height = 1u;
			td.arrayLength = 1u;
			td.mipmapLevelCount = 1u;
			td.usage = MTLTextureUsageShaderRead;
			td.storageMode = MTLStorageModeShared;
			unboundGuardTexArray_ = [device_ newTextureWithDescriptor:td];
		}

		if ( !allocateSurfaceBuffers( initSurfaces ) ||
			 !allocateWhiteFurnaceBuffers( maxWfRecs, maxWfAngles ) || !bytecodeBuf_ || !texBindingBuf_ ||
			 !unboundGuardTexArray_ ) {
			if ( errOut != nullptr ) {
				*errOut = "Failed allocating SubstrateMaterialGpuEngine Metal buffers";
			}
			return false;
		}
		return true;
	}

	bool ensureSurfaceCapacity( uint32_t requiredSurfaces ) {
		if ( requiredSurfaces <= maxSurfaces_ )
			return true;
		if ( device_ == nil )
			return false;
		const uint32_t grown = std::max<uint32_t>( requiredSurfaces, maxSurfaces_ * 2u );
		return allocateSurfaceBuffers( grown );
	}

	[[nodiscard]] uint32_t maxSurfaces() const noexcept { return maxSurfaces_; }
	[[nodiscard]] size_t bindlessRecordTableBytes() const noexcept { return allocatedGpuBytes_; }
	[[nodiscard]] id<MTLBuffer> recordBuffer() const noexcept { return recordBuf_; }
	[[nodiscard]] id<MTLBuffer> stackBuffer() const noexcept { return stackBuf_; }
	[[nodiscard]] id<MTLBuffer> graphInputBuffer() const noexcept { return graphInputBuf_; }

	// Zero-allocation GPU batch evaluation of N SubstrateStacks -> 64 B GpuMaterialRecord buffer.
	// Returns GPU kernel execution time in microseconds.
	double evaluateBatchGpu( id<MTLCommandQueue> queue, std::span<const SubstrateStack> stacks,
							 std::span<GpuMaterialRecord> outRecords, bool copyInputs = true,
							 bool copyOutputs = true ) {
		if ( stacks.size() > maxSurfaces_ &&
			 ( cfg_.allowUnboundedTableGrowth || cfg_.maxBindlessRecords == 0u ) ) {
			(void)ensureSurfaceCapacity( static_cast<uint32_t>( stacks.size() ) );
		}
		const uint32_t n = static_cast<uint32_t>( std::min<size_t>( stacks.size(), maxSurfaces_ ) );
		if ( n == 0u || queue == nil || psoEvalBatch_ == nil ) {
			return 0.0;
		}
		if ( copyInputs ) {
			std::memcpy( stackBuf_.contents, stacks.data(), size_t( n ) * sizeof( SubstrateStack ) );
		}

		SubstrateBatchUniforms u{};
		u.count = n;
		u.phys = cfg_.physics;

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"SubstrateMaterial.EvaluateBatch";
		[enc setComputePipelineState:psoEvalBatch_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:stackBuf_ offset:0u atIndex:1u];
		[enc setBuffer:recordBuf_ offset:0u atIndex:2u];
		const NSUInteger tg =
			std::min<NSUInteger>( cfg_.gpuThreadgroupSize, psoEvalBatch_.maxTotalThreadsPerThreadgroup );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		if ( copyOutputs && outRecords.size() >= n ) {
			std::memcpy( outRecords.data(), recordBuf_.contents, size_t( n ) * sizeof( GpuMaterialRecord ) );
		}
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1e6;
	}

	// Strict GPU bytecode execution with real bound textures (Foundry ORCK mip bindings).
	// Explicitly FAILS with UnboundTextureSlot if compiled.usesTextures and any slot is unbound!
	[[nodiscard]] engine::fx::Result<double, MaterialCompileErrorInfo>
	evaluateBytecodeGpuChecked( id<MTLCommandQueue> queue, const CompiledMaterialGraph& compiled,
								std::span<const MaterialGraphSampleInput> inputs,
								std::span<GpuMaterialRecord> outRecords,
								std::span<const MaterialTextureSlotBinding> texBindings = {},
								id<MTLTexture> textureArray = nil,
								std::span<uint32_t> outEvalStatuses = {}, bool inputWorldPosInCm = false ) {
		if ( inputs.size() > maxSurfaces_ &&
			 ( cfg_.allowUnboundedTableGrowth || cfg_.maxBindlessRecords == 0u ) ) {
			(void)ensureSurfaceCapacity( static_cast<uint32_t>( inputs.size() ) );
		}
		const uint32_t n = static_cast<uint32_t>( std::min<size_t>( inputs.size(), maxSurfaces_ ) );
		if ( compiled.bytecode.size() > kMaterialBytecodeMaxOps ) {
			return engine::fx::Result<double, MaterialCompileErrorInfo>::failure( MaterialCompileErrorInfo{
				MaterialCompileError::BytecodeCapacityExceeded, compiled.graphName,
				"Bytecode op count exceeds kMaterialBytecodeMaxOps" } );
		}
		if ( compiled.maxRegisterUsed >= kMaterialBytecodeMaxRegs ) {
			return engine::fx::Result<double, MaterialCompileErrorInfo>::failure( MaterialCompileErrorInfo{
				MaterialCompileError::InvalidRegisterReference, compiled.graphName,
				"Register index exceeds kMaterialBytecodeMaxRegs" } );
		}
		if ( compiled.usesTextures ) {
			if ( textureArray == nil ) {
				return engine::fx::Result<double, MaterialCompileErrorInfo>::failure( MaterialCompileErrorInfo{
					MaterialCompileError::UnboundTextureSlot, compiled.graphName,
					"Material graph requires bound MTLTexture array (never draws fallback)" } );
			}
			for ( uint32_t reqSlot : compiled.requiredTextureSlots ) {
				if ( reqSlot >= texBindings.size() ) {
					return engine::fx::Result<double, MaterialCompileErrorInfo>::failure(
						MaterialCompileErrorInfo{ MaterialCompileError::UnboundTextureSlot, compiled.graphName,
												  "Required texture slot " + std::to_string( reqSlot ) +
													  " is missing from MaterialTextureSlotBinding table" } );
				}
				const MaterialTextureSlotBinding& b = texBindings[reqSlot];
				const bool valid =
					( ( b.flags & kMatTexFlagBoundAndResident ) == kMatTexFlagBoundAndResident ) &&
					( b.arraySlice < static_cast<uint32_t>( textureArray.arrayLength ) ) && ( b.width > 0u ) &&
					( b.height > 0u ) && ( b.totalMips == 0u || b.residentMip < b.totalMips );
				if ( !valid ) {
					return engine::fx::Result<double, MaterialCompileErrorInfo>::failure(
						MaterialCompileErrorInfo{ MaterialCompileError::UnboundTextureSlot, compiled.graphName,
												  "Required texture slot " + std::to_string( reqSlot ) +
													  " is unbound or non-resident" } );
				}
			}
		}
		const uint32_t opCount = static_cast<uint32_t>( compiled.bytecode.size() );
		if ( n == 0u || opCount == 0u || queue == nil || psoEvalBytecode_ == nil ) {
			return engine::fx::Result<double, MaterialCompileErrorInfo>::success( 0.0 );
		}
		if ( opCount > bytecodeBufCapacity_ ) {
			if ( device_ == nil ) {
				return engine::fx::Result<double, MaterialCompileErrorInfo>::failure( MaterialCompileErrorInfo{
					MaterialCompileError::BytecodeCapacityExceeded, compiled.graphName,
					"Bytecode exceeds buffer capacity without MTLDevice" } );
			}
			id<MTLBuffer> grownBuf =
				[device_ newBufferWithLength:size_t( opCount ) * sizeof( MaterialBytecodeOp )
									 options:MTLResourceStorageModeShared];
			if ( grownBuf == nil ) {
				return engine::fx::Result<double, MaterialCompileErrorInfo>::failure( MaterialCompileErrorInfo{
					MaterialCompileError::BytecodeCapacityExceeded, compiled.graphName,
					"Failed growing Metal bytecode buffer" } );
			}
			bytecodeBuf_ = grownBuf;
			bytecodeBufCapacity_ = opCount;
		}
		if ( texBindings.size() > texBindingBufCapacity_ ) {
			id<MTLBuffer> grownTb =
				[device_ newBufferWithLength:texBindings.size() * sizeof( MaterialTextureSlotBinding )
									 options:MTLResourceStorageModeShared];
			if ( grownTb == nil ) {
				return engine::fx::Result<double, MaterialCompileErrorInfo>::failure( MaterialCompileErrorInfo{
					MaterialCompileError::UnboundTextureSlot, compiled.graphName,
					"Failed growing Metal texture binding buffer" } );
			}
			texBindingBuf_ = grownTb;
			texBindingBufCapacity_ = static_cast<uint32_t>( texBindings.size() );
		}
		std::memcpy( bytecodeBuf_.contents, compiled.bytecode.data(),
					 size_t( opCount ) * sizeof( MaterialBytecodeOp ) );
		std::memcpy( graphInputBuf_.contents, inputs.data(), size_t( n ) * sizeof( MaterialGraphSampleInput ) );
		if ( !texBindings.empty() ) {
			std::memcpy( texBindingBuf_.contents, texBindings.data(),
						 texBindings.size() * sizeof( MaterialTextureSlotBinding ) );
		}

		SubstrateBatchUniforms u{};
		u.count = n;
		u.bytecodeOpCount = opCount;
		u.bytecodeBasePreset = compiled.basePresetId;
		u.texBindingCount = static_cast<uint32_t>( texBindings.size() );
		u.evalFlags = inputWorldPosInCm ? kSubEvalFlagSceneUnitsCm : kSubEvalFlagNone;
		u.phys = cfg_.physics;

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"SubstrateMaterial.EvalBytecode";
		[enc setComputePipelineState:psoEvalBytecode_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:bytecodeBuf_ offset:0u atIndex:1u];
		[enc setBuffer:graphInputBuf_ offset:0u atIndex:2u];
		[enc setBuffer:recordBuf_ offset:0u atIndex:3u];
		[enc setBuffer:texBindingBuf_ offset:0u atIndex:4u];
		[enc setBuffer:bytecodeStatusBuf_ offset:0u atIndex:5u];
		// Note: unboundGuardTexArray_ is ONLY bound when texBindingCount == 0 for texture-free bytecode;
		// any TextureSample op immediately fails with kMatEvalErrUnboundTexture!
		[enc setTexture:( textureArray != nil ? textureArray : unboundGuardTexArray_ ) atIndex:0u];
		const NSUInteger tg =
			std::min<NSUInteger>( cfg_.gpuThreadgroupSize, psoEvalBytecode_.maxTotalThreadsPerThreadgroup );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto* gpuStatuses = static_cast<const uint32_t*>( bytecodeStatusBuf_.contents );
		if ( outEvalStatuses.size() >= n ) {
			std::memcpy( outEvalStatuses.data(), gpuStatuses, size_t( n ) * sizeof( uint32_t ) );
		}
		for ( uint32_t i = 0u; i < n; ++i ) {
			if ( gpuStatuses[i] != kMatEvalOk ) {
				const uint32_t missSlot = ( gpuStatuses[i] >> 8u ) & 0xFFFFu;
				return engine::fx::Result<double, MaterialCompileErrorInfo>::failure( MaterialCompileErrorInfo{
					MaterialCompileError::UnboundTextureSlot, compiled.graphName,
					"GPU bytecode evaluation failed: unbound/non-resident texture slot " +
						std::to_string( missSlot ) } );
			}
		}
		if ( outRecords.size() >= n ) {
			std::memcpy( outRecords.data(), recordBuf_.contents, size_t( n ) * sizeof( GpuMaterialRecord ) );
		}
		return engine::fx::Result<double, MaterialCompileErrorInfo>::success(
			( cmd.GPUEndTime - cmd.GPUStartTime ) * 1e6 );
	}

	// Convenience wrapper executing compiled MaterialBytecodeOp program on M5 Max GPU.
	// Throws explicitly if compiled.usesTextures and required textures are unbound.
	double evaluateBytecodeGpu( id<MTLCommandQueue> queue, const CompiledMaterialGraph& compiled,
								std::span<const MaterialGraphSampleInput> inputs,
								std::span<GpuMaterialRecord> outRecords,
								std::span<const MaterialTextureSlotBinding> texBindings = {},
								id<MTLTexture> textureArray = nil ) {
		auto res = evaluateBytecodeGpuChecked( queue, compiled, inputs, outRecords, texBindings, textureArray );
		if ( !res ) {
			throw std::invalid_argument( "SubstrateMaterialGpuEngine::evaluateBytecodeGpu: " +
										 res.error().message );
		}
		return res.value();
	}

	// Executes full Automated White-Furnace Energy-Conservation Audit on live Metal GPU!
	WhiteFurnaceAuditReport runWhiteFurnaceAuditGpu( id<MTLCommandQueue> queue, double* outGpuUs = nullptr,
													 std::vector<WhiteFurnaceSampleResult>* outRaw = nullptr ) {
		const WhiteFurnaceTestSuite suite = buildWhiteFurnaceTestSuite( cfg_ );
		const uint32_t nRecs = static_cast<uint32_t>( suite.records.size() );
		const uint32_t nAngs = static_cast<uint32_t>( suite.cosThetaAngles.size() );
		const uint32_t total = nRecs * nAngs;

		if ( nRecs > maxWfRecords_ || nAngs > maxWfAngles_ ) {
			if ( !allocateWhiteFurnaceBuffers( std::max( nRecs, maxWfRecords_ ),
											   std::max( nAngs, maxWfAngles_ ) ) ) {
				WhiteFurnaceAuditReport bad{};
				bad.firstViolationDetail = "WhiteFurnace GPU buffer resize failed";
				return bad;
			}
		}

		if ( total == 0u || total > maxWfJobs_ || queue == nil || psoWhiteFurnace_ == nil ) {
			WhiteFurnaceAuditReport bad{};
			bad.firstViolationDetail = "WhiteFurnace GPU buffer capacity or queue invalid";
			return bad;
		}

		std::memcpy( wfRecordBuf_.contents, suite.records.data(),
					 size_t( nRecs ) * sizeof( GpuMaterialRecord ) );
		std::memcpy( wfAngleBuf_.contents, suite.cosThetaAngles.data(), size_t( nAngs ) * sizeof( float ) );

		SubstrateBatchUniforms u{};
		u.count = nRecs;
		u.whiteFurnaceAngles = nAngs;
		u.whiteFurnaceSamples = cfg_.whiteFurnace.hemisphereSamples;
		u.phys = cfg_.physics;

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"SubstrateMaterial.WhiteFurnaceAudit";
		[enc setComputePipelineState:psoWhiteFurnace_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:wfRecordBuf_ offset:0u atIndex:1u];
		[enc setBuffer:wfAngleBuf_ offset:0u atIndex:2u];
		[enc setBuffer:wfOutBuf_ offset:0u atIndex:3u];
		const NSUInteger tg =
			std::min<NSUInteger>( cfg_.gpuThreadgroupSize, psoWhiteFurnace_.maxTotalThreadsPerThreadgroup );
		[enc dispatchThreads:MTLSizeMake( total, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		if ( outGpuUs != nullptr ) {
			*outGpuUs = ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1e6;
		}

		std::vector<WhiteFurnaceSampleResult> gpuResults( total );
		std::memcpy( gpuResults.data(), wfOutBuf_.contents,
					 size_t( total ) * sizeof( WhiteFurnaceSampleResult ) );
		const WhiteFurnaceAuditReport rep =
			summarizeWhiteFurnaceResults( suite, gpuResults, cfg_.whiteFurnace );
		if ( outRaw != nullptr ) {
			*outRaw = std::move( gpuResults );
		}
		return rep;
	}

	// Executes GPU White-Furnace energy-conservation audit over paired (GpuMaterialRecord,
	// GpuLiquidStainRecord) arrays.
	double runWhiteFurnaceLiquidStainGpu( id<MTLCommandQueue> queue, std::span<const GpuMaterialRecord> records,
										  std::span<const GpuLiquidStainRecord> sidebands,
										  std::span<const float> cosThetaAngles,
										  std::span<WhiteFurnaceSampleResult> outResults,
										  uint32_t hemisphereSamples = 0u ) {
		const uint32_t nRecs = static_cast<uint32_t>( std::min( records.size(), sidebands.size() ) );
		const uint32_t nAngs = static_cast<uint32_t>( cosThetaAngles.size() );
		const uint32_t total = nRecs * nAngs;
		if ( total == 0u || outResults.size() < total || queue == nil || psoWhiteFurnaceSideband_ == nil ) {
			return 0.0;
		}
		if ( nRecs > maxWfRecords_ || nAngs > maxWfAngles_ ) {
			if ( !allocateWhiteFurnaceBuffers( std::max( nRecs, maxWfRecords_ ),
											   std::max( nAngs, maxWfAngles_ ) ) ) {
				return 0.0;
			}
		}
		std::memcpy( wfRecordBuf_.contents, records.data(), size_t( nRecs ) * sizeof( GpuMaterialRecord ) );
		auto* dstSidebands = static_cast<GpuLiquidStainRecord*>( wfSidebandBuf_.contents );
		const LiquidStainDecayConfig& lsCfg = cfg_.liquidStainDecay;
		const bool fastDirectCopy = lsCfg.enableSidebandRecords && lsCfg.enableLeknerDorfWetDarkening &&
									lsCfg.enableOilTextileTranslucency && lsCfg.enableBeerLambertFilmAbsorption &&
									lsCfg.enableKubelkaMunkStains && lsCfg.enableDecayCoupling &&
									lsCfg.maxOilTranslucencyFraction >= 0.90f;
		if ( fastDirectCopy ) {
			std::memcpy( dstSidebands, sidebands.data(), size_t( nRecs ) * sizeof( GpuLiquidStainRecord ) );
		} else {
			for ( uint32_t i = 0u; i < nRecs; ++i ) {
				dstSidebands[i] = filterLiquidStainRecordByConfig( sidebands[i], lsCfg );
			}
		}
		std::memcpy( wfAngleBuf_.contents, cosThetaAngles.data(), size_t( nAngs ) * sizeof( float ) );

		SubstrateBatchUniforms u{};
		u.count = nRecs;
		u.whiteFurnaceAngles = nAngs;
		u.whiteFurnaceSamples =
			hemisphereSamples > 0u ? hemisphereSamples : cfg_.whiteFurnace.hemisphereSamples;
		u.phys = cfg_.physics;

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"SubstrateMaterial.WhiteFurnaceLiquidStain";
		[enc setComputePipelineState:psoWhiteFurnaceSideband_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:wfRecordBuf_ offset:0u atIndex:1u];
		[enc setBuffer:wfAngleBuf_ offset:0u atIndex:2u];
		[enc setBuffer:wfOutBuf_ offset:0u atIndex:3u];
		[enc setBuffer:wfSidebandBuf_ offset:0u atIndex:4u];
		const NSUInteger tg = std::min<NSUInteger>( cfg_.gpuThreadgroupSize,
													psoWhiteFurnaceSideband_.maxTotalThreadsPerThreadgroup );
		[enc dispatchThreads:MTLSizeMake( total, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		std::memcpy( outResults.data(), wfOutBuf_.contents,
					 size_t( total ) * sizeof( WhiteFurnaceSampleResult ) );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1e6;
	}

	// Dispatches psoComposeSideband_ (substrateComposeLiquidStainBatchKernel) on Metal GPU,
	// honoring all LiquidStainDecayConfig toggles & capacity limits. Returns GPU time in microseconds.
	double composeLiquidStainBatchGpu(
		id<MTLCommandQueue> queue, std::span<const GpuMaterialRecord> baseRecords,
		std::span<const SurfaceLiquidOpticalState> liquidStates,
		std::span<const engine::physics::deformation::multiscale::DecayDeformationEval> decayEvals,
		std::span<const engine::physics::thermo::LiquidSpeciesGpu> speciesTable,
		std::span<GpuLiquidStainRecord> outSidebands ) {
		const uint32_t rawN = static_cast<uint32_t>( std::min( baseRecords.size(), outSidebands.size() ) );
		if ( rawN == 0u ) {
			return 0.0;
		}
		const LiquidStainDecayConfig& lsCfg = cfg_.liquidStainDecay;
		if ( !lsCfg.enableSidebandRecords ) {
			const GpuLiquidStainRecord dry = makeDryCleanLiquidStainRecord();
			for ( uint32_t i = 0u; i < rawN; ++i ) {
				outSidebands[i] = dry;
			}
			return 0.0;
		}
		uint32_t n = rawN;
		if ( !cfg_.allowUnboundedTableGrowth && lsCfg.maxSidebandRecords > 0u ) {
			n = std::min<uint32_t>( n, lsCfg.maxSidebandRecords );
		}
		if ( n == 0u || queue == nil || psoComposeSideband_ == nil ) {
			return 0.0;
		}
		const uint32_t spCount = static_cast<uint32_t>( speciesTable.size() );
		if ( !allocateComposeSidebandBuffers( n, std::max<uint32_t>( spCount, 1u ) ) ) {
			return 0.0;
		}
		std::memcpy( composeBaseBuf_.contents, baseRecords.data(), size_t( n ) * sizeof( GpuMaterialRecord ) );
		const bool hasLiquid = liquidStates.size() >= n;
		const bool hasDecay = lsCfg.enableDecayCoupling && ( decayEvals.size() >= n );
		if ( hasLiquid ) {
			auto* dstLiq = static_cast<SurfaceLiquidOpticalState*>( composeLiquidBuf_.contents );
			const float defaultIor = std::clamp( lsCfg.defaultSubstrateSolidIor, 1.05f, 3.0f );
			for ( uint32_t i = 0u; i < n; ++i ) {
				SurfaceLiquidOpticalState st = liquidStates[i];
				if ( st.substrateSolidIor <= 1.05f ) {
					st.substrateSolidIor = defaultIor;
				}
				if ( !lsCfg.enableKubelkaMunkStains ) {
					st.stainConcentration01 = 0.0f;
				}
				dstLiq[i] = st;
			}
		}
		if ( hasDecay ) {
			std::memcpy( composeDecayBuf_.contents, decayEvals.data(),
						 size_t( n ) *
							 sizeof( engine::physics::deformation::multiscale::DecayDeformationEval ) );
		}
		if ( spCount > 0u ) {
			std::memcpy( composeSpeciesBuf_.contents, speciesTable.data(),
						 size_t( spCount ) * sizeof( engine::physics::thermo::LiquidSpeciesGpu ) );
		}

		SubstrateBatchUniforms u{};
		u.count = n;
		u.speciesCount = spCount;
		u.composeFlags = ( hasLiquid ? 1u : 0u ) | ( hasDecay ? 2u : 0u );
		u.maxOilTranslucency =
			lsCfg.enableOilTextileTranslucency ? std::clamp( lsCfg.maxOilTranslucencyFraction, 0.0f, 0.90f ) : 0.0f;
		u.phys = cfg_.physics;

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"SubstrateMaterial.ComposeLiquidStainBatch";
		[enc setComputePipelineState:psoComposeSideband_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		[enc setBuffer:composeBaseBuf_ offset:0u atIndex:1u];
		[enc setBuffer:composeLiquidBuf_ offset:0u atIndex:2u];
		[enc setBuffer:composeDecayBuf_ offset:0u atIndex:3u];
		[enc setBuffer:composeSpeciesBuf_ offset:0u atIndex:4u];
		[enc setBuffer:composeOutSidebandBuf_ offset:0u atIndex:5u];
		const NSUInteger tg = std::min<NSUInteger>( cfg_.gpuThreadgroupSize,
													psoComposeSideband_.maxTotalThreadsPerThreadgroup );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto* gpuOut = static_cast<const GpuLiquidStainRecord*>( composeOutSidebandBuf_.contents );
		const bool allEnabled = lsCfg.enableLeknerDorfWetDarkening && lsCfg.enableOilTextileTranslucency &&
								lsCfg.enableBeerLambertFilmAbsorption && lsCfg.enableKubelkaMunkStains &&
								lsCfg.enableDecayCoupling;
		if ( allEnabled ) {
			std::memcpy( outSidebands.data(), gpuOut, size_t( n ) * sizeof( GpuLiquidStainRecord ) );
		} else {
			for ( uint32_t i = 0u; i < n; ++i ) {
				outSidebands[i] = filterLiquidStainRecordByConfig( gpuOut[i], lsCfg );
			}
		}
		if ( n < rawN ) {
			const GpuLiquidStainRecord dry = makeDryCleanLiquidStainRecord();
			for ( uint32_t i = n; i < rawN; ++i ) {
				outSidebands[i] = dry;
			}
		}
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1e6;
	}
};

#endif // __OBJC__

} // namespace engine::materials
