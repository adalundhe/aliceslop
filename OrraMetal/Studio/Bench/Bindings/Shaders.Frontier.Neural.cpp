// Shaders: a BRDF learnt by a small network, splats lit anew, and a material fitted to a picture of itself.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.hpp"

#include <array>
#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

using namespace engine::shaders::frontier;

namespace {

constexpr float radians = std::numbers::pi_v<float> / 180.f;
using Config = SimdgroupNeuralBrdfAndRelightable4DgsConfig;

// --- The network -------------------------------------------------------------------------------------

// A NeuralBrdfSampleInput, by its angles.
struct At {
	float thetaHDeg = 12.f, thetaDDeg = 30.f, phiDDeg = 60.f;
	simd_float4 latent{ .2f, -.3f, .5f, .1f };
};
// What it is trained on: so many samples of the engine's anisotropic, iridescent BRDF. How long and how fast is the
// config's.
struct Training {
	uint32_t trainSamples = 256, datasetSeed = 0xA1150001u;
};

struct Trained {
	NeuralBrdfMlpWeights weights{};
	float initialRmse = 0.f, finalFp32Rmse = 0.f, finalFp16Rmse = 0.f;
	uint32_t epochsRun = 0;
};

// What the network says there in single and in half precision, beside the BRDF it was trained on.
struct Predicted {
	simd_float3 specularRgb{}, diffuseRgb{};
	float roughness = 0.f, energyScale = 0.f;
	simd_float3 halfFloatSpecularRgb{}, truthSpecularRgb{}, truthDiffuseRgb{};
	float truthRoughness = 0.f, truthEnergyScale = 0.f;
	float initialRmse = 0.f, finalFp32Rmse = 0.f, finalFp16Rmse = 0.f;
	uint32_t epochsRun = 0;
};

[[nodiscard]] simd_float3 rgb( const float from[3] ) { return { from[0], from[1], from[2] }; }

// --- A splat -----------------------------------------------------------------------------------------

// One Relightable4DgsSplat that faces up, under one directional light so far from overhead. The camera is the
// engine test's, three metres above it.
struct Splat {
	simd_float3 baseAlbedo{ .72f, .54f, .36f };
	float roughness = .85f, metallic = 0.f, sssWeight = 0.f, wetFilmDepthMm = 0.f, decayMask = 0.f, shadowOcclusion = 0.f;
	float lightAngleDeg = 30.f;
	simd_float3 lightRadiance{ 2.f, 2.f, 2.f }, ambientRgb{ 0.f, 0.f, 0.f }, residualSh0{ 0.f, 0.f, 0.f };
};

// --- A fit -------------------------------------------------------------------------------------------

// The material a shaderball was rendered with, which the fit does not know, and where the fit starts.
struct Target {
	simd_float3 albedo{ .76f, .24f, .14f };
	float roughness = .42f, metallic = .45f, coat = .72f;
};
struct Start {
	simd_float3 startAlbedo{ .35f, .35f, .35f };
	float startRoughness = .72f, startMetallic = .10f, startCoat = .10f;
};
struct Fit {
	DiffLookdevFitState state{};
};
struct Fitted {
	simd_float3 albedo{};
	float roughness = 0.f, metallic = 0.f, coat = 0.f;
	float currentMse = 0.f, initialMse = 0.f, learningRate = 0.f;
	uint32_t iteration = 0;
	bool converged = false;
};

const orra::bench::Bound neural{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.hpp";
	bind.at( header, "Neural BRDF against its training target in half floats" )
		.config<Config>()
		.input<At>()
		.input<Training>()
		.limit( "thetaHDeg", 0., 81. )
		.limit( "thetaDDeg", 0., 79. )
		.limit( "phiDDeg", 0., 180. )
		.limit( "latent", -.85, .85 )
		.limit( "trainSamples", 8, 1024 )
		.make( []( const Config& config, const Training& in ) {
			std::vector<NeuralBrdfSampleInput> inputs;
			std::vector<NeuralBrdfSampleOutput> targets;
			SimdgroupNeuralBrdfEngine::generateAnisoIridescentDataset( in.trainSamples, in.datasetSeed, inputs, targets );
			auto made = std::make_unique<Trained>();
			const BrdfTrainingReport report = SimdgroupNeuralBrdfEngine::trainAnisoIridescentBrdf(
				inputs, targets, made->weights, config.neuralBrdfTrainEpochs, config.neuralBrdfTrainLr );
			made->initialRmse = report.initialRmse;
			made->finalFp32Rmse = report.finalFp32Rmse;
			made->finalFp16Rmse = report.finalFp16Rmse;
			made->epochsRun = report.epochsRun;
			return made;
		} )
		.answer( []( const Trained& trained, const At& at ) {
			NeuralBrdfSampleInput asked{};
			asked.cosThetaH = std::cos( at.thetaHDeg * radians );
			asked.sinThetaH = std::sin( at.thetaHDeg * radians );
			asked.cosThetaD = std::cos( at.thetaDDeg * radians );
			asked.cosPhiD = std::cos( at.phiDDeg * radians );
			for ( int i = 0; i < 4; ++i )
				asked.latent[i] = at.latent[i];
			const NeuralBrdfSampleOutput single = SimdgroupNeuralBrdfEngine::evaluateSampleFp32( trained.weights, asked );
			const NeuralBrdfSampleOutput half = SimdgroupNeuralBrdfEngine::evaluateSampleFp16( trained.weights, asked );
			const NeuralBrdfSampleOutput truth = evalGroundTruthAnisoIridescentBrdf( asked );
			return Predicted{ rgb( single.specularRgb ), rgb( single.diffuseRgb ), single.roughness, single.energyScale,
							  rgb( half.specularRgb ), rgb( truth.specularRgb ), rgb( truth.diffuseRgb ), truth.roughness,
							  truth.energyScale, trained.initialRmse, trained.finalFp32Rmse, trained.finalFp16Rmse,
							  trained.epochsRun };
		} )
		.sweep( "thetaHDeg", 0., 80. );

	bind.at( header, "Relit splat shading by light angle, wetness and decay", "Relight" )
		.config<Config>()
		.input<Splat>()
		.limit( "baseAlbedo", 0., 1. )
		.limit( "roughness", .04, 1. )
		.limit( "wetFilmDepthMm", 0., 5. )
		.limit( "lightAngleDeg", -180., 180. )
		.limit( "lightRadiance", 0., 100. )
		.limit( "ambientRgb", 0., 10. )
		.limit( "residualSh0", -1., 1. )
		.answer( []( const Splat& in, const Config& config ) {
			Relightable4DgsSplat splat{};
			splat.opacity = 1.f;
			splat.cov3dScale[0] = splat.cov3dScale[1] = splat.cov3dScale[2] = .08f;
			splat.rotQuat[3] = 1.f;
			splat.normalWorld[1] = 1.f;
			for ( int i = 0; i < 3; ++i ) {
				splat.baseAlbedo[i] = in.baseAlbedo[i];
				splat.residualSh0[i] = in.residualSh0[i];
			}
			splat.roughness = in.roughness;
			splat.metallic = in.metallic;
			splat.sssWeight = in.sssWeight;
			splat.wetFilmDepthMm = in.wetFilmDepthMm;
			splat.decayMask = in.decayMask;
			splat.shadowOcclusion = in.shadowOcclusion;
			splat.flags = kSplatFlagActive;
			splat.materialId = 1u;
			const DynamicLightPrompt light = Relightable4DgsShadingEngine::makeDirectionalLight(
				{ std::sin( in.lightAngleDeg * radians ), std::cos( in.lightAngleDeg * radians ), 0.f }, in.lightRadiance );
			const Relight4DgsUniforms uniforms =
				Relightable4DgsShadingEngine::makeUniforms( config, { 0.f, 3.f, 0.f }, in.ambientRgb, 1u, 1u );
			Relit4DgsSplatOutput told{};
			Relightable4DgsShadingEngine().relightCpu( std::span( &splat, 1 ), std::span( &light, 1 ), uniforms,
													   std::span( &told, 1 ) );
			return told;
		} )
		.sweep( "lightAngleDeg", 0., 120. );

	bind.at( header, "Differentiable look-dev fit towards a hidden material", "Look-dev fit" )
		.config<Config>()
		.input<Target>()
		.input<Start>()
		.limit( "albedo", .02, .98 )
		.limit( "roughness", .05, 1. )
		.limit( "startAlbedo", .02, .98 )
		.limit( "startRoughness", .05, 1. )
		.make( []( const Start& in, const Config& config ) {
			return Fit{ GpuDifferentiableLookdevFitter::makeInitialFitState(
				{ in.startAlbedo.x, in.startAlbedo.y, in.startAlbedo.z, in.startRoughness, in.startMetallic, in.startCoat }, config ) };
		} )
		// One Adam iteration a step, on the shaderball of the engine's own test as the target has it just then.
		.step( []( Fit& fit, const Target& target, const Config& config ) {
			std::vector<LookdevSwatchPixel> swatch;
			GpuDifferentiableLookdevFitter::generateLookdevSphereSwatch(
				24u, 24u, { target.albedo.x, target.albedo.y, target.albedo.z, target.roughness, target.metallic, target.coat },
				{ .42f, .52f, .74f }, { 2.6f, 2.5f, 2.4f }, .22f, swatch );
			GpuDifferentiableLookdevFitter().fitCpu( swatch, fit.state, 1u, config.lookdevTargetMse, config.lookdevLrDecayPerIter );
		} )
		.answer( []( const Fit& fit ) {
			const DiffLookdevFitState& state = fit.state;
			return Fitted{ { state.params[0], state.params[1], state.params[2] }, state.params[3], state.params[4],
						   state.params[5], state.currentMse, state.initialMse, state.learningRate, state.iteration,
						   state.converged != 0 };
		} )
		// The hidden material is given another roughness after a second, while the fit is still moving. Once the fit
		// has converged it stays where it is, whatever the target does after: `converged` is kept once it is set.
		.over( "roughness", { { 0., .42 }, { 1., .42 }, { 1., .18 } } )
		.during( 4., 30. );
} };

} // namespace
