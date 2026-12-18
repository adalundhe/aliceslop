// Physics: cars, tanks, aircraft, boats and the machinery that moves things.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/Vehicles/VehicleAndMachineryDynamics.hpp"

#include <memory>

using namespace engine::physics::vehicles;
using Config = VehicleAndMachineryDynamicsConfig;

namespace {

// The ground a world is asked to stand on, which is flat and of one kind.
struct Ground {
	GroundContactSample sample{};

	static bool query( void* ground, VehVec3, GroundContactSample& out ) noexcept {
		out = static_cast<const Ground*>( ground )->sample;
		return true;
	}
};

// --- A car -----------------------------------------------------------------------------------------------

struct Car {
	GroundSurfaceKind surfaceKind = kGroundSurfaceDryAsphalt;
	float massKg = 1480.f;
	DrivetrainLayout drivetrainLayout = kDrivetrainRwd;
	DifferentialKind rearDiffKind = kDifferentialLimitedSlip;
	bool enableAbs = true, enableTcs = true, enableEsp = true;
};

struct Driven {
	VehicleAndMachineryWorld world;
	Ground ground;
	WheeledVehicleHandle car;

	explicit Driven( const Config& config ) : world( config ) {}
};

struct Wheel {
	float normalLoadN = 0.f, compressionM = 0.f;
	float slipRatio = 0.f, slipAngleRad = 0.f;
	float longForceN = 0.f, latForceN = 0.f;
};

struct CarState {
	float forwardSpeedMps = 0.f, engineRpm = 0.f;
	uint32_t currentGear = 0;
	float turboBoostBar = 0.f;
	float yawRateRadS = 0.f, referenceYawRateRadS = 0.f;
	bool absActive = false, tcsActive = false, espActive = false;
	Wheel frontLeft, frontRight, rearLeft, rearRight;
	VehVec3 positionM{};
};

[[nodiscard]] Wheel told( const WheelRuntimeState& wheel ) {
	return { wheel.normalLoadN,		wheel.compressionM,	 wheel.relaxedKappa,
			 wheel.relaxedAlphaRad, wheel.tireForce.fxN, wheel.tireForce.fyN };
}

// --- A tank ----------------------------------------------------------------------------------------------

// The soft mud of the engine's own test, by Bekker's measures of it.
struct Field {
	GroundSurfaceKind surfaceKind = kGroundSurfaceMud;
	BekkerSoilParams soil{ 1800.f, .28f, .045f, 10000.f, 180000.f, .70f };
	float massKg = 34000.f, trackWidthM = .60f;
};

struct Tracked {
	VehicleAndMachineryWorld world;
	Ground ground;
	TrackedVehicleHandle tank;

	explicit Tracked( const Config& config ) : world( config ) {}
};

struct Track {
	float beltSpeedMps = 0.f, sinkageM = 0.f, meanGroundPressurePa = 0.f;
	float compactionResistanceN = 0.f, longitudinalForceN = 0.f;
	uint32_t groundedRoadwheels = 0;
};

struct TankState {
	float forwardSpeedMps = 0.f, yawRateRadS = 0.f, yawRad = 0.f;
	Track left, right;
};

// --- An aircraft -----------------------------------------------------------------------------------------

struct Aircraft {
	float massKg = 1050.f, startSpeedMps = 55.f, startAltitudeM = 500.f;
};

struct Flown {
	VehicleAndMachineryWorld world;
	FixedWingHandle aircraft;

	explicit Flown( const Config& config ) : world( config ) {}
};

struct FlightState {
	float airspeedMps = 0.f, altitudeM = 0.f, angleOfAttackRad = 0.f;
	// As the engine turns it about its left: more is nose down.
	float pitchNoseDownRad = 0.f, rollRad = 0.f;
	float totalLiftN = 0.f, totalDragN = 0.f, thrustN = 0.f;
	float maxStallFactor01 = 0.f;
	bool stalled = false;
};

// --- A rotor ---------------------------------------------------------------------------------------------

// The helicopter of the engine's own test in a hover: 1600 kg on a disc 5.2 m in radius.
struct Rotor {
	float climbVelMps = -8.f, horizSpeedMps = 0.f;
	float thrustN = 15690.f, diskAreaM2 = 84.95f;
};

struct Inflow {
	float inducedVelMps = 0.f, hoverInducedVelMps = 0.f, vrsSeverity01 = 0.f;
};

// --- A boat ----------------------------------------------------------------------------------------------

enum class Craft { PlaningHull, WaterjetHull, Hydrofoil };

struct Boat {
	Craft craft = Craft::PlaningHull;
	float startSpeedMps = 0.f;
};

struct Afloat {
	VehicleAndMachineryWorld world;
	WatercraftHandle boat;

	explicit Afloat( const Config& config ) : world( config ) {}
};

struct BoatState {
	float forwardSpeedThroughWaterMps = 0.f, froudeNumber = 0.f, planingBlend01 = 0.f;
	// The pitch is as the engine turns it about its left: more is bow down.
	float hullDraftM = 0.f, hullKeelClearanceM = 0.f, pitchBowDownRad = 0.f;
	float buoyancyForceN = 0.f, planingLiftN = 0.f, hydrofoilLiftN = 0.f, thrustN = 0.f;
	uint32_t submergedHullPanels = 0;
	bool foilBorne = false;
};

// --- Machinery -------------------------------------------------------------------------------------------

struct Hoist {
	float loadMassKg = 500.f, maxTensionN = 12000.f;
	float drumRadiusM = .20f, maxBrakeTorqueNm = 4500.f;
};

struct Hoisted {
	VehicleAndMachineryWorld world;
	CableWinchHandle winch;

	explicit Hoisted( const Config& config ) : world( config ) {}
};

struct Gears {
	float stageRatio = 4.f, stageEfficiency01 = .92f, backlashRad = .02f;
	float outputInertiaKgM2 = 1.2f;
};

struct Geared {
	VehicleAndMachineryWorld world;
	GearTrainHandle gears;

	explicit Geared( const Config& config ) : world( config ) {}
};

struct GearState {
	float inputOmegaRadS = 0.f, outputOmegaRadS = 0.f;
	float transmittedOutputTorqueNm = 0.f, inputPowerW = 0.f, outputPowerW = 0.f;
	bool inBacklashDeadzone = false;
};

constexpr const char* header = "OrraMetal/Engine/Physics/Vehicles/VehicleAndMachineryDynamics.hpp";

const orra::bench::Bound vehicles{ []( orra::bench::Bindings& bind ) {
	bind.at( header, "Car drivetrain, tyre slip and stability control" )
		.config<Config>()
		.input<Car>()
		.input<WheeledVehicleControls>()
		.limit( "massKg", 400., 6000. )
		.limit( "throttle01", 0., 1. )
		.limit( "brake01", 0., 1. )
		.limit( "handbrake01", 0., 1. )
		.limit( "steerCmd", -1., 1. )
		.limit( "clutchCmd", 0., 1. )
		.make( []( const Config& config, const Car& in ) {
			auto made = std::make_unique<Driven>( config );
			made->ground.sample.surfaceKind = in.surfaceKind;
			made->world.setGroundQueryCallback( &Ground::query, &made->ground );
			WheeledVehicleSpec spec = makeSportsSedanSpec();
			spec.massKg = in.massKg;
			spec.drivetrainLayout = in.drivetrainLayout;
			spec.rearDiffKind = in.rearDiffKind;
			spec.enableAbs = in.enableAbs;
			spec.enableTcs = in.enableTcs;
			spec.enableEsp = in.enableEsp;
			made->car = made->world.createWheeledVehicle( spec );
			return made;
		} )
		.step( []( Driven& made, const WheeledVehicleControls& in, float dt ) {
			(void)made.world.setWheeledControls( made.car, in );
			made.world.stepFixed( dt );
		} )
		.answer( []( const Driven& made ) -> std::optional<CarState> {
			const WheeledVehicleState* car = made.world.wheeledState( made.car );
			if ( !car )
				return std::nullopt;
			return CarState{ car->forwardSpeedMps,
							 car->engineRpm,
							 car->currentGear,
							 car->turboBoostBar,
							 car->yawRateRadS,
							 car->referenceYawRateRadS,
							 car->absActive,
							 car->tcsActive,
							 car->espActive,
							 told( car->wheels[0] ),
							 told( car->wheels[1] ),
							 told( car->wheels[2] ),
							 told( car->wheels[3] ),
							 car->body.positionM };
		} )
		// Flat out through the gears, a bend, and then everything on the brakes with the clutch out, as the engine's
		// own test brakes. With the clutch left in, the idling engine goes on driving the wheels.
		.over( "throttle01", { { 0., 1. }, { 7., 1. }, { 7., .25 }, { 10., .25 }, { 10., 0. } } )
		.over( "steerCmd", { { 7., 0. }, { 7.3, .12 }, { 9.7, .12 }, { 10., 0. } } )
		.over( "brake01", { { 10., 0. }, { 10., 1. } } )
		.over( "clutchCmd", { { 10., 0. }, { 10., 1. } } )
		.during( 14., 120. );

	bind.at( header, "Combined-slip tyre force by Pacejka MF6.2", "Tyre" )
		.input<PacejkaEvalInput>( [] {
			PacejkaEvalInput start;
			start.normalLoadN = 4000.f;
			start.longSlipRatio = -.05f;
			return start;
		}() )
		.input<PacejkaMf62Params>( "tyre" )
		.limit( "normalLoadN", 0., 16000. )
		.limit( "longSlipRatio", -1., 1. )
		.limit( "slipAngleRad", -.6, .6 )
		.limit( "camberAngleRad", -.2, .2 )
		.limit( "surfaceFrictionScale", .02, 2.5 )
		.answer( []( const PacejkaEvalInput& in, const PacejkaMf62Params& tyre ) { return evaluatePacejkaMf62( tyre, in ); } )
		.sweep( "slipAngleRad", -.4, .4 );

	bind.at( header, "Tank skid steering and soft-soil sinkage", "Tank" )
		.config<Config>()
		.input<Field>()
		.input<TrackedVehicleControls>()
		.limit( "massKg", 2000., 80000. )
		.limit( "trackWidthM", .1, 1.5 )
		.limit( "throttleCmd", -1., 1. )
		.limit( "steerCmd", -1., 1. )
		.limit( "brake01", 0., 1. )
		.make( []( const Config& config, const Field& in ) {
			auto made = std::make_unique<Tracked>( config );
			made->ground.sample.surfaceKind = in.surfaceKind;
			made->ground.sample.soil = in.soil;
			made->world.setGroundQueryCallback( &Ground::query, &made->ground );
			TrackedVehicleSpec spec = makeArmoredTankSpec();
			spec.massKg = in.massKg;
			spec.trackWidthM = in.trackWidthM;
			made->tank = made->world.createTrackedVehicle( spec );
			return made;
		} )
		.step( []( Tracked& made, const TrackedVehicleControls& in, float dt ) {
			(void)made.world.setTrackedControls( made.tank, in );
			made.world.stepFixed( dt );
		} )
		.answer( []( const Tracked& made ) -> std::optional<TankState> {
			const TrackedVehicleState* tank = made.world.trackedState( made.tank );
			if ( !tank )
				return std::nullopt;
			const auto side = []( const TrackSideState& track ) {
				return Track{ track.beltSpeedMps,		   track.sinkageM,			 track.meanGroundPressurePa,
							  track.compactionResistanceN, track.longitudinalForceN, track.groundedRoadwheels };
			};
			return TankState{ tank->forwardSpeedMps, tank->yawRateRadS, detail::quatYawRad( tank->body.orientation ),
							  side( tank->leftTrack ), side( tank->rightTrack ) };
		} )
		.over( "throttleCmd", { { .5, 0. }, { .5, .65 }, { 6., .65 }, { 6., 0. } } )
		.over( "steerCmd", { { 4., 0. }, { 4., .3 }, { 6., .3 }, { 7., 1. } } )
		.during( 11., 120. );

	bind.at( header, "Light aircraft stall entry and recovery", "Aircraft" )
		.config<Config>()
		.input<Aircraft>()
		.input<FixedWingControls>()
		.limit( "massKg", 300., 5000. )
		.limit( "startSpeedMps", 10., 120. )
		.limit( "startAltitudeM", 50., 5000. )
		.limit( "throttle01", 0., 1. )
		.limit( "elevatorCmd", -1., 1. )
		.limit( "aileronCmd", -1., 1. )
		.limit( "rudderCmd", -1., 1. )
		.limit( "flap01", 0., 1. )
		.make( []( const Config& config, const Aircraft& in ) {
			auto made = std::make_unique<Flown>( config );
			FixedWingSpec spec = makeLightTrainerAircraftSpec();
			spec.massKg = in.massKg;
			made->aircraft = made->world.createFixedWing( spec, { 0.f, 0.f, in.startAltitudeM }, { in.startSpeedMps, 0.f, 0.f } );
			return made;
		} )
		.step( []( Flown& made, const FixedWingControls& in, float dt ) {
			(void)made.world.setFixedWingControls( made.aircraft, in );
			made.world.stepFixed( dt );
		} )
		.answer( []( const Flown& made ) -> std::optional<FlightState> {
			const FixedWingState* aircraft = made.world.fixedWingState( made.aircraft );
			if ( !aircraft )
				return std::nullopt;
			const VehQuat way = aircraft->body.orientation;
			return FlightState{ aircraft->airspeedMps,		aircraft->body.positionM.z,	  aircraft->angleOfAttackRad,
								detail::quatPitchRad( way ), detail::quatRollRad( way ), aircraft->totalLiftN,
								aircraft->totalDragN,		aircraft->thrustN,			  aircraft->maxStallFactor01,
								aircraft->stalled };
		} )
		.over( "throttle01", { { 0., .71 }, { 3., .71 }, { 3., 0. }, { 7., 0. }, { 7., 1. }, { 10., .8 } } )
		.over( "elevatorCmd", { { 3., 0. }, { 3., 1. }, { 7., 1. }, { 7., -.45 }, { 7.75, -.45 }, { 7.75, 0. } } )
		.during( 16., 120. );

	bind.at( header, "Rotor inflow and vortex ring state by descent rate", "Rotor" )
		.config<Config>()
		.input<Rotor>()
		.limit( "climbVelMps", -60., 30. )
		.limit( "horizSpeedMps", 0., 80. )
		.limit( "thrustN", 100., 200000. )
		.limit( "diskAreaM2", 1., 500. )
		.answer( []( const Rotor& in, const Config& config ) {
			Inflow out;
			out.inducedVelMps = evaluateRotorInducedVelocityBemt(
				in.thrustN, config.defaultAirDensityKgM3, in.diskAreaM2, in.climbVelMps, in.horizSpeedMps,
				config.vrsAdvanceWashoutSpeedRatio, out.vrsSeverity01, out.hoverInducedVelMps );
			return out;
		} )
		.sweep( "climbVelMps", -30., 10. );

	bind.at( header, "Boat planing onset and hydrofoil take-off", "Boat" )
		.config<Config>()
		.input<Boat>()
		.input<WatercraftControls>()
		.limit( "startSpeedMps", 0., 25. )
		.limit( "throttleCmd", -1., 1. )
		.limit( "rudderCmd", -1., 1. )
		.limit( "foilPitchCmd", -1., 1. )
		.make( []( const Config& config, const Boat& in ) {
			auto made = std::make_unique<Afloat>( config );
			WatercraftSpec spec = in.craft == Craft::Hydrofoil ? makeHydrofoilCraftSpec() : makePlaningBoatSpec();
			if ( in.craft == Craft::WaterjetHull )
				spec.propulsionKind = kWaterPropulsionWaterjet;
			made->boat = made->world.createWatercraft( spec );
			if ( WatercraftState* boat = made->world.watercraftStateMutable( made->boat ) )
				boat->body.velocityMps = { in.startSpeedMps, 0.f, 0.f };
			return made;
		} )
		.step( []( Afloat& made, const WatercraftControls& in, float dt ) {
			(void)made.world.setWatercraftControls( made.boat, in );
			made.world.stepFixed( dt );
		} )
		.answer( []( const Afloat& made ) -> std::optional<BoatState> {
			const WatercraftState* boat = made.world.watercraftState( made.boat );
			if ( !boat )
				return std::nullopt;
			return BoatState{ boat->forwardSpeedThroughWaterMps,
							  boat->froudeNumber,
							  boat->planingBlend01,
							  boat->hullDraftM,
							  boat->hullKeelClearanceM,
							  detail::quatPitchRad( boat->body.orientation ),
							  boat->buoyancyForceN,
							  boat->planingLiftN,
							  boat->hydrofoilLiftN,
							  boat->thrustN,
							  boat->submergedHullPanels,
							  boat->foilBorne };
		} )
		.over( "throttleCmd", { { 0., 0. }, { 2., 0. }, { 2., 1. }, { 10., 1. }, { 10., 0. } } )
		.during( 14., 120. );

	bind.at( header, "Cable winch hoist, holding brake and tension limit", "Winch" )
		.config<Config>()
		.input<Hoist>()
		.input<CableWinchControls>()
		.limit( "loadMassKg", 1., 5000. )
		.limit( "maxTensionN", 100., 100000. )
		.limit( "drumRadiusM", .05, 1. )
		.limit( "maxBrakeTorqueNm", 0., 20000. )
		.limit( "motorTorqueNm", -8000., 8000. )
		.limit( "brake01", 0., 1. )
		.make( []( const Config& config, const Hoist& in ) {
			auto made = std::make_unique<Hoisted>( config );
			CableWinchSpec spec{};
			spec.loadMassKg = in.loadMassKg;
			spec.maxTensionN = in.maxTensionN;
			spec.drumRadiusM = in.drumRadiusM;
			spec.maxBrakeTorqueNm = in.maxBrakeTorqueNm;
			made->winch = made->world.createCableWinch( spec );
			return made;
		} )
		.step( []( Hoisted& made, const CableWinchControls& in, float dt ) {
			(void)made.world.setCableWinchControls( made.winch, in );
			made.world.stepFixed( dt );
		} )
		.answer( []( const Hoisted& made ) -> std::optional<CableWinchState> {
			const CableWinchState* winch = made.world.cableWinchState( made.winch );
			return winch ? std::optional( *winch ) : std::nullopt;
		} )
		.over( "motorTorqueNm", { { 0., 1500. }, { 2.5, 1500. }, { 2.5, 0. }, { 5., 0. }, { 5., 3500. } } )
		.over( "brake01", { { 2.5, 0. }, { 2.5, 1. }, { 4.5, 1. }, { 4.5, 0. } } )
		.during( 6.5, 120. );

	bind.at( header, "Gear train backlash under a reversing torque", "Gears" )
		.config<Config>()
		.input<Gears>()
		.input<GearTrainControls>()
		.limit( "stageRatio", .1, 50. )
		.limit( "backlashRad", 0., .5 )
		.limit( "outputInertiaKgM2", .01, 100. )
		.limit( "inputTorqueNm", -500., 500. )
		.limit( "loadTorqueNm", -2000., 2000. )
		.make( []( const Config& config, const Gears& in ) {
			auto made = std::make_unique<Geared>( config );
			GearTrainSpec spec{};
			spec.stageRatios[0] = in.stageRatio;
			spec.stageEfficiencies[0] = in.stageEfficiency01;
			spec.stageBacklashRad[0] = in.backlashRad;
			spec.shaftInertiasKgM2[1] = in.outputInertiaKgM2;
			made->gears = made->world.createGearTrain( spec );
			return made;
		} )
		.step( []( Geared& made, const GearTrainControls& in, float dt ) {
			(void)made.world.setGearTrainControls( made.gears, in );
			made.world.stepFixed( dt );
		} )
		.answer( []( const Geared& made ) -> std::optional<GearState> {
			const GearTrainState* gears = made.world.gearTrainState( made.gears );
			if ( !gears )
				return std::nullopt;
			return GearState{ gears->shaftOmegaRadS[0],			gears->shaftOmegaRadS[1], gears->transmittedOutputTorqueNm,
							  gears->inputPowerW,				gears->outputPowerW,	  gears->inBacklashDeadzone };
		} )
		.over( "inputTorqueNm", { { 0., 50. }, { .6, 50. }, { .6, -50. }, { 1.2, -50. }, { 1.2, 50. } } )
		.during( 1.8, 480. );
} };

} // namespace
