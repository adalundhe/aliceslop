// Physics: what a liquid is at a temperature and a pressure, when its vapour turns to mist, and how it thickens and ages.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/Thermo/Condensation.hpp"
#include "Engine/Physics/Thermo/LiquidCondition.hpp"
#include "Engine/Physics/Thermo/LiquidProperties.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.hpp"
#include "Engine/Physics/Thermo/WaterEquation.hpp"

using namespace engine::physics;

namespace {

// --- Ordinary water ----------------------------------------------------------------------------------

// What ordinary::reference takes: liquid water at 0.1 MPa, from 20 K below freezing to 10 K above boiling.
struct Water {
	double kelvin = 293.15;
};

// What the saturation curve and its inverse take.
struct Boil {
	double kelvin = 373.15, absolutePa = 101325.;
};

// --- A liquid of the catalog -------------------------------------------------------------------------

// What thermo::evaluate takes, and the acceleration its capillary length is asked at.
struct Liquid {
	// A place in the config's liquids.
	int liquid = 0;
	double kelvin = 293.15, absolutePa = thermo::atmospherePa, downMps2 = 9.80665;
};

// thermo::Properties without the two it was handed, and with what its methods say.
struct State {
	double densityKgM3 = 0., viscosityPaS = 0., tensionNm = 0., bulkPa = 0., expansionPerK = 0.;
	double cpJkgK = 0., conductivityWmK = 0., boilingK = 0., freezingK = 0., latentJkg = 0., fusionJkg = 0., vaporPa = 0.;
	double refractiveIndex = 0.;
	bool fitted = false, subcooledExtension = false, superheated = false, belowFusion = false;
	double kinematicM2S = 0., diffusivityM2S = 0., prandtl = 0., capillaryLengthM = 0.;
};

// A column of one of them, as deep as it is said to be.
struct Column {
	int liquid = 0;
	double kelvin = 288.15, surfacePa = thermo::atmospherePa, depthM = 12., downMps2 = 9.80665;
};

[[nodiscard]] State stateOf( const thermo::Properties& at, double downMps2 ) {
	return { at.densityKgM3, at.viscosityPaS, at.tensionNm, at.bulkPa, at.expansionPerK, at.cpJkgK, at.conductivityWmK,
			 at.boilingK, at.freezingK, at.latentJkg, at.fusionJkg, at.vaporPa, at.refractiveIndex, at.fitted,
			 at.subcooledExtension, at.superheated(), at.belowFusion(), at.kinematicM2S(), at.diffusivityM2S(), at.prandtl(),
			 at.capillaryLengthM( downMps2 ) };
}

// A species of the other catalog, whose thermal data the engine makes up from its descriptor.
struct Bridged {
	thermo::LiquidSpeciesKind species = thermo::kLiquidSpeciesCrudeMotorOil;
	double kelvin = 293.15, absolutePa = thermo::atmospherePa;
	float shearRatePerS = 0.f, gelFrac01 = 0.f;
	double downMps2 = 9.80665;
};

[[nodiscard]] const thermo::LiquidProfileEntry& chosen( const thermo::LiquidPropertiesConfig& config, int liquid ) {
	if ( liquid < 0 || size_t( liquid ) >= config.profiles.size() )
		throw std::out_of_range( "The config has no liquid at this place" );
	return config.profiles[size_t( liquid )];
}

// --- A vessel's fill ---------------------------------------------------------------------------------

// The six registered fills, a placement nobody assigned, and a fill that is a copy of a registered one.
enum class Vessel { Temperate, Coastal, Distillate, Humectant, LightBath, HeavyBath, Unassigned, Unregistered };

struct Filling {
	Vessel fill = Vessel::Temperate;
	double depthM = 2., downMps2 = 9.80665;
};

struct Filled {
	thermo::Condition condition{};
	thermo::Properties surface{};
	thermo::AtDepth floor{};
};

// --- Mist --------------------------------------------------------------------------------------------

// The guide's steam vent in cold harbour air: what moist::Environment and moist::Exhaust::source take, and
// how far the parcel has been diluted and how much warmer than the air it still is.
struct Vent {
	float tempC = 6.f, relativeHumidity = .85f;
	double waterKg = .35, volumeM3 = 1., ventTempK = 365.;
	double fraction = .25, excessK = 18.;
};

struct Mist {
	double condensedFraction01 = 0.;
	// Water for each kilogram of dry air: at the mouth of the vent, and in the air around it.
	double exhaustRatio = 0., ambientQ = 0.;
};

struct Humid {
	double tempC = 20., volumeM3 = 1.;
};

// --- Species -----------------------------------------------------------------------------------------

struct Sheared {
	thermo::LiquidSpeciesKind species = thermo::kLiquidSpeciesArterialBlood;
	float shearRatePerS = 10.f, gelFrac01 = 0.f, tempC = 25.f;
};

struct Rheology {
	float effectiveViscosityPaS = 0.f, yieldStressPa = 0.f;
	// What the species is registered with.
	float baseViscosityPaS = 0.f, zeroShearViscosityPaS = 0.f, powerLawIndexN = 0.f, relaxationTimeSec = 0.f;
	std::string name;
};

struct Spilled {
	thermo::LiquidSpeciesKind species = thermo::kLiquidSpeciesArterialBlood;
	float ageSec = 900.f, tempC = 25.f, rh01 = .5f, wetness01 = .85f;
	// The shear its viscosity is asked at once it has aged.
	float shearRatePerS = 10.f;
};

// A species of one's own: a built-in one with its flow written anew.
struct Custom {
	thermo::LiquidSpeciesKind base = thermo::kLiquidSpeciesArterialBlood;
	float densityKgM3 = 1060.f, baseViscosityPaS = .0035f, zeroShearViscosityPaS = .056f, yieldStressPa = .004f;
	float powerLawIndexN = .3568f, relaxationTimeSec = 3.313f;
	bool nonNewtonian = true;
	float shearRatePerS = 10.f, tempC = 20.f;
};

struct Registered {
	float effectiveViscosityPaS = 0.f, yieldStressPa = 0.f;
	// What the catalog kept of it, and what the catalog holds now.
	float zeroShearViscosityPaS = 0.f;
	uint32_t speciesId = 0;
	uint64_t count = 0, customCount = 0, residentGpuBytes = 0;
};

const orra::bench::Bound liquids{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/Thermo/WaterEquation.hpp", "Liquid water properties at 0.1 MPa by temperature" )
		.input<Water>()
		.limit( "kelvin", 243.15, 393.15 )
		.answer( []( const Water& in ) { return thermo::ordinary::reference( in.kelvin ); } )
		.answer( "soundMps", []( const Water& in ) { return thermo::ordinary::reference( in.kelvin ).soundMps( in.kelvin ); } )
		.answer( "isothermalPa", []( const Water& in ) { return thermo::ordinary::reference( in.kelvin ).isothermalPa(); } )
		.sweep( "kelvin", 253.15, 383.15 );

	bind.at( "OrraMetal/Engine/Physics/Thermo/WaterEquation.hpp", "Saturation pressure, latent heat and boiling point of water",
			 "Saturation" )
		.input<Boil>()
		.limit( "kelvin", 263.15, 657.15 )
		.limit( "absolutePa", 100., 2.5e7 )
		.answer( []( const Boil& in ) { return thermo::ordinary::saturation( in.kelvin ); } )
		.answer( "latentJkg", []( const Boil& in ) { return thermo::ordinary::latentJkg( in.kelvin ); } )
		.answer( "boilingK", []( const Boil& in ) { return thermo::ordinary::boilingK( in.absolutePa ); } )
		.sweep( "kelvin", 273.16, 647. );

	bind.at( "OrraMetal/Engine/Physics/Thermo/LiquidProperties.hpp", "Density, viscosity and phase limits of a liquid" )
		.config<thermo::LiquidPropertiesConfig>()
		.input<Liquid>()
		.names( "liquid", { "fresh_water", "seawater", "ethanol", "glycerol", "silicone20", "silicone100" } )
		.limit( "kelvin", 243.15, 393.15 )
		.limit( "absolutePa", 500., 2.e7 )
		.limit( "downMps2", 0., 30. )
		.answer( []( const Liquid& in, const thermo::LiquidPropertiesConfig& config ) {
			return stateOf( thermo::evaluate( chosen( config, in.liquid ).asProfile(), in.kelvin, in.absolutePa, config ), in.downMps2 );
		} )
		.sweep( "kelvin", 253.15, 383.15 );

	bind.at( "OrraMetal/Engine/Physics/Thermo/LiquidProperties.hpp", "Hydrostatic head of a compressible liquid column", "Head" )
		.config<thermo::LiquidPropertiesConfig>()
		.input<Column>()
		.names( "liquid", { "fresh_water", "seawater", "ethanol", "glycerol", "silicone20", "silicone100" } )
		.limit( "kelvin", 243.15, 393.15 )
		.limit( "surfacePa", 500., 2.e7 )
		.limit( "depthM", 0., 20000. )
		.limit( "downMps2", 0., 30. )
		.answer( []( const Column& in, const thermo::LiquidPropertiesConfig& config ) {
			return thermo::head( thermo::evaluate( chosen( config, in.liquid ).asProfile(), in.kelvin, in.surfacePa, config ), in.depthM,
								 in.downMps2, config );
		} )
		// Fresh water is refused below some 4380 m, where the column weighs a fiftieth of its bulk modulus.
		.sweep( "depthM", 0., 6000. );

	bind.at( "OrraMetal/Engine/Physics/Thermo/LiquidProperties.hpp", "Thermophysical properties bridged from a liquid species",
			 "Species" )
		.also( "OrraMetal/Engine/Physics/Thermo/LiquidSpecies.hpp" )
		.config<thermo::LiquidPropertiesConfig>()
		.input<Bridged>()
		.limit( "kelvin", 150., 700. )
		.limit( "absolutePa", 500., 2.e7 )
		.limit( "shearRatePerS", 0., 1.e5 )
		.limit( "downMps2", 0., 30. )
		.answer( []( const Bridged& in, const thermo::LiquidPropertiesConfig& config ) {
			return stateOf( thermo::evaluateSpeciesProperties( thermo::makeBuiltinLiquidSpecies( in.species ), in.kelvin, in.absolutePa,
															   in.shearRatePerS, in.gelFrac01, config ),
							in.downMps2 );
		} )
		.sweep( "kelvin", 253.15, 383.15 );

	bind.at( "OrraMetal/Engine/Physics/Thermo/LiquidCondition.hpp", "Registered vessel fill and its liquid at depth" )
		.also( "OrraMetal/Engine/Physics/Thermo/LiquidProperties.hpp" )
		.input<Filling>()
		.limit( "depthM", 0., 20000. )
		.limit( "downMps2", 0., 30. )
		.answer( []( const Filling& in ) {
			// A copy of a registered fill is no registered fill: a placement points only at the catalog's own.
			const thermo::Fill copy = thermo::fills::Temperate;
			const thermo::Placement placement = in.fill == Vessel::Unassigned	  ? thermo::Placement()
												: in.fill == Vessel::Unregistered ? thermo::Placement( copy )
																				  : thermo::Placement( thermo::fills::all[size_t( in.fill )] );
			Filled out;
			out.condition = thermo::Condition::from( placement.fromWater() );
			const thermo::Profile* liquid = thermo::catalog::find( out.condition.material );
			if ( !liquid )
				throw std::invalid_argument( "Missing material for liquid fill" );
			out.surface = thermo::evaluate( *liquid, out.condition.kelvin, out.condition.surfacePa );
			out.floor = thermo::head( out.surface, in.depthM, in.downMps2 );
			return out;
		} )
		.sweep( "depthM", 0., 20. );

	bind.at( "OrraMetal/Engine/Physics/Thermo/Condensation.hpp", "Mist condensed from a vent plume mixing into air" )
		.config<thermo::CondensationConfig>()
		.input<Vent>()
		.limit( "tempC", -60., 80. )
		.limit( "relativeHumidity", 0., 1. )
		.limit( "waterKg", 0., 1. )
		.limit( "volumeM3", 0., 10. )
		.limit( "ventTempK", 273.15, 473.15 )
		.limit( "fraction", 0., 1. )
		.limit( "excessK", 0., 100. )
		.answer( []( const Vent& in, const thermo::CondensationConfig& config ) {
			const thermo::moist::Environment air( in.tempC, in.relativeHumidity, config );
			const thermo::moist::Exhaust vent = thermo::moist::Exhaust::source( in.waterKg, in.volumeM3, in.ventTempK, config );
			return Mist{ air.condensed( vent.ratio, in.fraction, in.excessK, config ), vent.ratio, air.q };
		} )
		.sweep( "excessK", 0., 70. );

	bind.at( "OrraMetal/Engine/Physics/Thermo/Condensation.hpp", "Saturation vapour pressure and humidity capacity of air",
			 "Saturation" )
		.config<thermo::CondensationConfig>()
		.input<Humid>()
		.limit( "tempC", -80., 250. )
		.limit( "volumeM3", 0., 100. )
		.answer( []( const Humid& in, const thermo::CondensationConfig& config ) {
			return thermo::moist::saturationWithDeriv( in.tempC, config );
		} )
		.answer( "waterPerDry", []( const Humid& in, const thermo::CondensationConfig& config ) {
			return thermo::moist::waterPerDry( thermo::moist::saturationPa( in.tempC, config ), config );
		} )
		.answer( "maxVapourKg", []( const Humid& in, const thermo::CondensationConfig& config ) {
			return thermo::moist::maxVapourKg( in.volumeM3, in.tempC + thermo::moist::liquidK, config );
		} )
		.sweep( "tempC", -40., 99. );

	bind.at( "OrraMetal/Engine/Physics/Thermo/LiquidSpecies.hpp", "Shear-thinning viscosity and yield stress of a species" )
		.config<thermo::LiquidSpeciesConfig>()
		.input<Sheared>()
		.limit( "shearRatePerS", 0., 1.e5 )
		.limit( "tempC", -40., 120. )
		.make( []( const thermo::LiquidSpeciesConfig& config ) {
			thermo::LiquidSpeciesCatalog made;
			made.initializeFromConfig( config );
			return made;
		} )
		.answer( []( const thermo::LiquidSpeciesCatalog& catalog, const Sheared& in ) {
			const thermo::LiquidSpeciesGpu& species = catalog.byId( in.species );
			return Rheology{ thermo::evalEffectiveViscosityPaS( species, in.shearRatePerS, in.gelFrac01, in.tempC ),
							 thermo::evalYieldStressPa( species, in.gelFrac01 ),
							 species.baseViscosityPaS,
							 species.zeroShearViscosityPaS,
							 species.powerLawIndexN,
							 species.relaxationTimeSec,
							 std::string( catalog.nameOf( in.species ) ) };
		} )
		.sweep( "shearRatePerS", .01, 1000. );

	bind.at( "OrraMetal/Engine/Physics/Thermo/LiquidSpecies.hpp", "Clotting, oxidation and crust of a spill by age", "Aging" )
		.config<thermo::LiquidSpeciesConfig>()
		.input<Spilled>()
		.limit( "ageSec", 0., 1.e6 )
		.limit( "tempC", -40., 120. )
		.limit( "shearRatePerS", 0., 1.e5 )
		.make( []( const thermo::LiquidSpeciesConfig& config ) {
			thermo::LiquidSpeciesCatalog made;
			made.initializeFromConfig( config );
			return made;
		} )
		.answer( []( const thermo::LiquidSpeciesCatalog& catalog, const Spilled& in ) {
			return thermo::evalSpeciesAgeOptics( catalog.byId( in.species ), in.ageSec, in.tempC, in.rh01, in.wetness01 );
		} )
		// The viscosity and the yield stress it has by then, as the engine's surface queries chain them.
		.answer( "effectiveViscosityPaS", []( const thermo::LiquidSpeciesCatalog& catalog, const Spilled& in ) {
			const thermo::LiquidSpeciesGpu& species = catalog.byId( in.species );
			return thermo::evalEffectiveViscosityPaS(
				species, in.shearRatePerS, thermo::evalSpeciesAgeOptics( species, in.ageSec, in.tempC, in.rh01, in.wetness01 ).gelFrac01,
				in.tempC );
		} )
		.answer( "yieldStressPa", []( const thermo::LiquidSpeciesCatalog& catalog, const Spilled& in ) {
			const thermo::LiquidSpeciesGpu& species = catalog.byId( in.species );
			return thermo::evalYieldStressPa(
				species, thermo::evalSpeciesAgeOptics( species, in.ageSec, in.tempC, in.rh01, in.wetness01 ).gelFrac01 );
		} )
		.sweep( "ageSec", 1., 172800. );

	bind.at( "OrraMetal/Engine/Physics/Thermo/LiquidSpecies.hpp", "Registration and validation of a custom species", "Catalog" )
		.config<thermo::LiquidSpeciesConfig>()
		.input<Custom>()
		.limit( "densityKgM3", -100., 20000. )
		.limit( "baseViscosityPaS", -.01, 10. )
		.limit( "zeroShearViscosityPaS", 0., 100. )
		.limit( "yieldStressPa", -1., 100. )
		.limit( "powerLawIndexN", -1., 3. )
		.limit( "relaxationTimeSec", -1., 60. )
		.limit( "shearRatePerS", 0., 1.e5 )
		.limit( "tempC", -40., 120. )
		.answer( []( const thermo::LiquidSpeciesConfig& config, const Custom& in ) {
			thermo::LiquidSpeciesCatalog catalog;
			catalog.initializeFromConfig( config );
			thermo::LiquidSpeciesGpu species = catalog.byId( in.base );
			species.densityKgM3 = in.densityKgM3;
			species.baseViscosityPaS = in.baseViscosityPaS;
			species.zeroShearViscosityPaS = in.zeroShearViscosityPaS;
			species.yieldStressPa = in.yieldStressPa;
			species.powerLawIndexN = in.powerLawIndexN;
			species.relaxationTimeSec = in.relaxationTimeSec;
			species.flags = in.nonNewtonian ? species.flags | thermo::kLiquidFlagNonNewtonian
											: species.flags & ~uint32_t( thermo::kLiquidFlagNonNewtonian );
			Registered out;
			out.speciesId = catalog.registerSpecies( "custom", species );
			const thermo::LiquidSpeciesGpu& kept = catalog.byId( out.speciesId );
			out.effectiveViscosityPaS = thermo::evalEffectiveViscosityPaS( kept, in.shearRatePerS, 0.f, in.tempC );
			out.yieldStressPa = thermo::evalYieldStressPa( kept, 0.f );
			out.zeroShearViscosityPaS = kept.zeroShearViscosityPaS;
			out.count = catalog.count();
			out.customCount = catalog.customCount();
			out.residentGpuBytes = catalog.residentGpuBytes();
			return out;
		} )
		.sweep( "powerLawIndexN", -.5, 2. );
} };

} // namespace
