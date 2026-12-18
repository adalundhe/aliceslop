// Color: light by its wavelengths.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Color/SpectralEngine.hpp"

using namespace engine::color;

namespace {

// The pigment the engine lifts to a spectrum, and the light it is seen under.
struct Swatch {
	simd_float3 albedoRgb{ .8f, .2f, .1f };
	IlluminantId illuminant = kIlluminantPlanckBlackbody;
	float blackbodyKelvin = 2856.f;
	uint32_t bounceCount = 1;
};

struct Seen {
	SpectrumCoeffs coeffs{};
	std::array<float, kSpectralBins81> reflectance01{}, illuminantSpd{};
	simd_float3 xyz{}, rgb{};
	simd_float2 illuminantXy{};
};

const orra::bench::Bound color{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Color/SpectralEngine.hpp", "RGB-to-spectrum uplift and relighting by illuminant SPD" )
		.config<SpectralEngineConfig>()
		.input<Swatch>()
		.limit( "albedoRgb", 0., 1. )
		.limit( "blackbodyKelvin", 1000., 12000. )
		.limit( "bounceCount", 1, 16 )
		.make( []( const SpectralEngineConfig& config ) {
			SpectralEngineCpu made;
			made.initialize( config, config.defaultUpliftSpace );
			return made;
		} )
		.answer( []( const SpectralEngineCpu& engine, const SpectralEngineConfig& config, const Swatch& in ) {
			Seen out;
			out.coeffs = engine.upliftRgb( in.albedoRgb );
			for ( uint32_t i = 0; i < kSpectralBins81; ++i ) {
				const float lambdaNm = 380.f + 5.f * float( i );
				out.reflectance01[i] = evalSigmoidReflectance( out.coeffs, lambdaNm );
				out.illuminantSpd[i] = sampleIlluminantSpd81( engine.spdTables(), in.illuminant, lambdaNm, in.blackbodyKelvin );
			}
			FluorescentMaterial pigment{};
			pigment.baseReflectance = out.coeffs;
			out.xyz = engine.evalMaterialXyz( pigment, in.bounceCount, in.illuminant, in.blackbodyKelvin );
			out.rgb = colorMulMat3Vec( colorSpaceXyzToRgbMatrix( config.defaultUpliftSpace ), out.xyz );
			out.illuminantXy = engine.illuminantChromaticityXy( in.illuminant, in.blackbodyKelvin );
			return out;
		} )
		.line( "reflectance01", "wavelengthNm", 380., 780. )
		.line( "illuminantSpd", "wavelengthNm", 380., 780. )
		.sweep( "blackbodyKelvin", 1500., 10000. );
} };

} // namespace
