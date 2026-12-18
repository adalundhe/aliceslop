// Physics: bodies that spin, stack and slide exactly, and islands that keep their precision far from the origin.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.hpp"
#include "Engine/Physics/FrontierNext/ExactIslandAndSymplecticSolver.hpp"

#include <cstdio>

using namespace engine::physics::frontier;

namespace {

// --- Spin --------------------------------------------------------------------------------------------

// The engine test's body with three different moments of inertia, set spinning about the middle one with a
// little of its spin about the smallest, and a torque that may be put on it.
struct Spin {
	Vec3d principalInertiaKgM2{ 1., 2., 3. }, bodyOmegaRadS{ .05, 10., 0. }, torqueWorldNm{};
};

struct Tumbler {
	ExactIslandAndSymplecticSolver solver;
	// The same body twice: one for the implicit midpoint, one for the explicit reference the header keeps.
	ExactRigidBody body, explicitEuler;
	GyroStepReport newton{};
};

struct Tumbling {
	Vec3d bodyAngularVelocityRadS{};
	// Where the body's own Y axis points in the world, and its angular momentum there.
	Vec3d bodyYAxisWorld{}, angularMomentumWorld{};
	double explicitEulerKineticEnergyJ = 0.;
	GyroStepReport newton{};
};

// --- A stack -----------------------------------------------------------------------------------------

// The engine test's stack: a cube of one kilogram on the ground and an anvil of a thousand on it, each sunk as
// far as is said into what it stands on. A pusher on the cube tries for a speed along X with a bounded impulse
// a step.
struct Stack {
	double cubeMassKg = 1., anvilMassKg = 1000., friction = .6, initialPenetrationM = 0.;
	double pushTargetVelocityMps = .5, pushMaxImpulseNs = 0.;
};

struct Pile {
	ExactIslandAndSymplecticSolver solver;
	std::array<ExactRigidBody, 2> bodies;
	ExactIslandSolveMetrics metrics{};
};

// An ExactIslandConstraint after it was solved.
struct Solved {
	ExactConstraintKind kind = ExactConstraintContact;
	uint32_t bodyA = 0, bodyB = 0;
	simd_float3 pointWorldM{}, normal{};
	double penetrationM = 0., normalImpulseNs = 0., tangentImpulse1Ns = 0., tangentImpulse2Ns = 0., splitPositionImpulse = 0.;
};

struct Held {
	Vec3d cubePositionM{}, cubeVelocityMps{}, anvilPositionM{}, anvilVelocityMps{};
	ExactIslandSolveMetrics metrics{};
	std::vector<Solved> constraints;
};

[[nodiscard]] std::vector<Solved> solvedOf( std::span<const ExactIslandConstraint> constraints ) {
	std::vector<Solved> out;
	for ( const ExactIslandConstraint& each : constraints ) {
		Solved row;
		row.kind = each.kind;
		row.bodyA = each.bodyA;
		row.bodyB = each.bodyB;
		row.pointWorldM = { float( each.pointWorldM.x ), float( each.pointWorldM.y ), float( each.pointWorldM.z ) };
		row.normal = { float( each.normal.x ), float( each.normal.y ), float( each.normal.z ) };
		row.penetrationM = each.penetrationM;
		row.normalImpulseNs = each.normalImpulse;
		row.tangentImpulse1Ns = each.tangentImpulse1;
		row.tangentImpulse2Ns = each.tangentImpulse2;
		row.splitPositionImpulse = each.splitPositionImpulse;
		out.push_back( row );
	}
	return out;
}

// --- A ball that slides ------------------------------------------------------------------------------

// The engine test's ball of ten kilograms on the ground, sliding without spin, slow enough that the edge of
// the friction cone is in view: one step either stops the slip at the contact or takes all the cone allows.
struct Slide {
	double slipSpeedMps = .5, slipDirectionDeg = 0., massKg = 10., radiusM = .5, friction = .5, dtS = 1. / 60.;
};

struct Slid {
	Vec3d linearVelocityMps{}, angularVelocityWorldRadS{};
	double normalImpulseNs = 0., tangentImpulse1Ns = 0., tangentImpulse2Ns = 0.;
	Vec3d tangent1{}, tangent2{};
	ExactIslandSolveMetrics metrics{};
};

// --- An island far away ------------------------------------------------------------------------------

constexpr uint32_t clusterBodies = 8, islandBodies = 16;

// Where the engine test's cluster of eight spheres and boxes is put in the world, and the spheres that are
// dropped on it afterwards.
struct Site {
	LargeWorldDouble3 originM{ 50000., 12500., -37000. };
	uint32_t droppedSpheres = 0, watchedBody = 0;
	float dropHeightM = 1.6f, dropRadiusM = .2f, dropMassKg = 1.f;
};

struct Island {
	LargeWorldIslandController island;
};

// GpuDeterministicContact, unpacked.
struct Touch {
	uint32_t bodyA = 0, bodyB = 0, featureKey = 0, color = 0;
	simd_float3 pointM{};
	float penetrationM = 0.f;
	simd_float3 normal{};
	float friction = 0.f, normalImpulseNs = 0.f, tangentImpulse1Ns = 0.f, tangentImpulse2Ns = 0.f, restitution = 0.f;
};

struct Settled {
	// The watched body: from the island's origin, and as the world keeps it.
	LargeWorldDouble3 relativeToOriginM{};
	LargeWorldCoord worldCoord{};
	simd_float3 linearVelocityMps{};
	uint32_t bodyCount = 0, activeContactCount = 0, contactOverflowCount = 0;
	// The island's state in its own floats, which is the same wherever in the world the island lies.
	std::string stateHash64;
	uint32_t hashedBodyCount = 0, nonFiniteCount = 0;
	std::vector<simd_float3> bodiesRelativeToOriginM;
	std::vector<Touch> contacts;
};

// A place in the world by its metres from an island's origin, which here lies a few centimetres short of the
// corner of a sector, and a step taken there in the island's own floats.
struct Place {
	LargeWorldDouble3 originM{ 50175.912345, 12287.987654, -36864.023456 }, offsetM{ .65, -.15, .32 };
	simd_float3 stepM{ .0015f, 0.f, 0.f };
};

struct Placed {
	LargeWorldCoord coord{}, origin{};
	simd_float3 relativeFloatM{};
	LargeWorldDouble3 relativeM{};
	// After the step.
	LargeWorldCoord steppedCoord{};
	LargeWorldDouble3 steppedRelativeM{};
};

[[nodiscard]] std::string hexOf( uint64_t value ) {
	char text[17];
	std::snprintf( text, sizeof( text ), "%016llx", static_cast<unsigned long long>( value ) );
	return text;
}

const orra::bench::Bound rigid{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/FrontierNext/ExactIslandAndSymplecticSolver.hpp",
			 "Intermediate-axis flip by the implicit midpoint gyroscopic integrator" )
		.config<ExactIslandAndSymplecticSolverConfig>()
		.input<Spin>()
		.limit( "principalInertiaKgM2.x", .05, 20. )
		.limit( "principalInertiaKgM2.y", .05, 20. )
		.limit( "principalInertiaKgM2.z", .05, 20. )
		.limit( "bodyOmegaRadS.x", -30., 30. )
		.limit( "bodyOmegaRadS.y", -30., 30. )
		.limit( "bodyOmegaRadS.z", -30., 30. )
		.limit( "torqueWorldNm.x", -50., 50. )
		.limit( "torqueWorldNm.y", -50., 50. )
		.limit( "torqueWorldNm.z", -50., 50. )
		.make( []( const ExactIslandAndSymplecticSolverConfig& config, const Spin& in ) {
			const ExactRigidBody body = ExactRigidBody::makeAsymmetricGyroBody( 1u, 1., in.principalInertiaKgM2, in.bodyOmegaRadS );
			return Tumbler{ ExactIslandAndSymplecticSolver( config ), body, body, GyroStepReport{} };
		} )
		.step( []( Tumbler& tumbler, const Spin& in, orra::bench::Moment moment ) {
			tumbler.newton = tumbler.solver.integrateGyroscopicMidpoint( tumbler.body, moment.dt, in.torqueWorldNm );
			ExactIslandAndSymplecticSolver::integrateGyroscopicExplicitEulerReference( tumbler.explicitEuler, moment.dt, in.torqueWorldNm );
		} )
		.answer( []( const Tumbler& tumbler ) {
			Tumbling out;
			out.bodyAngularVelocityRadS = tumbler.body.bodyAngularVelocity();
			out.bodyYAxisWorld = quatRotate( tumbler.body.orientation, Vec3d{ 0., 1., 0. } );
			out.angularMomentumWorld = tumbler.body.angularMomentumWorld();
			out.explicitEulerKineticEnergyJ = tumbler.explicitEuler.rotationalKineticEnergyJ();
			out.newton = tumbler.newton;
			return out;
		} )
		.during( 10., 120. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/ExactIslandAndSymplecticSolver.hpp",
			 "Mass-ratio stack and a pusher against Coulomb friction", "Stack" )
		.config<ExactIslandAndSymplecticSolverConfig>()
		.input<Stack>()
		.limit( "cubeMassKg", .01, 1.e4 )
		.limit( "anvilMassKg", .01, 1.e6 )
		.limit( "friction", 0., 2. )
		.limit( "initialPenetrationM", 0., .1 )
		.limit( "pushTargetVelocityMps", -5., 5. )
		.limit( "pushMaxImpulseNs", 0., 1.e4 )
		.make( []( const ExactIslandAndSymplecticSolverConfig& config, const Stack& in ) {
			const Vec3d half{ .5, .5, .5 };
			return Pile{ ExactIslandAndSymplecticSolver( config ),
						 { ExactRigidBody::makeBox( 1u, Vec3d{ 0., 0., .5 - in.initialPenetrationM }, half, in.cubeMassKg, in.friction ),
						   ExactRigidBody::makeBox( 2u, Vec3d{ 0., 0., 1.5 - 2. * in.initialPenetrationM }, half, in.anvilMassKg, in.friction ) },
						 ExactIslandSolveMetrics{} };
		} )
		.step( []( Pile& pile, const Stack& in, orra::bench::Moment moment ) {
			// It pushes and never pulls: nothing less than no impulse, and no more than it is allowed.
			ExactIslandConstraint push;
			push.kind = ExactConstraintBilateralLinear;
			push.bodyA = 0u;
			push.pointWorldM = pile.bodies[0].positionM;
			push.normal = Vec3d{ 1., 0., 0. };
			push.targetVelocity = in.pushTargetVelocityMps;
			push.minImpulse = 0.;
			push.maxImpulse = in.pushMaxImpulseNs;
			// A pusher that may give nothing is no pusher, and the island is then the engine test's own.
			pile.metrics = pile.solver.stepIsland( pile.bodies, moment.dt, true, 0., in.friction, 0.,
												   std::span<const ExactIslandConstraint>( &push, in.pushMaxImpulseNs > 0. ? 1u : 0u ) );
		} )
		.answer( []( const Pile& pile ) {
			Held out;
			out.cubePositionM = pile.bodies[0].positionM;
			out.cubeVelocityMps = pile.bodies[0].linearVelocityMps;
			out.anvilPositionM = pile.bodies[1].positionM;
			out.anvilVelocityMps = pile.bodies[1].linearVelocityMps;
			out.metrics = pile.metrics;
			out.constraints = solvedOf( pile.solver.lastGeneratedConstraints() );
			return out;
		} )
		.over( "pushMaxImpulseNs", { { 0., 0. }, { 1., 0. }, { 4., 150. } } )
		.during( 5., 60. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/ExactIslandAndSymplecticSolver.hpp",
			 "Stick and slip at the circular Coulomb cone", "Friction" )
		.config<ExactIslandAndSymplecticSolverConfig>()
		.input<Slide>()
		.limit( "slipSpeedMps", 0., 20. )
		.limit( "slipDirectionDeg", 0., 360. )
		.limit( "massKg", .01, 1.e4 )
		.limit( "radiusM", .05, 5. )
		.limit( "friction", 0., 2. )
		.limit( "dtS", .001, .1 )
		.answer( []( const Slide& in, const ExactIslandAndSymplecticSolverConfig& config ) {
			ExactIslandAndSymplecticSolver solver( config );
			std::array<ExactRigidBody, 1> ball{ ExactRigidBody::makeSphere( 1u, Vec3d{ 0., 0., in.radiusM }, in.radiusM, in.massKg, in.friction ) };
			const double direction = in.slipDirectionDeg * ( M_PI / 180. );
			ball[0].linearVelocityMps = Vec3d{ in.slipSpeedMps * std::cos( direction ), in.slipSpeedMps * std::sin( direction ), 0. };
			Slid out;
			out.metrics = solver.stepIsland( ball, in.dtS, true, 0., in.friction, 0. );
			out.linearVelocityMps = ball[0].linearVelocityMps;
			out.angularVelocityWorldRadS = ball[0].angularVelocityWorldRadS;
			if ( !solver.lastGeneratedConstraints().empty() ) {
				const ExactIslandConstraint& contact = solver.lastGeneratedConstraints().front();
				out.normalImpulseNs = contact.normalImpulse;
				out.tangentImpulse1Ns = contact.tangentImpulse1;
				out.tangentImpulse2Ns = contact.tangentImpulse2;
				out.tangent1 = contact.tangent1;
				out.tangent2 = contact.tangent2;
			}
			return out;
		} )
		.sweep( "slipSpeedMps", 0., 1. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.hpp",
			 "Debris island settling far from the world origin" )
		.config<DeterministicLargeWorldGpuPhysicsConfig>()
		.input<Site>()
		.limit( "originM.x", -1.e9, 1.e9 )
		.limit( "originM.y", -1.e9, 1.e9 )
		.limit( "originM.z", -1.e9, 1.e9 )
		.limit( "droppedSpheres", 0, 12 )
		.limit( "watchedBody", 0, 15 )
		.limit( "dropHeightM", .5, 10. )
		.limit( "dropRadiusM", .05, .5 )
		.limit( "dropMassKg", .05, 100. )
		.make( []( const DeterministicLargeWorldGpuPhysicsConfig& config, const Site& in ) {
			Island made{ LargeWorldIslandController( config, islandBodies, 128u ) };
			LargeWorldIslandController& island = made.island;
			island.setIslandOriginMeters( in.originM );
			const simd_float3 here{};
			const simd_float4 tilted = lw_detail::lwQuatNormalize( simd_make_float4( .12f, -.08f, .25f, .95f ) );
			const simd_float4 leaning = lw_detail::lwQuatNormalize( simd_make_float4( -.15f, .10f, -.18f, .96f ) );
			(void)island.addBody( in.originM + LargeWorldDouble3{ -.45, 0., .35 },
								  makeGpuSphereState( here, .30f, 2.f, simd_make_float3( 1.2f, .1f, 0.f ), simd_make_float3( 0.f, .5f, .2f ), .55f ),
								  makeGpuSphereShape( .30f, 2.f, .2f ) );
			(void)island.addBody( in.originM + LargeWorldDouble3{ .10, .04, .36 },
								  makeGpuBoxState( here, tilted, simd_make_float3( .28f, .28f, .28f ), 3.5f, simd_make_float3( -.9f, -.1f, 0.f ), simd_make_float3( .3f, -.2f, .4f ), .60f ),
								  makeGpuBoxShape( simd_make_float3( .28f, .28f, .28f ), 3.5f, .15f ) );
			(void)island.addBody( in.originM + LargeWorldDouble3{ .12, .02, .96 },
								  makeGpuBoxState( here, leaning, simd_make_float3( .26f, .26f, .26f ), 2.5f, simd_make_float3( .2f, .15f, -.4f ), simd_make_float3( -.4f, .3f, .1f ), .65f ),
								  makeGpuBoxShape( simd_make_float3( .26f, .26f, .26f ), 2.5f, .1f ) );
			(void)island.addBody( in.originM + LargeWorldDouble3{ .65, -.15, .32 },
								  makeGpuSphereState( here, .25f, 1.5f, simd_make_float3( -1.1f, .25f, 0.f ), simd_make_float3( .2f, 0.f, -.3f ), .50f ),
								  makeGpuSphereShape( .25f, 1.5f, .25f ) );
			for ( uint32_t k = 0; k < 4u; ++k )
				(void)island.addBody( in.originM + LargeWorldDouble3{ -.30 + .22 * double( k ), .55 - .10 * double( k ), .30 + .48 * double( k % 2u ) },
									  makeGpuSphereState( here, .20f, 1.f, simd_make_float3( .3f, -.7f, -.2f ), simd_make_float3( .1f, .2f, .3f ), .55f ),
									  makeGpuSphereShape( .20f, 1.f, .15f ) );
			return made;
		} )
		.step( []( Island& made, const Site& in, float dt ) {
			LargeWorldIslandController& island = made.island;
			while ( island.bodyCount() < clusterBodies + in.droppedSpheres ) {
				const double along = .12 * double( island.bodyCount() - clusterBodies );
				if ( island.addBody( in.originM + LargeWorldDouble3{ .1 + along, .1 - along, double( in.dropHeightM ) },
									 makeGpuSphereState( simd_float3{}, in.dropRadiusM, in.dropMassKg ),
									 makeGpuSphereShape( in.dropRadiusM, in.dropMassKg ) ) == kLargeWorldUncolored )
					throw std::runtime_error( "addBody refused: the island was made for " + std::to_string( islandBodies ) + " bodies" );
			}
			island.stepIslandLocal( dt );
		} )
		.answer( []( const Island& made, const Site& in ) {
			const LargeWorldIslandController& island = made.island;
			if ( in.watchedBody >= island.bodyCount() )
				throw std::out_of_range( "There is no body " + std::to_string( in.watchedBody ) + " in an island of " +
										 std::to_string( island.bodyCount() ) );
			Settled out;
			out.relativeToOriginM = island.relativeToOriginMeters( in.watchedBody );
			out.worldCoord = island.worldCoord( in.watchedBody );
			out.linearVelocityMps = simd_make_float3( island.localBody( in.watchedBody ).velAndInvMass );
			out.bodyCount = island.bodyCount();
			out.activeContactCount = island.activeContactCount();
			out.contactOverflowCount = island.contactOverflowCount();
			out.stateHash64 = hexOf( island.lastStateHash().stateHash64 );
			out.hashedBodyCount = island.lastStateHash().hashedBodyCount;
			out.nonFiniteCount = island.lastStateHash().nonFiniteCount;
			for ( uint32_t i = 0; i < island.bodyCount(); ++i ) {
				const LargeWorldDouble3 at = island.relativeToOriginMeters( i );
				out.bodiesRelativeToOriginM.push_back( simd_float3{ float( at.x ), float( at.y ), float( at.z ) } );
			}
			for ( const GpuDeterministicContact& each : island.activeContacts() ) {
				Touch touch;
				touch.bodyA = each.bodyA;
				touch.bodyB = each.bodyB;
				touch.featureKey = each.featureKey;
				touch.color = each.color;
				touch.pointM = simd_make_float3( each.pointAndPenetration );
				touch.penetrationM = each.pointAndPenetration.w;
				touch.normal = simd_make_float3( each.normalAndFriction );
				touch.friction = each.normalAndFriction.w;
				touch.normalImpulseNs = each.impulsesAndRestitution.x;
				touch.tangentImpulse1Ns = each.impulsesAndRestitution.y;
				touch.tangentImpulse2Ns = each.impulsesAndRestitution.z;
				touch.restitution = each.impulsesAndRestitution.w;
				out.contacts.push_back( touch );
			}
			return out;
		} )
		.over( "droppedSpheres", { { 0., 0. }, { 1., 1. }, { 1.5, 2. }, { 2., 3. } } )
		.during( 3., 60. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.hpp",
			 "Sector grid coordinates and island-local float precision", "Sectors" )
		.config<DeterministicLargeWorldGpuPhysicsConfig>()
		.input<Place>()
		.limit( "originM.x", -1.e9, 1.e9 )
		.limit( "originM.y", -1.e9, 1.e9 )
		.limit( "originM.z", -1.e9, 1.e9 )
		.limit( "offsetM.x", -4096., 4096. )
		.limit( "offsetM.y", -4096., 4096. )
		.limit( "offsetM.z", -4096., 4096. )
		.limit( "stepM", -1., 1. )
		.answer( []( const Place& in, const DeterministicLargeWorldGpuPhysicsConfig& config ) {
			Placed out;
			out.origin = LargeWorldCoord::fromWorldMeters( in.originM, config.sectorMeters );
			out.coord = LargeWorldCoord::fromWorldMeters( in.originM + in.offsetM, config.sectorMeters );
			out.relativeFloatM = out.coord.relativeFloat3( out.origin, config.sectorMeters );
			out.relativeM = out.coord.relativeMeters( out.origin, config.sectorMeters );
			out.steppedCoord = out.coord;
			out.steppedCoord.addLocalDelta( in.stepM, config.sectorMeters );
			out.steppedRelativeM = out.steppedCoord.relativeMeters( out.origin, config.sectorMeters );
			return out;
		} )
		.sweep( "offsetM.x", -1., 1. );

	bind.at( "OrraMetal/Engine/Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.hpp",
			 "GPU memory plan by body and contact capacity", "Memory" )
		.config<DeterministicLargeWorldGpuPhysicsConfig>()
		.answer( []( const DeterministicLargeWorldGpuPhysicsConfig& config ) { return computeDeterministicLargeWorldMemoryPlan( config ); } )
		.sweep( "config.max_bodies", 4096, 262144 );
} };

} // namespace
