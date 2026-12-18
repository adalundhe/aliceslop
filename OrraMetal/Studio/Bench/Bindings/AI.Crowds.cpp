// AI, crowds: many who share a street, a sky, a road or a front.

#include "Studio/Bench/Bind.hpp"
#include "Engine/AI/CrowdSteering.hpp"
#include "Engine/AI/Crowds/CrowdsSwarmsAndMultiModalNav.hpp"

#include <array>
#include <cmath>
#include <span>
#include <vector>

using engine::core::V2;
using engine::core::V3;
namespace fx = engine::fx;

namespace {

[[nodiscard]] simd_float3 at( V3 v ) {
	return { v.x, v.y, v.z };
}

// --- Steering ----------------------------------------------------------------------------------------

// Everybody on a ring wants to go straight over to the other side, as in the engine's own test.
struct Ring {
	uint32_t walkers = 24, heavyEvery = 8;
	float ringRadiusM = 7.f, walkSpeedMps = 1.6f, radiusM = .36f, heavyMassKg = 320.f, heavyRadiusM = .55f;
	float neighborDistM = 5.f, timeHorizonSec = 1.8f;
};

struct Walker {
	simd_float3 posM{};
	simd_float2 velMps{};
	float radiusM = 0.f, massKg = 0.f;
};

struct Crossing {
	uint32_t overlaps = 0;
	simd_float3 firstPosM{};
	simd_float2 firstVelMps{};
	std::vector<Walker> agents;
};

using engine::ai::CrowdAgentDesc;
using engine::ai::CrowdSteeringConfig;
using engine::ai::CrowdSteeringSystem;

// --- Swarm -------------------------------------------------------------------------------------------

namespace crowds = engine::ai::crowds;

struct Flock {
	uint32_t birds = 48;
	float cruiseSpeedMps = 4.f, maxSpeedMps = 8.f, maxAccelMps2 = 16.f, neighborDistM = 8.f;
};

struct Falcon {
	simd_float3 predatorPosM{ 18.f, 2.f, 14.f };
	float radiusM = 14.f, strength = 0.f;
};

struct Swarm {
	crowds::MassiveCrowdSwarmEngine engine;
};

struct Bird {
	simd_float3 posM{}, velMps{};
	float panic01 = 0.f;
};

struct Murmuration : crowds::CrowdStepStats {
	simd_float3 firstPosM{};
	float firstPanic01 = 0.f;
	std::vector<Bird> agents;
};

[[nodiscard]] crowds::CrowdsSwarmsAndMultiModalNavConfig sized( const crowds::CrowdsSwarmsAndMultiModalNavConfig& config ) {
	crowds::CrowdsSwarmsAndMultiModalNavConfig out = config;
	out.maxCrowdAgents = 128;
	out.crowdHashBuckets = 512;
	return out;
}

// --- Traffic -----------------------------------------------------------------------------------------

struct Road {
	float redSec = 8.f, greenSec = 12.f, approachSpeedMps = 11.f, desiredSpeedMps = 12.f, vehicleGapM = 9.f;
};

struct Crosswalk {
	bool pedestrianCrossing = false;
};

struct Traffic {
	crowds::RoadTrafficSimulation sim;
	uint32_t light = 0, pedestrian = 0;
	std::array<uint32_t, 3> cars{};
};

struct Car {
	crowds::VehicleState state{};
	simd_float3 posM{};
	float speedMps = 0.f;
};

struct Platoon {
	crowds::SignalPhaseColor signal{};
	bool overlap = false;
	Car lead, second, third;
};

[[nodiscard]] Car carOf( const Traffic& traffic, uint32_t id ) {
	const crowds::TrafficVehicleSnapshotGpu now = traffic.sim.snapshotVehicle( id );
	return { crowds::unpackVehicleState( now.vehicleStateAndFlags ), { now.posX, now.posY, now.posZ }, now.speedMps };
}

// --- Theatre of war ----------------------------------------------------------------------------------

struct Front {
	bool bridgeHeldByEnemy = false;
	float enemyAtFront = 22.f, enemyAtBridge = 0.f;
};

struct Theatre {
	crowds::StrategicTheaterDirector director;
	uint32_t depot = 0, bridge = 0, front = 0, quiet = 0, reserve = 0, guards = 0;
	bool before = false;
};

struct Sector {
	simd_float3 posM{};
	float threat = 0.f, control = 0.f, supply = 0.f;
	bool supplyCut = false;
};

struct Order {
	crowds::StrategicOrderKind kind{};
	uint32_t targetSectorId = 0;
	float utilityScore = 0.f;
};

struct Command {
	Order reserve, depotGuard;
	Sector depot, bridge, front, quiet;
};

// --- Ways of getting there ---------------------------------------------------------------------------

enum class Traveller { Pedestrian, Parkour, Amphibious, Vehicle, Portal };

struct Journey {
	Traveller traveller = Traveller::Parkour;
	float agentClearanceM = .5f;
};

struct Leg {
	crowds::NavModality modality{};
	simd_float3 posM{};
	float cumulativeCost = 0.f;
};

struct Way {
	float totalCost = 0.f;
	std::vector<Leg> steps;
};

struct Town {
	crowds::MultiModalNavigation3D nav;
	uint32_t start = 0, goal = 0;
};

const orra::bench::Bound crowd{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/AI/CrowdSteering.hpp", "Reciprocal collision avoidance across a busy square" )
		.config<CrowdSteeringConfig>()
		.input<Ring>()
		.limit( "walkers", 1, 64 )
		.limit( "heavyEvery", 1, 65 )
		.limit( "ringRadiusM", 4., 20. )
		.limit( "walkSpeedMps", 0., 4. )
		.make( []( const CrowdSteeringConfig& config, const Ring& in ) {
			CrowdSteeringSystem made( config );
			for ( uint32_t i = 0; i < in.walkers; ++i ) {
				const float angle = float( 2. * M_PI ) * float( i ) / float( in.walkers );
				const V2 inward{ -std::cos( angle ), -std::sin( angle ) };
				const bool heavy = i % in.heavyEvery == 0;
				CrowdAgentDesc walker;
				walker.agentId = i + 1;
				walker.posM = { in.ringRadiusM * std::cos( angle ), in.ringRadiusM * std::sin( angle ), 0.f };
				walker.prefVelMps = { inward.x * in.walkSpeedMps, inward.y * in.walkSpeedMps };
				walker.heading = inward;
				walker.radiusM = heavy ? in.heavyRadiusM : in.radiusM;
				walker.massKg = heavy ? in.heavyMassKg : 70.f;
				walker.neighborDistM = in.neighborDistM;
				walker.timeHorizonSec = in.timeHorizonSec;
				made.addAgent( walker );
			}
			return made;
		} )
		.step( []( CrowdSteeringSystem& system, float dt ) { system.step( dt, 1 ); } )
		.answer( []( const CrowdSteeringSystem& system ) {
			Crossing out;
			out.overlaps = system.countOverlaps();
			out.firstPosM = at( system.position( 0 ) );
			out.firstVelMps = { system.velocity( 0 ).x, system.velocity( 0 ).y };
			for ( uint32_t i = 0; i < system.agentCount(); ++i )
				out.agents.push_back( { at( system.position( i ) ),
										{ system.velocity( i ).x, system.velocity( i ).y },
										system.radius( i ),
										system.massKg( i ) } );
			return out;
		} )
		.during( 14., 30. );

	constexpr const char* header = "OrraMetal/Engine/AI/Crowds/CrowdsSwarmsAndMultiModalNav.hpp";
	using Config = crowds::CrowdsSwarmsAndMultiModalNavConfig;
	bind.at( header, "Murmuration, predator scatter and spreading panic" )
		.config<Config>()
		.input<Flock>()
		.input<Falcon>()
		.limit( "birds", 1, 128 )
		.limit( "strength", 0., 100. )
		.limit( "radiusM", 0., 40. )
		.make( []( const Config& config, const Flock& in ) {
			Swarm made;
			made.engine.initialize( sized( config ) );
			// Where the birds of the engine's test begin, each with a heading of its own.
			for ( uint32_t i = 0; i < in.birds; ++i ) {
				crowds::CrowdAgentSpawnDesc bird;
				bird.posM = { float( i % 4 ) * 1.6f, float( i / 4 % 4 ) * 1.6f, 12.f + float( i / 16 ) * 1.6f };
				bird.velMps = { 3.5f + ( i & 1 ? .5f : -.5f ), i & 2 ? 1.f : -1.f, i % 3 == 0 ? .8f : -.6f };
				bird.prefVelMps = { in.cruiseSpeedMps, 0.f, 0.f };
				bird.radiusM = .3f;
				bird.maxSpeedMps = in.maxSpeedMps;
				bird.maxAccelMps2 = in.maxAccelMps2;
				bird.neighborDistM = in.neighborDistM;
				bird.mode = crowds::CrowdMode::Boids3D;
				bird.flockId = 1;
				(void)made.engine.addAgent( bird );
			}
			return made;
		} )
		.step( []( Swarm& swarm, const Falcon& in, float dt ) {
			swarm.engine.clearPredators();
			if ( in.strength > 0.f )
				swarm.engine.addPredatorStimulus(
					{ { in.predatorPosM.x, in.predatorPosM.y, in.predatorPosM.z }, in.radiusM, in.strength } );
			swarm.engine.step( dt, 1 );
		} )
		.answer( []( const Swarm& swarm ) {
			Murmuration out{ swarm.engine.computeStats(), {}, 0.f, {} };
			out.firstPosM = at( swarm.engine.agentPosition( 0 ) );
			out.firstPanic01 = swarm.engine.agentPanic( 0 );
			for ( uint32_t i = 0; i < swarm.engine.agentCount(); ++i )
				out.agents.push_back( { at( swarm.engine.agentPosition( i ) ), at( swarm.engine.agentVelocity( i ) ),
										swarm.engine.agentPanic( i ) } );
			return out;
		} )
		// A falcon where the flock is after four seconds, for a second and a half.
		.over( "strength", { { 3.5, 0. }, { 3.5, 28. }, { 5., 28. }, { 5., 0. } } )
		.during( 14., 30. );

	bind.at( header, "Car following, a red light and a crosswalk", "Traffic" )
		.config<Config>()
		.input<Road>()
		.input<Crosswalk>()
		.limit( "redSec", 0., 60. )
		.limit( "greenSec", 1., 60. )
		.limit( "approachSpeedMps", 0., 20. )
		.limit( "desiredSpeedMps", 1., 25. )
		.limit( "vehicleGapM", 6., 12. )
		.make( []( const Config& config, const Road& in ) {
			Traffic made;
			auto& sim = made.sim;
			sim.initialize( config );
			made.light = sim.addIntersection( { { 66.f, 0.f, 0.f }, 6.f, crowds::IntersectionControlKind::TrafficSignal } );
			// The other street has its green first, and the last two seconds of the red are its yellow and the clearance.
			sim.addSignalPhase( made.light, { 1u << 1, std::max( 0.f, in.redSec - 2.f ), 1.5f, .5f } );
			sim.addSignalPhase( made.light, { 1u << 0, in.greenSec, 2.f, 1.f } );
			crowds::RoadLaneDesc approach;
			approach.endPosM = { 60.f, 0.f, 0.f };
			approach.intersectionId = made.light;
			const uint32_t in0 = sim.addLane( approach );
			crowds::RoadLaneDesc exit;
			exit.startPosM = { 60.f, 0.f, 0.f };
			exit.endPosM = { 200.f, 0.f, 0.f };
			exit.crosswalkDistM = 60.f;
			const uint32_t out0 = sim.addLane( exit );
			sim.connectLanes( in0, out0 );
			for ( uint32_t i = 0; i < 3; ++i )
				made.cars[i] = sim.addVehicle( { in0, 6.f + in.vehicleGapM * float( 2 - i ), in.approachSpeedMps,
												 in.desiredSpeedMps, 4.5f, 2.f, 0 } );
			made.pedestrian = sim.addPedestrian( { { 120.f, 12.f, 0.f }, {}, .4f, true } );
			return made;
		} )
		.step( []( Traffic& traffic, const Crosswalk& in, float dt ) {
			traffic.sim.setPedestrianPosition( traffic.pedestrian, { 120.f, in.pedestrianCrossing ? 0.f : 12.f, 0.f } );
			traffic.sim.step( dt );
		} )
		.answer( []( const Traffic& traffic ) {
			return Platoon{ traffic.sim.signalColorForGroup( traffic.light, 0 ), traffic.sim.hasAnyVehicleOverlap(),
							carOf( traffic, traffic.cars[0] ), carOf( traffic, traffic.cars[1] ), carOf( traffic, traffic.cars[2] ) };
		} )
		.over( "pedestrianCrossing", { { 0., 0. }, { 12., 1. }, { 19., 0. } } )
		.during( 28., 30. );

	bind.at( header, "Influence, supply lines and squad orders", "Theatre" )
		.config<Config>()
		.input<Front>()
		.limit( "enemyAtFront", 0., 60. )
		.limit( "enemyAtBridge", 0., 60. )
		.make( []( const Config& config ) {
			Theatre made;
			auto& director = made.director;
			director.initialize( config );
			made.depot = director.addSector( { { 0.f, 0.f, 0.f }, 1, true, 3.f, .5f, 10.f, 0.f, 1.f } );
			made.bridge = director.addSector( { { 50.f, 0.f, 0.f }, 1, false, 2.f, .3f, 2.f, 0.f, .5f } );
			made.front = director.addSector( { { 100.f, 0.f, 0.f }, 1, false, 4.f, .4f, 4.f, 22.f, .5f } );
			made.quiet = director.addSector( { { 50.f, 50.f, 0.f }, 1, false, 1.f, .2f, 2.f, 0.f, .2f } );
			director.connectSectors( made.depot, made.bridge );
			director.connectSectors( made.bridge, made.front );
			director.connectSectors( made.bridge, made.quiet );
			made.reserve = director.addSquad( { 1, made.bridge, 12.f, 1.2f, false } );
			made.guards = director.addSquad( { 1, made.depot, 15.f, 1.2f, false } );
			return made;
		} )
		.step( []( Theatre& theatre, const Front& in, float dt ) {
			auto& director = theatre.director;
			if ( in.bridgeHeldByEnemy != theatre.before )
				director.setSectorOwner( theatre.bridge, in.bridgeHeldByEnemy ? 2 : 1 );
			theatre.before = in.bridgeHeldByEnemy;
			director.setSectorEnemyStrength( theatre.bridge, in.enemyAtBridge );
			director.setSectorEnemyStrength( theatre.front, in.enemyAtFront );
			director.step( dt, 1 );
		} )
		.answer( []( const Theatre& theatre ) {
			const auto& director = theatre.director;
			const auto sector = [&]( uint32_t id, float xM, float yM ) {
				using Layer = crowds::StrategicInfluenceLayer;
				return Sector{ { xM, yM, 0.f }, director.sectorInfluence( id, Layer::Threat ), director.sectorInfluence( id, Layer::Control ),
							   director.sectorInfluence( id, Layer::Supply ), director.isSectorSupplyCut( id ) };
			};
			const auto order = [&]( uint32_t squad ) {
				const crowds::StrategicOrder now = director.squadOrder( squad );
				return Order{ now.kind, now.targetSectorId, now.utilityScore };
			};
			return Command{ order( theatre.reserve ),
							order( theatre.guards ),
							sector( theatre.depot, 0.f, 0.f ),
							sector( theatre.bridge, 50.f, 0.f ),
							sector( theatre.front, 100.f, 0.f ),
							sector( theatre.quiet, 50.f, 50.f ) };
		} )
		// The bridge is taken at five seconds and won back at fourteen. The director is stepped twice a second, as
		// the engine's test steps it: its diffusion is a share for each step, so a faster step spreads threat sooner.
		.over( "bridgeHeldByEnemy", { { 0., 0. }, { 5., 1. }, { 14., 0. } } )
		.over( "enemyAtBridge", { { 5., 0. }, { 5., 18. }, { 14., 18. }, { 14., 0. } } )
		.during( 24., 2. );

	bind.at( header, "Route by climbing, swimming, driving or walking", "Ways through" )
		.config<Config>()
		.input<Journey>()
		.limit( "agentClearanceM", 0., 2. )
		.make( []( const Config& config ) {
			using crowds::NavModality;
			Town made;
			auto& nav = made.nav;
			Config small = config;
			small.octreeMaxNodes = 512;
			nav.initialize( small );
			const uint32_t start = made.start = nav.addMultiModalNode( { 0.f, 0.f, 0.f } );
			const uint32_t bridge = nav.addMultiModalNode( { 60.f, 50.f, 0.f } );
			const uint32_t ladderTop = nav.addMultiModalNode( { 10.f, 0.f, 10.f }, NavModality::LedgeClimb );
			const uint32_t wallEnd = nav.addMultiModalNode( { 25.f, 0.f, 10.f }, NavModality::WallRun );
			const uint32_t canal = nav.addMultiModalNode( { 18.f, -10.f, -2.f }, NavModality::Swim );
			const uint32_t goal = made.goal = nav.addMultiModalNode( { 35.f, 0.f, 12.f } );
			const uint32_t garage = nav.addMultiModalNode( { 4.f, 10.f, 0.f } );
			const uint32_t dropOff = nav.addMultiModalNode( { 33.f, 10.f, 12.f } );
			nav.addMultiModalEdge( { start, bridge, NavModality::GroundWalk, 0, 60.f, 20.f, 1.f, true } );
			nav.addMultiModalEdge( { bridge, goal, NavModality::GroundWalk, 0, 60.f, 20.f, 1.f, true } );
			nav.addMultiModalEdge( { start, ladderTop, NavModality::LadderClimb, 0, 12.f, 4.f, .8f, false } );
			nav.addMultiModalEdge( { ladderTop, wallEnd, NavModality::WallRun, 0, 15.f, 3.f, .8f, false } );
			nav.addMultiModalEdge( { wallEnd, goal, NavModality::LedgeClimb, 0, 10.f, 3.f, .8f, false } );
			nav.addMultiModalEdge( { start, canal, NavModality::Swim, 0, 15.f, 8.f, 1.f, false } );
			nav.addMultiModalEdge( { canal, goal, NavModality::Dive, 0, 12.f, 6.f, 1.f, false } );
			nav.addMultiModalEdge( { start, garage, NavModality::VehicleEmbark, 0, 2.f, 1.f, 1.f, false } );
			nav.addMultiModalEdge( { garage, dropOff, NavModality::GroundWalk, 0, 10.f, 2.f, 2.5f, false } );
			nav.addMultiModalEdge( { dropOff, goal, NavModality::VehicleDisembark, 0, 2.f, 1.f, 1.f, false } );
			nav.addMultiModalEdge( { start, goal, NavModality::PortalJump, 0, 8.f, .2f, .5f, false } );
			return made;
		} )
		.answer( []( Town town, const Config& config, const Journey& in ) {
			using Answer = fx::Result<Way, crowds::NavErrorCode>;
			const uint32_t able = in.traveller == Traveller::Pedestrian	  ? crowds::kNavCapPedestrian
								  : in.traveller == Traveller::Parkour	  ? crowds::kNavCapParkour
								  : in.traveller == Traveller::Amphibious ? crowds::kNavCapAmphibious
								  : in.traveller == Traveller::Vehicle
									  ? crowds::kNavCapVehicle
									  : crowds::kNavCapGroundWalk | crowds::kNavCapPortalJump;
			std::array<crowds::MultiModalPathStepGpu, 32> steps{};
			uint32_t count = 0;
			Way out;
			const crowds::NavErrorCode found =
				town.nav.findMultiModalPath( town.start, town.goal, able, in.agentClearanceM,
											 crowds::ModalityCostProfile::fromConfig( config ), steps, count, out.totalCost );
			if ( found != crowds::NavErrorCode::Ok )
				return Answer::failure( found );
			for ( uint32_t i = 0; i < count; ++i )
				out.steps.push_back( { crowds::unpackModality( steps[i].modalityAndFlags ),
									   { steps[i].posX, steps[i].posY, steps[i].posZ },
									   steps[i].cumulativeCost } );
			return Answer::success( std::move( out ) );
		} )
		.sweep( "agentClearanceM", .2, 1.2 );
} };

} // namespace
