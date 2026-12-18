// Physics: ground that slumps and takes a wheel, wings and rotors, and hulls that float, drive and founder.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/FrontierNext/FlightAndAeroSurfacePhysics.hpp"
#include "Engine/Physics/FrontierNext/GranularAndTerramechanicsEngine.hpp"
#include "Engine/Physics/FrontierNext/NavalAndSubmergedHydrodynamics.hpp"

using namespace engine::physics::frontier;
using orra::bench::Picture;

namespace {

// --- Ground ------------------------------------------------------------------------------------------

// The engine test's column of sand let go on bare rock, and more of it poured onto the heap afterwards.
struct Heap {
	GranularMaterialKind material = kGranularDrySand;
	float columnRadiusM = .9f, columnHeightM = 2.8f;
	float compaction01 = 0.f, moisture01 = 0.f;
	float pourDepthMps = 0.f, pourRadiusM = .5f;
};
constexpr GranularVec2 heapCentreM{ .1f, .1f };

// GranularTelemetry, with what the heap does first.
struct Slumped {
	float maxSurfaceHeightM = 0.f, meanActiveSlopeDeg = 0.f, coneEquivalentAngleDeg = 0.f, maxSlopeAngleDeg = 0.f;
	uint32_t avalanchingCellCount = 0, jammedCellCount = 0;
	double totalConservedVolumeM3 = 0.;
	// The row of cells through the middle of the heap.
	std::vector<float> granularDepthM;
};

// The engine test's tyre: four kilonewtons on a quarter of a metre by 22 cm, slipping by a fifth.
struct Tread {
	GranularMaterialKind material = kGranularDrySand;
	float normalLoadN = 4000.f, contactWidthM = .25f, contactLengthM = .22f, slipRatio = .2f;
	float moisture01 = 0.f, compaction01 = 0.f;
};

// The engine test's wheel on half a metre of loose ground: 4.5 kN on 30 cm by 30 cm, slipping by a quarter. It is
// set down one contact length further at every step, so that no stretch of ground is rolled twice.
struct Wheel {
	GranularMaterialKind material = kGranularDrySand;
	float bedDepthM = .5f, moisture01 = 0.f, compaction01 = 0.f;
	float normalLoadN = 4500.f, tireWidthM = .3f, contactLengthM = .3f, slipRatio = .25f;
};
constexpr float wheelStartXM = -7.f, sectionXM = -5.f;
struct Track {
	GranularAndTerramechanicsEngine ground;
	float wheelXM = wheelStartXM;
	TerramechanicsContactResult contact{};
};
struct Rutted {
	float maxRutDepthM = 0.f, maxSurfaceHeightM = 0.f, wheelXM = 0.f;
	double totalConservedVolumeM3 = 0.;
	TerramechanicsContactResult contact{};
	// The ground along the wheel's path, and across it two metres from where the wheel began.
	std::vector<float> depthAlongM, depthAcrossM;
};

// --- Air ---------------------------------------------------------------------------------------------

// One section of a wing, as the engine's test flies it: seven degrees, 45 m/s, a hundred metres up.
struct Section {
	float alphaRad = .122173f, controlDeflectionRad = 0.f, flap01 = 0.f, spoiler01 = 0.f;
	float altitudeAboveGroundM = 100.f, wingspanM = 10.f, airspeedMps = 45.f, chordM = 1.4f, simTimeSec = 0.f;
	float aspectRatio = 8.f, clMax = 1.52f, stallAlphaPosRad = .244f;
};

// Where the engine test's trainer begins.
struct Launch {
	float altitudeM = 80.f, airspeedMps = 42.f;
};
struct Flown {
	float altitudeM = 0.f, verticalSpeedMps = 0.f;
	FixedWingTelemetry telemetry{};
	FlightVec3 positionM{};
	FlightQuat orientation{};
};

[[nodiscard]] FixedWingControlInput cruising() {
	FixedWingControlInput out{};
	out.throttle01 = .65f;
	return out;
}
[[nodiscard]] AeroWindShearField calm() {
	AeroWindShearField out{};
	out.baseWindMps = FlightVec3{ 0.f, 0.f, 0.f };
	return out;
}

// The engine test's helicopter, in the air it is flown through.
struct Rotor {
	float massKg = 2200.f, altitudeM = 150.f, climbVelMps = 0.f, forwardSpeedMps = 0.f, rotorOmegaRadS = 38.f;
	float collectiveRad = .145f, engineThrottle01 = 1.f;
};
struct Descent {
	float rotorOmegaRadS = 0.f, altitudeM = 0.f, climbVelMps = 0.f;
};

// The engine test's sail, trimmed 32 degrees off a wind that freshens.
struct Trim {
	float trimRad = .558505f, widthM = 3.6f, heightM = 5.4f;
	uint32_t columns = 6, rows = 7;
	float windSpeedMps = 12.f, shearExponent = .14f, refHeightM = 10.f, gustAmplitudeMps = 0.f;
};
// The engine test's square canopy, let down through still air.
struct Drop {
	float descentSpeedMps = 10.f, sideM = 4.f;
	uint32_t cellsAcross = 6;
};

[[nodiscard]] AeroClothMaterialParams sailcloth() {
	AeroClothMaterialParams out{};
	out.normalDragCoeff = 1.15f;
	out.sailLiftCoeff = 1.55f;
	out.porosity01 = .01f;
	out.billowingGain = .45f;
	out.camberLiftBias = .22f;
	return out;
}
[[nodiscard]] AeroClothMaterialParams canopyCloth() {
	AeroClothMaterialParams out{};
	out.normalDragCoeff = 1.45f;
	out.sailLiftCoeff = .35f;
	out.porosity01 = .04f;
	out.billowingGain = .55f;
	return out;
}

// AeroClothTelemetry, with what the cloth pulls with first, and where the cloth is.
struct Filled {
	float downwindDragN = 0.f, lateralTackingLiftN = 0.f, verticalLiftN = 0.f;
	float maxBillowDeflectionM = 0.f, meanBillowPressurePa = 0.f, totalAreaM2 = 0.f;
	FlightVec3 totalAeroForceN{}, totalDragForceN{}, totalLiftForceN{};
	std::vector<simd_float3> posM;
};
[[nodiscard]] Filled filled( const AeroClothPatchSolver& cloth ) {
	const AeroClothTelemetry& told = cloth.lastTelemetry();
	Filled out{ told.downwindDragN, told.lateralTackingLiftN, told.verticalLiftN,	 told.maxBillowDeflectionM, told.meanBillowPressurePa,
				told.totalAreaM2,	told.totalAeroForceN,	  told.totalDragForceN, told.totalLiftForceN,	   {} };
	for ( const AeroClothVertex& each : cloth.vertices() )
		out.posM.push_back( simd_float3{ each.posM.x, each.posM.y, each.posM.z } );
	return out;
}

// --- Water -------------------------------------------------------------------------------------------

// The engine test's hull of twelve metres and 26 tonnes, heeled over and let go, and then holed on its port side.
struct Hull {
	float lengthM = 12.f, beamM = 4.f, depthM = 2.6f, massKg = 26000.f;
	float initialRollDeg = 8.f;
	// Of each of the three compartments on the port side.
	float portBreachAreaM2 = 0.f, bilgePumpM3S = 0.f;
};

// VesselHydroTelemetry, with how the hull lies first.
struct Afloat {
	float rollAngleDeg = 0.f, pitchAngleDeg = 0.f, metacentricHeightGmM = 0.f, freeSurfaceGmPenaltyM = 0.f;
	float floodedWaterMassKg = 0.f;
	bool isCapsized = false;
	float totalBuoyancyZN = 0.f, displacedVolumeM3 = 0.f, totalMassKg = 0.f, submergedAreaM2 = 0.f;
	float forwardSpeedMps = 0.f, froudeNumber = 0.f, totalDragN = 0.f, totalPlaningLiftN = 0.f, oarSurgeImpulseN = 0.f;
	NavalVec3 positionM{};
	NavalPropellerOutput propeller{};
	NavalRudderForceResult rudder{};
};

struct Shaft {
	float shaftRpm = 300.f, vesselSurgeVelMps = 2.f;
};

struct Helm {
	float rudderDeflectionRad = .3f, inflowSpeedMps = 8.f;
};

// The engine test's vessel under way, and a place in its wake.
struct Probe {
	simd_float2 probePosM{ .2f, 8.5f };
};
struct Wash {
	KelvinWakeCellGpu probe{};
	// The cells abeam of the probe, from one side of the grid to the other.
	std::vector<float> heightAcrossM;
	// The grid from above: the cusp in red and foam in green. Blue is the height, half for still water and none
	// and all of it for a tenth of a metre below and above.
	Picture cuspFoamHeight;
};

[[nodiscard]] KelvinWakeSourceGpu underWay() {
	KelvinWakeSourceGpu out{};
	out.posXY = NavalVec2{ 20.f, 0.f };
	out.speedMps = 8.5f;
	out.draftM = .85f;
	out.vesselId = 7u;
	return out;
}

const orra::bench::Bound vehicles{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/FrontierNext/GranularAndTerramechanicsEngine.hpp",
			 "Granular column collapse to the angle of repose" )
		.config<GranularAndTerramechanicsConfig>()
		.input<Heap>()
		.limit( "columnRadiusM", .25, 4. )
		.limit( "columnHeightM", .1, 6. )
		.limit( "pourDepthMps", 0., 5. )
		.limit( "pourRadiusM", .25, 3. )
		.make( []( const GranularAndTerramechanicsConfig& config, const Heap& in ) {
			auto made = std::make_unique<GranularAndTerramechanicsEngine>();
			made->init( config );
			made->fillUniformBed( 0.f, 0.f, in.material, in.compaction01, in.moisture01 );
			made->addGranularColumn( heapCentreM.x, heapCentreM.y, in.columnRadiusM, in.columnHeightM, in.material, in.compaction01,
									 in.moisture01 );
			return made;
		} )
		.step( []( GranularAndTerramechanicsEngine& ground, const Heap& in, float dt ) {
			if ( in.pourDepthMps > 0.f ) {
				GranularToolStampGpu pour{};
				pour.centerXY = heapCentreM;
				pour.halfWidthM = pour.halfLengthM = in.pourRadiusM;
				pour.sinkageOrDepthM = in.pourDepthMps * dt;
				pour.stampKind = kGranularStampDeposit;
				pour.materialKind = in.material;
				(void)ground.queueStamp( pour, true );
			}
			ground.stepFixed( dt );
		} )
		.answer( []( const GranularAndTerramechanicsEngine& ground ) {
			const GranularTelemetry told = ground.computeTelemetry();
			Slumped out{ told.maxSurfaceHeightM,	told.meanActiveSlopeDeg, told.coneEquivalentAngleDeg,	 told.maxSlopeAngleDeg,
						 told.avalanchingCellCount, told.jammedCellCount,	 told.totalConservedVolumeM3, {} };
			const GranularAndTerramechanicsConfig& config = ground.config();
			if ( ground.cells().empty() )
				return out;
			const uint32_t row = std::min( config.gridDimY - 1u, uint32_t( std::max( 0.f, ( heapCentreM.y - config.originYM ) / config.cellSizeM ) ) );
			for ( uint32_t x = 0; x < config.gridDimX; ++x )
				out.granularDepthM.push_back( ground.cells()[size_t( row ) * config.gridDimX + x].granularDepthM );
			return out;
		} )
		.line( "granularDepthM", "acrossM", -8., 8. )
		.over( "pourDepthMps", { { 0., 0. }, { 3., 0. }, { 3., 1. }, { 4., 1. }, { 4., 0. } } )
		.during( 7., 60. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/GranularAndTerramechanicsEngine.hpp",
			 "Bekker-Wong sinkage, rolling resistance and traction by slip", "Terramechanics" )
		.config<GranularAndTerramechanicsConfig>()
		.input<Tread>()
		.limit( "normalLoadN", 0., 50000. )
		.limit( "contactWidthM", .02, 1. )
		.limit( "contactLengthM", .04, 1. )
		.limit( "slipRatio", -1., 1. )
		.answer( []( const Tread& in, const GranularAndTerramechanicsConfig& config ) {
			return evaluateBekkerWongContact( in.normalLoadN, in.contactWidthM, in.contactLengthM, in.slipRatio, in.moisture01,
											  in.compaction01, makeGranularMaterialPreset( in.material ), config.gravityMps2 );
		} )
		.sweep( "slipRatio", 0., 1. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/GranularAndTerramechanicsEngine.hpp",
			 "Wheel ruts and berms carved into loose ground", "Rut" )
		.config<GranularAndTerramechanicsConfig>()
		.input<Wheel>()
		.limit( "bedDepthM", .05, 2. )
		.limit( "normalLoadN", 0., 50000. )
		.limit( "tireWidthM", .04, 1.5 )
		.limit( "contactLengthM", .08, 1.5 )
		.limit( "slipRatio", -1., 1. )
		.make( []( const GranularAndTerramechanicsConfig& config, const Wheel& in ) {
			auto made = std::make_unique<Track>();
			made->ground.init( config );
			made->ground.fillUniformBed( 0.f, in.bedDepthM, in.material, in.compaction01, in.moisture01 );
			return made;
		} )
		.step( []( Track& track, const Wheel& in, float dt ) {
			track.contact = track.ground.evaluateTireContact( track.wheelXM, 0.f, GranularVec2{ 1.f, 0.f }, in.normalLoadN, in.tireWidthM,
															  in.contactLengthM, in.slipRatio, true );
			track.ground.stepFixed( dt );
			track.wheelXM += in.contactLengthM;
		} )
		.answer( []( const Track& track ) {
			const GranularTelemetry told = track.ground.computeTelemetry();
			Rutted out{ told.maxRutDepthM, told.maxSurfaceHeightM, track.wheelXM, told.totalConservedVolumeM3, track.contact, {}, {} };
			const GranularAndTerramechanicsConfig& config = track.ground.config();
			const std::span<const GranularCellGpu> cells = track.ground.cells();
			if ( cells.empty() )
				return out;
			const auto cellOf = [&]( float atM, float originM, uint32_t count ) {
				return std::min( count - 1u, uint32_t( std::max( 0.f, ( atM - originM ) / config.cellSizeM ) ) );
			};
			const uint32_t row = cellOf( 0.f, config.originYM, config.gridDimY ), column = cellOf( sectionXM, config.originXM, config.gridDimX );
			for ( uint32_t x = 0; x < config.gridDimX; ++x )
				out.depthAlongM.push_back( cells[size_t( row ) * config.gridDimX + x].granularDepthM );
			for ( uint32_t y = 0; y < config.gridDimY; ++y )
				out.depthAcrossM.push_back( cells[size_t( y ) * config.gridDimX + column].granularDepthM );
			return out;
		} )
		.line( "depthAlongM", "alongM", -8., 8. )
		.line( "depthAcrossM", "acrossM", -8., 8. )
		.over( "normalLoadN", { { 0., 4500. }, { .4, 4500. }, { .4, 12000. } } )
		.during( .8, 60. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/FlightAndAeroSurfacePhysics.hpp",
			 "Airfoil lift, drag and moment through stall" )
		.config<FlightAndAeroSurfacePhysicsConfig>()
		.input<Section>()
		.limit( "alphaRad", -3.1416, 3.1416 )
		.limit( "controlDeflectionRad", -.78, .78 )
		.limit( "altitudeAboveGroundM", 0., 200. )
		.limit( "wingspanM", .25, 80. )
		.limit( "airspeedMps", 0., 340. )
		.limit( "chordM", .05, 10. )
		.limit( "simTimeSec", 0., 10. )
		.limit( "aspectRatio", .5, 30. )
		.limit( "clMax", .2, 3. )
		.limit( "stallAlphaPosRad", .05, .6 )
		.answer( []( const Section& in, const FlightAndAeroSurfacePhysicsConfig& config ) {
			// The rest of the section is the engine's own, and the three that the config keeps come from it.
			AirfoilPolar360Params polar{};
			polar.groundEffectMinFactor = config.defaultGroundEffectMinFactor;
			polar.buffetClAmplitude = config.defaultBuffetClAmplitude;
			polar.buffetStrouhalNumber = config.defaultBuffetStrouhalNumber;
			polar.aspectRatio = in.aspectRatio;
			polar.clMax = in.clMax;
			polar.stallAlphaPosRad = in.stallAlphaPosRad;
			return evaluateAirfoilPolar360( polar, in.alphaRad, in.controlDeflectionRad, in.flap01, in.spoiler01, in.altitudeAboveGroundM,
											in.wingspanM, in.airspeedMps, in.chordM, in.simTimeSec );
		} )
		.sweep( "alphaRad", -.35, .8 );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/FlightAndAeroSurfacePhysics.hpp",
			 "Six-degree-of-freedom flight of a trainer under its controls", "Aircraft" )
		.config<FlightAndAeroSurfacePhysicsConfig>()
		.input<Launch>()
		.input( cruising() )
		.input( "wind", calm() )
		.limit( "altitudeM", 0., 3000. )
		.limit( "airspeedMps", 5., 120. )
		.limit( "aileronCmd", -1., 1. )
		.limit( "elevatorCmd", -1., 1. )
		.limit( "rudderCmd", -1., 1. )
		.make( []( const FlightAndAeroSurfacePhysicsConfig& config, const Launch& in ) {
			FixedWingFlightSolver made;
			made.init( config );
			made.configureDefaultTrainerWingAndTail();
			made.setKinematicState( FlightVec3{ 0.f, 0.f, in.altitudeM }, FlightVec3{ in.airspeedMps, 0.f, 0.f }, flight_detail::qIdentity(),
									FlightVec3{ 0.f, 0.f, 0.f } );
			return made;
		} )
		.step( []( FixedWingFlightSolver& plane, const FixedWingControlInput& controls, const AeroWindShearField& wind, float dt ) {
			plane.stepFixed( controls, wind, dt );
		} )
		.answer( []( const FixedWingFlightSolver& plane ) {
			return Flown{ plane.positionM().z, plane.velocityMps().z, plane.lastTelemetry(), plane.positionM(), plane.orientation() };
		} )
		.over( "elevatorCmd", { { 0., 0. }, { 3., 0. }, { 4., -.6 }, { 7., -.6 }, { 8., 0. } } )
		.during( 12., 120. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/FlightAndAeroSurfacePhysics.hpp",
			 "Rotor thrust through the vortex-ring state", "Rotor" )
		.config<FlightAndAeroSurfacePhysicsConfig>()
		.input<Rotor>()
		.limit( "massKg", 50., 20000. )
		.limit( "altitudeM", 0., 6000. )
		.limit( "climbVelMps", -40., 20. )
		.limit( "forwardSpeedMps", 0., 80. )
		.limit( "rotorOmegaRadS", 4., 80. )
		.limit( "collectiveRad", -.1, .35 )
		.answer( []( const Rotor& in, const FlightAndAeroSurfacePhysicsConfig& config ) {
			RotorcraftBemtSolver rotor;
			rotor.init( config );
			rotor.setState( in.massKg, in.altitudeM, in.climbVelMps, in.forwardSpeedMps, in.rotorOmegaRadS );
			RotorcraftControlInput controls{};
			controls.collectiveRad = in.collectiveRad;
			controls.engineThrottle01 = in.engineThrottle01;
			return rotor.stepFixed( controls, config.fixedTimeStepSec, false );
		} )
		.sweep( "climbVelMps", -25., 10. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/FlightAndAeroSurfacePhysics.hpp",
			 "Engine failure and autorotation of a helicopter", "Autorotation" )
		.config<FlightAndAeroSurfacePhysicsConfig>()
		.input( Rotor{ 2200.f, 300.f, 0.f, 6.f, 38.f, .145f, 1.f } )
		.limit( "massKg", 50., 20000. )
		.limit( "altitudeM", 0., 6000. )
		.limit( "climbVelMps", -40., 20. )
		.limit( "forwardSpeedMps", 0., 80. )
		.limit( "rotorOmegaRadS", 4., 80. )
		.limit( "collectiveRad", -.1, .35 )
		.make( []( const FlightAndAeroSurfacePhysicsConfig& config, const Rotor& in ) {
			RotorcraftBemtSolver made;
			made.init( config );
			made.setState( in.massKg, in.altitudeM, in.climbVelMps, in.forwardSpeedMps, in.rotorOmegaRadS );
			return made;
		} )
		.step( []( RotorcraftBemtSolver& rotor, const Rotor& in, float dt ) {
			RotorcraftControlInput controls{};
			controls.collectiveRad = in.collectiveRad;
			controls.engineThrottle01 = in.engineThrottle01;
			return rotor.stepFixed( controls, dt, true );
		} )
		.answer( []( const RotorcraftBemtSolver& rotor ) {
			return Descent{ rotor.rotorOmegaRadS(), rotor.altitudeM(), rotor.climbVelMps() };
		} )
		.over( "engineThrottle01", { { 0., 1. }, { 2., 1. }, { 2., 0. } } )
		.over( "collectiveRad", { { 0., .145 }, { 2.4, .145 }, { 3.2, .035 } } )
		.during( 12., 120. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/FlightAndAeroSurfacePhysics.hpp",
			 "Sail lift, drag and billowing in a freshening wind", "Sail" )
		.config<FlightAndAeroSurfacePhysicsConfig>()
		.input<Trim>()
		.input( "cloth", sailcloth() )
		.limit( "trimRad", -1.5708, 1.5708 )
		.limit( "widthM", .5, 20. )
		.limit( "heightM", .5, 30. )
		.limit( "columns", 2, 40 )
		.limit( "rows", 2, 40 )
		.limit( "windSpeedMps", 0., 40. )
		.limit( "shearExponent", 0., .5 )
		.limit( "refHeightM", .5, 100. )
		.limit( "gustAmplitudeMps", 0., 15. )
		.make( []( const FlightAndAeroSurfacePhysicsConfig& config, const Trim& in, const AeroClothMaterialParams& cloth ) {
			AeroClothPatchSolver made;
			made.init( config );
			if ( !made.buildGridPatch( in.columns, in.rows, in.widthM, in.heightM, FlightVec3{ 0.f, 0.f, 5.f },
									   FlightVec3{ std::cos( in.trimRad ), std::sin( in.trimRad ), 0.f }, FlightVec3{ 0.f, 0.f, 1.f },
									   kAeroClothSail, cloth ) )
				throw std::runtime_error( "buildGridPatch takes no patch of this size: see max_cloth_vertices" );
			return made;
		} )
		.step( []( AeroClothPatchSolver& sail, const Trim& in, float dt ) {
			AeroWindShearField wind{};
			wind.baseWindMps = FlightVec3{ in.windSpeedMps, 0.f, 0.f };
			wind.shearExponent = in.shearExponent;
			wind.refHeightM = in.refHeightM;
			wind.gustAmplitudeMps = in.gustAmplitudeMps;
			(void)sail.stepFixed( wind, dt );
		} )
		.answer( []( const AeroClothPatchSolver& sail ) { return filled( sail ); } )
		.over( "windSpeedMps", { { 0., 4. }, { 1.5, 12. }, { 3., 12. }, { 3., 20. } } )
		.during( 5., 120. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/FlightAndAeroSurfacePhysics.hpp",
			 "Parachute canopy drag and inflation by descent speed", "Parachute" )
		.config<FlightAndAeroSurfacePhysicsConfig>()
		.input<Drop>()
		.input( "cloth", canopyCloth() )
		.limit( "descentSpeedMps", 0., 60. )
		.limit( "sideM", .5, 20. )
		.limit( "cellsAcross", 2, 32 )
		.make( []( const FlightAndAeroSurfacePhysicsConfig& config, const Drop& in, const AeroClothMaterialParams& cloth ) {
			AeroClothPatchSolver made;
			made.init( config );
			if ( !made.buildGridPatch( in.cellsAcross, in.cellsAcross, in.sideM, in.sideM, FlightVec3{ 0.f, 0.f, 50.f },
									   FlightVec3{ 1.f, 0.f, 0.f }, FlightVec3{ 0.f, 1.f, 0.f }, kAeroClothParachute, cloth ) )
				throw std::runtime_error( "buildGridPatch takes no patch of this size: see max_cloth_vertices" );
			return made;
		} )
		.step( []( AeroClothPatchSolver& canopy, const Drop& in, float dt ) {
			AeroWindShearField still{};
			still.baseWindMps = FlightVec3{ 0.f, 0.f, 0.f };
			still.shearExponent = 0.f;
			(void)canopy.stepFixed( still, dt, FlightVec3{ 0.f, 0.f, -in.descentSpeedMps } );
		} )
		.answer( []( const AeroClothPatchSolver& canopy ) { return filled( canopy ); } )
		.over( "descentSpeedMps", { { 0., 2. }, { 1., 10. }, { 2.5, 10. }, { 3.5, 5. } } )
		.during( 5., 120. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/NavalAndSubmergedHydrodynamics.hpp",
			 "Hull righting, flooding through a breach and capsize" )
		.config<NavalAndSubmergedHydrodynamicsConfig>()
		.input<Hull>()
		.input<NavalVesselControls>()
		.limit( "lengthM", 3., 60. )
		.limit( "beamM", 1., 15. )
		.limit( "depthM", .5, 10. )
		.limit( "massKg", 500., 500000. )
		.limit( "initialRollDeg", -60., 60. )
		.limit( "portBreachAreaM2", 0., 4. )
		.limit( "bilgePumpM3S", 0., 5. )
		.limit( "propellerRpm", -1500., 1500. )
		.limit( "rudderAngleRad", -1.05, 1.05 )
		.make( []( const NavalAndSubmergedHydrodynamicsConfig& config, const Hull& in ) {
			auto made = std::make_unique<NavalAndSubmergedHydrodynamicsEngine>();
			made->init( config );
			made->configureDefaultDisplacementHull( in.lengthM, in.beamM, in.depthM, in.massKg );
			const float half = in.initialRollDeg * kNavalDegToRad / 2.f;
			made->setVesselPose( made->positionM(), NavalVec3{ 0.f, 0.f, 0.f }, NavalQuat{ std::sin( half ), 0.f, 0.f, std::cos( half ) },
								 NavalVec3{ 0.f, 0.f, 0.f } );
			return made;
		} )
		.step( []( NavalAndSubmergedHydrodynamicsEngine& vessel, const Hull& in, const NavalVesselControls& controls, float dt ) {
			// The compartments on the port side are the even ones.
			for ( const uint32_t port : { 0u, 2u, 4u } )
				(void)vessel.setCompartmentBreach( port, in.portBreachAreaM2, in.bilgePumpM3S );
			(void)vessel.stepFixed( controls, dt, false );
		} )
		.answer( []( const NavalAndSubmergedHydrodynamicsEngine& vessel ) {
			const VesselHydroTelemetry& told = vessel.lastTelemetry();
			return Afloat{ told.rollAngleDeg,	  told.pitchAngleDeg,	  told.metacentricHeightGmM, told.freeSurfaceGmPenaltyM,
						   told.floodedWaterMassKg, told.isCapsized,		  told.totalBuoyancyZN,		 told.displacedVolumeM3,
						   told.totalMassKg,		  told.submergedAreaM2,	  told.forwardSpeedMps,		 told.froudeNumber,
						   told.totalDragN,		  told.totalPlaningLiftN, told.oarSurgeImpulseN,	 vessel.positionM(),
						   told.propeller,		  told.rudder };
		} )
		.over( "portBreachAreaM2", { { 0., 0. }, { 5., 0. }, { 5., .9 } } )
		.during( 30., 60. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/NavalAndSubmergedHydrodynamics.hpp",
			 "Propeller thrust and its breakdown by cavitation", "Propeller" )
		.config<NavalAndSubmergedHydrodynamicsConfig>()
		.input<Shaft>()
		.input<NavalPropellerParams>( "propeller" )
		.limit( "shaftRpm", -1600., 1600. )
		.limit( "vesselSurgeVelMps", -5., 25. )
		.limit( "propeller.diameterM", .08, 6. )
		.answer( []( const Shaft& in, const NavalPropellerParams& propeller, const NavalAndSubmergedHydrodynamicsConfig& config ) {
			return evaluatePropellerWithCavitation( propeller, in.shaftRpm, in.vesselSurgeVelMps, config.waterDensityKgM3, config.gravityMps2 );
		} )
		.sweep( "shaftRpm", 60., 1600. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/NavalAndSubmergedHydrodynamics.hpp",
			 "Rudder lift, drag and stall by deflection", "Rudder" )
		.config<NavalAndSubmergedHydrodynamicsConfig>()
		.input<Helm>()
		.input<NavalRudderParams>( "rudder" )
		.limit( "rudderDeflectionRad", -1.05, 1.05 )
		.limit( "inflowSpeedMps", 0., 30. )
		.answer( []( const Helm& in, const NavalRudderParams& rudder, const NavalAndSubmergedHydrodynamicsConfig& config ) {
			return evaluateRudderHydrodynamics( rudder, in.rudderDeflectionRad, in.inflowSpeedMps, config.waterDensityKgM3 );
		} )
		.sweep( "rudderDeflectionRad", 0., 1.05 );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/NavalAndSubmergedHydrodynamics.hpp",
			 "Kelvin wake of a vessel under way", "Wake" )
		.config<NavalAndSubmergedHydrodynamicsConfig>()
		.input( underWay() )
		.input<Probe>()
		.limit( "speedMps", 0., 25. )
		.limit( "hullLengthM", 2., 60. )
		.limit( "hullBeamM", .5, 15. )
		.limit( "draftM", .1, 6. )
		.limit( "wakeAmplitudeScale", 0., 4. )
		.limit( "probePosM", -48., 48. )
		.answer( []( const KelvinWakeSourceGpu& source, const Probe& in, const NavalAndSubmergedHydrodynamicsConfig& config ) {
			NavalAndSubmergedHydrodynamicsEngine sea;
			sea.init( config );
			sea.setWakeSources( std::span<const KelvinWakeSourceGpu>( &source, 1 ) );
			sea.injectKelvinWakeCpu();
			Wash out;
			const KelvinWakeGridUniforms grid = sea.buildWakeUniforms();
			const std::span<const KelvinWakeCellGpu> cells = sea.wakeGrid();
			if ( cells.empty() )
				return out;
			// The cell a place is in, as the engine's test finds it.
			const auto cellOf = []( float atM, float originM, float cellSizeM, uint32_t count ) {
				return uint32_t( std::clamp( int32_t( ( atM - originM ) / cellSizeM ), 0, int32_t( count ) - 1 ) );
			};
			const uint32_t column = cellOf( in.probePosM.x, grid.originXY.x, grid.cellSizeM, grid.dimX );
			const uint32_t row = cellOf( in.probePosM.y, grid.originXY.y, grid.cellSizeM, grid.dimY );
			out.probe = cells[size_t( row ) * grid.dimX + column];
			for ( uint32_t y = 0; y < grid.dimY; ++y )
				out.heightAcrossM.push_back( cells[size_t( y ) * grid.dimX + column].heightOffsetM );
			out.cuspFoamHeight.width = std::min( grid.dimX, orra::bench::largestPicture );
			out.cuspFoamHeight.height = std::min( grid.dimY, orra::bench::largestPicture );
			// North at the top: the last row of the grid first.
			for ( uint32_t y = out.cuspFoamHeight.height; y-- > 0; )
				for ( uint32_t x = 0; x < out.cuspFoamHeight.width; ++x ) {
					const KelvinWakeCellGpu& cell = cells[size_t( y ) * grid.dimX + x];
					out.cuspFoamHeight.pixels.push_back(
						simd_float4{ cell.cuspIntensity01, cell.foamWhitewater01, .5f + cell.heightOffsetM / .2f, 1.f } );
				}
			out.cuspFoamHeight.ready = true;
			return out;
		} )
		.line( "heightAcrossM", "abeamM", -48., 48. )
		.sweep( "probePosM.y", -30., 30. );
} };

} // namespace
