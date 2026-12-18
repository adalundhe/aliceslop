// Shaders: the typed graph a shader is written as, what it refuses, and what it is lowered to.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Shaders/OrraShaderIR.hpp"

#include <array>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

using namespace engine::shaders;

namespace {

constexpr float radians = std::numbers::pi_v<float> / 180.f;

// --- A graph -----------------------------------------------------------------------------------------

// The four graphs of the engine's own test: one that converts every unit by name, and three that do not.
enum class Written { ExplicitSurface, SrgbAsAcescg, RoughnessAsAlpha, TangentNormalAsWorld };

struct Graph {
	Written graph = Written::ExplicitSurface;
	IrTargetStage stage = IrTargetStage::Fragment;
	// What the compiled graph is then given.
	simd_float3 albedoSrgb{ .65f, .42f, .18f };
	float roughness = .45f, ndoth = .9f;
};

[[nodiscard]] IrGraph graphOf( const Graph& in ) {
	if ( in.graph == Written::SrgbAsAcescg ) {
		IrBuilder b( "invalid_srgb_to_acescg" );
		const IrValueId srgb = b.param( 0u, PhysicalType::sRGB, "albedo_srgb", false, { "MaterialA.ir", 12u } );
		(void)b.output( srgb, PhysicalType::ACEScg, "out_acescg", { "MaterialA.ir", 19u } );
		return b.takeGraph();
	}
	if ( in.graph == Written::RoughnessAsAlpha ) {
		IrBuilder b( "invalid_rough_to_alpha" );
		const IrValueId ndoth = b.constScalar( in.ndoth, PhysicalType::Normalized01, "ndoth", { "MaterialB.ir", 8u } );
		const IrValueId rough = b.param( 1u, PhysicalType::RoughnessPerceptual, "roughness", false, { "MaterialB.ir", 9u } );
		const IrValueId ndf = b.ggxNdf( ndoth, rough, "ggx_ndf", { "MaterialB.ir", 25u } );
		(void)b.output( ndf, PhysicalType::ScalarDimensionless, "out_d", { "MaterialB.ir", 26u } );
		return b.takeGraph();
	}
	if ( in.graph == Written::TangentNormalAsWorld ) {
		IrBuilder b( "invalid_normal_space" );
		const IrValueId normal = b.param( 2u, PhysicalType::NormalsTangent, "n_ts", false, { "NormalC.ir", 7u } );
		(void)b.output( normal, PhysicalType::NormalsWorld, "n_ws", { "NormalC.ir", 14u } );
		return b.takeGraph();
	}
	IrBuilder b( "valid_explicit_surface" );
	const IrValueId srgb = b.param( 0u, PhysicalType::sRGB, "albedo_srgb", false, { "SurfaceValid.ir", 10u } );
	const IrValueId linear = b.colorConvert( srgb, PhysicalType::LinearRec709, "to_lin709", { "SurfaceValid.ir", 11u } );
	const IrValueId acescg = b.colorConvert( linear, PhysicalType::ACEScg, "to_acescg", { "SurfaceValid.ir", 12u } );
	const IrValueId rough = b.param( 1u, PhysicalType::RoughnessPerceptual, "roughness", false, { "SurfaceValid.ir", 15u } );
	const IrValueId alpha = b.squareRoughness( rough, "alpha_rough", { "SurfaceValid.ir", 16u } );
	const IrValueId tangent = b.param( 2u, PhysicalType::NormalsTangent, "n_ts", false, { "SurfaceValid.ir", 18u } );
	(void)b.normalTangentToWorld( tangent, "n_ws", { "SurfaceValid.ir", 19u } );
	const IrValueId ndoth = b.constScalar( in.ndoth, PhysicalType::Normalized01, "ndoth", { "SurfaceValid.ir", 21u } );
	const IrValueId ndf = b.ggxNdf( ndoth, alpha, "ggx_d", { "SurfaceValid.ir", 22u } );
	const IrValueId lit = b.mul( acescg, ndf, PhysicalType::ACEScg, "lit_acescg", { "SurfaceValid.ir", 24u } );
	(void)b.output( lit, PhysicalType::ACEScg, "out_color", { "SurfaceValid.ir", 25u } );
	return b.takeGraph();
}

// What the validator, the derivative pass, both code generators and the bytecode compiler made of it.
struct Lowered {
	bool valid = false, truncated = false;
	size_t errorCount = 0, nodeCount = 0, nodeCountWithDerivatives = 0;
	uint32_t insertedDfdxNodes = 0, insertedDfdyNodes = 0, insertedToksvigNodes = 0;
	bool metalOk = false, hlslOk = false;
	size_t metalSourceBytes = 0, hlslSourceBytes = 0, sourceMapEntries = 0;
	bool bytecodeValid = false;
	size_t bytecodeInstructions = 0;
	// The compiled graph run on the CPU with the albedo and roughness given: ACEScg times the GGX distribution.
	simd_float4 evaluated{};
	std::vector<ShaderIrDiagnostic> diagnostics;
	std::string metalSource;
};

// --- A gradient --------------------------------------------------------------------------------------

// One sample of a fit: where it is seen and lit from, the material as it stands, and what was measured there.
struct Sample {
	float viewAngleDeg = 35.f, lightAngleDeg = 25.f, lightAzimuthDeg = 60.f;
	simd_float3 baseColor{ .55f, .38f, .22f };
	float roughness = .45f, metallic = .3f, coatWeight = .4f, sheenWeight = .3f, thinFilmNm = 320.f;
	float ior = 1.5f, coatRoughness = .2f, sheenRoughness = .5f, filmIor = 1.6f;
	simd_float3 targetBrdf{ .2f, .15f, .1f };
	float sampleWeight = 1.f, normalVarianceDx = .01f, normalVarianceDy = .01f;
};

// An IrBrdfAdjointOutput beside the central differences that check it.
struct Gradients {
	simd_float3 brdfRgb{};
	float loss = 0.f;
	simd_float3 dBaseColor{};
	float dRoughness = 0.f, dMetallic = 0.f, dCoatWeight = 0.f, dSheenWeight = 0.f, dThinFilmNm = 0.f, dIor = 0.f;
	simd_float3 finiteDiffBaseColor{};
	float finiteDiffRoughness = 0.f, finiteDiffMetallic = 0.f, finiteDiffCoatWeight = 0.f, finiteDiffSheenWeight = 0.f;
	float finiteDiffThinFilmNm = 0.f, finiteDiffIor = 0.f;
	float toksvigAlpha = 0.f, normalVarianceSq = 0.f;
	bool finite = false;
};

const orra::bench::Bound ir{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/Shaders/OrraShaderIR.hpp";
	bind.at( header, "Physical unit checking, derivative pass and code generation" )
		.config<OrraShaderIRConfig>()
		.input<Graph>()
		.limit( "albedoSrgb", 0., 1. )
		.limit( "roughness", 0., 1. )
		.limit( "ndoth", 0., 1. )
		.answer( []( const Graph& in, const OrraShaderIRConfig& config ) {
			const IrGraph graph = graphOf( in );
			const IrValidator validator( config );
			const ShaderIrValidationReport report = validator.validate( graph );
			const IrDerivativePassResult derived = IrDerivativePass( config ).run( graph );
			const IrCodegenOutput metal =
				IrCodegenMetal( config ).emit( derived.graph, ProtocolLoweringMode::FunctionConstant, in.stage, "orraSurface" );
			const IrCodegenOutput hlsl = IrCodegenHlsl( config ).emit( derived.graph, "OrraSurfaceHlsl" );
			const CompiledIrProgram program = compileIrGraphToBytecode( graph, config );
			std::array<ShF4, kIrMaxInputs> inputs{};
			inputs[0] = simd_make_float4( in.albedoSrgb, 1.f );
			inputs[1] = { in.roughness, 0.f, 0.f, 0.f };
			inputs[2] = { 0.f, 0.f, 1.f, 0.f };
			Lowered out;
			out.valid = report.ok();
			out.truncated = report.truncated;
			out.errorCount = report.errorCount();
			out.nodeCount = graph.nodeCount();
			out.nodeCountWithDerivatives = derived.graph.nodeCount();
			out.insertedDfdxNodes = derived.insertedDfdxNodes;
			out.insertedDfdyNodes = derived.insertedDfdyNodes;
			out.insertedToksvigNodes = derived.insertedToksvigNodes;
			out.metalOk = metal.ok;
			out.hlslOk = hlsl.ok;
			out.metalSourceBytes = metal.source.size();
			out.hlslSourceBytes = hlsl.source.size();
			out.sourceMapEntries = metal.sourceMap.entries.size();
			out.bytecodeValid = program.valid;
			out.bytecodeInstructions = program.instructions.size();
			out.evaluated = program.evaluateCpu( inputs );
			out.diagnostics = report.diagnostics;
			out.metalSource = metal.source;
			return out;
		} )
		.sweep( "roughness", .05, 1. );

	bind.at( header, "Reverse-mode BRDF gradients against central differences", "Adjoint" )
		.config<OrraShaderIRConfig>()
		.input<Sample>()
		.limit( "viewAngleDeg", 0., 85. )
		.limit( "lightAngleDeg", 0., 85. )
		.limit( "lightAzimuthDeg", 0., 360. )
		.limit( "baseColor", .02, .98 )
		.limit( "roughness", .05, 1. )
		.limit( "thinFilmNm", 0., 1200. )
		.limit( "ior", 1.05, 2.5 )
		.limit( "coatRoughness", .05, 1. )
		.limit( "sheenRoughness", .05, 1. )
		.limit( "filmIor", 1.05, 2.5 )
		.limit( "targetBrdf", 0., 4. )
		.limit( "sampleWeight", 0., 16. )
		.limit( "normalVarianceDx", 0., 1. )
		.limit( "normalVarianceDy", 0., 1. )
		.answer( []( const Sample& in, const OrraShaderIRConfig& config ) {
			const float viewSine = std::sin( in.viewAngleDeg * radians ), lightSine = std::sin( in.lightAngleDeg * radians );
			const simd_float3 view{ viewSine, 0.f, std::cos( in.viewAngleDeg * radians ) };
			const simd_float3 light{ lightSine * std::cos( in.lightAzimuthDeg * radians ),
									 lightSine * std::sin( in.lightAzimuthDeg * radians ), std::cos( in.lightAngleDeg * radians ) };
			const simd_float3 half = simd_normalize( view + light );
			IrEvalVertexInput geometry{};
			geometry.normalWorldAndNdotV = { 0.f, 0.f, 1.f, view.z };
			geometry.viewDirAndNdotL = simd_make_float4( view, light.z );
			geometry.lightDirAndVdotH = simd_make_float4( light, simd_dot( view, half ) );
			geometry.halfDirAndNdotH = simd_make_float4( half, half.z );
			IrDifferentiableBrdfParams params{};
			params.baseColorAndRoughness = simd_make_float4( in.baseColor, in.roughness );
			params.metallicCoatSheenThinFilm = { in.metallic, in.coatWeight, in.sheenWeight, in.thinFilmNm };
			params.iorCoatRoughSheenRoughFilm = { in.ior, in.coatRoughness, in.sheenRoughness, in.filmIor };
			IrTargetSample target{};
			target.targetBrdfAndWeight = simd_make_float4( in.targetBrdf, in.sampleWeight );
			target.dNdxDndyToksvigPad = { in.normalVarianceDx, in.normalVarianceDy, config.toksvigVarianceScale, 0.f };
			const IrBrdfAdjointOutput told = IrAutodiffPass::evaluateBrdfAdjointCpu( geometry, params, target );
			const IrBrdfFiniteDiffGradients checked =
				IrAutodiffPass::evaluateFiniteDiffGradientsCpu( geometry, params, target, config.autodiffFdEpsilon, .05f );
			Gradients out;
			out.brdfRgb = told.brdfRgbAndLoss.xyz;
			out.loss = told.brdfRgbAndLoss.w;
			out.dBaseColor = told.dBaseColorAndDRoughness.xyz;
			out.dRoughness = told.dBaseColorAndDRoughness.w;
			out.dMetallic = told.dMetallicCoatSheenThinFilm.x;
			out.dCoatWeight = told.dMetallicCoatSheenThinFilm.y;
			out.dSheenWeight = told.dMetallicCoatSheenThinFilm.z;
			out.dThinFilmNm = told.dMetallicCoatSheenThinFilm.w;
			out.dIor = told.dIorToksvigAlphaVarFinite.x;
			out.finiteDiffBaseColor = { checked.dBaseColor[0], checked.dBaseColor[1], checked.dBaseColor[2] };
			out.finiteDiffRoughness = checked.dRoughness;
			out.finiteDiffMetallic = checked.dMetallic;
			out.finiteDiffCoatWeight = checked.dCoatWeight;
			out.finiteDiffSheenWeight = checked.dSheenWeight;
			out.finiteDiffThinFilmNm = checked.dThinFilmNm;
			out.finiteDiffIor = checked.dIor;
			out.toksvigAlpha = told.dIorToksvigAlphaVarFinite.y;
			out.normalVarianceSq = told.dIorToksvigAlphaVarFinite.z;
			out.finite = told.dIorToksvigAlphaVarFinite.w == 1.f;
			return out;
		} )
		.sweep( "roughness", .08, 1. );
} };

} // namespace
