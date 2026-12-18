// Physics: fire in a room, current through wet ground and through gears, a hand's grip and a blade's edge, and
// worlds whose down, doors and clocks are not the usual ones.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/FrontierNext/ElectromechanicsAndCircuitPhysics.hpp"
#include "Engine/Physics/FrontierNext/InteractiveBioAndSlicingPhysics.hpp"
#include "Engine/Physics/FrontierNext/NonEuclideanAndMultiFramePhysics.hpp"
#include "Engine/Physics/FrontierNext/ThermodynamicsAndFirePropagation.hpp"

using namespace engine::physics::frontier;
using orra::bench::Picture;

namespace {

constexpr float radPerDeg = float( M_PI ) / 180.f;

// --- Fire --------------------------------------------------------------------------------------------

// The engine test's sealed room with a wood fuel bed over its floor, and a door in one wall.
struct Room {
	// Cells a side, and never more of them than the config's grid has.
	uint32_t roomCells = 6;
	float solidFuelKg = 1.8f, initialTempK = 1050.f, initialFuelGasKg = .08f;
	bool ventOpen = false;
};
struct Compartment {
	ThermodynamicsFireSolver solver;
	bool ventOpen = false;
};
struct Burning : ThermoGridSummary {
	// The air in the middle of the room, and what its rise pushes half a square metre with in a twentieth of a second.
	ThermoPlumeImpulseSample plume{};
	// An upright cut through the middle: heat in red, fuel gas in green, oxygen in blue.
	Picture heatFuelOxygen;
};

// The engine test's burning cell of wood in the open, and what is thrown on it.
struct Douse {
	ThermoSuppressionAgent agent = kThermoSuppressWater;
	// Kilograms of water, or the share that foam covers or that carbon dioxide displaces.
	float amount = .85f;
	uint32_t radiusCells = 1;
	bool discharge = false;
	float solidFuelKg = 1.f, initialTempK = 1100.f, initialFuelGasKg = .08f;
};
struct Hearth {
	ThermodynamicsFireSolver solver;
	uint32_t middle = 0;
	bool discharged = false;
};
struct Doused {
	ThermoVoxelCell cell{};
	float totalHeatReleaseW = 0.f, totalSteamKg = 0.f, totalWaterKg = 0.f;
};

struct Heated {
	float temperatureK = 923.15f;
};
struct Retention {
	float steelYieldRetention01 = 1.f, aluminumYieldRetention01 = 1.f, concreteYieldRetention01 = 1.f, woodYieldRetention01 = 1.f;
};

// A grid of no more cells a side than asked for, and otherwise the config's.
[[nodiscard]] ThermodynamicsAndFirePropagationConfig roomOf( ThermodynamicsAndFirePropagationConfig config, uint32_t cells ) {
	config.gridDimX = std::min( config.gridDimX, cells );
	config.gridDimY = std::min( config.gridDimY, cells );
	config.gridDimZ = std::min( config.gridDimZ, cells );
	return config;
}

// --- Current, magnets and shafts ---------------------------------------------------------------------

enum class Puddle { Dry, FreshWater, SaltBrine };

// The engine test's gap between a live part and earth, with a puddle and a piece of armor lying beside the
// straight way across, at the voltage that the test's dry air withstands.
struct Gap {
	float potentialV = 1.5e5f, gapM = 1.f;
	Puddle puddle = Puddle::SaltBrine;
	float filmThicknessMm = 4.5f, dtS = .01f;
};
struct Arc : EmArcRoutingResult {
	float puddleTemperatureK = 0.f;
	std::vector<EmArcSegment> segments;
};

// The engine test's aluminium plate, thrown across a field that is switched on.
struct Plate {
	simd_float3 fieldT{ 0.f, 0.f, .4f }, velMps{ 10.f, 0.f, 0.f };
	float massKg = 2.f, volumeM3 = .0005f, conductivitySm = 1.e5f;
};
struct Braking {
	ElectromechanicsCircuitSolver solver;
	uint32_t plate = 0;
};
struct Braked {
	simd_float3 velMps{}, posM{}, lastForceN{};
	float eddyPowerW = 0.f, temperatureK = 0.f;
};

// A motor that turns at one speed, a clutch that is let in, and a load on the shaft behind it.
struct Drive {
	float engagement01 = 1.f, inputTorqueNm = 50.f, loadTorqueNm = 10.f, omegaInRadPerS = 20.f;
	float clampForceN = 2000.f, outputInertiaKgM2 = .5f;
};
struct Slipping {
	float omegaOutRadPerS = 0.f, transmittedTorqueNm = 0.f, slipPowerW = 0.f, temperatureK = 0.f;
	bool locked = false;
};

// The engine test's two stages, each of three to one, turned one way and then the other.
struct Shaft {
	float inputTorqueNm = 10.f, inputOmegaRadPerS = 2.f, backlashRad = .04f, efficiency = .95f;
	uint32_t firstInputTeeth = 20, firstOutputTeeth = 60, secondInputTeeth = 15, secondOutputTeeth = 45;
};
struct Train {
	std::array<EmGearStage, 2> stages{};
};

// --- Hands and blades --------------------------------------------------------------------------------

// The engine test's sword hilt across a palm. It lies on the palm whatever its radius is.
struct Grip {
	float radiusM = .022f, frictionMu = .78f, gripEffort01 = .8f, handScale = 1.f;
	// What pulls at the hilt: the weapon's weight, and along x whatever would draw it out of the hand.
	simd_float3 externalForceN{ 0.f, 0.f, -14.f };
	bool allowPalmOpposition = true;
};

// The engine test's masonry ledge, with the fingers over its lip and the palm against its face.
struct Hang {
	float lipRadiusM = .012f, frictionMu = .8f, gripEffort01 = .85f, handScale = 1.f;
	// What the ledge answers the hand with: upwards, as much as hangs from the hand.
	simd_float3 externalForceN{ 0.f, 0.f, 60.f };
	bool allowPalmOpposition = true;
};

struct Finger {
	simd_float3 contactPosM{}, contactForceN{}, jointAnglesRad{};
	float tendonTensionN = 0.f, maxTendonTensionN = 0.f, normalForceN = 0.f, tangentialForceN = 0.f;
	float frictionConeSlackN = 0.f, penetrationDepthM = 0.f;
	bool inContact = false;
};
struct Held {
	bool forceClosureAchieved = false;
	float forceClosureMarginN = 0.f, wrenchResidualNorm = 0.f, totalGripForceN = 0.f, slipRisk01 = 0.f, maxPenetrationM = 0.f;
	float dualSenseTriggerResistance01 = 0.f, dualSenseTriggerStartPos01 = 0.f;
	uint32_t activeContactCount = 0;
	bool palmInContact = false;
	simd_float3 palmContactForceN{};
	std::vector<Finger> fingers;
};

[[nodiscard]] Held heldOf( const GraspSolveResult& found ) {
	Held out{ found.forceClosureAchieved, found.forceClosureMarginN, found.wrenchResidualNorm, found.totalGripForceN,
			  found.slipRisk01, found.maxPenetrationM, found.dualSenseTriggerResistance01, found.dualSenseTriggerStartPos01,
			  found.activeContactCount, found.palmInContact, found.palmContactForceN, {} };
	for ( const FingerGraspState& each : found.fingers )
		out.fingers.push_back( { each.contactPosM, each.contactForceN,
								 simd_make_float3( each.jointAnglesRad[0], each.jointAnglesRad[1], each.jointAnglesRad[2] ),
								 each.tendonTensionN, each.maxTendonTensionN, each.normalForceN, each.tangentialForceN,
								 each.frictionConeSlackN, each.penetrationDepthM, each.inContact } );
	return out;
}

// The engine test's sword, and the cut it makes downwards while it is drawn along its length.
struct Strike {
	simd_float3 bladeVelMps{ 0.f, 4.f, -15.f };
	// How far the edge is rolled about the blade's length, out of the way it is going.
	float edgeRollDeg = 0.f;
	float massKg = 1.2f, sharpness01 = .95f, hardnessHv = 600.f;
};
struct Cut {
	float cutDepthM = 0.f;
	BladeContactOutcome outcome = kBladeOutcomeNone;
	float cuttingDragMagN = 0.f, edgeAlignmentAngleRad = 0.f, incidenceAngleRad = 0.f;
	float criticalDeflectAngleRad = 0.f, slicePushRatio = 0.f, sparkIntensity01 = 0.f;
	simd_float3 exitVelocityMps{}, twistTorqueNm{}, deflectNormalImpulseNs{};
};

// The engine test's soft target, made deep enough that the cut ends inside it.
[[nodiscard]] CutTargetMaterialDesc softTarget() {
	CutTargetMaterialDesc soft{};
	soft.fractureToughnessJPerM2 = 1600.f;
	soft.yieldStrengthPa = 1.5e6f;
	soft.hardnessHv = 35.f;
	soft.thicknessM = 1.f;
	return soft;
}

[[nodiscard]] BladePhysicsDesc swordOf( float massKg, float sharpness01, float hardnessHv ) {
	BladePhysicsDesc sword{};
	sword.massKg = massKg;
	sword.sharpness01 = sharpness01;
	sword.hardnessHv = hardnessHv;
	return sword;
}

// The engine test's parry: an attacker's blade laid across a defender's, which stands along y from its hilt.
struct Cross {
	// How far from the defender's hilt the blades cross: near it is the forte, far from it the foible.
	float crossingOnDefenderM = .17f;
	simd_float3 attackerVelMps{ .15f, 0.f, -1.2f };
	float defenderPressForceN = 90.f, attackerPressForceN = 70.f, dtS = .016f;
};
// Blade A is the defender's.
struct Parry {
	BladeBindRegime regime = kBladeBindNone;
	float leverageRatioAOverB = 1.f, normalImpulseMagNs = 0.f, tangentialSlideSpeedMps = 0.f, sparkIntensity01 = 0.f;
	float contactFracA01 = 0.f, contactFracB01 = 0.f;
	simd_float3 linearImpulseOnANs{}, angularImpulseOnANms{}, windTorqueOnANm{}, contactPosAM{};
};

// --- Frames, doors and clocks ------------------------------------------------------------------------

// The engine test's small planet.
[[nodiscard]] GravityFrameDesc planet() {
	GravityFrameDesc frame{};
	frame.kind = kGravityFrameSphericalPlanet;
	frame.muGravM3PerS2 = 1000.f;
	frame.coreRadiusM = 2.f;
	return frame;
}
// The engine test's station, turning about z.
[[nodiscard]] GravityFrameDesc ring() {
	GravityFrameDesc frame{};
	frame.kind = kGravityFrameRotatingRing;
	frame.angularVelRadPerS = simd_make_float3( 0.f, 0.f, .8f );
	return frame;
}
const std::vector<std::string> frameKinds{ "Uniform", "SphericalPlanet", "RotatingRing", "ZeroG" };

struct Probe {
	simd_float3 posM{ 10.f, 0.f, 0.f }, velMps{ 0.f, 10.f, 0.f };
};

// Something let go inside the station, towards its axle.
struct Launch {
	simd_float3 posM{ 20.f, 0.f, 0.f }, properVelMps{ -6.f, 0.f, 0.f };
};
struct Coasting {
	NonEuclideanPhysicsWorld world;
	GravityFrameDesc frame{};
	uint32_t body = 0;
};
struct Flight {
	simd_float3 posM{}, properVelMps{}, accelerationMps2{};
	float properTimeAccumS = 0.f;
};

// The engine test's spinning body, thrown at a gate that faces +y at the origin. The other gate of the pair
// stands at ( 25, 10, 4 ) and looks along ( 0.8, 0, 0.6 ).
struct Thrown {
	simd_float3 posM{ .2f, .6f, .15f }, properVelMps{ 1.5f, -12.f, .8f }, angularVelRadPerS{ 3.f, -4.5f, 2.2f };
	float massKg = 2.5f, colliderRadiusM = .35f;
};
struct Gated {
	NonEuclideanPhysicsWorld world;
	uint32_t body = 0;
};
struct Through {
	simd_float3 posM{}, properVelMps{}, angularVelRadPerS{};
	bool straddlingPortal = false, ghostValid = false;
	uint32_t portalTransferCount = 0;
	float kineticEnergyJ = 0.f;
	simd_float3 angularMomentumNms{}, ghostPosM{};
};

// The engine test's bubble of slowed time, and a second, wide one about it that changes nothing as it stands.
[[nodiscard]] TimeDilationBubble bubbleOf( float innerRadiusM, float outerRadiusM, float coreTimeScale ) {
	TimeDilationBubble bubble{};
	bubble.centerM = simd_make_float3( 10.f, 0.f, 0.f );
	bubble.innerRadiusM = innerRadiusM;
	bubble.outerRadiusM = outerRadiusM;
	bubble.coreTimeScale = coreTimeScale;
	return bubble;
}
struct Bubbles {
	TimeDilationBubble slow = bubbleOf( 2.f, 5.f, .2f ), wide = bubbleOf( 8.f, 9.f, 1.f );
};
struct Shot {
	simd_float3 properVelMps{ 20.f, 0.f, 0.f };
	float massKg = .5f;
};
struct Dilated {
	NonEuclideanPhysicsWorld world;
	uint32_t body = 0;
};
struct Slowed {
	simd_float3 posM{}, worldVelMps{}, properVelMps{};
	float localTimeScale = 1.f, properTimeAccumS = 0.f;
	// The field where the body is.
	TimeDilationSample field{};
};

// The engine test's boots under a hull that is a ceiling: its outward normal points down.
struct Boots {
	float surfaceGapM = .02f, tiltDeg = 17.5f, pullAwayN = 0.f, frictionMu = .9f, colliderRadiusM = .25f;
	bool ferromagnetic = true, bootsEnabled = true;
};

const orra::bench::Bound fields{ []( orra::bench::Bindings& bind ) {
	// --- Thermodynamics and fire -----------------------------------------------------------------------

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/ThermodynamicsAndFirePropagation.hpp",
			 "Sealed room fire, oxygen starvation and backdraft" )
		.config<ThermodynamicsAndFirePropagationConfig>()
		.input<Room>()
		.limit( "roomCells", 4, 16 )
		.limit( "solidFuelKg", 0., 20. )
		.limit( "initialTempK", 293.15, 1500. )
		.limit( "initialFuelGasKg", 0., 1. )
		.make( []( const ThermodynamicsAndFirePropagationConfig& config, const Room& in ) {
			Compartment made{ ThermodynamicsFireSolver( roomOf( config, in.roomCells ) ) };
			const ThermodynamicsAndFirePropagationConfig& grid = made.solver.config();
			made.solver.setSolidWallShell();
			made.solver.setSealedDomain( true );
			for ( uint32_t y = 1; y + 1 < grid.gridDimY; ++y )
				for ( uint32_t x = 1; x + 1 < grid.gridDimX; ++x )
					made.solver.seedFuelBed( x, y, 1u, in.solidFuelKg, in.initialTempK, in.initialFuelGasKg, kThermoMatWood );
			return made;
		} )
		.step( []( Compartment& room, const Room& in, float dt ) {
			if ( in.ventOpen != room.ventOpen ) {
				// The door of the engine's test: four cells of the wall at x = 0.
				const uint32_t y = room.solver.config().gridDimY / 2;
				for ( const uint32_t z : { 1u, 2u } ) {
					room.solver.setVentOpen( 0u, y - 1, z, in.ventOpen );
					room.solver.setVentOpen( 0u, y, z, in.ventOpen );
				}
				room.ventOpen = in.ventOpen;
			}
			room.solver.step( dt );
		} )
		.answer( []( const Compartment& room ) {
			const ThermodynamicsAndFirePropagationConfig& grid = room.solver.config();
			const simd_float3 middle = grid.gridDxM * simd_make_float3( float( grid.gridDimX / 2 ) - .5f, float( grid.gridDimY / 2 ) - .5f,
																		 float( grid.gridDimZ / 2 ) - .5f );
			Burning out{ room.solver.summarize(), room.solver.sampleBuoyantPlumeImpulse( middle, .05f, .5f, 1.f ), {} };
			out.heatFuelOxygen.width = grid.gridDimX;
			out.heatFuelOxygen.height = grid.gridDimZ;
			// White is 1500 K, a tenth of a kilogram of fuel gas in a cell, and the air's own share of oxygen.
			for ( uint32_t z = grid.gridDimZ; z-- > 0; )
				for ( uint32_t x = 0; x < grid.gridDimX; ++x ) {
					const ThermoVoxelCell& cell = room.solver.cellAt( x, grid.gridDimY / 2, z );
					out.heatFuelOxygen.pixels.push_back(
						simd_float4{ cell.temperatureK / 1500.f, cell.fuelGasKg / .1f, cell.oxygenFrac01 / kThermoAmbientOxygenFrac, 1.f } );
				}
			return out;
		} )
		.over( "ventOpen", { { 0., 0. }, { 7., 0. }, { 7., 1. } } )
		.during( 9.25, 20. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/ThermodynamicsAndFirePropagation.hpp",
			 "Water, foam and carbon dioxide on a burning cell", "Suppression" )
		.config<ThermodynamicsAndFirePropagationConfig>()
		.input<Douse>()
		.limit( "amount", 0., 5. )
		.limit( "radiusCells", 0, 2 )
		.limit( "solidFuelKg", 0., 20. )
		.limit( "initialTempK", 293.15, 1500. )
		.limit( "initialFuelGasKg", 0., 1. )
		.make( []( const ThermodynamicsAndFirePropagationConfig& config, const Douse& in ) {
			Hearth made{ ThermodynamicsFireSolver( roomOf( config, 5u ) ) };
			const ThermodynamicsAndFirePropagationConfig& grid = made.solver.config();
			made.middle = std::min( { grid.gridDimX, grid.gridDimY, grid.gridDimZ } ) / 2;
			made.solver.seedFuelBed( made.middle, made.middle, made.middle, in.solidFuelKg, in.initialTempK, in.initialFuelGasKg,
									 kThermoMatWood );
			return made;
		} )
		.step( []( Hearth& hearth, const Douse& in, float dt ) {
			if ( in.discharge && !hearth.discharged )
				hearth.solver.applySuppression( hearth.middle, hearth.middle, hearth.middle, in.radiusCells, in.agent, in.amount );
			hearth.discharged = in.discharge;
			hearth.solver.step( dt );
		} )
		.answer( []( const Hearth& hearth ) {
			const ThermoGridSummary all = hearth.solver.summarize();
			return Doused{ hearth.solver.cellAt( hearth.middle, hearth.middle, hearth.middle ), all.totalHeatReleaseW, all.totalSteamKg,
						   all.totalWaterKg };
		} )
		.over( "discharge", { { 0., 0. }, { .2, 0. }, { .2, 1. } } )
		.during( 1.5, 50. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/ThermodynamicsAndFirePropagation.hpp",
			 "Yield strength retention of structural materials by temperature", "Yield" )
		.also( "OrraMetal/Engine/Physics/FrontierNext/ThermodynamicsAndFirePropagation.h" )
		.input<Heated>()
		.limit( "temperatureK", 150., 2600. )
		.answer( []( const Heated& in ) {
			return Retention{ thermo_detail::thermoYieldStrengthRetention( kThermoMatSteel, in.temperatureK ),
							  thermo_detail::thermoYieldStrengthRetention( kThermoMatAluminum, in.temperatureK ),
							  thermo_detail::thermoYieldStrengthRetention( kThermoMatConcrete, in.temperatureK ),
							  thermo_detail::thermoYieldStrengthRetention( kThermoMatWood, in.temperatureK ) };
		} )
		.sweep( "temperatureK", 293.15, 1500. );

	// --- Electromechanics and circuits -----------------------------------------------------------------

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/ElectromechanicsAndCircuitPhysics.hpp",
			 "Power-grid voltage sag, brownout and breaker trip" )
		.config<ElectromechanicsAndCircuitPhysicsConfig>()
		// The engine test's lighting and its winch, on one bus.
		.input( EmGridLoad{ 48.f, 20000.f, true } )
		.limit( "resistanceOhm", 0., 1000. )
		.limit( "constantPowerW", 0., 100000. )
		.answer( []( const EmGridLoad& load, const ElectromechanicsAndCircuitPhysicsConfig& config ) {
			ElectromechanicsCircuitSolver grid( config );
			(void)grid.addGridLoad( load );
			return grid.solvePowerGrid();
		} )
		.sweep( "constantPowerW", 0., 40000. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/ElectromechanicsAndCircuitPhysics.hpp",
			 "Dielectric breakdown and arc routing over wet ground", "Arc" )
		.config<ElectromechanicsAndCircuitPhysicsConfig>()
		.input<Gap>()
		.limit( "potentialV", 0., 2.e7 )
		.limit( "gapM", .05, 3. )
		.limit( "filmThicknessMm", 0., 50. )
		.limit( "dtS", .001, .1 )
		.answer( []( const Gap& in, const ElectromechanicsAndCircuitPhysicsConfig& config ) {
			ElectromechanicsCircuitSolver solver( config );
			EmArcNode source{}, ground{}, puddle{}, armor{};
			source.potentialV = in.potentialV;
			source.flags = kEmNodeActive | kEmNodeSource;
			ground.posM = simd_make_float3( in.gapM, 0.f, 0.f );
			ground.flags = kEmNodeActive | kEmNodeGround;
			puddle.posM = in.gapM * simd_make_float3( .35f, .45f, 0.f );
			puddle.flags = kEmNodeActive;
			armor.posM = in.gapM * simd_make_float3( .7f, .45f, 0.f );
			armor.mediumKind = kEmMediumConductiveArmor;
			armor.flags = kEmNodeActive | kEmNodeArmor;
			if ( in.puddle != Puddle::Dry ) {
				engine::core::fields::SurfaceLiquidSample wet{};
				wet.filmThicknessMm = in.filmThicknessMm;
				wet.primarySpeciesId = in.puddle == Puddle::SaltBrine ? engine::core::fields::kLiquidSpeciesSaltBrine
																	  : engine::core::fields::kLiquidSpeciesFreshWater;
				wet.surfaceFlags = engine::core::fields::kSurfFlagStandingPuddle;
				applySurfaceLiquidSampleToNode( puddle, wet );
				applySurfaceLiquidSampleToNode( armor, wet );
			}
			(void)solver.addArcNode( source );
			(void)solver.addArcNode( ground );
			const uint32_t wetNode = solver.addArcNode( puddle );
			(void)solver.addArcNode( armor );
			Arc out{ solver.solveDielectricArcs( in.dtS ), solver.arcNode( wetNode ).temperatureK, {} };
			out.segments.assign( solver.lastArcSegments().begin(), solver.lastArcSegments().end() );
			return out;
		} )
		.sweep( "potentialV", 1.e3, 5.e6 );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/ElectromechanicsAndCircuitPhysics.hpp",
			 "Lenz eddy-current braking of a moving plate", "Eddy" )
		.config<ElectromechanicsAndCircuitPhysicsConfig>()
		.input<Plate>()
		.limit( "fieldT", -2., 2. )
		.limit( "velMps", -50., 50. )
		.limit( "massKg", .01, 100. )
		.limit( "volumeM3", 0., .1 )
		.limit( "conductivitySm", 0., 6.e7 )
		.make( []( const ElectromechanicsAndCircuitPhysicsConfig& config, const Plate& in ) {
			Braking made{ ElectromechanicsCircuitSolver( config ) };
			EmMagneticBody plate{};
			plate.velMps = in.velMps;
			plate.massKg = in.massKg;
			plate.volumeM3 = in.volumeM3;
			plate.conductivitySm = in.conductivitySm;
			plate.flags = kEmMagActive | kEmMagEddyConductor;
			made.plate = made.solver.addMagneticBody( plate );
			return made;
		} )
		.step( []( Braking& braking, const Plate& in, float dt ) {
			braking.solver.setAmbientMagneticFieldT( in.fieldT );
			braking.solver.stepMagneticBodies( dt );
		} )
		.answer( []( const Braking& braking ) {
			const EmMagneticBody& plate = braking.solver.magneticBody( braking.plate );
			return Braked{ plate.velMps, plate.posM, plate.lastForceN, plate.eddyPowerW, plate.temperatureK };
		} )
		.over( "fieldT.z", { { 0., 0. }, { .1, 0. }, { .1, .4 } } )
		.during( 1., 100. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/ElectromechanicsAndCircuitPhysics.hpp", "Friction clutch slip, heat and lock-up",
			 "Clutch" )
		.input<Drive>()
		.limit( "inputTorqueNm", -500., 500. )
		.limit( "loadTorqueNm", -500., 500. )
		.limit( "omegaInRadPerS", -200., 200. )
		.limit( "clampForceN", 0., 20000. )
		.limit( "outputInertiaKgM2", .01, 50. )
		.make( []( const Drive& ) { return EmFrictionClutch{}; } )
		.step( []( EmFrictionClutch& clutch, const Drive& in, float dt ) {
			clutch.engagement01 = in.engagement01;
			clutch.omegaInRadPerS = in.omegaInRadPerS;
			clutch.clampForceN = in.clampForceN;
			clutch.outputInertiaKgM2 = in.outputInertiaKgM2;
			stepFrictionClutch( clutch, in.inputTorqueNm, in.loadTorqueNm, dt );
		} )
		.answer( []( const EmFrictionClutch& clutch ) {
			return Slipping{ clutch.omegaOutRadPerS, clutch.transmittedTorqueNm, clutch.slipPowerW, clutch.temperatureK, clutch.locked };
		} )
		.over( "engagement01", { { 0., 0. }, { .1, 0. }, { .3, 1. } } )
		.over( "loadTorqueNm", { { 0., 10. }, { .7, 10. }, { .7, 260. } } )
		.during( 1., 100. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/ElectromechanicsAndCircuitPhysics.hpp",
			 "Gear train torque through backlash at a reversal", "Gears" )
		.input<Shaft>()
		.limit( "inputTorqueNm", -200., 200. )
		.limit( "inputOmegaRadPerS", -50., 50. )
		.limit( "backlashRad", 0., .3 )
		.limit( "efficiency", .05, 1. )
		.limit( "firstInputTeeth", 6, 200 )
		.limit( "firstOutputTeeth", 6, 200 )
		.limit( "secondInputTeeth", 6, 200 )
		.limit( "secondOutputTeeth", 6, 200 )
		.make( []( const Shaft& in ) {
			Train made;
			made.stages[0].inputTeeth = in.firstInputTeeth;
			made.stages[0].outputTeeth = in.firstOutputTeeth;
			made.stages[1].inputTeeth = in.secondInputTeeth;
			made.stages[1].outputTeeth = in.secondOutputTeeth;
			for ( EmGearStage& each : made.stages ) {
				each.efficiency = in.efficiency;
				each.backlashRad = in.backlashRad;
			}
			return made;
		} )
		.step( []( Train& train, const Shaft& in, float dt ) {
			return evaluateGearTrain( train.stages, in.inputTorqueNm, in.inputOmegaRadPerS, dt );
		} )
		.answer( "stages", []( const Train& train ) { return std::vector<EmGearStage>( train.stages.begin(), train.stages.end() ); } )
		.over( "inputOmegaRadPerS", { { 0., 2. }, { .5, 2. }, { .5, -2. } } )
		.over( "inputTorqueNm", { { 0., 10. }, { .5, 10. }, { .5, -10. } } )
		.during( 1., 240. );

	// --- Hands and blades ------------------------------------------------------------------------------

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/InteractiveBioAndSlicingPhysics.hpp",
			 "Five-finger tendon grasp and force closure on a hilt" )
		.config<InteractiveBioAndSlicingPhysicsConfig>()
		.input<Grip>()
		.limit( "radiusM", .005, .06 )
		.limit( "frictionMu", 0., 2.5 )
		.limit( "handScale", .5, 2. )
		.limit( "externalForceN", -600., 600. )
		.answer( []( const Grip& in, const InteractiveBioAndSlicingPhysicsConfig& config ) {
			GraspTargetDesc hilt{};
			hilt.kind = kGraspTargetCylinder;
			hilt.centerM = simd_make_float3( 0.f, in.radiusM + .008f, .045f );
			hilt.primaryAxis = simd_make_float3( 1.f, 0.f, 0.f );
			hilt.radiusM = in.radiusM;
			hilt.halfLengthM = .12f;
			hilt.frictionMu = in.frictionMu;
			HandGraspPoseInput hand{};
			hand.externalForceN = in.externalForceN;
			hand.gripEffort01 = in.gripEffort01;
			hand.handScale = in.handScale;
			hand.allowPalmOpposition = in.allowPalmOpposition;
			return heldOf( TendonGraspSolver( config ).solve( hand, hilt ) );
		} )
		.sweep( "externalForceN.x", 0., 100. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/InteractiveBioAndSlicingPhysics.hpp", "Tendon grasp of a ledge under hanging load",
			 "Ledge" )
		.config<InteractiveBioAndSlicingPhysicsConfig>()
		.input<Hang>()
		.limit( "lipRadiusM", .002, .05 )
		.limit( "frictionMu", 0., 2.5 )
		.limit( "handScale", .5, 2. )
		.limit( "externalForceN", -1200., 1200. )
		.answer( []( const Hang& in, const InteractiveBioAndSlicingPhysicsConfig& config ) {
			GraspTargetDesc ledge{};
			ledge.kind = kGraspTargetLedge;
			ledge.primaryAxis = simd_make_float3( 0.f, 0.f, 1.f );
			ledge.secondaryAxis = simd_make_float3( 0.f, 1.f, 0.f );
			ledge.halfExtentsM = simd_make_float3( .3f, .2f, .2f );
			ledge.radiusM = in.lipRadiusM;
			ledge.halfLengthM = .3f;
			ledge.frictionMu = in.frictionMu;
			HandGraspPoseInput hand{};
			hand.palmCenterM = simd_make_float3( 0.f, .024f, -.062f );
			hand.palmNormalUnit = simd_make_float3( 0.f, -1.f, 0.f );
			hand.externalForceN = in.externalForceN;
			hand.gripEffort01 = in.gripEffort01;
			hand.handScale = in.handScale;
			hand.allowPalmOpposition = in.allowPalmOpposition;
			return heldOf( TendonGraspSolver( config ).solve( hand, ledge ) );
		} )
		.sweep( "externalForceN.z", 0., 400. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/InteractiveBioAndSlicingPhysics.hpp",
			 "Blade edge alignment, cut depth and armor deflection", "Blade" )
		.config<InteractiveBioAndSlicingPhysicsConfig>()
		.input<Strike>()
		.input( "target", softTarget() )
		.limit( "bladeVelMps", -40., 40. )
		.limit( "edgeRollDeg", -180., 180. )
		.limit( "massKg", .05, 10. )
		.limit( "hardnessHv", 1., 2000. )
		.limit( "target.fractureToughnessJPerM2", 1., 1.e5 )
		.limit( "target.yieldStrengthPa", 1.e4, 2.e9 )
		.limit( "target.hardnessHv", 1., 2000. )
		.limit( "target.thicknessM", .001, 2. )
		.limit( "target.frictionMu", 0., 1.5 )
		.answer( []( const Strike& in, const CutTargetMaterialDesc& target, const InteractiveBioAndSlicingPhysicsConfig& config ) {
			const float roll = in.edgeRollDeg * radPerDeg;
			const BladeCutResult found = BladeContactMechanics( config ).evaluateCutOrDeflect(
				swordOf( in.massKg, in.sharpness01, in.hardnessHv ), in.bladeVelMps, simd_make_float3( 0.f, 1.f, 0.f ),
				simd_make_float3( std::sin( roll ), 0.f, -std::cos( roll ) ), target );
			return Cut{ found.cutDepthM, BladeContactOutcome( found.outcome ), found.cuttingDragMagN, found.edgeAlignmentAngleRad,
						found.incidenceAngleRad, found.criticalDeflectAngleRad, found.slicePushRatio, found.sparkIntensity01,
						found.exitVelocityMps, found.twistTorqueNm, found.deflectNormalImpulseNs };
		} )
		.sweep( "edgeRollDeg", 0., 90. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/InteractiveBioAndSlicingPhysics.hpp", "Blade-on-blade bind, slide and leverage",
			 "Bind" )
		.config<InteractiveBioAndSlicingPhysicsConfig>()
		.input<Cross>()
		.limit( "crossingOnDefenderM", .01, .85 )
		.limit( "attackerVelMps", -20., 20. )
		.limit( "defenderPressForceN", 0., 600. )
		.limit( "attackerPressForceN", 0., 600. )
		.limit( "dtS", .001, .1 )
		.answer( []( const Cross& in, const InteractiveBioAndSlicingPhysicsConfig& config ) {
			BladeMotionState defender{}, attacker{};
			defender.linearVelMps = simd_make_float3( 0.f, 0.f, .15f );
			defender.pressForceN = in.defenderPressForceN;
			defender.desc = swordOf( 1.2f, .95f, 600.f );
			attacker.hiltPosM = simd_make_float3( -.72f, in.crossingOnDefenderM, .01f );
			attacker.tipPosM = simd_make_float3( .13f, in.crossingOnDefenderM, .01f );
			attacker.edgeDirUnit = simd_make_float3( 0.f, -1.f, 0.f );
			attacker.linearVelMps = in.attackerVelMps;
			attacker.pressForceN = in.attackerPressForceN;
			attacker.desc = defender.desc;
			const BladeBindResult found = BladeContactMechanics( config ).solveBladeOnBladeBind( defender, attacker, in.dtS );
			return Parry{ BladeBindRegime( found.regime ), found.leverageRatioAOverB, found.normalImpulseMagNs,
						  found.tangentialSlideSpeedMps, found.sparkIntensity01, found.contactFracA01, found.contactFracB01,
						  found.linearImpulseOnANs, found.angularImpulseOnANms, found.windTorqueOnANm, found.contactPosAM };
		} )
		.sweep( "attackerVelMps.x", 0., 8. );

	// --- Other frames, doors and clocks ----------------------------------------------------------------

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/NonEuclideanAndMultiFramePhysics.hpp",
			 "Gravity, centrifugal and Coriolis acceleration by frame" )
		.input( planet() )
		.input<Probe>()
		.names( "kind", frameKinds )
		.limit( "muGravM3PerS2", 0., 1.e6 )
		.limit( "coreRadiusM", .001, 100. )
		.limit( "angularVelRadPerS", -5., 5. )
		.limit( "posM", -100., 100. )
		.limit( "velMps", -100., 100. )
		.answer( "accelerationMps2",
				 []( const GravityFrameDesc& frame, const Probe& in ) { return evalGravityFrameAcceleration( frame, in.posM, in.velMps ); } )
		.sweep( "posM.x", .25, 12. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/NonEuclideanAndMultiFramePhysics.hpp",
			 "Free flight in a rotating ring or planetary frame", "Orbit" )
		.config<NonEuclideanAndMultiFramePhysicsConfig>()
		.input( ring() )
		.input<Launch>()
		.names( "kind", frameKinds )
		.limit( "muGravM3PerS2", 0., 1.e6 )
		.limit( "coreRadiusM", .001, 100. )
		.limit( "angularVelRadPerS", -5., 5. )
		.limit( "posM", -100., 100. )
		.limit( "properVelMps", -100., 100. )
		.make( []( const NonEuclideanAndMultiFramePhysicsConfig& config, const GravityFrameDesc& frame, const Launch& in ) {
			Coasting made{ NonEuclideanPhysicsWorld( config ), frame };
			(void)made.world.addGravityFrame( frame );
			MultiFrameRigidBody body{};
			body.posM = in.posM;
			body.properVelMps = in.properVelMps;
			body.worldInertiaKgM2 = ne_detail::makeDiagonalMat3( 1.f, 1.f, 1.f );
			made.body = made.world.addBody( body );
			return made;
		} )
		.step( []( Coasting& coasting, float dt ) { coasting.world.step( dt ); } )
		.answer( []( const Coasting& coasting ) {
			const MultiFrameRigidBody& body = coasting.world.body( coasting.body );
			return Flight{ body.posM, body.properVelMps, evalGravityFrameAcceleration( coasting.frame, body.posM, body.properVelMps ),
						   body.properTimeAccumS };
		} )
		.during( 2., 100. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/NonEuclideanAndMultiFramePhysics.hpp",
			 "Portal crossing with conserved energy and momentum", "Portal" )
		.config<NonEuclideanAndMultiFramePhysicsConfig>()
		.input<Thrown>()
		.limit( "posM", -3., 3. )
		.limit( "properVelMps", -40., 40. )
		.limit( "angularVelRadPerS", -20., 20. )
		.limit( "massKg", .05, 100. )
		.limit( "colliderRadiusM", .05, 1. )
		.make( []( const NonEuclideanAndMultiFramePhysicsConfig& config, const Thrown& in ) {
			Gated made{ NonEuclideanPhysicsWorld( config ) };
			PortalGateDesc entry{}, exit{};
			entry.halfWidthM = exit.halfWidthM = 1.5f;
			entry.halfHeightM = exit.halfHeightM = 2.f;
			exit.centerM = simd_make_float3( 25.f, 10.f, 4.f );
			exit.normalUnit = simd_normalize( simd_make_float3( .8f, 0.f, .6f ) );
			exit.upUnit = simd_normalize( simd_make_float3( -.6f, 0.f, .8f ) );
			(void)made.world.addPortalPair( entry, exit );
			MultiFrameRigidBody body{};
			body.posM = in.posM;
			body.properVelMps = in.properVelMps;
			body.angularVelRadPerS = in.angularVelRadPerS;
			body.massKg = in.massKg;
			body.colliderRadiusM = in.colliderRadiusM;
			body.worldInertiaKgM2 = ne_detail::makeDiagonalMat3( .25f, .45f, .7f );
			made.body = made.world.addBody( body );
			return made;
		} )
		.step( []( Gated& gated, float dt ) { gated.world.step( dt ); } )
		.answer( []( const Gated& gated ) {
			const MultiFrameRigidBody& body = gated.world.body( gated.body );
			const PortalGhostClone& ghost = gated.world.ghostClone( gated.body );
			return Through{ body.posM, body.properVelMps, body.angularVelRadPerS, body.straddlingPortal, ghost.valid,
							body.portalTransferCount, ne_detail::computeBodyKineticEnergyJ( body ),
							ne_detail::computeBodyAngularMomentumNms( body ), ghost.posM };
		} )
		.during( .2, 100. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/NonEuclideanAndMultiFramePhysics.hpp",
			 "Projectile through a local time-dilation bubble", "TimeDilation" )
		.config<NonEuclideanAndMultiFramePhysicsConfig>()
		.input<Bubbles>()
		.input<Shot>()
		.limit( "slow.innerRadiusM", 0., 20. )
		.limit( "slow.outerRadiusM", .1, 20. )
		.limit( "slow.coreTimeScale", .01, 4. )
		.limit( "wide.innerRadiusM", 0., 40. )
		.limit( "wide.outerRadiusM", .1, 40. )
		.limit( "wide.coreTimeScale", .01, 4. )
		.limit( "properVelMps", -100., 100. )
		.limit( "massKg", .01, 100. )
		.make( []( const NonEuclideanAndMultiFramePhysicsConfig& config, const Bubbles& bubbles, const Shot& in ) {
			Dilated made{ NonEuclideanPhysicsWorld( config ) };
			(void)made.world.addTimeDilationBubble( bubbles.slow );
			(void)made.world.addTimeDilationBubble( bubbles.wide );
			MultiFrameRigidBody body{};
			body.properVelMps = in.properVelMps;
			body.massKg = in.massKg;
			body.worldInertiaKgM2 = ne_detail::makeDiagonalMat3( .01f, .01f, .01f );
			made.body = made.world.addBody( body );
			return made;
		} )
		.step( []( Dilated& dilated, float dt ) { dilated.world.step( dt ); } )
		.answer( []( const Dilated& dilated, const NonEuclideanAndMultiFramePhysicsConfig& config ) {
			const MultiFrameRigidBody& body = dilated.world.body( dilated.body );
			return Slowed{ body.posM, body.worldVelMps, body.properVelMps, body.localTimeScale, body.properTimeAccumS,
						   evaluateTimeDilationAtPoint( dilated.world.timeBubbles(), body.posM, config.minTimeScale, config.maxTimeScale ) };
		} )
		.during( 2.5, 100. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/NonEuclideanAndMultiFramePhysics.hpp",
			 "Magnetic boot hold, traction and alignment on a hull", "MagBoots" )
		.config<NonEuclideanAndMultiFramePhysicsConfig>()
		.input<Boots>()
		.limit( "surfaceGapM", -.05, 1. )
		.limit( "tiltDeg", 0., 180. )
		.limit( "pullAwayN", 0., 5000. )
		.limit( "frictionMu", 0., 2. )
		.limit( "colliderRadiusM", .05, 1. )
		.answer( []( const Boots& in, const NonEuclideanAndMultiFramePhysicsConfig& config ) {
			MagBootHullSurface hull{};
			hull.pointOnSurfaceM = simd_make_float3( 0.f, 0.f, 5.f );
			hull.outwardNormalUnit = simd_make_float3( 0.f, 0.f, -1.f );
			hull.ferromagnetic = in.ferromagnetic;
			hull.frictionMu = in.frictionMu;
			const float tilt = in.tiltDeg * radPerDeg;
			return evaluateMagBootLock( config, simd_make_float3( 0.f, 0.f, 5.f - in.colliderRadiusM - in.surfaceGapM ),
										simd_make_float3( std::sin( tilt ), 0.f, -std::cos( tilt ) ), simd_make_float3( 0.f, 0.f, 0.f ),
										in.colliderRadiusM, hull, in.bootsEnabled, in.pullAwayN * hull.outwardNormalUnit );
		} )
		.sweep( "surfaceGapM", 0., .4 );
} };

} // namespace
