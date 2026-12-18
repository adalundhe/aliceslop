// Materials: a surface in layers, what weather does to it, and the graph it is written as.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Materials/SubstrateMaterial.hpp"
#include "Engine/Materials/WeatheringField.hpp"

#include <array>
#include <memory>

using namespace engine::materials;
namespace fx = engine::fx;

namespace {

// --- The layers --------------------------------------------------------------------------------------

// A SubstrateStack, with its kinds by name. Forged iron, rusted, under rain.
struct Layers {
	struct Base {
		SubstratePresetId preset = kSubstrateForgedIron;
		float wear01 = 0.f, uvBleach01 = 0.f, scratch01 = 0.f;
	} base;
	struct Oxide {
		OxideKind kind = kOxideRust;
		float coverage01 = .75f, thicknessUm = 60.f;
	} oxide;
	struct Deposit {
		DepositKind kind = kDepositNone;
		float coverage01 = 0.f, thicknessMm = 0.f, moisture01 = 0.f;
	} deposit;
	struct Liquid {
		LiquidFilmKind kind = kLiquidRainwater;
		float thicknessMm = .5f, coverage01 = 1.f, contactSec = 300.f;
	} liquid;
	struct Frost {
		float surfaceTempK = 285.f, rimeCover01 = 0.f, thermalChar01 = 0.f;
	} frost;
};

[[nodiscard]] SubstrateStack stackOf( const Layers& in ) {
	SubstrateStack out = makePresetStack( in.base.preset );
	out.base.wear01 = in.base.wear01;
	out.base.uvBleach01 = in.base.uvBleach01;
	out.base.scratch01 = in.base.scratch01;
	if ( in.oxide.kind != kOxideNone ) {
		out.oxide.kind = in.oxide.kind;
		out.oxide.coverage01 = in.oxide.coverage01;
		out.oxide.thicknessUm = in.oxide.thicknessUm;
	}
	if ( in.deposit.kind != kDepositNone )
		out.deposit = { in.deposit.kind, in.deposit.coverage01, in.deposit.thicknessMm, in.deposit.moisture01 };
	if ( in.liquid.kind != kLiquidNone ) {
		out.liquid.kind = in.liquid.kind;
		out.liquid.thicknessMm = in.liquid.thicknessMm;
		out.liquid.coverage01 = in.liquid.coverage01;
		out.liquid.contactSeconds = in.liquid.contactSec;
	}
	out.frost.surfaceTempK = in.frost.surfaceTempK;
	out.frost.rimeCover01 = in.frost.rimeCover01;
	out.frost.thermalChar01 = in.frost.thermalChar01;
	return out;
}

// What the record for the GPU says of the surface, read back out of it.
struct Surface {
	simd_float3 albedoRgb{}, f0Rgb{};
	float roughness = 0.f, metallic = 0.f, clearcoatWeight = 0.f, sheenWeight = 0.f, thinFilmThicknessNm = 0.f;
	float wetness01 = 0.f, frostFraction01 = 0.f, charFraction01 = 0.f, porosity = 0.f;
	float dynamicFriction = 0.f, restitution = 0.f, fractureToughnessJM2 = 0.f;
	float thermalConductivityWmK = 0.f, electricalConductivitySm = 0.f, acousticImpedanceRayl = 0.f;
	std::array<float, kSubstrateAcousticBands> acousticAbsorption{};
};

[[nodiscard]] Surface surfaceOf( const GpuMaterialRecord& record ) {
	const EvaluatedSubstrate from = unpackGpuMaterialRecord( record );
	Surface out;
	out.albedoRgb = { from.albedo.x, from.albedo.y, from.albedo.z };
	out.f0Rgb = { from.f0.x, from.f0.y, from.f0.z };
	out.roughness = from.roughness;
	out.metallic = from.metallic;
	out.clearcoatWeight = from.clearcoatWeight;
	out.sheenWeight = from.sheenWeight;
	out.thinFilmThicknessNm = from.thinFilmThicknessNm;
	out.wetness01 = from.wetness01;
	out.frostFraction01 = from.frostFraction01;
	out.charFraction01 = from.charFraction01;
	out.porosity = from.porosity;
	out.dynamicFriction = from.dynamicFriction;
	out.restitution = from.restitution;
	out.fractureToughnessJM2 = from.fractureToughnessJm2;
	out.thermalConductivityWmK = from.thermalConductivityWmK;
	out.electricalConductivitySm = from.electricalConductivitySm;
	out.acousticImpedanceRayl = from.acousticImpedanceRayl;
	for ( size_t i = 0; i < out.acousticAbsorption.size(); ++i )
		out.acousticAbsorption[i] = from.acousticAbsorption[i];
	return out;
}

// --- The white furnace -------------------------------------------------------------------------------

struct Furnace {
	SubstratePresetId preset = kSubstrateGold;
	float roughness01 = .5f, cosThetaV = .5f;
	bool white = true;
};
struct Reflected {
	simd_float3 albedoRgb{};
	float leastChannel = 0.f;
};

// --- The weather -------------------------------------------------------------------------------------

// A LocationContext with its kinds by name: the damp shaded crevice of the engine's own test.
struct Place {
	SubstratePresetId substrate = kSubstrateGranite;
	BiomeTag biome = kBiomeTemperate;
	float elapsedExposureHr = 900.f;
	float skyAccessibility01 = .65f, sunExposure01 = .05f, ambientOcclusion01 = .15f;
	float drainageFlow01 = .75f, trafficWear01 = 0.f, impactScratch01 = 0.f;
	float thermalHistoryK = 286.15f;
	simd_float3 worldPosM{ 12.4f, -8.2f, .5f }, surfaceNormal{ 0.f, 0.f, 1.f };
};

struct Weathered {
	DepositKind deposit{};
	OxideKind oxide{};
	float depositCoverage01 = 0.f, depositThicknessMm = 0.f, oxideCoverage01 = 0.f, oxideThicknessUm = 0.f;
	float uvBleach01 = 0.f, filmThicknessMm = 0.f, filmCoverage01 = 0.f, rimeCover01 = 0.f, thermalChar01 = 0.f;
	Surface surface;
};

// --- The graph ---------------------------------------------------------------------------------------

// The engine test's weathered wet iron: rust by a mask and a texture, and a group of nodes that wets it.
struct Written {
	SubstratePresetId preset = kSubstrateForgedIron;
	float rustThicknessUm = 65.f, filmMm = .55f;
	uint32_t groupDepth = 1;
	bool scriptNode = false;
};
struct Sample {
	float elapsedHr = 500.f, wetnessHint01 = .8f, drainageFlow01 = .7f, ambientOcclusion01 = .4f, sunExposure01 = .1f;
	float curvature = 0.f;
	simd_float3 worldPosM{ 4.f, 7.f, 1.f };
};

[[nodiscard]] MaterialNode node( std::string name, MaterialNodeKind kind, uint16_t dst, std::array<float, 4> params = {},
								 uint16_t a = 0, uint16_t b = 0, uint16_t c = 0, uint16_t aux = 0, uint32_t flags = 0 ) {
	MaterialNode out;
	out.name = std::move( name );
	out.kind = kind;
	out.dstReg = dst;
	out.params = params;
	out.srcA = a;
	out.srcB = b;
	out.srcC = c;
	out.aux = aux;
	out.flags = flags;
	return out;
}

[[nodiscard]] MaterialGraph graphOf( const Written& in ) {
	using Kind = MaterialNodeKind;
	auto wet = std::make_shared<MaterialGraph>();
	wet->name = "Wetness";
	wet->nodes = { node( "RunoffMask", Kind::WeatheringMask, 4, { 120.f } ),
				   node( "Porosity", Kind::Constant, 5, { .42f } ),
				   node( "StormSeconds", Kind::Constant, 6, { 300.f } ),
				   node( "FilmMm", Kind::Constant, 7, { in.filmMm } ),
				   node( "Washburn", Kind::WashburnWetness, 8, { 0.f, 0.f, 0.f, 6.e-6f }, 5, 6, 7 ),
				   node( "Rainwater", Kind::SlabLayer, 0, { in.filmMm, 1.333f, 300.f }, 4, 7, 0, 3, kLiquidRainwater ) };
	if ( in.scriptNode )
		wet->nodes.push_back( node( "Script", Kind::ShaderNodeScript, 9 ) );
	for ( uint32_t i = 1; i < in.groupDepth; ++i ) {
		auto outer = std::make_shared<MaterialGraph>();
		outer->name = "Group" + std::to_string( i );
		outer->nodes = { node( wet->name, Kind::SubgraphGroup, 0 ) };
		outer->nodes.back().subgraph = wet;
		wet = outer;
	}
	MaterialGraph out;
	out.name = "WeatheredIron";
	out.basePresetId = in.preset;
	out.nodes = { node( "WorldPosition", Kind::WorldPos, 0 ),
				  node( "RustPattern", Kind::TextureSample, 1, { .5f, .5f, .1f, .2f }, 0, 0, 0, 2 ),
				  node( "OxidationMask", Kind::WeatheringMask, 2, { 200.f }, 0, 0, 0, 1 ),
				  node( "RustCoverage", Kind::Multiply, 3, {}, 1, 2 ),
				  node( "ClampCoverage", Kind::Clamp, 3, { .15f, .95f }, 3 ),
				  node( "RustThickness", Kind::Constant, 9, { in.rustThicknessUm } ),
				  node( "Rust", Kind::SlabLayer, 0, { .85f, .28f, .095f, 65.f }, 3, 9, 0, 1, kOxideRust ),
				  node( "Wetness", Kind::SubgraphGroup, 0 ) };
	out.nodes.back().subgraph = wet;
	return out;
}

struct Op {
	MaterialBytecodeOpcode opcode{};
	uint16_t dstReg = 0, srcA = 0, srcB = 0, srcC = 0, aux = 0;
	simd_float4 imm{};
};
struct Compiled {
	uint32_t visitedNodeCount = 0, bytecodeBytes = 0, maxRegisterUsed = 0;
	size_t metalSourceBytes = 0;
	Surface surface;
	std::vector<Op> bytecode;
	std::string metalSource;
};
// A graph, compiled or refused.
struct Program {
	fx::Result<CompiledMaterialGraph, MaterialCompileErrorInfo> made;
};

const orra::bench::Bound substrate{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Materials/SubstrateMaterial.hpp", "Slab layers resolved to optics, friction and acoustics" )
		.config<SubstrateMaterialConfig>()
		.input<Layers>()
		.limit( "oxide.thicknessUm", 0., 1000. )
		.limit( "deposit.thicknessMm", 0., 100. )
		.limit( "liquid.thicknessMm", 0., 10. )
		.limit( "liquid.contactSec", 0., 86400. )
		.limit( "frost.surfaceTempK", 150., 1500. )
		.answer( []( const Layers& in, const SubstrateMaterialConfig& config ) {
			return surfaceOf( evaluateSubstrateToGpuRecord( stackOf( in ), config.physics ) );
		} )
		.sweep( "liquid.thicknessMm", 0., 2. );

	bind.at( "OrraMetal/Engine/Materials/SubstrateMaterial.hpp", "White-furnace energy conservation by roughness", "White furnace" )
		.config<SubstrateMaterialConfig>()
		.input<Furnace>()
		.limit( "cosThetaV", .05, 1. )
		.answer( []( const Furnace& in, const SubstrateMaterialConfig& config ) {
			SubstrateStack stack = makePresetStack( in.preset );
			stack.base.roughnessOverride = in.roughness01;
			EvaluatedSubstrate surface = evaluateSubstrateStack( stack, config.physics );
			if ( in.white ) {
				// The controls of the engine's own audit: nothing absorbed, and no other lobe.
				surface.albedo = { .985f, .985f, .985f };
				if ( surface.metallic > .5f )
					surface.f0 = { .985f, .985f, .985f };
				surface.anisotropy = surface.clearcoatWeight = surface.sheenWeight = surface.glintWeight01 = 0.f;
				surface.roughness = in.roughness01;
			}
			const simd_float4 told = integrateWhiteFurnaceHemisphere( packGpuMaterialRecord( surface ), in.cosThetaV,
																	  config.whiteFurnace.hemisphereSamples ).albedoRgbAndMin;
			return Reflected{ told.xyz, told.w };
		} )
		.sweep( "roughness01", 0., 1. );

	bind.at( "OrraMetal/Engine/Materials/SubstrateMaterial.hpp", "Material graph compiled to bytecode and Metal source", "Graph" )
		.config<SubstrateMaterialConfig>()
		.input<Written>()
		.input<Sample>()
		.limit( "groupDepth", 1, 32 )
		.limit( "rustThicknessUm", 0., 1000. )
		.limit( "filmMm", 0., 10. )
		.limit( "elapsedHr", 0., 10000. )
		.limit( "curvature", -1., 1. )
		.make( []( const Written& in, const SubstrateMaterialConfig& config ) {
			return Program{ MaterialGraphCompiler::compile( graphOf( in ), config.compiler ) };
		} )
		.answer( []( const Program& program, const Sample& at, const SubstrateMaterialConfig& config ) {
			using Answer = fx::Result<Compiled, MaterialCompileErrorInfo>;
			if ( !program.made )
				return Answer::failure( program.made.error() );
			const CompiledMaterialGraph& from = program.made.value();
			MaterialGraphSampleInput input{};
			input.worldPosM = { at.worldPosM.x, at.worldPosM.y, at.worldPosM.z };
			input.curvature = at.curvature;
			input.surfaceNormal = { 0.f, 0.f, 1.f };
			input.wetnessHint01 = at.wetnessHint01;
			input.sunExposure01 = at.sunExposure01;
			input.ambientOcclusion01 = at.ambientOcclusion01;
			input.drainageFlow01 = at.drainageFlow01;
			input.elapsedHours = at.elapsedHr;
			const SubstrateStack stack = evalMaterialBytecode( from.bytecode.data(), uint32_t( from.bytecode.size() ),
															   from.basePresetId, input, config.physics );
			Compiled out;
			out.visitedNodeCount = from.visitedNodeCount;
			out.bytecodeBytes = uint32_t( from.bytecode.size() * sizeof( MaterialBytecodeOp ) );
			out.maxRegisterUsed = from.maxRegisterUsed;
			out.metalSourceBytes = from.metalSource.size();
			out.surface = surfaceOf( evaluateSubstrateToGpuRecord( stack, config.physics ) );
			for ( const MaterialBytecodeOp& op : from.bytecode )
				out.bytecode.push_back( { MaterialBytecodeOpcode( op.opcode ), op.dstReg, op.srcA, op.srcB, op.srcC, op.aux,
										  { op.imm[0], op.imm[1], op.imm[2], op.imm[3] } } );
			out.metalSource = from.metalSource;
			return Answer::success( std::move( out ) );
		} )
		.sweep( "elapsedHr", 0., 2000. );

	bind.at( "OrraMetal/Engine/Materials/WeatheringField.hpp", "Moss, rust, bleaching and runoff by hours exposed" )
		.config<WeatheringFieldConfig>()
		.input<Place>()
		.limit( "elapsedExposureHr", 0., 100000. )
		.limit( "thermalHistoryK", 150., 1500. )
		.limit( "surfaceNormal", -1., 1. )
		// The weather is the config's: environment_defaults, and rates for how fast it works.
		.answer( []( const Place& in, const WeatheringFieldConfig& config ) {
			LocationContext at{};
			at.worldPosM = { in.worldPosM.x, in.worldPosM.y, in.worldPosM.z };
			at.elapsedExposureHours = in.elapsedExposureHr;
			at.surfaceNormal = { in.surfaceNormal.x, in.surfaceNormal.y, in.surfaceNormal.z };
			at.skyAccessibility01 = in.skyAccessibility01;
			at.sunExposure01 = in.sunExposure01;
			at.ambientOcclusion01 = in.ambientOcclusion01;
			at.drainageFlow01 = in.drainageFlow01;
			at.trafficWear01 = in.trafficWear01;
			at.thermalHistoryK = in.thermalHistoryK;
			at.impactScratch01 = in.impactScratch01;
			at.biomeTag = in.biome;
			at.basePresetId = in.substrate;
			GpuMaterialRecord record{};
			SubstrateStack stack{};
			WeatheringFieldEngine( config ).evaluateBatchCpu( std::span( &at, 1 ), {}, config.defaults, std::span( &record, 1 ),
															  std::span( &stack, 1 ), 1u );
			return Weathered{ DepositKind( stack.deposit.kind ), OxideKind( stack.oxide.kind ),
							  stack.deposit.coverage01, stack.deposit.thicknessMm,
							  stack.oxide.coverage01, stack.oxide.thicknessUm,
							  stack.base.uvBleach01, stack.liquid.thicknessMm,
							  stack.liquid.coverage01, stack.frost.rimeCover01,
							  stack.frost.thermalChar01, surfaceOf( record ) };
		} )
		.sweep( "elapsedExposureHr", 0., 2000. );
} };

} // namespace
