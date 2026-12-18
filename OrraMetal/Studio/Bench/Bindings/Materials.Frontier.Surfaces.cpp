// Materials: what a surface is made of below what can be seen, and how that is measured.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Materials/Frontier/InverseBrdfFitter.hpp"
#include "Engine/Materials/Frontier/ProceduralMicrostructure.hpp"
#include "Engine/Materials/Frontier/StratifiedInterior.hpp"

#include <numbers>

using namespace engine::materials::frontier;
using orra::bench::Picture;

namespace {

constexpr float radians = std::numbers::pi_v<float> / 180.f;

// --- Microstructure ----------------------------------------------------------------------------------

enum class Micro { SilkBrocade, OakWood, DamascusSteel, BrushedMetal, QuartzStone, OrganicDermal };

struct Close {
	Micro material = Micro::SilkBrocade;
	float pixelFootprintMm = .04f;
	simd_float2 uvMm{ .11f, .07f };
	simd_float3 halfVec{ .04f, -.03f, .9987f };
};

// MicrostructureEval, by what its parts are, and a patch of 64 pixels a side at the same footprint.
struct Seen {
	simd_float3 normal{}, albedoTint{};
	float heightMm = 0.f, sheen01 = 0.f, roughnessX = 0.f, roughnessY = 0.f, glintDensity01 = 0.f, energyScale = 0.f;
	Picture albedoPatch, normalPatch;
};

[[nodiscard]] MicrostructureDesc descOf( Micro material, const ProceduralMicrostructureConfig& config ) {
	switch ( material ) {
		case Micro::OakWood:
			return makeOakWoodMicrostructure( config );
		case Micro::DamascusSteel:
			return makeDamascusSteelMicrostructure( config );
		case Micro::BrushedMetal:
			return makeBrushedMetalMicrostructure( config );
		case Micro::QuartzStone:
			return makeQuartzStoneMicrostructure( config );
		case Micro::OrganicDermal:
			return makeOrganicDermalMicrostructure( config );
		default:
			return makeSilkBrocadeMicrostructure( config );
	}
}

// --- Strata ------------------------------------------------------------------------------------------

enum class Wall { MasonryWall, RustedSteel, CharredTimber };

[[nodiscard]] StratifiedMaterialProfile profileOf( Wall wall, const StratifiedInteriorConfig& config ) {
	return wall == Wall::RustedSteel	 ? makeRustedSteelStratifiedProfile( config )
		   : wall == Wall::CharredTimber ? makeCharredTimberStratifiedProfile( config )
										 : makeMasonryWallStratifiedProfile( config );
}

struct Cut {
	Wall profile = Wall::MasonryWall;
	float depthMm = 5.f, scratchExtraDepthMm = 0.f;
	float exposureTimeSec = 600.f, rainFlux = .8f;
	simd_float3 posMm{ 10.f, 20.f, 30.f };
};

// StratifiedInteriorEval, by what its parts are.
struct Interior {
	simd_float3 albedoRgb{};
	float roughness = 0.f, f0 = 0.f, metallic01 = 0.f, washburnSaturation01 = 0.f;
	float dominantStratum = 0.f, fractureToughnessJM2 = 0.f, acousticImpedanceMRayl = 0.f;
	float porosity01 = 0.f, effectiveDepthMm = 0.f;
};

[[nodiscard]] Interior interiorOf( const StratifiedInteriorEval& eval ) {
	return { eval.albedoAndRoughness.xyz,  eval.albedoAndRoughness.w, eval.f0MetalSatStratum.x,
			 eval.f0MetalSatStratum.y,	   eval.f0MetalSatStratum.z,  eval.f0MetalSatStratum.w,
			 eval.mechAcousticParams.x,	   eval.mechAcousticParams.y, eval.mechAcousticParams.z,
			 eval.mechAcousticParams.w };
}

// A StratifiedSeepageDecayQuery, by what its parts are.
struct Soak {
	Wall profile = Wall::MasonryWall;
	engine::physics::thermo::LiquidSpeciesKind liquid = engine::physics::thermo::kLiquidSpeciesSeawaterBrine;
	float depthMm = .2f, wetContactTimeSec = 300.f, dryingTimeSec = 1800.f, liquidAgeSec = 2100.f;
	float ambientTempC = 22.f, relativeHumidity01 = .35f, windSpeedMps = 3.f;
	float grainAlign01 = .5f, anisotropyRatio = 1.f, supplyFlux = .6f;
	simd_float3 posMm{ 10.f, 12.f, 5.f };
};

struct Soaked : Interior {
	float wetFrontDepthMm = 0.f, dryRetreatDepthMm = 0.f, efflorescence01 = 0.f, stainFrontDepthMm = 0.f;
};

// --- Measured reflectance ----------------------------------------------------------------------------

// A FittedOrraMaterial as somebody would write one: the ceramic under lacquer of the engine's own test.
struct Coated {
	simd_float3 baseColor{ .68f, .24f, .16f }, f0{ .04f, .04f, .04f };
	float roughnessX = .56f, roughnessY = .56f, metallic01 = 0.f;
	float clearcoat01 = .85f, clearcoatRoughness = .08f, thinFilmNm = 0.f, sheen01 = 0.f, sheenRoughness = .35f;
};

[[nodiscard]] FittedOrraMaterial materialOf( const Coated& in ) {
	FittedOrraMaterial out{};
	for ( int i = 0; i < 3; ++i ) {
		out.baseColor[i] = in.baseColor[i];
		out.f0[i] = in.f0[i];
	}
	out.roughnessX = in.roughnessX;
	out.roughnessY = in.roughnessY;
	out.metallic = in.metallic01;
	out.clearcoat = in.clearcoat01;
	out.clearcoatRoughness = in.clearcoatRoughness;
	out.thinFilmNm = in.thinFilmNm;
	out.sheen = in.sheen01;
	out.sheenRoughness = in.sheenRoughness;
	return out;
}

struct Slice {
	uint32_t thetaHCount = 10, phiHCount = 3, thetaDCount = 6, phiDCount = 3;
};

// What the fitter made of the slice, without how long it took.
struct Fitted {
	float rmse = 0.f, maxAbsError = 0.f;
	uint32_t iterations = 0, sampleCount = 0;
	bool energyConserved = false;
	FittedOrraMaterial material{};
};

struct Angles {
	float thetaHDeg = 2.f, phiHDeg = 0.f, thetaDDeg = 30.f, phiDDeg = 90.f;
};
struct Lobes {
	bool aboveHorizon = false;
	simd_float3 brdfRgb{};
	float maxHemisphericalAlbedo = 0.f;
};

const orra::bench::Bound surfaces{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Materials/Frontier/ProceduralMicrostructure.hpp",
			 "Microrelief folded into anisotropic roughness by pixel footprint" )
		.config<ProceduralMicrostructureConfig>()
		.input<Close>()
		.limit( "pixelFootprintMm", .01, 100. )
		.limit( "uvMm", -10., 10. )
		.limit( "halfVec", -1., 1. )
		.answer( []( const Close& in, const ProceduralMicrostructureConfig& config ) {
			const MicrostructureDesc desc = descOf( in.material, config );
			constexpr uint32_t side = 64;
			const FmVec4 half{ in.halfVec.x, in.halfVec.y, in.halfVec.z, 1.f };
			std::vector<MicrostructureSampleInput> asked{ { { in.uvMm.x, in.uvMm.y, in.pixelFootprintMm, 0.f }, half } };
			for ( uint32_t y = 0; y < side; ++y )
				for ( uint32_t x = 0; x < side; ++x )
					asked.push_back( { { in.uvMm.x + float( x ) * in.pixelFootprintMm,
										 in.uvMm.y + float( y ) * in.pixelFootprintMm, in.pixelFootprintMm, 0.f },
									   half } );
			std::vector<MicrostructureEval> told( asked.size() );
			evaluateMicrostructureBatchCpu( std::span( &desc, 1 ), asked, told, config, 1u );
			const MicrostructureEval& one = told.front();
			Seen out{ one.normalAndHeight.xyz,	   one.albedoTintAndSheen.xyz, one.normalAndHeight.w,
					  one.albedoTintAndSheen.w,	   one.roughGlintLodEnergy.x,  one.roughGlintLodEnergy.y,
					  one.roughGlintLodEnergy.z,   one.roughGlintLodEnergy.w,  {}, {} };
			out.albedoPatch.width = out.albedoPatch.height = out.normalPatch.width = out.normalPatch.height = side;
			// A normal map is looked at as its numbers are stored: from -1 to 1 as 0 to 1.
			out.normalPatch.ready = true;
			for ( size_t i = 1; i < told.size(); ++i ) {
				out.albedoPatch.pixels.push_back( simd_make_float4( told[i].albedoTintAndSheen.xyz, 1.f ) );
				out.normalPatch.pixels.push_back( simd_make_float4( told[i].normalAndHeight.xyz * .5f + .5f, 1.f ) );
			}
			return out;
		} )
		.sweep( "pixelFootprintMm", .02, 60. );

	bind.at( "OrraMetal/Engine/Materials/Frontier/StratifiedInterior.hpp",
			 "Strata and capillary moisture by depth of a cut" )
		.config<StratifiedInteriorConfig>()
		.input<Cut>()
		.limit( "depthMm", 0., 500. )
		.limit( "scratchExtraDepthMm", 0., 100. )
		.limit( "exposureTimeSec", 0., 86400. )
		.limit( "rainFlux", 0., 10. )
		.answer( []( const Cut& in, const StratifiedInteriorConfig& config ) {
			const StratifiedMaterialProfile profile = profileOf( in.profile, config );
			const StratifiedSampleInput asked{ simd_make_float4( in.posMm, in.depthMm ),
											   { in.exposureTimeSec, in.rainFlux, 0.f, in.scratchExtraDepthMm } };
			StratifiedInteriorEval told{};
			evaluateStratifiedBatchCpu( std::span( &profile, 1 ), std::span( &asked, 1 ), std::span( &told, 1 ), config, 1u );
			return interiorOf( told );
		} )
		.sweep( "depthMm", 0., 120. );

	bind.at( "OrraMetal/Engine/Materials/Frontier/StratifiedInterior.hpp",
			 "Liquid seepage, drying front and salt efflorescence in strata", "Seepage" )
		.also( "OrraMetal/Engine/Physics/Thermo/LiquidSpecies.hpp" )
		.config<StratifiedInteriorConfig>()
		.input<Soak>()
		.limit( "depthMm", 0., 500. )
		.limit( "wetContactTimeSec", 0., 86400. )
		.limit( "dryingTimeSec", 0., 864000. )
		.limit( "liquidAgeSec", 0., 864000. )
		.limit( "ambientTempC", -40., 120. )
		.limit( "anisotropyRatio", 1., 16. )
		.limit( "supplyFlux", 0., 10. )
		.answer( []( const Soak& in, const StratifiedInteriorConfig& config ) {
			const StratifiedMaterialProfile profile = profileOf( in.profile, config );
			StratifiedSeepageDecayQuery asked{};
			asked.posAndBaseDepthMm = simd_make_float4( in.posMm, in.depthMm );
			asked.wetDryAgeTempC = { in.wetContactTimeSec, in.dryingTimeSec, in.liquidAgeSec, in.ambientTempC };
			asked.rhWindAnisoDir = { in.relativeHumidity01, in.windSpeedMps, in.grainAlign01, in.anisotropyRatio };
			asked.speciesId = uint32_t( in.liquid );
			asked.supplyFlux = in.supplyFlux;
			StratifiedSeepageDecayEval told{};
			evaluateStratifiedSeepageDecayBatchCpu( std::span( &profile, 1 ), {}, std::span( &asked, 1 ), {},
													std::span( &told, 1 ), config, 1u );
			return Soaked{ interiorOf( told.baseEval ), told.seepageMetrics.x, told.seepageMetrics.y, told.seepageMetrics.z,
						   told.seepageMetrics.w };
		} )
		.sweep( "dryingTimeSec", 0., 7200. );

	bind.at( "OrraMetal/Engine/Materials/Frontier/InverseBrdfFitter.hpp", "Material recovery from a measured BRDF slice" )
		.config<InverseBrdfFitterConfig>()
		.input<Coated>()
		.input<Slice>()
		.limit( "baseColor", 0., .98 )
		.limit( "f0", .01, .99 )
		.limit( "roughnessX", .02, 1. )
		.limit( "roughnessY", .02, 1. )
		.limit( "clearcoatRoughness", .02, .6 )
		.limit( "thinFilmNm", 0., 800. )
		.limit( "sheenRoughness", .05, 1. )
		.limit( "thetaHCount", 4, 18 )
		.limit( "phiHCount", 1, 6 )
		.limit( "thetaDCount", 2, 10 )
		.limit( "phiDCount", 1, 6 )
		// The slice is measured off the same material, by the engine's evaluator, as in its own test.
		.answer( []( const Coated& in, const Slice& slice, const InverseBrdfFitterConfig& config ) {
			const FittedOrraMaterial truth = materialOf( in );
			std::vector<RusinkiewiczMeasurement> measured;
			for ( uint32_t h = 0; h < slice.thetaHCount; ++h )
				for ( uint32_t ph = 0; ph < slice.phiHCount; ++ph )
					for ( uint32_t d = 0; d < slice.thetaDCount; ++d )
						for ( uint32_t pd = 0; pd < slice.phiDCount; ++pd ) {
							RusinkiewiczMeasurement each;
							each.thetaH = merlThetaHFromBin( h, slice.thetaHCount );
							each.phiH = merlPhiDFromBin( ph, slice.phiHCount );
							each.thetaD = .04f + merlThetaDFromBin( d, slice.thetaDCount ) * .85f;
							each.phiD = merlPhiDFromBin( pd, slice.phiDCount );
							float wi[3], wo[3], half[3];
							if ( !rusinkiewiczToDirections( each.thetaH, each.phiH, each.thetaD, each.phiD, wi, wo, half ) )
								continue;
							evaluateOrraBrdfRgb( truth, wi, wo, half, each.brdfRgb );
							measured.push_back( each );
						}
			InverseBrdfFitter fitter( config );
			const InverseFitResult fit = fitter.fitMeasurements( measured, 1u );
			return Fitted{ fit.rmse, fit.maxAbsError, fit.iterations, fit.sampleCount, fit.energyConserved, fit.material };
		} )
		.sweep( "clearcoatRoughness", .02, .6 );

	bind.at( "OrraMetal/Engine/Materials/Frontier/InverseBrdfFitter.hpp",
			 "GGX, clearcoat, sheen and thin-film BRDF lobes", "Lobes" )
		.input<Coated>()
		.input<Angles>()
		.limit( "baseColor", 0., .98 )
		.limit( "f0", .01, .99 )
		.limit( "roughnessX", .02, 1. )
		.limit( "roughnessY", .02, 1. )
		.limit( "clearcoatRoughness", .02, .6 )
		.limit( "thinFilmNm", 0., 800. )
		.limit( "sheenRoughness", .05, 1. )
		.limit( "thetaHDeg", 0., 89. )
		.limit( "phiHDeg", 0., 360. )
		.limit( "thetaDDeg", 0., 89. )
		.limit( "phiDDeg", 0., 180. )
		.answer( []( const Coated& in, const Angles& at ) {
			const FittedOrraMaterial material = materialOf( in );
			Lobes out;
			float wi[3], wo[3], half[3], rgb[3]{};
			out.aboveHorizon = rusinkiewiczToDirections( at.thetaHDeg * radians, at.phiHDeg * radians, at.thetaDDeg * radians,
														 at.phiDDeg * radians, wi, wo, half );
			if ( out.aboveHorizon )
				evaluateOrraBrdfRgb( material, wi, wo, half, rgb );
			out.brdfRgb = { rgb[0], rgb[1], rgb[2] };
			out.maxHemisphericalAlbedo = auditHemisphericalAlbedo( material );
			return out;
		} )
		.sweep( "thetaHDeg", 0., 60. );
} };

} // namespace
