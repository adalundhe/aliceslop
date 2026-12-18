// Physics: rigid bodies, what holds them together and how the work of them is shared out.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/Rigid/CollisionFilter.hpp"
#include "Engine/Physics/Rigid/IslandRows.hpp"
#include "Engine/Physics/Rigid/Joints.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>
#include <vector>

using namespace engine::physics;
using namespace engine::physics::rigid;
using collision::ConvexShape;
using orra::bench::Figure;
using orra::bench::Solids;

namespace {

// --- CollisionFilter -------------------------------------------------------------------------------------

// The bits are 1 for a body, 2 for scenery and 8 for a driven part.
struct FilterPair {
	CollisionFilter a{ bodyGroup, ~0u & 15u }, b{ sceneryGroup, bodyGroup | drivenGroup };
};

struct Accepted {
	bool pair = false, queryOfASeesB = false, queryOfBSeesA = false;
};

// A thing to look for, as CollisionQuery takes it: its filter and who it is.
struct Target {
	uint32_t group = 0;
	uint64_t id = 0;
};

// --- IslandRows ------------------------------------------------------------------------------------------

// Contacts and joints of a step, and the island each belongs to. Every `sleeping`th contact is of none, as a contact
// of a sleeping body is. The last contact names an island of its own, which need not be one there is.
struct Rows {
	uint32_t contacts = 240, joints = 18, islands = 8, sleeping = 7;
	uint32_t lastContactIsland = 0;
};

struct Island {
	uint32_t contactBegin = 0, contactEnd = 0, jointBegin = 0, jointEnd = 0;
	uint64_t work = 0;
};

struct Packed {
	uint32_t contactRows = 0, jointRows = 0;
	// How many tasks the islands are shared out to. It is at most the workers of this machine.
	uint32_t tasks = 0;
	std::vector<Island> islands;
	std::vector<uint32_t> contactOrder;
};

// --- Joints ----------------------------------------------------------------------------------------------

// The engine's own test: an arm half a metre long on a fixed block, moved by the motor of its hinge.
struct Arm {
	float targetAngleRad = -.8f;
	float densityKgM3 = 500.f;
	bool enableLimits = true;
	float minAngleRad = -1.2f, maxAngleRad = 1.2f;
};

struct Hinged {
	ParallelPhysicsWorld world;
	uint32_t arm = 0, joint = 0;
};

struct HingeState {
	float angleRad = 0.f;
	float motorImpulseNms = 0.f, limitImpulseNms = 0.f;
	V3 anchorImpulseNs{};
	// The middle of the arm.
	V3 armCm{};
};

// A plate held under a fixed block by one joint with every axis locked, and pulled down harder and harder. A ledge
// a centimetre under it catches it when the joint lets go.
struct Mount {
	float pullN = 0.f;
	float massKg = 2.f;
	float breakForceN = 360.f;
};

struct Mounted {
	ParallelPhysicsWorld world;
	uint32_t plate = 0, joint = 0;
};

struct MountState {
	V3 linImpulseNs{};
	bool broken = false;
	V3 plateCm{};
};

// A limb on a ball joint, sent off turning.
struct Limb {
	V3 angularRadS{ 14.f, 12.f, 10.f };
	float radiusCm = 5.f, halfLengthCm = 15.f, densityKgM3 = 500.f;
};

struct Socketed {
	ParallelPhysicsWorld world;
	uint32_t limb = 0, joint = 0;
};

struct SwingState {
	float swingYRad = 0.f, swingZRad = 0.f, twistRad = 0.f;
	float swingImpulseNms = 0.f, twistImpulseNms = 0.f;
	// The middle of the limb.
	V3 limbCm{};
};

// --- ParallelSolver --------------------------------------------------------------------------------------

// Four courses stand and go to sleep within a second. See what five do.
struct Wall {
	uint32_t wide = 6, high = 4;
	V3 halfCm{ 10.f, 10.f, 10.f };
	float densityKgM3 = 600.f, friction = .65f, restitution = 0.f;
};

struct Push {
	// On the middle of the wall, along the ground.
	float pushN = 0.f;
};

struct Stacked {
	ParallelPhysicsWorld world;
	uint32_t middle = 0, top = 0;
};

constexpr V3 groundHalfCm{ 1500.f, 1500.f, 25.f }, groundCm{ 0.f, 0.f, -25.f };

// The contacts the solver found, where they are and what went through them.
struct Touch {
	uint64_t bodyIdA = 0, bodyIdB = 0;
	V3 pointCm{}, normal{};
	float normalImpulseNs = 0.f, penetrationCm = 0.f;
};

struct Wallstate {
	V3 topCm{}, middleVelMps{};
	uint32_t activeBodyCount = 0, sleepingBodyCount = 0, islandCount = 0, largeIslandCount = 0;
	uint32_t contactManifoldCount = 0, neonBatchesSolved = 0;
	std::vector<Touch> contacts;
};

const orra::bench::Bound rigidBodies{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/Rigid/CollisionFilter.hpp", "Group and mask pair acceptance" )
		.input<FilterPair>()
		.limit( "a.group", 0, 15 )
		.limit( "a.mask", 0, 15 )
		.limit( "b.group", 0, 15 )
		.limit( "b.mask", 0, 15 )
		.answer( []( const FilterPair& in ) {
			return Accepted{ acceptsPair( in.a, in.b ), CollisionQuery{ in.a.mask }.sees( Target{ in.b.group, 1 } ),
							 CollisionQuery{ in.b.mask }.sees( Target{ in.a.group, 1 } ) };
		} )
		.sweep( "a.mask", 0, 15 );

	bind.at( "OrraMetal/Engine/Physics/Rigid/IslandRows.hpp", "Island row packing and worker task split" )
		.config<ParallelSolverConfig>( "Physics/Rigid/ParallelSolver" )
		.input<Rows>()
		.limit( "contacts", 1, 4096 )
		.limit( "joints", 0, 1024 )
		.limit( "islands", 1, 64 )
		.limit( "sleeping", 2, 100 )
		.limit( "lastContactIsland", 0, 80 )
		.answer( []( const Rows& in, const ParallelSolverConfig& config ) {
			std::vector<IslandData> islands( in.islands );
			Packed out;
			std::vector<uint32_t> jointOrder;
			const auto room = []( std::vector<uint32_t>& rows ) {
				return [&rows]( uint32_t length ) {
					rows.resize( length );
					return std::span<uint32_t>( rows );
				};
			};
			out.contactRows = packIslandRows<&IslandData::contactBegin, &IslandData::contactEnd>(
				islands, in.contacts,
				[&]( uint32_t i ) {
					// The first islands have the most, as a pile beside single bodies does.
					return i + 1 == in.contacts ? in.lastContactIsland
						   : i % in.sleeping == 0 ? noIsland
												  : ( i % in.islands ) * ( i % 3 ) / 2;
				},
				room( out.contactOrder ) );
			out.jointRows = packIslandRows<&IslandData::jointBegin, &IslandData::jointEnd>(
				islands, in.joints, [&]( uint32_t i ) { return i % in.islands; }, room( jointOrder ) );
			for ( const IslandData& island : islands )
				out.islands.push_back( { island.contactBegin, island.contactEnd, island.jointBegin, island.jointEnd,
										 islandWork( island ) } );
			out.tasks = islandTasks( config, islands.size(), islandWork( out.contactRows, out.jointRows ) );
			return out;
		} )
		.sweep( "contacts", 1, 512 );

	bind.at( "OrraMetal/Engine/Physics/Rigid/Joints.hpp", "Hinge motor tracking a target against gravity" )
		.config<JointsConfig>( "Physics/Rigid/Joints" )
		.also( "OrraMetal/Engine/Physics/Rigid/ParallelSolver.hpp" )
		.input<Arm>()
		.limit( "targetAngleRad", -1.5, 1.5 )
		.limit( "densityKgM3", 50., 8000. )
		.limit( "minAngleRad", -3.1, 0. )
		.limit( "maxAngleRad", 0., 3.1 )
		.make( []( const JointsConfig& config, const Arm& in ) {
			auto made = std::make_unique<Hinged>();
			const uint32_t block =
				made->world.addBody( ConvexShape::makeBox( V3{ 5.f, 5.f, 5.f } ), V3{ 0.f, 0.f, 100.f }, identity, 1000.f, true );
			made->arm = made->world.addBody( ConvexShape::makeBox( V3{ 25.f, 4.f, 4.f } ), V3{ 25.f, 0.f, 100.f }, identity,
											 in.densityKgM3 );
			HingeJoint hinge{};
			hinge.applyConfig( config );
			hinge.bodyA = block;
			hinge.bodyB = made->arm;
			hinge.localAnchorBCm = { -25.f, 0.f, 0.f };
			hinge.localAxisA = hinge.localAxisB = { 0.f, 1.f, 0.f };
			hinge.enableLimits = in.enableLimits;
			hinge.minAngleRad = in.minAngleRad;
			hinge.maxAngleRad = in.maxAngleRad;
			hinge.motor.mode = MotorMode::Position;
			made->joint = made->world.addHingeJoint( hinge );
			return made;
		} )
		.step( []( Hinged& made, const Arm& in, float dt ) {
			ParallelSolverConfig solver{};
			solver.enableSleeping = false;
			HingeJoint& hinge = made.world.hinge( made.joint );
			hinge.motor.targetPosition = in.targetAngleRad;
			made.world.step( dt, earth, solver );
			return HingeState{ hinge.currentAngleRad, hinge.motorImpulse, hinge.limitImpulse, hinge.anchorImpulseNs,
							   made.world.storage().position( made.arm ) };
		} )
		.over( "targetAngleRad", { { 0., -.8 }, { 2., -.8 }, { 2., .6 }, { 4., .6 }, { 4., -1.4 } } )
		.during( 6., 120. );

	bind.at( "OrraMetal/Engine/Physics/Rigid/Joints.hpp", "Break impulse and compliance of a locked mount", "Mount" )
		.config<JointsConfig>( "Physics/Rigid/Joints" )
		.also( "OrraMetal/Engine/Physics/Rigid/ParallelSolver.hpp" )
		.input<Mount>()
		.limit( "pullN", 0., 5000. )
		.limit( "massKg", .1, 100. )
		.limit( "breakForceN", 0., 24000. )
		.make( []( const JointsConfig& config, const Mount& in ) {
			auto made = std::make_unique<Mounted>();
			const uint32_t block = made->world.addBody( ConvexShape::makeBox( V3{ 10.f, 10.f, 10.f } ),
														V3{ 0.f, 0.f, 100.f }, identity, 1000.f, true );
			(void)made->world.addBody( ConvexShape::makeBox( V3{ 30.f, 30.f, 5.f } ), V3{ 0.f, 0.f, 74.f }, identity, 1000.f,
									   true );
			made->plate = made->world.addBody( ConvexShape::makeBox( V3{ 10.f, 10.f, 5.f } ), V3{ 0.f, 0.f, 85.f } );
			made->world.setBodyDynamic( made->plate, {}, {}, in.massKg );
			SixDofJoint mount{};
			mount.applyConfig( config );
			mount.bodyA = block;
			mount.bodyB = made->plate;
			mount.localAnchorACm = { 0.f, 0.f, -10.f };
			mount.localAnchorBCm = { 0.f, 0.f, 5.f };
			for ( int axis = 0; axis < 3; ++axis )
				mount.linear[axis].mode = mount.angular[axis].mode = AxisMode::Locked;
			mount.breakForceN = in.breakForceN;
			made->joint = made->world.addSixDofJoint( mount );
			return made;
		} )
		.step( []( Mounted& made, const Mount& in, float dt ) {
			ParallelSolverConfig solver{};
			solver.enableSleeping = false;
			solver.linearDamping = solver.angularDamping = 0.f;
			const V3 at = made.world.storage().position( made.plate );
			made.world.applyImpulse( made.plate, V3{ 0.f, 0.f, -in.pullN * dt }, at );
			made.world.step( dt, earth, solver );
			const SixDofJoint& mount = made.world.sixDof( made.joint );
			return MountState{ mount.linImpulseNs, mount.broken, made.world.storage().position( made.plate ) };
		} )
		// Pulled harder until past where it breaks, and then let go.
		.over( "pullN", { { 0., 0. }, { .5, 0. }, { 2.5, 600. }, { 2.5, 0. } } )
		.during( 3., 120. );

	bind.at( "OrraMetal/Engine/Physics/Rigid/Joints.hpp", "Swing cone and twist limits of a thrown limb", "Cone" )
		.config<JointsConfig>( "Physics/Rigid/Joints" )
		.also( "OrraMetal/Engine/Physics/Rigid/ParallelSolver.hpp" )
		.input<Limb>()
		.limit( "angularRadS", -40., 40. )
		.limit( "radiusCm", 1., 20. )
		.limit( "halfLengthCm", 2., 60. )
		.limit( "densityKgM3", 50., 8000. )
		.make( []( const JointsConfig& config, const Limb& in ) {
			auto made = std::make_unique<Socketed>();
			const uint32_t torso = made->world.addBody( ConvexShape::makeBox( V3{ 10.f, 10.f, 15.f } ),
														V3{ 0.f, 0.f, 120.f }, identity, 1000.f, true );
			made->limb = made->world.addBody(
				ConvexShape::makeCapsule( in.radiusCm, in.halfLengthCm, V3{ 1.f, 0.f, 0.f } ),
				V3{ 10.f + in.halfLengthCm, 0.f, 120.f }, identity, in.densityKgM3 );
			ConeTwistJoint socket{};
			socket.applyConfig( config );
			socket.bodyA = torso;
			socket.bodyB = made->limb;
			socket.localAnchorACm = { 10.f, 0.f, 0.f };
			socket.localAnchorBCm = { -in.halfLengthCm, 0.f, 0.f };
			made->joint = made->world.addConeTwistJoint( socket );
			made->world.storage().setAngularVelocity( made->limb, in.angularRadS );
			return made;
		} )
		.step( []( Socketed& made, float dt ) {
			ParallelSolverConfig solver{};
			solver.enableSleeping = false;
			made.world.step( dt, earth, solver );
			const ConeTwistJoint& socket = made.world.coneTwist( made.joint );
			return SwingState{ socket.currentSwingYRad, socket.currentSwingZRad, socket.currentTwistRad,
							   socket.swingImpulse,		socket.twistImpulse,	 made.world.storage().position( made.limb ) };
		} )
		.during( 3., 120. );

	bind.at( "OrraMetal/Engine/Physics/Rigid/ParallelSolver.hpp", "Islands, contacts and sleep of a pushed wall" )
		.config<ParallelSolverConfig>()
		.input<Wall>()
		.input<Push>()
		.limit( "wide", 1, 12 )
		.limit( "high", 1, 12 )
		.limit( "halfCm", 2., 50. )
		.limit( "densityKgM3", 20., 8000. )
		.limit( "friction", 0., 2. )
		.limit( "restitution", 0., 1. )
		.limit( "pushN", 0., 2000. )
		.make( []( const Wall& in ) {
			auto made = std::make_unique<Stacked>();
			made->world.reserve( in.wide * in.high + 1 );
			(void)made->world.addBody( ConvexShape::makeBox( groundHalfCm ), groundCm, identity, 1000.f, true, false,
									   in.friction, in.restitution );
			const ConvexShape brick = ConvexShape::makeBox( in.halfCm );
			for ( uint32_t z = 0; z < in.high; ++z ) {
				for ( uint32_t y = 0; y < in.wide; ++y ) {
					const V3 at{ 0.f, ( float( y ) - .5f * float( in.wide - 1 ) ) * 2.f * in.halfCm.y,
								 ( 2.f * float( z ) + 1.f ) * in.halfCm.z };
					const uint32_t slot = made->world.addBody( brick, at, identity, in.densityKgM3, false, false, in.friction,
															   in.restitution );
					if ( y == in.wide / 2 && z == in.high / 2 )
						made->middle = slot;
					made->top = slot;
				}
			}
			return made;
		} )
		.step( []( Stacked& made, const Push& in, const ParallelSolverConfig& config, float dt ) {
			if ( in.pushN > 0.f )
				made.world.applyImpulse( made.middle, V3{ in.pushN * dt, 0.f, 0.f },
										 made.world.storage().position( made.middle ) );
			made.world.step( dt, earth, config );
		} )
		.answer( []( const Stacked& made ) {
			const SolverTelemetry told = made.world.telemetry();
			Wallstate out{ made.world.storage().position( made.top ),
						   made.world.storage().velocity( made.middle ),
						   told.activeBodyCount,
						   told.sleepingBodyCount,
						   told.islandCount,
						   told.largeIslandCount,
						   told.contactManifoldCount,
						   told.neonBatchesSolved,
						   {} };
			for ( const RigidContactEvent& event : made.world.contactEvents() )
				out.contacts.push_back( { event.bodyIdA, event.bodyIdB, event.pointCm, event.normal, event.normalImpulseNs,
										  event.penetrationCm } );
			return out;
		} )
		.figure( []( const Stacked& made, const Wall& in ) {
			Solids out;
			out.box( groundCm, groundHalfCm, identity, false );
			const SoABodies& bodies = made.world.storage();
			for ( size_t i = 1; i < bodies.count; ++i )
				out.box( bodies.position( i ), in.halfCm, bodies.rot[i] );
			return out;
		} )
		.over( "pushN", { { 0., 0. }, { 1.5, 0. }, { 1.5, 600. }, { 1.6, 600. }, { 1.6, 0. } } )
		.during( 6., 120. );
} };

} // namespace
