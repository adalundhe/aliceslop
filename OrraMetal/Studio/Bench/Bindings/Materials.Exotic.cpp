// Materials: colour that comes from structure, light that comes from inside, old film and other eyes.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Materials/Exotic/ExoticMaterialsAndSpecialtyColor.hpp"

#include <array>
#include <cmath>
#include <numbers>

using namespace engine::materials::exotic;
using orra::bench::Picture;

namespace {

constexpr float radians = std::numbers::pi_v<float> / 180.f;

// The engine's catalogue, in its order.
enum class Exotic : uint32_t {
	MorphoButterfly, JewelScarab, CompactDisc, Dvd, PreciousOpal, ThermochromicCholesteric, PearlescentCarPaint,
	GlassBeadRetroreflector, CornerCubeRetroreflector, UvFluorescentMineral, StrontiumAluminatePhosphor,
	LuciferinBioluminescent, Diamond, Emerald, Ruby, Sapphire, AnisotropicVelvet, AnisotropicSilk, BrushedMetal,
	HolographicFoil
};

// Both directions lie in one plane with the normal, which is at 0.
struct Lit {
	Exotic material = Exotic::CompactDisc;
	float viewAngleDeg = 20.f, lightAngleDeg = -35.f, azimuthDeg = 0.f;
	float temperatureC = 28.f, darkSeconds = 0.f;
	float uvIrradiance = 0.f, blueIrradiance = 0.f, luciferin01 = 1.f, oxygen01 = 1.f;
	simd_float2 uvMm{ 1.37f, 2.91f };
};
struct View {
	float exposure = 1.f;
};

[[nodiscard]] ExoticF4 direction( float angleDeg, float azimuthDeg, float w ) {
	const float sine = std::sin( angleDeg * radians );
	return { sine * std::cos( azimuthDeg * radians ), sine * std::sin( azimuthDeg * radians ), std::cos( angleDeg * radians ), w };
}

// ExoticMaterialEval and the white furnace, by what their parts are.
struct Seen {
	simd_float3 brdfRgb{}, emissiveRgb{};
	float energyBound = 0.f, peakLambdaNm = 0.f, retroPeak = 0.f, dispersionSpreadNm = 0.f, topFresnel = 0.f;
	float directionalAlbedoMax = 0.f;
	// The same for every angle of view across and every angle of light down, from -85 to 85 degrees.
	Picture brdfByAngles;
};

// --- Film --------------------------------------------------------------------------------------------

struct Shot {
	HistoricalFilmProcess process = kFilmProcessKodachrome64;
	FilmLensFilter lensFilter = kLensFilterNone;
	simd_float3 sceneRgb{ .18f, .18f, .18f };
	float nirRadiance = .25f, exposureEv = 0.f, contrastScale = 1.f, grainAmount01 = 0.f;
	uint32_t seed = 7;
};
struct Developed {
	simd_float3 filmRgb{};
	float density = 0.f, nirResponse = 0.f, cyanDyeDensity = 0.f, grainDelta = 0.f;
	Picture hueByExposure;
};

[[nodiscard]] HistoricalFilmParams filmOf( const Shot& in ) {
	HistoricalFilmParams out = [&] {
		switch ( in.process ) {
			case kFilmProcessTechnicolor3Strip:
				return makeTechnicolor3StripParams();
			case kFilmProcessKodachrome64:
				return makeKodachrome64Params();
			case kFilmProcessKodakTriX400:
				return makeKodakTriX400Params();
			case kFilmProcessKodakAerochromeIr:
				return makeKodakAerochromeIrParams();
			case kFilmProcessCyanotype:
				return makeCyanotypeParams();
			case kFilmProcessAutochrome:
				return makeAutochromeParams();
			case kFilmProcessWetPlateCollodion:
				return makeWetPlateCollodionParams();
			default:
				return makeDisabledFilmParams();
		}
	}();
	if ( in.lensFilter != kLensFilterNone )
		out.lensFilter = in.lensFilter;
	out.enableGrain = in.grainAmount01 > 0.f;
	out.exposureContrastGrain.y *= in.contrastScale;
	out.exposureContrastGrain.z = in.grainAmount01;
	out.seed = in.seed;
	return out;
}

// A row of hues, full and even, for a chart of colours.
[[nodiscard]] simd_float3 hue( float turn ) {
	const auto channel = [&]( float at ) {
		const float away = std::fabs( std::remainder( turn - at, 1.f ) ) * 6.f;
		return std::clamp( 2.f - away, 0.f, 1.f );
	};
	return { channel( 0.f ), channel( 1.f / 3.f ), channel( 2.f / 3.f ) };
}

// --- Eyes --------------------------------------------------------------------------------------------

struct Eye {
	simd_float3 colorRgb{ .72f, .12f, .08f };
	CvdDeficiencyType deficiency = kCvdDeuteranopia;
	CvdAccessibilityMode mode = kCvdModeDaltonize;
	float severity01 = 1.f;
};
struct Perceived {
	simd_float3 shownRgb{}, simulatedRgb{};
	float luma = 0.f, shift = 0.f;
	// Hues across, and from white at the top to black at the bottom: as it is shown, and as that eye sees it.
	Picture shownChart, simulatedChart;
};

const orra::bench::Bound exotic{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/Materials/Exotic/ExoticMaterialsAndSpecialtyColor.hpp";
	bind.at( header, "Structural colour, retroreflection and luminescence by angle" )
		.config<ExoticMaterialsAndSpecialtyColorConfig>()
		.input<Lit>()
		.input<View>()
		.limit( "viewAngleDeg", -85., 85. )
		.limit( "lightAngleDeg", -85., 85. )
		.limit( "azimuthDeg", 0., 180. )
		.limit( "temperatureC", -40., 120. )
		.limit( "darkSeconds", 0., 7200. )
		.limit( "uvIrradiance", 0., 10. )
		.limit( "blueIrradiance", 0., 10. )
		.limit( "exposure", 0., 100. )
		.answer( []( const Lit& in, const View& shown, const ExoticMaterialsAndSpecialtyColorConfig& config ) {
			const auto catalog = buildCanonicalExoticMaterialCatalog();
			const auto sampleAt = [&]( float view, float light ) {
				ExoticMaterialSampleInput out{};
				out.viewDirAndTempC = direction( view, in.azimuthDeg, in.temperatureC );
				out.lightDirAndTimeSec = direction( light, in.azimuthDeg, in.darkSeconds );
				out.uvAndExcitation = { in.uvMm.x, in.uvMm.y, in.uvIrradiance, in.luciferin01 };
				out.materialIndex = uint32_t( in.material );
				out.oxygenConc = in.oxygen01;
				out.blueIrradiance = in.blueIrradiance;
				return out;
			};
			constexpr uint32_t side = 48;
			std::vector<ExoticMaterialSampleInput> asked{ sampleAt( in.viewAngleDeg, in.lightAngleDeg ) };
			for ( uint32_t y = 0; y < side; ++y )
				for ( uint32_t x = 0; x < side; ++x )
					asked.push_back( sampleAt( -85.f + 170.f * ( float( x ) + .5f ) / side, -85.f + 170.f * ( float( y ) + .5f ) / side ) );
			std::vector<ExoticMaterialEval> told( asked.size() );
			evaluateExoticMaterialBatchCpu( catalog, asked, told, config, 1u );
			const ExoticMaterialEval& one = told.front();
			Seen out;
			out.brdfRgb = one.brdfAndEnergyBound.xyz;
			out.energyBound = one.brdfAndEnergyBound.w;
			out.emissiveRgb = one.emissiveAndPeakLambda.xyz;
			out.peakLambdaNm = one.emissiveAndPeakLambda.w;
			out.retroPeak = one.diagnostics.x;
			out.dispersionSpreadNm = one.diagnostics.y;
			out.topFresnel = one.diagnostics.z;
			ExoticWhiteFurnaceQuery furnace{};
			furnace.materialIndex = uint32_t( in.material );
			furnace.sampleCount = config.whiteFurnaceSamples;
			furnace.cosThetaV = std::cos( in.viewAngleDeg * radians );
			furnace.temperatureC = in.temperatureC;
			furnace.uvAndPad = { in.uvMm.x, in.uvMm.y, 0.f, 0.f };
			ExoticWhiteFurnaceResult gathered{};
			evaluateWhiteFurnaceBatchCpu( catalog, std::span( &furnace, 1 ), std::span( &gathered, 1 ), config, 1u );
			out.directionalAlbedoMax = gathered.directionalAlbedoAndMax.w;
			out.brdfByAngles.width = out.brdfByAngles.height = side;
			for ( size_t i = 1; i < told.size(); ++i )
				out.brdfByAngles.pixels.push_back( simd_make_float4( told[i].brdfAndEnergyBound.xyz * shown.exposure, 1.f ) );
			return out;
		} )
		.sweep( "viewAngleDeg", -80., 80. );

	bind.at( header, "Film emulsion density and colour by exposure", "Film" )
		.config<ExoticMaterialsAndSpecialtyColorConfig>()
		.input<Shot>()
		.limit( "sceneRgb", 0., 16. )
		.limit( "nirRadiance", 0., 16. )
		.limit( "exposureEv", -10., 10. )
		.limit( "contrastScale", .25, 4. )
		.answer( []( const Shot& in, const ExoticMaterialsAndSpecialtyColorConfig& config ) {
			const HistoricalFilmParams film = filmOf( in );
			constexpr uint32_t side = 64;
			std::vector<FilmSampleInput> asked{ { simd_make_float4( in.sceneRgb, in.nirRadiance ), { .5f, .5f, in.exposureEv, 0.f } } };
			for ( uint32_t y = 0; y < side; ++y )
				for ( uint32_t x = 0; x < side; ++x ) {
					const float u = ( float( x ) + .5f ) / side, v = ( float( y ) + .5f ) / side;
					// Hues across, from four stops over to six under. Grain is so many to a unit, and here a pixel is a quarter of one.
					asked.push_back( { simd_make_float4( .18f + .62f * hue( u ), in.nirRadiance ),
									   { .25f * float( x ), .25f * float( y ), 4.f - 10.f * v, 0.f } } );
				}
			std::vector<FilmSampleOutput> told( asked.size() );
			evaluateHistoricalFilmBatchCpu( film, asked, told, config, 1u );
			Developed out{ told.front().rgbAndDensity.xyz, told.front().rgbAndDensity.w, told.front().diagnostics.y,
						   told.front().diagnostics.z, told.front().diagnostics.x, {} };
			out.hueByExposure.width = out.hueByExposure.height = side;
			for ( size_t i = 1; i < told.size(); ++i )
				out.hueByExposure.pixels.push_back( simd_make_float4( told[i].rgbAndDensity.xyz, 1.f ) );
			return out;
		} )
		.sweep( "exposureEv", -8., 8. );

	bind.at( header, "Colour-vision deficiency simulation and daltonization", "Colour vision" )
		.config<ExoticMaterialsAndSpecialtyColorConfig>()
		.input<Eye>()
		.limit( "colorRgb", 0., 1. )
		.answer( []( const Eye& in, const ExoticMaterialsAndSpecialtyColorConfig& config ) {
			const CvdAccessibilityParams params =
				makeCvdAccessibilityParams( in.deficiency, in.mode, in.severity01, config.defaultDaltonizationStrength,
											config.cvdPreserveLuminance, config.cvdGamutClampMax );
			constexpr uint32_t side = 64;
			std::vector<ExoticF4> asked{ simd_make_float4( in.colorRgb, 1.f ) };
			for ( uint32_t y = 0; y < side; ++y )
				for ( uint32_t x = 0; x < side; ++x ) {
					const float down = 2.f * ( float( y ) + .5f ) / side;
					const simd_float3 full = hue( ( float( x ) + .5f ) / side );
					const simd_float3 color = down < 1.f ? simd_mix( simd_float3{ 1.f, 1.f, 1.f }, full, simd_float3{ down, down, down } )
														 : full * ( 2.f - down );
					asked.push_back( simd_make_float4( color, 1.f ) );
				}
			std::vector<CvdSampleOutput> told( asked.size() );
			evaluateCvdAccessibilityBatchCpu( params, asked, told, config, 1u );
			Perceived out{ told.front().rgbAndLuma.xyz, told.front().simulatedRgbAndError.xyz, told.front().rgbAndLuma.w,
						   told.front().simulatedRgbAndError.w, {}, {} };
			out.shownChart.width = out.shownChart.height = out.simulatedChart.width = out.simulatedChart.height = side;
			for ( size_t i = 1; i < told.size(); ++i ) {
				out.shownChart.pixels.push_back( simd_make_float4( told[i].rgbAndLuma.xyz, 1.f ) );
				out.simulatedChart.pixels.push_back( simd_make_float4( told[i].simulatedRgbAndError.xyz, 1.f ) );
			}
			return out;
		} )
		.sweep( "severity01", 0., 1. );
} };

} // namespace
