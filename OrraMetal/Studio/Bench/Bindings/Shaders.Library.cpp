// Shaders: the sixty-four canonical cartridges, by the engine's CPU twin of their kernel.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Shaders/OrraCanonicalShaderLibrary.hpp"

#include <cmath>
#include <numbers>
#include <string>
#include <vector>

using namespace engine::shaders;
using orra::bench::Picture;

namespace {

constexpr float radians = std::numbers::pi_v<float> / 180.f;

// A direction in a plane with the normal, which is at 0, turned about it by the azimuth.
[[nodiscard]] ShF4 direction( float angleDeg, float azimuthDeg, float w ) {
	const float sine = std::sin( angleDeg * radians );
	return { sine * std::cos( azimuthDeg * radians ), sine * std::sin( azimuthDeg * radians ), std::cos( angleDeg * radians ), w };
}

struct Which {
	CanonicalCartridgeId cartridge = kCartridgeAiryThinFilmIridescence;
	// How bright the picture is made.
	float exposure = 1.f;
};

// A CartridgeEvalInput, by what its parts are. The temperature, time, wetness and decay are the engine test's.
struct Lit {
	float viewAngleDeg = 30.f, lightAngleDeg = -30.f, azimuthDeg = 0.f;
	float surfaceTempK = 315.f, timeSec = 1.25f, wetness01 = .5f, decayProgress01 = .6f, thicknessOrDepthM = .05f;
	simd_float2 uv{ .42f, .73f };
};

[[nodiscard]] CartridgeEvalInput inputOf( const Lit& in, float viewAngleDeg, float lightAngleDeg, uint32_t index ) {
	CartridgeEvalInput out{};
	out.viewDirAndTempK = direction( viewAngleDeg, in.azimuthDeg, in.surfaceTempK );
	out.lightDirAndTimeSec = direction( lightAngleDeg, in.azimuthDeg, in.timeSec );
	out.uvAndWetDecay = { in.uv.x, in.uv.y, in.wetness01, in.decayProgress01 };
	out.cartridgeIndex = index;
	out.thicknessOrDepthM = in.thicknessOrDepthM;
	return out;
}

// What the catalogue says of a cartridge.
struct Entry {
	std::string uniqueKey, displayName;
	CanonicalCartridgeFamily family{};
	CanonicalOpticsMode opticsMode{};
	uint32_t aluOpsEstimate = 0, registerCountEstimate = 0, sramBytesEstimate = 0;
	int32_t coupledDecayMechanismId = -1;
	std::string mayaOpenPbrMapping, blenderPrincipledMapping, ue5HlslTag;
};

// A CartridgeEvalOutput, its white furnace and its reciprocity, by what their parts are.
struct Seen {
	simd_float3 brdfRgb{}, emissiveRgb{}, normalPerturbed{};
	float energyBound = 0.f, sensorSignal = 0.f, cavityAoOrOpacity01 = 0.f;
	float specWeight = 0.f, sheenCoatWeight = 0.f, spectralPhase = 0.f;
	bool valid = false;
	simd_float3 directionalAlbedo{};
	float directionalAlbedoMax = 0.f, furnaceNonFiniteCount = 0.f;
	float reciprocityMaxDiff = 0.f;
};

struct Shown : Seen {
	Entry catalogue;
	// The same for every angle of view across and every angle of light down, from -85 to 85 degrees.
	Picture brdfByAngles;
};

[[nodiscard]] Seen seenOf( const CartridgeEvalOutput& told, const CartridgeWhiteFurnaceResult& furnace,
						   const CartridgeReciprocityResult& swapped ) {
	Seen out;
	out.brdfRgb = told.brdfAndEnergyBound.xyz;
	out.energyBound = told.brdfAndEnergyBound.w;
	out.emissiveRgb = told.emissiveAndSensor.xyz;
	out.sensorSignal = told.emissiveAndSensor.w;
	out.normalPerturbed = told.normalPerturbAndAo.xyz;
	out.cavityAoOrOpacity01 = told.normalPerturbAndAo.w;
	out.specWeight = told.diagnostics.x;
	out.sheenCoatWeight = told.diagnostics.y;
	out.spectralPhase = told.diagnostics.z;
	out.valid = told.diagnostics.w != 0.f;
	out.directionalAlbedo = furnace.directionalAlbedoAndMax.xyz;
	out.directionalAlbedoMax = furnace.directionalAlbedoAndMax.w;
	out.furnaceNonFiniteCount = furnace.stats.w;
	out.reciprocityMaxDiff = swapped.brdfVLAndMaxDiff.w;
	return out;
}

[[nodiscard]] CartridgeWhiteFurnaceQuery furnaceOf( const Lit& in, uint32_t samples ) {
	CartridgeWhiteFurnaceQuery out{};
	out.cartridgeIndex = 0;
	out.sampleCount = samples;
	out.cosThetaV = std::cos( in.viewAngleDeg * radians );
	out.tempK = in.surfaceTempK;
	out.uvWetDecayPad = { in.uv.x, in.uv.y, in.wetness01, in.decayProgress01 };
	return out;
}

// --- Two cartridges in one ---------------------------------------------------------------------------

// The engine test's brushed steel going to rust.
struct Blend {
	CanonicalCartridgeId base = kCartridgeBrushedAnisotropicSteel, overlay = kCartridgeRedRustFlakingCurl;
	float blend01 = .45f;
};

// What composition made of the two, and what it then answers.
struct Blended : Seen {
	simd_float3 baseAlbedo{};
	float baseRoughness = 0.f, metallic = 0.f, ior = 0.f, anisotropy = 0.f, coatWeight = 0.f, sheenWeight = 0.f;
	uint32_t featureFlags = 0;
};

const orra::bench::Bound library{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/Shaders/OrraCanonicalShaderLibrary.hpp";
	bind.at( header, "Canonical cartridge BRDF, emission and energy by angle" )
		.config<OrraCanonicalShaderLibraryConfig>()
		.input<Which>()
		.input<Lit>()
		.limit( "viewAngleDeg", -89., 89. )
		.limit( "lightAngleDeg", -89., 89. )
		.limit( "azimuthDeg", 0., 180. )
		.limit( "surfaceTempK", 150., 3000. )
		.limit( "timeSec", 0., 3600. )
		.limit( "thicknessOrDepthM", 0., 100. )
		.limit( "exposure", 0., 100. )
		.answer( []( const Which& which, const Lit& in, const OrraCanonicalShaderLibraryConfig& config ) {
			const CanonicalCartridgeDesc* desc = findCartridgeById( which.cartridge );
			if ( !desc )
				throw std::runtime_error( "There is no cartridge of that number" );
			const CanonicalCartridgeParams params = desc->defaultParams;
			constexpr uint32_t side = 40;
			std::vector<CartridgeEvalInput> asked{ inputOf( in, in.viewAngleDeg, in.lightAngleDeg, 0 ) };
			for ( uint32_t y = 0; y < side; ++y )
				for ( uint32_t x = 0; x < side; ++x )
					asked.push_back( inputOf( in, -85.f + 170.f * ( float( x ) + .5f ) / side,
											  -85.f + 170.f * ( float( y ) + .5f ) / side, 0 ) );
			std::vector<CartridgeEvalOutput> told( asked.size() );
			evaluateCartridgeBatchCpu( std::span( &params, 1 ), asked, told );
			Shown out{ seenOf( told.front(), evaluateCartridgeWhiteFurnaceCpu( params, furnaceOf( in, config.whiteFurnaceSamples ) ),
							   evaluateCartridgeReciprocityCpu( params, asked.front() ) ),
					   {}, {} };
			out.catalogue = { desc->uniqueKey, desc->displayName, desc->family, CanonicalOpticsMode( params.opticsMode ),
							  desc->aluOpsEstimate, desc->registerCountEstimate, desc->sramBytesEstimate,
							  desc->coupledDecayMechanismId, desc->mayaOpenPbrMapping, desc->blenderPrincipledMapping,
							  desc->ue5HlslTag };
			out.brdfByAngles.width = out.brdfByAngles.height = side;
			for ( size_t i = 1; i < told.size(); ++i )
				out.brdfByAngles.pixels.push_back( simd_make_float4( told[i].brdfAndEnergyBound.xyz * which.exposure, 1.f ) );
			return out;
		} )
		.sweep( "viewAngleDeg", -85., 85. );

	bind.at( header, "Convex composition of two cartridges and its energy", "Composition" )
		.config<OrraCanonicalShaderLibraryConfig>()
		.input<Blend>()
		.input( Lit{ 35.f, -30.f, 0.f, 310.f, 1.25f, .35f, .45f, .05f, { .37f, .61f } } )
		.limit( "viewAngleDeg", -89., 89. )
		.limit( "lightAngleDeg", -89., 89. )
		.limit( "azimuthDeg", 0., 180. )
		.limit( "surfaceTempK", 150., 3000. )
		.limit( "timeSec", 0., 3600. )
		.limit( "thicknessOrDepthM", 0., 100. )
		.answer( []( const Blend& in, const Lit& lit, const OrraCanonicalShaderLibraryConfig& config ) {
			const CanonicalCartridgeDesc* base = findCartridgeById( in.base );
			const CanonicalCartridgeDesc* overlay = findCartridgeById( in.overlay );
			if ( !base || !overlay )
				throw std::runtime_error( "There is no cartridge of that number" );
			const CanonicalCartridgeParams params = composeCartridges( base->defaultParams, overlay->defaultParams, in.blend01 );
			const CartridgeEvalInput asked = inputOf( lit, lit.viewAngleDeg, lit.lightAngleDeg, 0 );
			Blended out{ seenOf( evaluateCartridgeCpu( params, asked ),
								 evaluateCartridgeWhiteFurnaceCpu( params, furnaceOf( lit, config.whiteFurnaceSamples ) ),
								 evaluateCartridgeReciprocityCpu( params, asked ) ),
						 {} };
			out.baseAlbedo = params.baseAlbedoAndRoughness.xyz;
			out.baseRoughness = params.baseAlbedoAndRoughness.w;
			out.metallic = params.metalIorAnisoRot.x;
			out.ior = params.metalIorAnisoRot.y;
			out.anisotropy = params.metalIorAnisoRot.z;
			out.coatWeight = params.coatColorAndWeight.w;
			out.sheenWeight = params.sheenColorAndWeight.w;
			out.featureFlags = params.featureFlags;
			return out;
		} )
		.sweep( "blend01", 0., 1. );
} };

} // namespace
