// Shaders: one material as four renderers evaluate it, and the lobe in which two of them disagree.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Shaders/OrraShaderExchange.hpp"

#include <string>
#include <vector>

using namespace engine::shaders;

namespace {

using Config = OrraShaderExchangeConfig;

// The lobes the parity harness tells apart, as the engine's test varies them. Everything else of the material stands
// at the canonical defaults.
struct Lobes {
	simd_float3 baseColor{ .8f, .8f, .8f };
	float metallic = .85f, roughness = .2f;
	float coatWeight = 0.f, coatRoughness = .03f;
	float sheenWeight = 0.f, sheenRoughness = .5f;
	float thinFilmThicknessNm = 0.f, thinFilmIor = 1.33f;
	float subsurfaceWeight = 0.f;
};

[[nodiscard]] CanonicalPbrMaterialParams paramsOf( const Lobes& in ) {
	CanonicalPbrMaterialParams out;
	out.baseColor = { in.baseColor.x, in.baseColor.y, in.baseColor.z };
	out.metallic = in.metallic;
	out.roughness = in.roughness;
	out.coatWeight = in.coatWeight;
	out.coatRoughness = in.coatRoughness;
	out.sheenWeight = in.sheenWeight;
	out.sheenRoughness = in.sheenRoughness;
	out.thinFilmThicknessNm = in.thinFilmThicknessNm;
	out.thinFilmIor = in.thinFilmIor;
	out.subsurfaceWeight = in.subsurfaceWeight;
	return out;
}

// The material as one renderer has it, and as another has it: the engine test's specular case, which differs only
// once the candidate's roughness is moved.
struct Reference {
	ParityBackendKind backend = ParityBackendKind::OrraMetal31;
	Lobes material;
};
struct Candidate {
	ParityBackendKind backend = ParityBackendKind::Ue5Hlsl;
	Lobes material;
};

// PairwiseParityMetrics, with its residual for each lobe under the lobe's name.
struct Parity {
	bool passedThresholds = false;
	ParityLobeKind dominantMismatchLobe{};
	float lobeAttributionConfidence = 0.f;
	float rmsCombined = 0.f, meanCiede2000 = 0.f, maxCiede2000 = 0.f, ssim = 0.f;
	float highlightCentroidShiftDeg = 0.f, whiteFurnaceDelta = 0.f;
	float diffuseAlbedoResidualRms = 0.f, ggxSpecularResidualRms = 0.f, sheenResidualRms = 0.f;
	float clearcoatResidualRms = 0.f, thinFilmResidualRms = 0.f, subsurfaceResidualRms = 0.f;
};

[[nodiscard]] Parity parityOf( const PairwiseParityMetrics& told ) {
	const auto residual = [&]( ParityLobeKind lobe ) { return told.lobeResidualRms[size_t( lobe )]; };
	return { told.passedThresholds,
			 told.dominantMismatchLobe,
			 told.lobeAttributionConfidence,
			 told.rmsCombined,
			 told.meanCiede2000,
			 told.maxCiede2000,
			 told.ssim,
			 told.highlightCentroidShiftDeg,
			 told.whiteFurnaceDelta,
			 residual( ParityLobeKind::DiffuseAlbedo ),
			 residual( ParityLobeKind::GgxSpecular ),
			 residual( ParityLobeKind::Sheen ),
			 residual( ParityLobeKind::Clearcoat ),
			 residual( ParityLobeKind::ThinFilm ),
			 residual( ParityLobeKind::Subsurface ) };
}

// One of the six pairs of the four renderers.
struct Pair {
	ParityBackendKind backendA{}, backendB{};
	bool passedThresholds = false;
	ParityLobeKind dominantMismatchLobe{};
	float rmsCombined = 0.f, meanCiede2000 = 0.f, ssim = 0.f, whiteFurnaceDelta = 0.f;
};

// A CrossDccParityReport without its summary text, which says the same.
struct FourWay {
	bool allPassed = false;
	float whiteFurnaceBlender = 0.f, whiteFurnaceMaya = 0.f, whiteFurnaceOrraMetal = 0.f, whiteFurnaceUe5Hlsl = 0.f;
	ParityLobeKind overallDominantLobe{};
	std::vector<Pair> pairs;
};

const orra::bench::Bound exchange{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/Shaders/OrraShaderExchange.hpp";

	bind.at( header, "Cross-renderer BRDF parity and mismatch lobe attribution" )
		.also( "OrraMetal/Engine/Shaders/OrraShaderExchange.h" )
		.config<Config>()
		.input<Reference>()
		.input( "candidate", Candidate{} )
		.limit( "material.baseColor", 0., 1. )
		.limit( "material.metallic", 0., 1. )
		.limit( "material.roughness", 0., 1. )
		.limit( "material.coatWeight", 0., 1. )
		.limit( "material.coatRoughness", 0., 1. )
		.limit( "material.sheenWeight", 0., 1. )
		.limit( "material.sheenRoughness", 0., 1. )
		.limit( "material.thinFilmThicknessNm", 0., 2000. )
		.limit( "material.thinFilmIor", 1., 3. )
		.limit( "material.subsurfaceWeight", 0., 1. )
		.limit( "candidate.material.baseColor", 0., 1. )
		.limit( "candidate.material.metallic", 0., 1. )
		.limit( "candidate.material.roughness", 0., 1. )
		.limit( "candidate.material.coatWeight", 0., 1. )
		.limit( "candidate.material.coatRoughness", 0., 1. )
		.limit( "candidate.material.sheenWeight", 0., 1. )
		.limit( "candidate.material.sheenRoughness", 0., 1. )
		.limit( "candidate.material.thinFilmThicknessNm", 0., 2000. )
		.limit( "candidate.material.thinFilmIor", 1., 3. )
		.limit( "candidate.material.subsurfaceWeight", 0., 1. )
		.answer( []( const Reference& reference, const Candidate& candidate, const Config& config ) {
			return parityOf( CrossDccParityHarness::comparePair( reference.backend, paramsOf( reference.material ),
																  candidate.backend, paramsOf( candidate.material ), config ) );
		} )
		.sweep( "candidate.material.roughness", .05, 1. );

	bind.at( header, "Four-renderer parity matrix and white furnace", "Four-way" )
		.also( "OrraMetal/Engine/Shaders/OrraShaderExchange.h" )
		.config<Config>()
		.input<Lobes>()
		.limit( "baseColor", 0., 1. )
		.limit( "metallic", 0., 1. )
		.limit( "roughness", 0., 1. )
		.limit( "coatWeight", 0., 1. )
		.limit( "coatRoughness", 0., 1. )
		.limit( "sheenWeight", 0., 1. )
		.limit( "sheenRoughness", 0., 1. )
		.limit( "thinFilmThicknessNm", 0., 2000. )
		.limit( "thinFilmIor", 1., 3. )
		.limit( "subsurfaceWeight", 0., 1. )
		.answer( []( const Lobes& in, const Config& config ) {
			CanonicalShaderGraph graph;
			graph.params = paramsOf( in );
			const CrossDccParityReport told = CrossDccParityHarness::evaluateFourWayUnified( graph, config );
			FourWay out{ told.allPassed,		   told.whiteFurnaceBlender, told.whiteFurnaceMaya, told.whiteFurnaceOrraMetal,
						 told.whiteFurnaceUe5Hlsl, told.overallDominantLobe, {} };
			for ( const PairwiseParityMetrics& each : told.pairs )
				out.pairs.push_back( { each.backendA, each.backendB, each.passedThresholds, each.dominantMismatchLobe,
									   each.rmsCombined, each.meanCiede2000, each.ssim, each.whiteFurnaceDelta } );
			return out;
		} )
		.sweep( "roughness", .02, 1. );
} };

} // namespace
