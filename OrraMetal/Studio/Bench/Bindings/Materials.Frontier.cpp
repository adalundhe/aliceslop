// Materials: surfaces that remember what was done to them.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Materials/Frontier/ThermomechanicalPhase.hpp"

using namespace engine::materials::frontier;

namespace {

enum class Substance { ForgedSteel, WetStone, Timber };

// ThermoEnvForcing, by what its parts are.
struct Forcing {
	Substance material = Substance::ForgedSteel;
	float ambientTempK = 293.15f, externalHeatFluxWm2 = 0.f;
	float rainFluxKgM2S = 0.f, quenchWaterKgM2S = 0.f;
	float convCoeffWm2K = 15.f, ndotv = 1.f;
};

struct Element {
	ThermoMaterialDesc material{};
	ThermoPhaseState state{};
	ThermoCoupledOutput out{};
};

// The state as the engine unpacks it, and what it hands to the systems that read it.
struct Surface {
	float temperatureK = 0.f, oxideNm = 0.f, quenchHardness01 = 0.f, stress01 = 0.f;
	float wetness01 = 0.f, frostMm = 0.f, char01 = 0.f;
	float yieldStressPa = 0.f, dynamicFriction = 0.f, brittleness01 = 0.f;
	float steamFluxKgM2S = 0.f, smokeFluxKgM2S = 0.f, heatReleaseWm2 = 0.f;
	simd_float3 thinFilmRgb{}, emissiveRgb{};
};

const orra::bench::Bound materials{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Materials/Frontier/ThermomechanicalPhase.hpp",
			 "Heating, oxide temper colours and martensitic quench" )
		.config<ThermomechanicalPhaseConfig>()
		.input<Forcing>()
		.limit( "externalHeatFluxWm2", 0., 1.e6 )
		.limit( "quenchWaterKgM2S", 0., 10. )
		.make( []( const ThermomechanicalPhaseConfig& config, const Forcing& in ) {
			Element made;
			made.material = in.material == Substance::ForgedSteel ? makeForgedSteelThermoDesc( config )
							: in.material == Substance::WetStone  ? makeWetStoneThermoDesc( config )
																  : makeTimberThermoDesc( config );
			made.state = packThermoPhaseState( in.ambientTempK, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f );
			return made;
		} )
		.step( []( Element& element, const Forcing& in, const ThermomechanicalPhaseConfig& config, float dt ) {
			const ThermoEnvForcing forcing{
				{ in.ambientTempK, in.externalHeatFluxWm2, in.rainFluxKgM2S, in.quenchWaterKgM2S },
				{ in.convCoeffWm2K, in.ndotv, 0.f, dt } };
			element.out = stepThermoPhaseElement( element.state, element.material, forcing, config.globalDtScale,
												  config.blackbodyRadianceScale );
		} )
		.answer( []( const Element& element ) {
			const ThermoPhaseState& state = element.state;
			const ThermoCoupledOutput& out = element.out;
			return Surface{ unpackTemperatureK( state ),
							unpackOxideNm( state ),
							unpackQuenchHardness01( state ),
							unpackStress01( state ),
							unpackWetness01( state ),
							unpackFrostMm( state ),
							unpackChar01( state ),
							out.yieldFricBritCond.x,
							out.yieldFricBritCond.y,
							out.yieldFricBritCond.z,
							out.steamSmokeHeatTemp.x,
							out.steamSmokeHeatTemp.y,
							out.steamSmokeHeatTemp.z,
							out.thinFilmF0AndRoughness.xyz,
							out.emissiveAndAlbedoScale.xyz };
		} )
		// The engine's own test: a forge until the steel is past 1200 K, then four seconds of water.
		.over( "externalHeatFluxWm2", { { 0., 6.5e5 }, { 23., 6.5e5 }, { 23., 0. } } )
		.over( "quenchWaterKgM2S", { { 23., 0. }, { 23., 2.5 } } )
		.over( "convCoeffWm2K", { { 23., 15. }, { 23., 80. } } )
		.during( 30., 30. );
} };

} // namespace
