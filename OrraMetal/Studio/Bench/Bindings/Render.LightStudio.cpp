// Render: lights as a gaffer knows them, by their spectrum, their flicker and the rig they make together.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Render/Lighting/LightStudio.hpp"

using namespace engine::render::lighting;
namespace fields = engine::core::fields;

namespace {

// A stain half a day old under a street lamp.
struct Stain {
	StudioIlluminantPreset illuminant = StudioIlluminantPreset::HighPressureSodium;
	IlluminantStainMaterialKind surface = IlluminantStainMaterialKind::AgedOxidizedBlood;
	float ageSec = 43200.f, thicknessNm = 420.f, cosTheta = .85f;
};

// What is seen of it, and the two spectra that make it.
struct Seen : IlluminantStainResponse {
	std::array<float, engine::color::kSpectralBins81> illuminantSpd{}, reflectance01{};
};

struct Rig {
	LightingPreset preset = LightingPreset::CaravaggioChiaroscuro;
};

// Where the light is measured.
struct Subject {
	simd_float3 subjectCm{ 0.f, 0.f, 145.f };
};

struct Lamp {
	std::string name;
	StudioLightType type{};
	simd_float3 positionCm{}, direction{}, colorRgb{};
	float photometricValue = 0.f;
	PhotometricUnit unit{};
	float kelvin = 0.f;
	FlickerWaveform flicker{};
};

// One light as the field bus hears of it at the subject.
struct Arriving {
	float intensityLux = 0.f, cctKelvin = 0.f, tintDuv = 0.f;
	simd_float3 toLightDir{};
	bool dominant = false, castsShadows = false;
};

struct Lit {
	uint32_t lightCount = 0, illuminantCount = 0;
	float exposureEv100 = 0.f, ambientNits = 0.f, sunElevationDeg = 0.f, moonElevationDeg = 0.f;
	Arriving key;
	std::vector<Lamp> lamps;
	std::vector<Arriving> illuminants;
};

[[nodiscard]] Arriving arriving( const fields::SpectralIlluminantSample& sample ) {
	return { sample.intensityLux,
			 sample.cctKelvin,
			 sample.tintDuv,
			 { sample.dirX, sample.dirY, sample.dirZ },
			 ( sample.flags & fields::kIlluminantFlagDominant ) != 0u,
			 ( sample.flags & fields::kIlluminantFlagCastsShadows ) != 0u };
}

const orra::bench::Bound studio{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Render/Lighting/LightStudio.hpp", "Stain colour and metamerism under an illuminant SPD" )
		.config<LightStudioConfig>()
		.input<Stain>()
		.limit( "ageSec", 0., 2.6e6 )
		.limit( "thicknessNm", 1., 1200. )
		.limit( "cosTheta", .05, 1. )
		.make( []( const LightStudioConfig& config ) { return LightStudio( config ); } )
		.answer( []( const LightStudio& made, const LightStudioConfig& config, const Stain& in ) {
			return Seen{ made.stainResponse( in.illuminant, in.surface, in.ageSec, in.thicknessNm, in.cosTheta ),
						 evaluateStudioIlluminantSpd81( in.illuminant ),
						 studio_spectral_detail::buildStainReflectance81( in.surface, in.ageSec, in.thicknessNm, in.cosTheta,
																		  config.stainAbsorption ) };
		} )
		.line( "illuminantSpd", "wavelengthNm", 380., 780. )
		.line( "reflectance01", "wavelengthNm", 380., 780. )
		.sweep( "ageSec", 60., 2.6e6 );

	bind.at( "OrraMetal/Engine/Render/Lighting/LightStudio.hpp", "Cinematic lighting rig and illuminance at the subject", "Rig" )
		.also( "OrraMetal/Engine/Core/PhysicalFieldBus.hpp" )
		.config<LightStudioConfig>()
		.input<Rig>()
		.input<Subject>()
		.limit( "subjectCm", -500., 500. )
		.make( []( const LightStudioConfig& config, const Rig& in ) {
			LightStudio made( config );
			made.applyPreset( in.preset );
			return made;
		} )
		.answer( []( const LightStudio& made, const Subject& in ) {
			Lit out;
			fields::SpectralIlluminantPort port;
			port.configure( true );
			out.lightCount = uint32_t( made.lightCount() );
			out.illuminantCount = made.publishToSpectralIlluminantPort( port, in.subjectCm );
			out.exposureEv100 = made.exposureEv100();
			out.ambientNits = made.ambientNits();
			out.sunElevationDeg = made.sky().sunElevationDeg;
			out.moonElevationDeg = made.sky().moonElevationDeg;
			out.key = arriving( port.dominantIlluminant() );
			for ( uint32_t i = 0; i < out.lightCount; ++i ) {
				const StudioLightDesc& light = *made.get( StudioLightHandle{ i } );
				out.lamps.push_back( { light.name, light.type, light.positionCm, light.direction, light.resolvedLinearColor(),
									   light.photometricValue, light.unit, light.kelvin, light.flicker } );
			}
			for ( const fields::SpectralIlluminantSample& sample : port.activeIlluminants() )
				out.illuminants.push_back( arriving( sample ) );
			return out;
		} )
		.sweep( "subjectCm.x", -300., 300. );
} };

} // namespace
