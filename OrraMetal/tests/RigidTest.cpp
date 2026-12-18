#include "Game/Physics/Rigid.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/Physics/Fracture.hpp"
#include "Game/Physics/Surface.hpp"
#include "Game/Physics/IntegrationJobs.hpp"
#include <cstdio>
#include <limits>
#include <thread>
using namespace orra;
using namespace orra::physics;

namespace {
void require( bool ok, const char* condition ) {
	if ( !ok )
		throw std::runtime_error( condition );
}
void near( float actual, float expected, float epsilon, const char* condition ) {
	if ( !( std::abs( actual - expected ) <= epsilon ) ) {
		std::fprintf( stderr, "%s, actual %.9g expected %.9g tolerance %.9g\n", condition, actual, expected,
					  epsilon );
		throw std::runtime_error( condition );
	}
}
void near( V3 actual, V3 expected, float epsilon, const char* condition ) {
	for ( int i = 0; i < 3; ++i )
		near( actual[i], expected[i], epsilon, condition );
}
template <class Exception = std::invalid_argument, class Call>
void reject( Call&& call, const char* condition ) {
	try {
		call();
	} catch ( const Exception& ) {
		return;
	}
	throw std::runtime_error( condition );
}
Body cube( uint64_t id, V3 centre, float half = 5.f ) {
	Body body;
	body.id = id;
	body.positionCm = centre;
	body.shape.halfCm = { half, half, half };
	body.restitution = 0;
	return body;
}
Body ball( uint64_t id, V3 centre, float radius = 5.f ) {
	Body body = cube( id, centre, radius );
	body.shape.kind = Geometry::Sphere;
	return body;
}
Collider floorPlane() {
	Collider floor;
	floor.id = 900;
	floor.shape.halfCm = { 500, 500, .2f };
	floor.positionCm.z = -.2f;
	floor.restitution = 0.f;
	return floor;
}
V4 rotation( float radians, V3 axis ) {
	return simd_quaternion( radians, simd_normalize( axis ) ).vector;
}
V3 angularMomentum( const Body& b ) {
	const auto q = simd_quaternion( b.rotation );
	return simd_act( q, inertiaKgM2( b ) * simd_act( simd_conjugate( q ), b.angularRadS ) );
}
void units() {
	Body body = cube( 1, V3{ 12, -70, 34 } );
	body.shape.halfCm = { 5, 10, 20 };
	body.densityKgM3 = 1250;
	body.rotation = rotation( std::numbers::pi_v<float> * .5f, V3{ 0, 0, 1 } );
	near( volumeM3( body.shape ), .008f, 1.e-8f, "box volume" );
	near( massKg( body ), 10, 1.e-5f, "box mass" );
	near( inertiaKgM2( body ), V3{ 1.f / 6, 17.f / 120, 1.f / 24 }, 2.e-6f, "box principal inertia" );
	body.asleep = true;
	impulse( body, V3{ 0, 0, 0 }, body.positionCm );
	require( body.asleep, "zero impulse woke a sleeping body" );
	impulse( body, V3{ 5, 0, 0 }, body.positionCm + V3{ 0, 0, 10 } );
	near( body.velocityMps, V3{ .5f, 0, 0 }, 1.e-6f, "linear impulse mass" );
	near( body.angularRadS, V3{ 0, 3, 0 }, 2.e-5f, "off-centre impulse uses world inertia" );
	require( !body.asleep, "impulse failed to wake a body" );
	const auto sphere = ball( 2, V3{}, 10.f );
	near( massKg( sphere ), 4.f * std::numbers::pi_v<float> / 3, 2.e-6f, "sphere volume mass" );
	near( inertiaKgM2( sphere ).z, .004f * massKg( sphere ), 1.e-7f, "sphere inverse mass units" );
}
void ballistic() {
	RigidWorld world;
	const V3 gravity{ 2, -3, -7 };
	auto& a = world.add( ball( 1, V3{ 0, 0, 500 } ) );
	auto& b = world.add( cube( 2, V3{ 30, 0, 500 } ) );
	a.densityKgM3 = 40;
	b.densityKgM3 = 7800;
	b.shape.halfCm = { 3, 5, 11 };
	b.angularRadS = { 3, 4, -7 };
	b.rotation = rotation( .7f, V3{ 1, 1, -1 } );
	const auto angular = angularMomentum( b );
	const auto twiceEnergy = simd_dot( b.angularRadS, angular );
	for ( int i = 0; i < SimulationHz; ++i )
		world.step( {}, gravity );
	near( a.velocityMps, gravity, .00002f, "fixed tick gravity" );
	near( a.positionCm, V3{ 0, 0, 500 } + 50.f * gravity, .001f, "one-second analytic trajectory" );
	near( b.positionCm - a.positionCm, V3{ 30, 0, 0 }, .001f, "density changed free-fall" );
	near( simd_length( b.rotation ), 1.f, .00001f, "quaternion drift" );
	near( angularMomentum( b ), angular, .0002f, "free angular momentum" );
	near( simd_dot( b.angularRadS, angularMomentum( b ) ), twiceEnergy, .001f, "free angular energy" );
	require( world.contacts().empty(), "disjoint free bodies generated contact" );
}

void casts() {
	Collider wall;
	wall.id = 42;
	wall.shape.halfCm = { 5, 5, 5 };
	RigidIndex index;
	index.build( { &wall, 1 } );
	auto cast = [&]( V3 from, V3 to, float r ) {
		const auto hit = index.sweepSphere( from, to, r );
		const auto linear = sweepSphere( from, to, r, { &wall, 1 } );
		require( hit.b == linear.b && hit.fraction == linear.fraction, "index and direct cast disagree" );
		return hit;
	};
	auto hit = cast( V3{ -20, 0, 0 }, V3{ 20, 0, 0 }, 1 );
	require( hit.b == 42, "missing wall" );
	near( hit.fraction, .35f, .00001f, "face entry" );
	near( hit.normal, V3{ -1, 0, 0 }, .00001f, "face normal" );
	near( hit.pointCm, V3{ -5, 0, 0 }, .0001f, "face surface point" );
	near( hit.relativeMps, V3{ 48, 0, 0 }, .0001f, "cast speed units" );
	require( !cast( V3{ -20, 5.8f, 5.8f }, V3{ 20, 5.8f, 5.8f }, 1 ).b, "expanded slab corner false positive" );
	hit = cast( V3{ -20, 5.6f, 0 }, V3{ 20, 5.6f, 0 }, 1 );
	near( hit.fraction, 14.2f / 40, .00001f, "rounded edge entry" );
	near( hit.normal, V3{ -.8f, .6f, 0 }, .00001f, "rounded edge normal" );
	near( hit.pointCm, V3{ -5, 5, 0 }, .0001f, "rounded edge contact" );
	hit = cast( V3{ -20, 5.48f, 5.36f }, V3{ 20, 5.48f, 5.36f }, 1 );
	near( hit.fraction, 14.2f / 40, .00001f, "corner sphere entry" );
	near( hit.normal, V3{ -.8f, .48f, .36f }, .00001f, "corner normal" );
	hit = cast( V3{ -20, 0, 0 }, V3{ -5, 0, 0 }, 0 );
	require( hit.b && hit.fraction == 1, "ray endpoint was dropped" );
	require( !cast( V3{ -6, 0, 0 }, V3{ -10, 0, 0 }, 1 ).b, "receding touch counted as an impact" );
	hit = cast( V3{ 0, 1, 0 }, V3{ 0, 1, 0 }, .2f );
	require( hit.b && hit.fraction == 0, "stationary overlap lost" );
	near( hit.normal, V3{ 0, 1, 0 }, .00001f, "inside exit normal" );
	near( hit.pointCm, V3{ 0, 5, 0 }, .00001f, "inside exit point" );
	wall.rotation = rotation( .75f, V3{ 1, -2, 3 } );
	const auto q = simd_quaternion( wall.rotation );
	index.build( { &wall, 1 } );
	hit = cast( simd_act( q, V3{ -20, 5.6f, 0 } ), simd_act( q, V3{ 20, 5.6f, 0 } ), 1 );
	near( hit.normal, simd_act( q, V3{ -.8f, .6f, 0 } ), .0001f, "rotated edge normal" );
	wall.rotation = identity;
	wall.positionCm = { -16, 0, 0 };
	wall.velocityMps = { 24, 0, 0 };
	index.build( { &wall, 1 } );
	hit = index.sweepSphere( V3{}, V3{}, 1, ~0u, 0, .25f, .75f );
	require( hit.b == 42, "moving surface missed stationary particle" );
	near( hit.fraction, .5f, .00001f, "absolute sub-interval time" );
	near( hit.relativeMps, V3{ -24, 0, 0 }, .0001f, "moving surface velocity" );
	near( hit.pointCm, V3{ -1, 0, 0 }, .0001f, "moving surface point" );
	require( !index.sweepSphere( V3{}, V3{}, 1, ~0u, 42 ).b, "skip id" );
	require( !index.sweepSphere( V3{}, V3{}, 1, 1u ).b, "group filter" );
	wall.velocityMps = {};
	wall.positionCm = {};
	wall.shape.halfCm = { 10, .2f, .2f };
	wall.angularRadS.z = std::numbers::pi_v<float> * SimulationHz;
	index.build( { &wall, 1 } );
	hit = cast( V3{ 0, 8, 0 }, V3{ 0, 8, 0 }, .3f );
	require( hit.b == 42, "rotating thin plank missed between coincident endpoints" );
	near( hit.fraction, std::acos( .5f / 8 ) / std::numbers::pi_v<float>, .0001f, "angular time of impact" );
	hit = cast( V3{ 0, 1, 0 }, V3{ 0, 1, 0 }, .3f );
	require( hit.b == 42, "missed near-pivot rotational sweep" );
	near( hit.fraction, 1.f / 3, .0003f, "near-pivot angular TOI" );
	wall.angularRadS = {};
	wall.shape = ball( 1, V3{}, 1 ).shape;
	index.build( { &wall, 1 } );
	hit = cast( V3{ -10000, 0, 0 }, V3{ 10000, 0, 0 }, 1 );
	near( hit.fraction, .4999f, 1.e-7f, "fast sphere cast cancellation" );
	const Body other = ball( 9, V3{}, 1 );
	index.build( { &wall, 1 }, { &other, 1 } );
	require( index.sweepSphere( V3{ -10, 0, 0 }, V3{ 10, 0, 0 }, 1 ).b == 9,
			 "stable tie between dynamic and static" );
	index.build( {} );
	require( !index.sweepSphere( V3{ -10, 0, 0 }, V3{ 10, 0, 0 }, 1 ).b, "clear retained stale tree" );
}

void impacts() {
	RigidWorld world;
	auto panel = floorPlane();
	panel.friction = 0;
	panel.shape.halfCm.z = .025f;
	panel.positionCm.z = -.025f;
	auto& a = world.add( ball( 1, V3{ 0, 0, 20 }, .5f ) );
	a.restitution = .6f;
	a.velocityMps = { 3, 0, -60 };
	world.step( { &panel, 1 }, V3{} );
	require( world.contacts().size() == 1, "thin panel contact count" );
	const auto& impact = world.contacts()[0];
	require( impact.a == 1 && impact.b == panel.id, "contact pair identities" );
	near( impact.normal, V3{ 0, 0, 1 }, .00001f, "contact normal towards A" );
	near( impact.fraction, .39f, .00001f, "thin panel TOI" );
	near( impact.pointCm.z, 0, .001f, "thin panel surface point" );
	near( impact.relativeMps, V3{ 3, 0, -60 }, .0001f, "incoming velocity" );
	near( impact.impulseNs, V3{ 0, 0, 96.f * massKg( a ) }, .00001f, "SI restitution impulse" );
	near( a.velocityMps, V3{ 3, 0, 36 }, .0001f, "frictionless bounce" );
	near( a.positionCm, V3{ 2.5f, 0, 18.8f }, .001f, "lost post-impact drift" );
	require( world.remove( 1 ), "remove live sphere" );
	auto& b = world.add( cube( 1, V3{ 0, 0, 25 } ) );
	b.rotation = rotation( .41f, V3{ 0, 0, 1 } );
	b.shape.halfCm = { 2, 3, .1f };
	b.velocityMps.z = -80.f;
	world.step( { &panel, 1 }, V3{} );
	require( !world.contacts().empty(), "swept box crossed a thin panel" );
	near( b.positionCm.z, .1f, .005f, "thin slab stopped on wrong side" );
	near( b.angularRadS, V3{}, .05f, "flat slab acquired spin" );
	world.remove( 1 );
	auto& light = world.add( ball( 2, V3{ -20, 0, 0 }, 2 ) );
	auto& heavy = world.add( ball( 3, V3{ 20, 0, 0 }, 2 ) );
	heavy.densityKgM3 = 3000;
	light.restitution = 1;
	light.velocityMps.x = 36;
	heavy.velocityMps.x = -36;
	world.step( {}, V3{} );
	near( light.velocityMps.x, -72, .0002f, "elastic light body" );
	near( heavy.velocityMps.x, 0, .0002f, "elastic heavy body" );
	near( world.contacts()[0].fraction, .6f, .0001f, "moving pair TOI" );
	near( massKg( light ) * light.velocityMps.x + massKg( heavy ) * heavy.velocityMps.x,
		  36.f * ( massKg( light ) - massKg( heavy ) ), .0001f, "pair linear momentum" );
	require( light.positionCm.x < heavy.positionCm.x, "moving pair crossed" );
	world.remove( 2 );
	world.remove( 3 );
	auto& through = world.add( ball( 4, V3{ 0, 0, 20 }, .5f ) );
	through.velocityMps.z = -60;
	panel.mask = 0;
	world.step( { &panel, 1 }, V3{} );
	require( world.contacts().empty(), "masked collider produced an event" );
	near( through.positionCm.z, -30, .00001f, "masked collider changed trajectory" );
}
void stack( const rigid::engine_rows::ParallelSolverConfig& settings ) {
	// The city stack has a tighter bearing tolerance than the general solver.
	// Exercise the settings installed by the host, including override layers.
	RigidWorld world( settings );
	const auto floor = floorPlane();
	for ( int i = 0; i < 8; ++i )
		world.add( cube( i + 1, V3{ 0, 0, 5.f + 10.f * i } ) );
	for ( int i = 0; i < 240; ++i )
		world.step( { &floor, 1 } );
	for ( int i = 0; i < 8; ++i ) {
		const auto& body = *world.find( i + 1 );
		near( body.positionCm, V3{ 0, 0, 5.f + 10.f * i }, .04f, "resting stack drift" );
		require( body.asleep, "stack never slept" );
	}
	const auto sleeping = world.digest();
	world.step( { &floor, 1 } );
	require( world.digest() == sleeping, "sleeping stack changed" );
	auto copy = world;
	impulse( *copy.find( 8 ), V3{ 2, 0, 0 }, copy.find( 8 )->positionCm );
	copy.step( { &floor, 1 } );
	require( !copy.find( 1 )->asleep && copy.find( 8 )->positionCm.x > 0, "impact failed to wake island" );
	require( world.digest() == sleeping, "mutating a take changed live state" );
	copy = world;
	copy.step( { &floor, 1 }, V3{ 0, 0, 9.81f } );
	require( !copy.find( 1 )->asleep && copy.find( 1 )->velocityMps.z > 0,
			 "gravity reversal failed to wake island" );
	world.step( {} );
	require( !world.find( 8 )->asleep && world.find( 8 )->velocityMps.z < 0,
			 "removed support left floating bodies" );
}

void traction() {
	RigidWorld world;
	auto floor = floorPlane();
	floor.friction = 1.f;
	auto& sliding = world.add( cube( 1, V3{ 0, 0, 5 } ) );
	sliding.friction = 1.f;
	sliding.velocityMps = { 1, 1, 0 };
	world.step( { &floor, 1 } );
	const auto& hit = world.contacts()[0];
	const float tangent = simd_length( hit.impulseNs.xy );
	near( hit.impulseNs.z, gravityMps2 * SimulationTick * massKg( sliding ), .0005f,
		  "support impulse integrates two half kicks" );
	require( tangent <= hit.impulseNs.z + .00001f && tangent > .99f * hit.impulseNs.z,
			 "combined tangent impulse exceeded Coulomb cone" );
	near( sliding.velocityMps.x, sliding.velocityMps.y, .0002f, "diagonal friction anisotropy" );
	for ( int i = 0; i < 120; ++i )
		world.step( { &floor, 1 } );
	require( sliding.asleep, "sliding box never settled" );
	floor.velocityMps.x = 1.f;
	for ( int i = 0; i < 30; ++i ) {
		world.step( { &floor, 1 } );
		floor.positionCm.x += SimulationTick * 100;
	}
	near( sliding.velocityMps.x, 1, .005f, "driven surface slip" );
	require( !sliding.asleep, "active driven surface failed to wake box" );
}
void joints() {
	RigidWorld world;
	auto& b = world.add( cube( 5, V3{ 10, 20, 30 } ) );
	DistanceConstraint pin{ 65, 5, 0, {}, b.positionCm };
	world.attach( pin );
	for ( int i = 0; i < 100; ++i )
		world.step( {} );
	near( b.positionCm, V3{ 10, 20, 30 }, .001f, "fixed pin drift" );
	world.shift( V3{ 1100, -200, 17 } );
	world.step( {} );
	near( b.positionCm, V3{ 1110, -180, 47 }, .001f, "origin shift detached pin" );
	require( world.detach( 65 ), "detach active pin" );
	pin.anchorBCm = b.positionCm;
	pin.breakImpulseNs = .5f;
	world.attach( pin );
	impulse( b, V3{ 2, 0, 0 }, b.positionCm );
	world.step( {}, V3{} );
	require( world.constraints().empty() && world.broken().size() == 1 && world.broken()[0] == 65,
			 "overloaded pin did not break" );
	near( b.velocityMps.x, 2, .0001f, "broken pin swallowed momentum" );
	world.step( {}, V3{} );
	require( world.broken().empty(), "repeated joint break event" );
	world.remove( 5 );
	auto& left = world.add( cube( 2, V3{ -20, 0, 0 } ) );
	auto& right = world.add( cube( 3, V3{ 20, 0, 0 } ) );
	world.attach( { 11, 2, 3, {}, {}, 40.f } );
	left.velocityMps.x = -2.f;
	world.step( {}, V3{} );
	near( left.velocityMps.x, -1.f, .0001f, "rod transferred wrong impulse to left" );
	near( right.velocityMps.x, -1.f, .0001f, "rod failed to pull right" );
	world.remove( 2 );
	require( world.constraints().empty(), "joint retained detached body" );
	auto& retained = *world.find( 3 );
	retained.velocityMps.x = 2.f;
	world.attach( { 12, 3, 0, {}, retained.positionCm, 10.f, 0.f, true } );
	world.step( {}, V3{} );
	near( retained.velocityMps.x, 2.f, .0001f, "slack rope applied a force" );
	for ( int i = 0; i < 60; ++i )
		world.step( {}, V3{} );
	near( retained.positionCm.x - world.constraints()[0].anchorBCm.x, 10.f, .003f, "tether extended" );
}
void replay() {
	RigidWorld play;
	auto floor = floorPlane();
	for ( int i = 0; i < 4; ++i ) {
		auto& b = play.add( cube( i + 1, V3{ .25f * i, 0, 5.f + 10 * i } ) );
		b.rotation = rotation( .1f * i, V3{ 0, 0, 1 } );
	}
	for ( int i = 0; i < 10; ++i )
		play.step( { &floor, 1 } );
	RigidWorld film = play;
	auto altered = film;
	for ( int tick = 0; tick < 120; ++tick ) {
		auto command = [&]( RigidWorld& w ) {
			auto& b = *w.find( 4 );
			if ( tick == 21 )
				impulse( b, V3{ .5f, -.3f, .5f }, b.positionCm + V3{ 1, 2, 4 } );
			w.step( { &floor, 1 } );
		};
		command( play );
		command( film );
		if ( tick == 27 )
			altered.find( 3 )->wetness = .125f;
		command( altered );
		if ( play.digest() != film.digest() ) {
			std::fprintf( stderr, "copy mismatch on tick %d\n", tick );
			throw std::runtime_error( "take failed to copy active solver state" );
		}
		require( ( play.digest() != altered.digest() ) == ( tick >= 27 ), "first altered replay tick" );
	}
	auto stale = play;
	stale.find( 1 )->velocityMps.y = 0.f;
	const auto expected = stale.digest();
	stale.find( 1 )->velocityMps.y = -0.f;
	require( stale.digest() != expected, "digest ignored signed zero" );
}
void forces() {
	RigidWorld coupled;
	const V3 gravity{ 1, 0, -9.81f };
	auto& neutral = coupled.add( ball( 1, V3{ 0, 0, 30 } ) );
	auto& heavy = coupled.add( cube( 2, V3{ 100, 0, 100 } ) );
	unsigned calls = 0;
	for ( int i = 0; i < SimulationHz; ++i ) {
		coupled.step( {}, gravity, [&]( Body& body ) {
			++calls;
			const float displaced = body.id == 1 ? 1.f : .5f;
			body.velocityMps -= gravity * ( displaced * SimulationTick );
			body.wetness = .75f;
		} );
	}
	near( neutral.positionCm, V3{ 0, 0, 30 }, .0001f, "neutral buoyancy drift" );
	near( neutral.velocityMps, V3{}, .0001f, "neutral buoyancy velocity" );
	near( heavy.positionCm, V3{ 100, 0, 100 } + 25.f * gravity, .001f, "partly balanced fluid acceleration" );
	require( calls == 2 * SimulationHz && heavy.wetness == .75f, "continuous forces repeated or lost" );
	RigidWorld dry;
	dry.add( cube( 1, V3{ 0, 0, 5 } ) );
	const auto floor = floorPlane();
	for ( int i = 0; i < 80; ++i )
		dry.step( { &floor, 1 } );
	require( dry.find( 1 )->asleep, "dry force control failed to sleep" );
	auto copy = dry;
	dry.step( { &floor, 1 } );
	copy.step( { &floor, 1 }, earth, []( Body& ) {} );
	require( copy.digest() == dry.digest(), "no-force callback changed simulation" );
	calls = 0;
	copy.step( { &floor, 1 }, earth, [&]( Body& body ) {
		++calls;
		body.velocityMps -= earth * ( 2 * SimulationTick );
	} );
	require( calls == 1 && !copy.find( 1 )->asleep && copy.find( 1 )->positionCm.z > 5,
			 "force did not wake a sleeper" );
}

void validation() {
	const float nan = std::numeric_limits<float>::quiet_NaN();
	RigidWorld world;
	require( world.digest() == 0, "empty world carries state" );
	reject( [&] { world.add( {} ); }, "accepted zero body id" );
	auto sphere = ball( 1, V3{} );
	sphere.shape.halfCm.z = 6;
	reject( [&] { world.add( sphere ); }, "accepted asymmetric sphere" );
	sphere = ball( 1, V3{} );
	sphere.densityKgM3 = 0;
	reject( [&] { world.add( sphere ); }, "accepted zero density" );
	sphere.densityKgM3 = 1000;
	sphere.rotation = {};
	reject( [&] { world.add( sphere ); }, "accepted zero rotation" );
	auto& body = world.add( ball( 1, V3{} ) );
	reject( [&] { world.add( body ); }, "accepted duplicate body id" );
	reject( [&] { world.step( {}, V3{ 0, nan, 0 } ); }, "accepted NaN gravity" );
	reject( [&] { impulse( body, V3{ 1, 2, nan }, V3{} ); }, "accepted NaN impulse" );
	reject( [&] { world.attach( { 3, 1, 2 } ); }, "accepted unknown joint endpoint" );
	auto floor = floorPlane();
	floor.id = 1;
	reject( [&] { world.step( { &floor, 1 } ); }, "colliding body and collider ids" );
	RigidIndex index;
	reject( [&] { index.build( { &floor, 1 }, world.bodies() ); }, "ambiguous query id" );
	reject( [&] { index.sweepSphere( V3{}, V3{}, -1 ); }, "negative cast radius" );
	reject( [&] { index.sweepSphere( V3{}, V3{}, 1, ~0u, 0, .9f, .5f ); }, "inverted time range" );
	floor.id = 0;
	reject( [&] { index.build( { &floor, 1 } ); }, "accepted zero collider id" );
	for ( unsigned i = 1; i < maxBodies; ++i )
		world.add( ball( i + 1, V3{ 20.f * i, 0, 0 } ) );
	reject<std::length_error>( [&] { world.add( ball( maxBodies + 1, V3{} ) ); },
							   "body capacity silent overflow" );
	world.step( {}, V3{} );
	require( world.bodies().size() == maxBodies && world.contacts().empty(),
			 "valid bodies changed at capacity" );
}

void supportLoss() {
	RigidWorld world;
	auto& platform = world.add( cube( 1, V3{ 0, 0, 5 } ) );
	platform.shape.halfCm = { 30, 10, 5 };
	Collider props[2] = { floorPlane(), floorPlane() };
	props[0].shape.halfCm = { 4, 12, .2f };
	props[1].shape.halfCm = props[0].shape.halfCm;
	props[0].positionCm.x = -20;
	props[1].positionCm.x = 20;
	props[1].id = 901;
	for ( int tick = 0; tick < 180; ++tick )
		world.step( props );
	require( platform.asleep, "two-support beam remained active" );
	auto intact = world;
	std::swap( props[0], props[1] );
	intact.step( props );
	require( intact.find( 1 )->asleep, "reordered supports woke intact beam" );
	world.step( { props, 1 } );
	require( !platform.asleep && platform.angularRadS.y < 0,
			 "beam failed to tip when only one support was removed" );
}
void castFamily() {
	// Each path is parallel to local X. The exact local hit is the
	// left face offset by the remaining radius in the YZ cross-section.
	for ( unsigned i = 1; i <= 160; ++i ) {
		const V3 h{ float( i % 7 + 1 ), float( i % 3 + 1 ), float( i % 5 + 1 ) };
		const float r = .1f + .05f * ( i % 11 );
		const float y = ( int( i * 11 % 16 ) - 3 ) * .1f * r;
		const float z = ( int( i * 7 % 17 ) - 3 ) * .1f * r;
		const float d = r * r - std::pow( std::max( 0.f, y ), 2.f ) - std::pow( std::max( 0.f, z ), 2.f );
		if ( std::abs( d ) < .01f * r * r )
			continue;
		Collider box;
		box.id = i;
		box.positionCm = { -5, 7, -9 };
		box.shape.halfCm = h;
		box.rotation = rotation( .033f * i, V3{ .1f * i, 1, -2 } );
		const auto q = simd_quaternion( box.rotation );
		auto point = [&]( float x ) { return box.positionCm + simd_act( q, V3{ x, h.y + y, h.z + z } ); };
		const auto hit = sweepSphere( point( -20 ), point( 20 ), r, { &box, 1 } );
		require( ( hit.b != 0 ) == ( d > 0 ), "rounded feature family changed hit classification" );
		if ( d > 0 )
			near( hit.fraction, ( 20.f - h.x - std::sqrt( d ) ) / 40.f, .00002f,
				  "rotated rounded feature arrival" );
	}
}
void offAxis() {
	RigidWorld world;
	auto& incoming = world.add( ball( 1, V3{ -15, 4, 0 }, 3 ) );
	auto& target = world.add( cube( 2, V3{} ) );
	incoming.velocityMps = { 25, 0, 0 };
	target.shape.halfCm = { 5, 8, 7 };
	auto moment = []( const Body& b ) {
		return angularMomentum( b ) + simd_cross( .01f * b.positionCm, massKg( b ) * b.velocityMps );
	};
	const auto before = moment( incoming ) + moment( target );
	const auto p = massKg( incoming ) * incoming.velocityMps;
	world.step( {}, V3{} );
	near( moment( incoming ) + moment( target ), before, .00004f, "off-axis angular momentum transfer" );
	near( massKg( incoming ) * incoming.velocityMps + massKg( target ) * target.velocityMps, p, .00003f,
		  "off-axis momentum" );
	require( target.angularRadS.z < -.1f, "off-axis contact failed to spin the target" );
	require( world.contacts().size() == 1, "off-axis impact contact count" );
	auto hit = world.contacts()[0];
	const V3 origin{ 1024, -2112, 80 };
	world.shift( origin );
	near( world.contacts()[0].pointCm, hit.pointCm + origin, .0001f, "rebase lost event point" );
	near( world.contacts()[0].impulseNs, hit.impulseNs, .00001f, "rebase changed impulse" );
}
void axialRotation() {
	auto panel = floorPlane();
	panel.shape.halfCm.z = .025f;
	panel.positionCm.z = -.025f;
	for ( float spin : { 0.f, 60.f } ) {
		RigidWorld world;
		auto& plate = world.add( cube( 1, V3{ 0, 0, .2f } ) );
		plate.shape.halfCm = { 40, 5, .025f };
		plate.angularRadS.z = spin;
		plate.velocityMps.z = -.6f;
		panel.friction = 0.f;
		world.step( { &panel, 1 }, V3{} );
		require( !world.contacts().empty(), "rotation about separation normal hid thin plate impact" );
		near( world.contacts()[0].fraction, .35f, .0003f, "axial plate sweep time" );
		near( plate.positionCm.z, .025f, .001f, "axial plate crossed the support" );
		near( plate.angularRadS.z, spin, .001f, "frictionless axial spin changed" );
		auto target = panel;
		target.positionCm = {};
		target.shape = plate.shape;
		target.angularRadS.z = spin;
		RigidIndex index;
		index.build( { &target, 1 } );
		auto hit = index.sweepSphere( V3{ 10, 0, .2f }, V3{ 10, 0, -.3f }, .04f );
		require( hit.b == target.id, "rotating panel missed a crossing probe" );
		near( hit.fraction, .27f, .0003f, "rotating face TOI" );
		require( !index.sweepSphere( V3{ 60, 0, .2f }, V3{ 60, 0, -.3f }, .04f ).b,
				 "off-path spinning panel hit probe" );
	}
}
void tangentRotation() {
	Collider plank;
	plank.id = 1;
	plank.shape.halfCm = { 10, .2f, .1f };
	plank.angularRadS.z = std::numbers::pi_v<float> * SimulationHz;
	const float rho = std::hypot( 10.f, .2f ), r = .3f;
	auto hit = [&]( float x ) { return sweepSphere( V3{ 0, x, 0 }, V3{ 0, x, 0 }, r, { &plank, 1 } ); };
	for ( float penetration : { .05f, .005f, .0002f } ) {
		const float radius = rho + r - penetration;
		const auto h = hit( radius );
		require( h.b == 1, "near-tangent rotational impact missed" );
		const float angle = std::atan2( 10.f, .2f ) -
							std::acos( ( radius * radius + rho * rho - r * r ) / ( 2 * radius * rho ) );
		near( h.fraction, angle / std::numbers::pi_v<float>, .00065f, "corner angular grazing time" );
	}
	require( !hit( rho + r + .002f ).b, "near-miss angular false positive" );
}
void rapidRotation() {
	RigidWorld world;
	auto& b = world.add( cube( 3, V3{} ) );
	b.shape.halfCm = { 1, 3, 10 };
	b.angularRadS = { 64, 70, 23 };
	const auto L = angularMomentum( b );
	const auto E = simd_dot( b.angularRadS, L );
	for ( int i = 0; i < 30; ++i )
		world.step( {}, V3{} );
	near( simd_length( angularMomentum( b ) - L ) / simd_length( L ), 0.f, .0015f,
		  "rapid free angular momentum drift" );
	near( simd_dot( b.angularRadS, angularMomentum( b ) ) / E, 1.f, .002f, "rapid free angular energy drift" );
}
void offsetPin() {
	RigidWorld world;
	auto& body = world.add( cube( 1, V3{} ) );
	body.shape.halfCm = { 30, 1, 1 };
	body.rotation = rotation( .73f, V3{ 1, 2, 3 } );
	const V3 local{ 30, 1, 1 };
	const V3 anchor = simd_act( simd_quaternion( body.rotation ), local );
	world.attach( { 1, 1, 0, local, anchor } );
	body.velocityMps = { -1, 2, 3 };
	for ( int tick = 0; tick < 60; ++tick ) {
		world.step( {} );
		const V3 arm = simd_act( simd_quaternion( body.rotation ), local );
		const V3 error = body.positionCm + arm - anchor;
		const V3 v = body.velocityMps + simd_cross( body.angularRadS, .01f * arm );
		near( simd_length( error ), 0, .04f, "off-centre pin opened" );
		near( simd_length( v ), 0, .005f, "off-centre pin residual velocity" );
	}
}
void dormant() {
	RigidWorld world;
	auto floor = floorPlane();
	require( !world.needsStep() && !world.hasSleepingBodies(), "empty world requested integration" );
	world.add( cube( 1, V3{ 0, 0, 5 } ) );
	world.add( cube( 2, V3{ 80, 0, 5 } ) );
	require( world.needsStep(), "new bodies did not request integration" );
	for ( int i = 0; i < 180 && world.needsStep(); ++i )
		world.step( { &floor, 1 } );
	require( !world.needsStep() && world.hasSleepingBodies(), "unsupported idle decision" );
	auto full = world;
	require( world.newlySlept().size() == 2, "missing sleep transitions" );
	world.clearEvents();
	require( world.newlySlept().empty(), "repeated stale sleep transitions" );
	for ( int i = 0; i < 12; ++i )
		full.step( { &floor, 1 } );
	require( world.digest() == full.digest() && world.contacts().empty(), "idle path altered replay state" );
	require( !world.wake( rigid::Bounds{ { -90, -10, -10 }, { -80, 10, 10 } } ),
			 "distant wake region disturbed a sleeper" );
	require( world.wake( rigid::Bounds{ { 4, -10, -10 }, { 6, 10, 10 } } ),
			 "overlapping wake region left sleeper" );
	require( world.needsStep() && !world.find( 1 )->asleep && world.find( 2 )->asleep,
			 "wake region affected unrelated sleeper" );
	require( !world.wake( 999 ) && world.wake( 2 ), "id wake selection" );
	require( !world.hasSleepingBodies(), "wake did not propagate to queries" );
	full.wakeAll();
	require( !full.hasSleepingBodies(), "wake-all left a sleeper" );
}
void mixedIslands() {
	RigidWorld eventful;
	const auto floor = floorPlane();
	eventful.add( cube( 1, V3{ 0, 0, 5 } ) );
	eventful.add( cube( 2, V3{ 0, 0, 15 } ) );
	eventful.add( cube( 3, V3{ 80, 0, 5 } ) );
	for ( int i = 0; i < 180 && eventful.needsStep(); ++i )
		eventful.stepActive( { &floor, 1 } );
	require( !eventful.needsStep(), "mixed island setup did not sleep" );
	unsigned calls = 0;
	auto count = [&]( Body& ) { ++calls; };
	eventful.stepActive( { &floor, 1 }, earth, count );
	require( !calls && eventful.newlySlept().empty(), "idle callback repeated" );
	require( eventful.wake( rigid::Bounds{ { -1, -1, 0 }, { 1, 1, 1 } } ), "dirty bounds missed support" );
	require( !eventful.find( 2 )->asleep && eventful.find( 3 )->asleep, "wake failed to follow island" );
	eventful.stepActive( { &floor, 1 }, earth, count );
	require( calls == 2, "dormant island evaluated forces" );
	auto reference = eventful;
	for ( int i = 0; i < 150; ++i ) {
		eventful.stepActive( { &floor, 1 } );
		reference.step( { &floor, 1 } );
		require( eventful.digest() == reference.digest(), "active-only step diverged from standalone mate" );
	}
	auto& flyer = eventful.add( ball( 4, V3{ -30, 0, 15 }, 2 ) );
	flyer.velocityMps = { 40, 0, 0 };
	eventful.stepActive( { &floor, 1 } );
	require( !eventful.find( 1 )->asleep && !eventful.find( 2 )->asleep && eventful.find( 3 )->asleep,
			 "incoming body failed to wake only the struck stack" );
	require( !eventful.contacts().empty(), "active collision emitted no contact" );
}
void endpointProxy() {
	const V3 axis = simd_normalize( V3{ 1, -3, 2 } );
	Body start = cube( 31, V3{ 11, -17, 3 } );
	start.shape.halfCm = { 1, 3, 8 };
	start.rotation = rotation( .8f, V3{ -2, 3, 1 } );
	Body end = start;
	end.positionCm += V3{ 5, -2, 3 };
	for ( const float angle : { 0.f, .000001f, .35f, -1.2f, std::numbers::pi_v<float>,
								-std::numbers::pi_v<float>, 4.5f, 2.f * std::numbers::pi_v<float>, 7.4f } ) {
		const V3 hint = std::abs( angle ) > 3.f ? axis * ( angle * SimulationHz ) : V3{};
		start.angularRadS = end.angularRadS = hint;
		end.rotation = rigid::rotate( start.rotation, axis * angle );
		for ( int sign : { 1, -1 } ) {
			Body alias = end;
			alias.rotation *= float( sign );
			const auto proxy = rigid::motionBetween( start, alias );
			near( proxy.positionCm, start.positionCm, .00001f, "proxy did not retain start pose" );
			near( proxy.velocityMps, V3{ 6, -2.4f, 3.6f }, .00001f, "proxy translation units" );
			near( proxy.angularRadS, axis * ( angle * SimulationHz ), .00025f,
				  "proxy winding or quaternion sign" );
			const auto final = rigid::path( proxy ).at( 1.f );
			const auto reference = rigid::frame( end.positionCm, end.shape, end.rotation );
			near( final.centre, end.positionCm, .00001f, "proxy centre endpoint" );
			for ( int i = 0; i < 3; ++i )
				near( final.axis( i ), reference.axis( i ), .00001f, "proxy rotation endpoint" );
		}
	}
	for ( float sign : { -1.f, 1.f } ) {
		start.rotation = { 0, 0, 0, 1 };
		start.angularRadS = end.angularRadS = V3{ 0, 0, std::numbers::pi_v<float> * SimulationHz * sign };
		for ( float small : { 0.f, -4.e-8f, 4.e-8f } ) {
			end.rotation = V4{ 0, 0, sign, small };
			near( rigid::motionBetween( start, end ).angularRadS, start.angularRadS, .00025f,
				  "ambiguous half turn dropped winding hint" );
		}
	}
	start.angularRadS = end.angularRadS = {};
	end.rotation = { 0, 0, 1, 0 };
	const auto canonical = rigid::motionBetween( start, end ).angularRadS;
	end.rotation = -end.rotation;
	near( rigid::motionBetween( start, end ).angularRadS, canonical, .00001f, "half-turn sign alias" );
	end.id = 0x123;
	reject( [&] { (void)rigid::motionBetween( start, end ); }, "proxy crossed a body identity" );
}
float kinetic( const Body& b ) {
	return .5f * ( massKg( b ) * simd_length_squared( b.velocityMps ) +
				   simd_dot( b.angularRadS, angularMomentum( b ) ) );
}
void contactWork() {
	auto floor = floorPlane();
	for ( float bounce : { 0.f, .35f, 1.f } ) {
		RigidWorld world;
		auto& b = world.add( cube( 9, V3{ 0, 0, 10 } ) );
		b.velocityMps.z = -20;
		floor.restitution = bounce;
		const float before = kinetic( b );
		world.step( { &floor, 1 }, V3{} );
		require( world.contacts().size() == 1, "manifold work emitted more than once" );
		const float loss = world.contacts()[0].dissipatedJ;
		near( world.contacts()[0].slidingJ, 0.f, .000001f, "normal work became sliding work" );
		near( loss, before - kinetic( b ), .0002f, "contact work disagrees with kinetic change" );
		near( loss, before * ( 1.f - bounce * bounce ), .0003f, "surface restitution absent from work" );
	}
	RigidWorld world;
	floor.restitution = 0.f;
	auto& support = world.add( cube( 9, V3{ 0, 0, 5 } ) );
	for ( int i = 0; i < 80; ++i ) {
		world.step( { &floor, 1 } );
		for ( const auto& hit : world.contacts() ) {
			near( hit.dissipatedJ, 0, .000001f, "ordinary support generated fracture work" );
			near( hit.slidingJ, 0.f, .000001f, "support generated sliding work" );
		}
	}
	impulse( support, V3{ .5f, 0, 0 }, support.positionCm );
	const float startEnergy = kinetic( support );
	world.step( { &floor, 1 } );
	require( world.contacts().size() == 1, "sliding surface work missing" );
	near( world.contacts()[0].dissipatedJ, startEnergy - kinetic( support ), .00001f,
		  "friction energy double counted" );
	near( world.contacts()[0].slidingJ, world.contacts()[0].dissipatedJ, .00001f, "pure sliding work missing" );
	RigidWorld pair;
	auto& a = pair.add( ball( 1, V3{ -15, 4, 0 }, 3 ) );
	auto& b = pair.add( cube( 2, V3{} ) );
	a.velocityMps.x = 25;
	b.shape.halfCm = { 5, 8, 7 };
	const float initial = kinetic( a ) + kinetic( b );
	pair.step( {}, V3{} );
	near( pair.contacts()[0].dissipatedJ, initial - kinetic( a ) - kinetic( b ), .0001f,
		  "off-axis pair work omitted spin" );
	auto copy = pair;
	require( copy.digest() == pair.digest(), "work did not survive take copy" );
}

void supportPrecision() {
	Collider plane = floorPlane();
	plane.positionCm = {};
	plane.shape.halfCm = { 30, 20, .5f };
	plane.friction = .59f;
	for ( float density : { 2510.f, 670.f, 2410.f } ) {
		for ( float radius : { 4.f, 2.75f } ) {
			for ( int up : { 2, 0 } ) {
				auto surface = plane;
				V3 g{}, centre{};
				g[up] = up == 2 ? earth.z : .4f * earth.z;
				centre[up] = radius + .5f;
				if ( up == 0 )
					surface.shape.halfCm = { .5f, 20, 30 };
				RigidWorld w;
				auto& b = w.add( ball( 1, centre, radius ) );
				b.friction = .46f;
				b.densityKgM3 = density;
				unsigned loads = 0;
				for ( unsigned t = 0; t < 64 && w.needsStep(); ++t ) {
					w.stepActive( { &surface, 1 }, g );
					for ( const auto& hit : w.contacts() ) {
						require( hit.dissipatedJ == 0.f && hit.slidingJ == 0.f,
								 "stationary support generated positive work" );
						loads += hit.impulseNs[up] > 0.f;
					}
				}
				require( loads && !w.needsStep(), "lost support reaction or failed to sleep" );
			}
		}
	}
	// A tiny tangential slide under normal load and a zero-g micro-impact
	// both do resolvable work, well below a fixed 1e-10 joule cutoff.
	for ( bool slide : { true, false } ) {
		RigidWorld w;
		auto& b = w.add( ball( 1, V3{ 0, 0, 4.5f }, 4.f ) );
		b.densityKgM3 = 2510;
		b.velocityMps = slide ? V3{ 1.e-6f, 0, 0 } : V3{ 0, 0, -1.e-6f };
		const auto start = kinetic( b );
		w.stepActive( { &plane, 1 }, slide ? earth : V3{} );
		const auto expected = start - kinetic( b );
		require( expected > 0.f && expected < 1.e-10f && w.contacts().size() == 1, "missing small contact" );
		const auto& hit = w.contacts()[0];
		near( hit.dissipatedJ, expected, expected * .002f, "small resolvable work was lost" );
		near( hit.slidingJ, slide ? expected : 0.f, expected * .002f, "small sliding work assignment" );
	}
}

void siteMaterials() {
	// Preserve every bit of the dry solve. Then vary only the film on
	// the minus-Y corners to demonstrate a pointwise, moment-bearing load.
	const auto floor = floorPlane();
	const std::span contacts{ &floor, 1 };
	auto force = []( Body& ) {};
	auto batch = rigid::InlineBatch{};
	RigidWorld original;
	auto& block = original.add( cube( 42, V3{ 0, 0, 5 } ) );
	block.velocityMps.x = 4.f;
	block.wetness = .35f;
	auto dry = original, coated = original, patch = original;
	original.stepActive( contacts, earth );
	unsigned corners = 0;
	dry.stepActive( contacts, earth, force, batch, [&]( const rigid::CollisionSite& site ) {
		require( site.a == 42 && site.b == floor.id && site.materialA == block.material &&
					 site.materialB == floor.material && site.wetA == .35f && site.wetB == 0.f,
				 "lost surface identity" );
		corners |= 1u << ( 2 * ( site.pointCm.x >= 0.f ) + ( site.pointCm.y >= 0.f ) );
		return 1.f;
	} );
	require( corners == 15 && dry.digest() == original.digest(), "identity query changed dry motion" );
	coated.stepActive( contacts, earth, force, batch, []( const rigid::CollisionSite& ) { return 0.f; } );
	near( coated.find( 42 )->velocityMps.x, 4.f, .000001f, "frictionless coating was ignored" );
	near( coated.contacts()[0].slidingJ, 0.f, .000001f, "frictionless contact lost sliding work" );
	patch.stepActive( contacts, earth, force, batch,
					  []( const rigid::CollisionSite& s ) { return s.pointCm.y < 0.f ? 0.f : 1.f; } );
	require( patch.find( 42 )->velocityMps.x > block.velocityMps.x && patch.find( 42 )->velocityMps.x < 4.f &&
				 std::abs( patch.find( 42 )->angularRadS.z ) > .02f,
			 "per-point friction reduced to a face constant" );
	require( patch.contacts()[0].slidingJ > 0.f &&
				 patch.contacts()[0].slidingJ <= patch.contacts()[0].dissipatedJ,
			 "coating sliding budget" );
	// Carry a warm row into a suddenly frictionless tick.
	const auto v = block.velocityMps.x;
	original.stepActive( contacts, earth, force, batch, []( const rigid::CollisionSite& ) { return 0.f; } );
	near( block.velocityMps.x, v, .000001f, "dry warm impulse leaked through the coating" );
	RigidWorld quiet;
	quiet.add( cube( 1, V3{ 0, 0, 5 } ) );
	for ( int i = 0; i < 80; ++i )
		quiet.stepActive( contacts );
	bool called = false;
	quiet.stepActive( contacts, earth, force, batch, [&]( const rigid::CollisionSite& ) {
		called = true;
		return 1.f;
	} );
	require( !called && !quiet.needsStep(), "idle coating sampled without wake" );
	quiet.wake( 1 );
	reject(
		[&] {
			quiet.stepActive( contacts, earth, force, batch,
							  []( const rigid::CollisionSite& ) { return -1.f; } );
		},
		"negative coating accepted" );

	// Both endpoints spin during a sweep. The reported local coordinates
	// must map to the point at impact rather than at the start or end.
	RigidWorld launch;
	auto& orb = launch.add( ball( 17, V3{ -15, 0, 0 }, 3 ) );
	orb.angularRadS = { 0, 0, 45 };
	orb.rotation = rotation( .35f, V3{ 1, 2, 1 } );
	orb.velocityMps = { 30, 0, 0 };
	orb.restitution = .4f;
	const auto start = orb;
	Collider roller;
	roller.id = 200;
	roller.shape = orb.shape;
	roller.material = Material::Iron;
	roller.rotation = rotation( -1.2f, V3{ 0, 1, 0 } );
	roller.angularRadS = { 0, -95, 0 };
	roller.velocityMps = { 1, 0, 0 };
	auto first = []( V3 point, V3 centre, V4 orientation, V3 spin, float t ) {
		const auto q = simd_quaternion( rigid::rotate( orientation, t * SimulationTick * spin ) );
		return simd_act( simd_conjugate( q ), point - centre );
	};
	unsigned sampled = 0;
	auto check = [&]( const rigid::CollisionSite& s ) {
		const float t = s.fraction;
		require( t > 0.f && t < 1.f && s.materialB == Material::Iron, "incorrect CCD coating time" );
		const auto a = start.positionCm + 100.f * SimulationTick * t * start.velocityMps;
		const auto b = roller.positionCm + 100.f * SimulationTick * t * roller.velocityMps;
		near( s.frameA.centre, a, .00002f, "CCD frame A" );
		near( s.frameB.centre, b, .00002f, "CCD frame B" );
		near( s.frameA.local( s.pointCm - a ), first( s.pointCm, a, start.rotation, start.angularRadS, t ),
			  .00002f, "orb orientation lost" );
		near( s.frameB.local( s.pointCm - b ), first( s.pointCm, b, roller.rotation, roller.angularRadS, t ),
			  .00002f, "roller orientation lost" );
		++sampled;
		return 1.f;
	};
	launch.stepActive( { &roller, 1 }, V3{}, force, batch, check );
	require( sampled && launch.contacts().size() == 1, "isolated sweep bypassed coating" );
	const auto hit = launch.contacts()[0];
	const float t = hit.fraction;
	const auto a = start.positionCm + 100.f * SimulationTick * t * start.velocityMps;
	const auto b = roller.positionCm + 100.f * SimulationTick * t * roller.velocityMps;
	near( hit.localPointACm, first( hit.pointCm, a, start.rotation, start.angularRadS, t ), .00002f,
		  "wrong local impact on A" );
	near( hit.localPointBCm, first( hit.pointCm, b, roller.rotation, roller.angularRadS, t ), .00002f,
		  "wrong local impact on B" );
	require( hit.slidingJ > 0.f && hit.slidingJ < hit.dissipatedJ, "mixed sliding and normal budget" );
	launch.shift( V3{ 10, 500, -80 } );
	near( launch.contacts()[0].localPointACm, hit.localPointACm, 0.f, "local impact rebased" );
	near( launch.contacts()[0].localPointBCm, hit.localPointBCm, 0.f, "local coating changed on shift" );
}

void showers() {
	RigidWorld world;
	auto floor = floorPlane();
	constexpr unsigned count = 24;
	for ( unsigned i = 0; i < count; ++i ) {
		auto& b = world.add( ball( 1 + i, V3{ -345.f + 30.f * i, 0, 2.f + .5f * i }, 1 ) );
		b.velocityMps.z = -30.f;
		b.restitution = .5f;
	}
	world.step( { &floor, 1 }, V3{} );
	require( world.contacts().size() == count, "independent swept impacts lost" );
	for ( unsigned i = 0; i < count; ++i ) {
		const auto& b = *world.find( 1 + i );
		near( b.velocityMps.z, 15, .0001f, "shower rebound speed" );
		near( b.positionCm.z, 1.f + .5f * ( 24.f - .5f * i ), .001f, "unrelated arrivals stole drift time" );
	}
}
void secondaryContacts() {
	Collider supports[2] = { floorPlane(), floorPlane() };
	supports[1].id = 901;
	supports[1].positionCm.z = 20.2f;
	RigidWorld world;
	auto& first = world.add( ball( 1, V3{ 0, 0, 5 }, 1.f ) );
	first.velocityMps.z = -42.f;
	first.restitution = 1.f;
	auto dynamic = world;
	world.step( supports, V3{} );
	require( world.contacts().size() == 2, "secondary surface was lost" );
	near( world.contacts()[0].fraction, 4.f / 35, .0001f, "first hit time" );
	near( world.contacts()[1].fraction, 22.f / 35, .0001f, "second hit time" );
	near( first.positionCm.z, 6.f, .001f, "incorrect two-bounce trajectory" );
	near( first.velocityMps.z, -42.f, .001f, "incorrect two-bounce velocity" );
	auto& other = dynamic.add( ball( 2, V3{ 0, 0, 20 }, 1.f ) );
	dynamic.step( { supports, 1 }, V3{} );
	require( dynamic.contacts().size() == 2, "rebound into a dynamic body was skipped" );
	near( dynamic.contacts()[1].fraction, 21.f / 35, .0001f, "secondary moving pair time" );
	near( dynamic.find( 1 )->positionCm.z, 18.f, .001f, "equal-mass transfer failed to stop incoming body" );
	near( other.positionCm.z, 34.f, .001f, "equal-mass transfer lost secondary motion" );
	near( other.velocityMps.z, 42.f, .001f, "secondary momentum transfer" );
	Collider lift = floorPlane();
	lift.positionCm.z -= 10.f;
	lift.velocityMps.z = 24;
	RigidWorld driven;
	auto& sleeping = driven.add( ball( 3, V3{}, 1.f ) );
	sleeping.asleep = true;
	driven.step( { &lift, 1 }, V3{} );
	require( !sleeping.asleep && driven.contacts().size() == 1, "moving surface failed to wake a sleeper" );
	near( driven.contacts()[0].fraction, .45f, .0001f, "driven surface time" );
	near( sleeping.positionCm.z, 11.f, .001f, "driven surface crossed a sleeping body" );
}
void fullTree() {
	auto objects = std::make_unique<std::array<Collider, 2049>>();
	for ( unsigned i = 0; i < objects->size(); ++i ) {
		auto& c = ( *objects )[i];
		c.id = i + 1;
		c.positionCm = { 10.f * ( i % 64 ), 10.f * ( i / 64 ), 0 };
	}
	RigidIndex index;
	index.build( { objects->data(), 2048 } );
	auto hit = index.sweepSphere( V3{ 630, 310, 10 }, V3{ 630, 310, -10 }, .25f );
	require( hit.b == 2048, "last indexed collider missing at capacity" );
	unsigned visits = 0;
	const RigidIndex& snapshot = index;
	snapshot.visit( rigid::Bounds{ { 628, 308, -2 }, { 632, 312, 2 } }, [&]( const rigid::Target& entry ) {
		require( entry.id == 2048, "query visitor returned unrelated bounds" );
		++visits;
	} );
	require( visits == 1, "const visitor lost or repeated target" );
	near( hit.fraction, .4375f, .0001f, "last leaf cast time" );
	require( !index.sweepSphere( V3{ 625, 315, 5 }, V3{ 625, 315, -5 }, .25f ).b,
			 "empty gap at capacity blocked" );
	reject<std::length_error>( [&] { index.build( *objects ); }, "collider capacity silently overflowed" );
	require( !index.sweepSphere( V3{ 630, 310, 10 }, V3{ 630, 310, -10 }, .25f ).b,
			 "invalid rebuild exposed stale nodes" );
}
// Compare every live receipt in order. A world digest by itself can miss
// an error that only changes the material sample or the work witness.
void sameEvents( const RigidWorld& expected, const RigidWorld& actual ) {
	require( expected.digest() == actual.digest(), "scheduled solve changed body state" );
	const auto left = expected.contacts(), right = actual.contacts();
	require( left.size() == right.size(), "scheduled solve changed contact count" );
	for ( size_t i = 0; i < left.size(); ++i ) {
		const auto& a = left[i];
		const auto& b = right[i];
		require( a.a == b.a && a.b == b.b && a.fraction == b.fraction && simd_all( a.pointCm == b.pointCm ) &&
					 simd_all( a.normal == b.normal ) && simd_all( a.relativeMps == b.relativeMps ) &&
					 simd_all( a.impulseNs == b.impulseNs ) && a.dissipatedJ == b.dissipatedJ &&
					 a.slidingJ == b.slidingJ && simd_all( a.localPointACm == b.localPointACm ) &&
					 simd_all( a.localPointBCm == b.localPointBCm ) && a.materialB == b.materialB &&
					 a.frictionB == b.frictionB && a.restitutionB == b.restitutionB &&
					 a.workAtContact == b.workAtContact && simd_all( a.firstRotationA == b.firstRotationA ) &&
					 simd_all( a.firstRotationB == b.firstRotationB ),
				 "scheduled solve changed an individual contact" );
	}
}

void independentSolves() {
	namespace rows = ::engine::physics::rigid;
	// A fixed plane is support for every cube. Sharing it must not make
	// a single connected island. Disable candidate dispatch in this probe.
	rows::ParallelSolverConfig cfg;
	cfg.parallelCollisionPairs = cfg.parallelCollisionBodies = UINT32_MAX;
	cfg.maxWorkerThreads = 3;
	cfg.islandWorkPerWorker = 1;
	const auto floor = floorPlane();
	auto populate = []( const auto& settings ) {
		RigidWorld world( settings );
		for ( unsigned i = 0; i < 72; ++i ) {
			auto& b = world.add( cube( i + 1, V3{ 20.f * ( i % 12 ), 20.f * ( i / 12 ), 2.f }, 2.f ) );
			b.velocityMps.x = .02f * ( i % 7 );
		}
		return world;
	};
	auto first = populate( cfg );
	auto copy = first;
	RigidWorld assigned;
	assigned = copy;
	require( assigned.solverSettings().maxWorkerThreads == 3 &&
				 assigned.solverSettings().islandWorkPerWorker == 1,
			 "scheduler profile lost through assignment" );
	const std::span<const Collider> surfaces( &floor, 1 );
	const auto idle = []( Body& ) {};
	unsigned runs = 0;
	auto intercept = [&]( unsigned tasks, const auto& fn ) {
		require( tasks > 1 && tasks <= 3, "island jobs exceeded the registered worker cap" );
		++runs;
		for ( auto index = tasks; index; --index )
			fn( index - 1 );
	};
	first.stepActive( surfaces, earth );
	copy.stepActive( surfaces, earth, idle, intercept );
	assigned.stepActive( surfaces, earth, idle, IntegrationJobs{} );
	sameEvents( first, copy );
	sameEvents( first, assigned );
	require( first.contacts().size() >= 72, "resting rows absent" );
	if ( rows::solverWorkers( cfg ) > 1u ) {
		require( runs > 0, "independent contacts sharing a floor were serialized" );
		auto interrupted = populate( cfg );
		auto omit = []( unsigned count, const auto& fn ) {
			for ( unsigned i = 0; i + 1 < count; ++i )
				fn( i );
		};
		reject<std::logic_error>( [&] { interrupted.stepActive( surfaces, earth, idle, omit ); },
								  "incomplete island dispatch was accepted" );
	} else
		require( !runs, "caller-only policy dispatched islands" );
	for ( unsigned i = 0; i < 3; ++i ) {
		auto tuned = cfg;
		if ( i == 0 )
			tuned.enableParallel = false;
		else if ( i == 1 )
			tuned.maxWorkerThreads = 1;
		else
			tuned.islandWorkPerWorker = UINT32_MAX;
		auto serial = populate( tuned );
		serial.stepActive( surfaces, earth, idle, []( unsigned, const auto& ) {
			throw std::logic_error( "unexpected worker request" );
		} );
		sameEvents( first, serial );
	}
}
void stableRows() {
	namespace rows = ::engine::physics::rigid;
	using Data = rows::IslandData;
	std::array<Data, 3> groups{};
	constexpr uint32_t exit = rows::noIsland;
	const std::array ids{ 2u, 0u, 2u, exit, 0u, 0u };
	std::array<uint32_t, 6> order{ exit, exit, exit, exit, exit, exit };
	auto scatter = [&]( auto visit, size_t room ) {
		return rows::packIslandRows<&Data::contactBegin, &Data::contactEnd>(
			std::span( groups ), ids.size(), visit,
			[&]( uint32_t ) { return std::span( order ).first( room ); } );
	};
	const auto at = [&]( uint32_t i ) { return ids[i]; };
	require( scatter( at, 5 ) == 5 && order == std::array{ 1u, 4u, 5u, 0u, 2u, exit } &&
				 groups[0].contactBegin == 0 && groups[0].contactEnd == 3 && groups[1].contactBegin == 3 &&
				 groups[1].contactEnd == 3 && groups[2].contactBegin == 3 && groups[2].contactEnd == 5,
			 "scatter lost row order or wrote a retired row" );
	reject<std::length_error>( [&] { (void)scatter( at, 4 ); }, "scatter ignored capacity" );
	reject<std::out_of_range>( [&] { (void)scatter( []( uint32_t ) { return 3u; }, 6 ); },
							   "missing island accepted" );
	unsigned calls = 0;
	reject<std::logic_error>(
		[&] {
			(void)scatter( [&]( uint32_t i ) { return ++calls > ids.size() && i == 0 ? exit : ids[i]; }, 6 );
		},
		"dropped row between passes accepted" );
}

void orderedBatch() {
	const auto cap = ::engine::physics::rigid::solverWorkers( {} );
	// Logical chunks can outnumber workers. The bound here is on actual
	// dispatch width, even when a project intentionally requests one.
	auto idle = []( Body& ) {};
	unsigned dispatched = 0, largest = 0;
	auto run = [&]( unsigned count, auto chunk ) {
		require( count >= 2 && count <= cap, "unexpected rigid chunk count" );
		largest = std::max( largest, count );
		++dispatched;
		if ( dispatched == 1 ) {
			// One test-only worker consumes odd chunks, with even chunks
			// on the calling thread. Join before any contact can commit.
			std::thread odd( [&] {
				for ( unsigned i = 1; i < count; i += 2 )
					chunk( i );
			} );
			for ( unsigned i = 0; i < count; i += 2 )
				chunk( i );
			odd.join();
		} else {
			for ( unsigned i = count; i > 0; --i )
				chunk( i - 1 );
		}
	};
	std::array<Collider, 5> surfaces{};
	for ( unsigned i = 0; i < surfaces.size(); ++i ) {
		surfaces[i] = floorPlane();
		surfaces[i].id += i;
		if ( i )
			surfaces[i].positionCm.z -= .018f; // Can overlap the broad phase only.
	}
	RigidWorld small;
	small.add( cube( 1, V3{ 0, 0, 2 }, 2 ) );
	small.stepActive( surfaces, earth, idle, run );
	require( !dispatched, "small island dispatched a batch" );
	RigidWorld serial;
	for ( unsigned i = 0; i < maxBodies; ++i ) {
		auto& b = serial.add( cube( i + 1, V3{ 20.f * ( i % 16 ), 20.f * ( i / 16 ), 2 }, 2 ) );
		b.velocityMps.x = .01f * ( i % 7 );
		b.rotation = rotation( .002f * i, V3{ 0, 0, 1 } );
	}
	auto parallel = serial;
	auto scheduled = serial;
	auto& team = ::engine::core::allCoreTeam();
	size_t paid = 0;
	for ( unsigned step = 0; step < 4; ++step ) {
		serial.stepActive( surfaces, earth );
		parallel.stepActive( surfaces, earth, idle, run );
		require( serial.digest() == parallel.digest(), "chunk completion order changed solver state" );
		// Hold the parent's other lanes. Run on a borrowed thread when
		// possible, with zero, one or all remaining lanes available.
		auto advance = [&] { scheduled.stepActive( surfaces, earth, idle, IntegrationJobs{} ); };
		if ( step < 2u ) {
			team.runWithBarrier( std::max( 1u, team.maxThreads() - step ),
								 [&]( uint32_t id, uint32_t count, auto& join ) {
									 if ( id + 1u == count )
										 advance();
									 uint32_t epoch = 0u;
									 (void)join.wait( epoch );
								 } );
		} else if ( step == 2u ) {
			::engine::jobs::parallelForNested( 2u, 1u, [&]( size_t i ) {
				if ( i == 1u )
					advance();
			} );
		} else
			advance();
		sameEvents( serial, scheduled );
		paid += serial.contacts().size();
	}
	require( paid > 0, "dense scheduler test emitted no contacts" );
	require( cap == 1u ? !dispatched : ( dispatched >= 2 && largest >= std::min( 16u, cap ) ),
			 "dense fixture missed a full candidate batch" );
	auto drop = []( unsigned count, auto task ) {
		for ( unsigned i = 1; i < count; ++i )
			task( i );
	};
	if ( cap > 1u )
		reject<std::logic_error>( [&] { parallel.stepActive( surfaces, earth, idle, drop ); },
								  "incomplete batch consumed stale data" );

	RigidWorld falling;
	for ( unsigned i = 0; i < 160; ++i ) {
		auto& b = falling.add( ball( i + 1, V3{ 20.f * ( i % 16 ), 20.f * ( i / 16 ), 3.f + .01f * i }, 1 ) );
		b.velocityMps.z = -15;
		b.restitution = .3f;
	}
	auto fast = falling;
	auto active = falling;
	const unsigned earlier = dispatched;
	falling.stepActive( { surfaces.data(), 1 }, earth );
	fast.stepActive( { surfaces.data(), 1 }, earth, idle, run );
	require( cap == 1u ? !dispatched : dispatched > earlier, "missing or unexpected dense sweep dispatch" );
	require( fast.digest() == falling.digest(), "batched sweep diverged from serial solve" );
	active.stepActive( { surfaces.data(), 1 }, earth, idle, IntegrationJobs{} );
	require( !falling.contacts().empty(), "sweep test emitted no contacts" );
	sameEvents( falling, active );
	std::printf( "Scheduled RigidWorld team=%u resting=%zu sweep=%zu contact records match\n",
				 team.maxThreads(), paid, falling.contacts().size() );
}

// The same assembly supplies dense and light test slabs. Spend the
// prescribed work exactly on the seam. All subsequent motion must come
// from gravity, contact or an explicit impulse on the released solid.
template <Material M> struct SampleCourse {
	static constexpr unsigned addresses = 1, maxSites = 1;
	static fracture::Region locate( V3 ) { return {}; }
	static void visit( fracture::Region, auto emit ) { emit( 0 ); }
	static fracture::Placement place( unsigned ) { return { 0, {} }; }
	static const fracture::Pattern& pattern( unsigned ) {
		static const auto geometry = [] {
			fracture::Pattern p;
			p.course( Material::Chip, 0, -3, 40, 14, 3 );
			p.course( M, 0, 0, 40, 14, 5 );
			return p;
		}();
		return geometry;
	}
};
template <Material M> Body detachedSlab() {
	using Model = SampleCourse<M>;
	FractureScene<Model> graph;
	graph.stream( {}, {} );
	const auto id = graph.colliders()[1].id;
	const auto& seam = Model::pattern( 0 ).seams[0];
	const Collision pry{ 77, id, seam.centreCm, { -1, 0, 0 }, { 6, 0, 0 }, { -64, 0, 0 }, .2f, seam.workJ };
	const auto batch = graph.step( {}, { &pry, 1 }, 1 );
	require( batch.released.size() == 1 && batch.bursts.size() == 1 && batch.released[0].id == id &&
				 !batch.bursts[0].yieldBasisJ,
			 "Detached slab fixture did not separate at its work limit" );
	const auto b = batch.released[0];
	require( b.material == M && massKg( b ) == massKg( b.shape, substance( M ).densityKgM3 ) &&
				 simd_all( b.velocityMps == V3{} ) && simd_all( b.angularRadS == V3{} ),
			 "Assembly changed material or donated motion" );
	return b;
}
Collider bench() {
	auto f = floorPlane();
	f.material = Material::Wood;
	f.friction = substance( f.material ).friction;
	f.restitution = substance( f.material ).restitution;
	return f;
}
void coatedStep( RigidWorld& world, std::span<const Collider> scene, const surface::Ledger& finish,
				 float wet ) {
	world.stepActive(
		scene, earth, []( Body& ) {}, rigid::InlineBatch{},
		[&]( const rigid::CollisionSite& site ) { return surface::grip( finish, site, wet, 0 ); } );
}
float grip( const Body& body, const Collider& support, float wet ) {
	const float a = surface::finish( body.material )->data.wetGripRatio;
	const float b = surface::finish( support.material )->data.wetGripRatio;
	return std::sqrt( body.friction * support.friction * std::lerp( 1.f, a, wet ) * std::lerp( 1.f, b, wet ) );
}

float brake( Body b, float direction, float spin, float wet, V3 carrier ) {
	auto floor = bench();
	floor.velocityMps = carrier;
	const float mu = grip( b, floor, wet );
	const V3 dir{ cosf( direction ), sinf( direction ), 0 };
	const V3 side = simd_cross( V3{ 0, 0, 1 }, dir );
	b.rotation = rotation( spin, V3{ 0, 0, 1 } );
	const float speed = 2.f;
	const auto mass = massKg( b );
	impulse( b, ( carrier + dir * speed ) * mass, b.positionCm );
	const auto start = b.positionCm - floor.positionCm;
	RigidWorld w;
	auto& moving = w.add( b );
	surface::Ledger finish;
	float work = 0, sideError = 0;
	for ( int tick = 1; tick <= 150; ++tick ) {
		if ( !w.needsStep() )
			break;
		coatedStep( w, { &floor, 1 }, finish, wet );
		for ( const auto& hit : w.contacts() )
			work += hit.slidingJ;
		floor.positionCm += carrier * ( 100 * SimulationTick );
		const auto relative = moving.velocityMps - carrier;
		const float expected = std::max( 0.f, speed - mu * gravityMps2 * SimulationTick * tick );
		if ( tick <= 20 || expected > .1f )
			near( simd_dot( relative, dir ), expected, .004f, "Wrong dry/wet deceleration" );
		sideError = std::max( sideError, std::abs( simd_dot( relative, side ) ) );
	}
	const auto path = moving.positionCm - floor.positionCm - start;
	const float distance = simd_dot( path, dir );
	printf( "slab kg %.3f angle %.3f base %.3f wet %.2f stop %.5f cm lateral %.7f m/s work %.6f J\n", mass,
			direction, spin, wet, distance, sideError, work );
	near( distance, 100.f * speed * speed / ( 2.f * mu * gravityMps2 ), .22f,
		  "Wrong stop distance relative to support" );
	near( simd_dot( path, side ), 0, .1f, "Slab drifted across braking path" );
	require( sideError < .004f, "Anisotropic friction in motion" );
	near( moving.velocityMps, carrier, .003f, "Relative slide failed to stop" );
	require( moving.asleep == simd_all( carrier == V3{} ), "Wrong sleep on moving or static support" );
	near( work, .5f * mass * speed * speed, .004f * mass, "Sliding lost the wrong relative energy" );
	return distance;
}
void detachedTraction() {
	const auto heavy = detachedSlab<Material::Glass>();
	const auto light = detachedSlab<Material::Wood>();
	require( massKg( heavy ) > 3.f * massKg( light ), "Density control did not vary mass" );
	const float axis = brake( heavy, 0, 0, 0, {} );
	const float across = brake( heavy, .62f, 0, 0, {} );
	const float rotated = brake( heavy, .62f, .78f, 0, {} );
	const float wet = brake( heavy, .62f, 0, 1, {} );
	const float carriage = brake( heavy, .62f, 0, 1, V3{ -.65f, .3f, 0 } );
	near( across, axis, .1f, "Contact direction changed dry distance" );
	near( rotated, across, .1f, "Body yaw changed dry distance" );
	near( carriage, wet, .1f, "Moving reference frame changed braking" );
	require( wet > across, "Wet pair did not run on" );
	brake( light, .7853982f, -.35f, .7f, {} );
}

void gentleSlip() {
	surface::Ledger finish;
	for ( float tilt : { atanf( .5f ) - .001f, atanf( .5f ) + .001f, .001f } ) {
		auto b = detachedSlab<Material::Glass>();
		auto f = bench();
		f.friction = b.friction = tilt < .01f ? 0.f : .5f;
		const auto q = simd_quaternion( tilt, V3{ 0, 1, 0 } );
		const V3 downhill = simd_act( q, V3{ 1, 0, 0 } );
		f.rotation = b.rotation = q.vector;
		b.positionCm = simd_act( q, b.positionCm );
		f.positionCm = simd_act( q, f.positionCm );
		const float acceleration = gravityMps2 * ( sinf( tilt ) - b.friction * cosf( tilt ) );
		RigidWorld w;
		auto& block = w.add( b );
		for ( int i = 0; i < 120 && w.needsStep(); ++i )
			coatedStep( w, { &f, 1 }, finish, 0 );
		const float actual = simd_dot( block.velocityMps, downhill );
		printf( "incline %.6f rad expected %.8f measured %.8f m/s asleep %d\n", tilt,
				std::max( acceleration, 0.f ), actual, block.asleep );
		require( block.asleep == ( acceleration < 0 ), "Quiet timer erased downhill acceleration" );
		near( actual, std::max( 0.f, acceleration ), .0006f, "Slip at the friction limit" );
		if ( acceleration < 0 ) {
			auto control = w;
			require( w.wake( rigid::Bounds{ { -40, -40, -20 }, { 40, 40, 20 } } ),
					 "Dirty traction failed to wake" );
			for ( int i = 0; i < 24; ++i )
				coatedStep( w, { &f, 1 }, finish, 1 );
			const auto wet = gravityMps2 * ( sinf( tilt ) - grip( b, f, 1 ) * cosf( tilt ) );
			near( simd_dot( block.velocityMps, downhill ), 24 * SimulationTick * wet, .004f,
				  "Wet surface still held dry load" );
			require( !control.needsStep(), "Wet event woke independent copy" );
		}
	}
	auto f = bench();
	f.friction = 0;
	auto free = detachedSlab<Material::Wood>();
	free.velocityMps.x = .01f;
	RigidWorld w;
	auto& sliding = w.add( free );
	for ( int i = 0; i < 120 && w.needsStep(); ++i )
		w.stepActive( { &f, 1 } );
	near( sliding.positionCm.x, 1.f, .0002f, "Unopposed horizontal glide stopped" );
	near( sliding.velocityMps.x, .01f, .000001f, "Sleep manufactured a brake" );
}

void pushCoastFlight() {
	for ( auto b : { detachedSlab<Material::Wood>(), detachedSlab<Material::Glass>() } ) {
		const float mass = massKg( b );
		b.restitution = 0;
		auto floor = bench(), pusher = bench();
		floor.restitution = pusher.restitution = pusher.friction = 0;
		pusher.id = floor.id + 1;
		pusher.shape.halfCm = { 2, 8, 2.45f };
		pusher.positionCm = { -22, 0, 2.5f };
		std::array scene{ floor, pusher };
		RigidWorld w;
		auto& item = w.add( b );
		for ( int i = 0; i < 120 && w.needsStep(); ++i )
			w.stepActive( { &floor, 1 } );
		require( item.asleep, "Stationary slab failed to sleep" );
		auto quiet = w;
		const V3 press{ .7f, 0, 0 };
		scene[1].velocityMps = press;
		const auto current = rigid::frame( scene[1].positionCm, scene[1].shape, scene[1].rotation );
		const auto path =
			rigid::swept( current.centre, current.centre + press * ( 100 * SimulationTick ), current.extent() );
		require( w.wake( path ), "Moving pusher failed to wake slab" );
		float total = 0;
		for ( int tick = 0; tick < 30; ++tick ) {
			w.stepActive( scene );
			for ( const auto& c : w.contacts() )
				if ( c.b == pusher.id ) {
					require( c.impulseNs.x >= 0, "Contact pulled a slab" );
					total += c.impulseNs.x;
				}
			scene[1].positionCm += press * ( 100 * SimulationTick );
		}
		near( item.velocityMps, press, .004f, "Unilateral push failed to transport a slab" );
		near( item.positionCm.x, 17.5f, .06f, "Driven contact lost travel" );
		near( total / mass, press.x + grip( b, floor, 0 ) * gravityMps2 * 30 * SimulationTick, .005f,
			  "Push missed weight or momentum" );
		scene[1].velocityMps = { -1.5f, 0, 0 };
		for ( int i = 0; i < 140 && w.needsStep(); ++i ) {
			w.stepActive( scene );
			for ( const auto& c : w.contacts() )
				require( c.b != pusher.id, "Withdrawing pusher dragged object backwards" );
			scene[1].positionCm += scene[1].velocityMps * ( 100 * SimulationTick );
			if ( i == 0 )
				near( item.velocityMps.x, press.x - grip( b, floor, 0 ) * gravityMps2 * SimulationTick, .004f,
					  "No free coast after release" );
		}
		require( item.asleep && !quiet.needsStep(), "Push never settled or woke another copy" );
		const auto start = item.positionCm;
		const V3 takeoff{ -.8f, .15f, 1.5f };
		impulse( item, takeoff * mass, start );
		w.stepActive( { &floor, 1 } );
		require( w.contacts().empty() && !item.asleep, "Old support pulled on departing body" );
		near( item.velocityMps, takeoff + earth * SimulationTick, .00001f,
			  "Airborne kick repeated or cancelled" );
		near( item.positionCm, start + 100 * SimulationTick * ( takeoff + .5f * earth * SimulationTick ),
			  .0001f, "Launch lost travel" );
	}
}

void movingRebound() {
	for ( const auto& initial : { detachedSlab<Material::Wood>(), detachedSlab<Material::Glass>() } ) {
		for ( float carrier : { -.65f, 0.f, .7f } ) {
			auto b = initial;
			auto floor = bench();
			const float normalIn = 2.f;
			const float e = std::max( b.restitution, floor.restitution );
			floor.velocityMps = { -.4f, .2f, carrier };
			b.positionCm.z += normalIn * ( 50 * SimulationTick );
			// Frictionless control isolates restitution against a moving
			// support from the tangential drag measured above.
			b.friction = 0;
			b.velocityMps = floor.velocityMps + V3{ 1.2f, 0, -normalIn };
			RigidWorld w;
			auto& piece = w.add( b );
			w.stepActive( { &floor, 1 }, {} );
			require( w.contacts().size() == 1, "Missing moving support contact" );
			const auto& hit = w.contacts()[0];
			near( hit.fraction, .5f, .00003f, "Relative impact time" );
			near( piece.velocityMps - floor.velocityMps, V3{ 1.2f, 0, e * normalIn }, .0001f,
				  "Counter-motion changed bounce" );
			const auto kg = massKg( piece );
			near( hit.dissipatedJ, .5f * kg * normalIn * normalIn * ( 1.f - e * e ), .0001f * kg,
				  "Moving support work used absolute speed" );
			near( hit.impulseNs.z, kg * ( 1.f + e ) * normalIn, .0001f * kg,
				  "Moving support impulse ignored mass" );
		}
	}
}

void endpointBounce() {
	for ( auto source : { ball( 2, V3{ 0, 0, 5 } ), detachedSlab<Material::Wood>() } )
		for ( float e : { .55f, 1.f } ) {
			auto floor = floorPlane();
			floor.friction = 0;
			floor.velocityMps = { 0, 0, .35f };
			source.restitution = e;
			source.velocityMps = floor.velocityMps + V3{ .35f, 0, -2 };
			RigidWorld w;
			auto& b = w.add( source );
			w.stepActive( { &floor, 1 } );
			require( w.contacts().size() == 1, "Opening rebound missing" );
			const auto& impact = w.contacts()[0];
			const V3 outgoing = floor.velocityMps + V3{ .35f, 0, 2 * e };
			near( impact.fraction, 0, 1.e-6f, "Opening rebound time" );
			near( impact.relativeMps.z, -2, .000001f, "Force changed impact speed" );
			near( b.velocityMps, outgoing + earth * SimulationTick, .00002f,
				  "Opening impact received a duplicated kick" );
			near( b.positionCm,
				  source.positionCm + 100 * SimulationTick * ( outgoing + .5f * earth * SimulationTick ),
				  .0001f, "Opening rebound violated free flight" );
			near( impact.dissipatedJ, 2 * massKg( source ) * ( 1 - e * e ), .00002f * massKg( source ),
				  "Opening force converted to loss" );
		}
	auto floor = floorPlane();
	// Stop half a skin shy of the plane so the final contact
	// solve, not the interior cast, owns this near-endpoint hit.
	{
		auto b = ball( 3, V3{ 0, 0, 5 + 200 * SimulationTick + .5f * rigid::skinCm } );
		b.velocityMps.z = -2 + .5f * gravityMps2 * SimulationTick;
		b.restitution = .55f;
		RigidWorld landing;
		auto& settled = landing.add( b );
		landing.stepActive( { &floor, 1 } );
		require( landing.contacts().size() == 1 && landing.contacts()[0].fraction == 1.f,
				 "Closing contact missed its owner" );
		const float speed = 2 + .5f * gravityMps2 * SimulationTick;
		near( settled.velocityMps.z, speed * b.restitution, .00001f, "Closing force sampled on wrong side" );
		near( landing.contacts()[0].dissipatedJ,
			  .5f * massKg( b ) * speed * speed * ( 1 - b.restitution * b.restitution ), .00001f,
			  "Closing impact borrowed gravity twice" );
	}
	RigidWorld w;
	auto& resting = w.add( ball( 1, V3{ 0, 0, 5 } ) );
	resting.restitution = 1;
	for ( int i = 0; i < 2; ++i ) {
		w.stepActive( { &floor, 1 }, V3{ 0, 0, -120 } );
		near( resting.velocityMps, V3{}, .000001f, "Strong gravity alone launched a supported object" );
		require( w.contacts().size() == 1, "Strong load lost support reaction" );
		near( w.contacts()[0].dissipatedJ, 0, .000001f, "Standing load yielded free energy" );
	}
}

void reboundRunout() {
	for ( auto b : { detachedSlab<Material::Glass>(), detachedSlab<Material::Wood>() } ) {
		auto floor = bench();
		b.positionCm.z += 10.f;
		const V3 incoming{ 2.8f, 1.4f, -2.f };
		impulse( b, massKg( b ) * incoming, b.positionCm );
		RigidWorld w;
		auto& item = w.add( b );
		const auto wet = b.material == Material::Glass ? 1.f : 0.f;
		surface::Ledger finish;
		bool freeFall = false, bounce = false, clear = false, skid = false;
		float spent = 0;
		for ( int i = 0; i < 240 && w.needsStep(); ++i ) {
			coatedStep( w, { &floor, 1 }, finish, wet );
			if ( w.contacts().empty() ) {
				freeFall |= !bounce && item.velocityMps.z < 0;
				clear |= bounce && item.velocityMps.z > 0.f;
			}
			for ( const auto& c : w.contacts() ) {
				require( c.impulseNs.z >= 0 && c.slidingJ >= 0 && c.slidingJ <= c.dissipatedJ,
						 "Runout pulled or double charged a surface" );
				if ( !bounce && freeFall && c.relativeMps.z < -1.5f && item.velocityMps.z > .2f )
					bounce = true;
				if ( clear && std::abs( item.velocityMps.z ) < .06f &&
					 simd_length( item.velocityMps.xy ) > .1f && c.slidingJ > 0 )
					skid = true;
				spent += c.dissipatedJ;
			}
		}
		const float available =
			kinetic( b ) + massKg( b ) * gravityMps2 * .01f * ( b.positionCm.z - item.positionCm.z );
		printf( "runout kg %.4f wet %.1f fall %d bounce %d clear %d skid %d asleep %d loss %.6f of %.6f J\n",
				massKg( b ), wet, freeFall, bounce, clear, skid, item.asleep, spent, available );
		require( freeFall && bounce && clear && skid && item.asleep,
				 "Airborne bounce did not lead to a settling slide" );
		near( spent, available, .025f * available, "Runout energy budget inconsistent" );
	}
}

RigidWorld chain( V3 speed, float firstLimit, float secondLimit, bool reversed = false, float massB = 1,
				  float massC = 1 ) {
	RigidWorld w;
	for ( unsigned i = 0; i < 3; ++i ) {
		auto b = cube( i + 1, V3{ 20.f * float( i ), 0, 40 } );
		b.velocityMps.x = speed[i];
		b.densityKgM3 *= i == 1 ? massB : i == 2 ? massC : 1.f;
		w.add( b );
	}
	const DistanceConstraint first{ 11, 1, 2, {}, {}, 20.f, firstLimit };
	const DistanceConstraint second{ 12, 2, 3, {}, {}, 20.f, secondLimit };
	w.attach( reversed ? second : first );
	w.attach( reversed ? first : second );
	return w;
}
void breakLoad() {
	// B and C collide through their tie. The leading tie carries zero net
	// load, but if solved first it momentarily transfers 1 N s to A.
	for ( bool reverse : { false, true } )
		for ( bool asymmetric : { false, true } ) {
			const V3 speed = asymmetric ? V3{ 0, 1, -2 } : V3{ 0, 2, -2 };
			auto w = chain( speed, .5f, 0.f, reverse, asymmetric ? 2.f : 1.f );
			auto control = chain( speed, 0, 0, reverse, asymmetric ? 2.f : 1.f );
			w.step( {}, V3{} );
			control.step( {}, V3{} );
			require( w.constraints().size() == 2 && w.broken().empty(),
					 "Iteration transient broke an unloaded tie" );
			for ( unsigned i = 0; i < 3; ++i ) {
				near( w.bodies()[i].velocityMps, control.bodies()[i].velocityMps, 0.f,
					  "Threshold changed an intact solve" );
				near( w.bodies()[i].velocityMps, V3{}, .00002f, "Balanced chain carried residual drift" );
			}
		}
	// The first link breaks under load. The remaining rods and a separate
	// supported island must match a control that never had this link.
	for ( bool cascade : { false, true } ) {
		auto w = chain( V3{ 2, -2, 0 }, 1.f, cascade ? .5f : 0 );
		auto control = w;
		require( control.detach( 11 ) && ( !cascade || control.detach( 12 ) ), "Control detachment failed" );
		const auto floor = floorPlane();
		for ( auto* scene : { &w, &control } ) {
			auto other = cube( 40, V3{ 140, 0, 5 } );
			other.velocityMps = { .5f, -.2f, -.3f };
			scene->add( other );
			scene->step( { &floor, 1 }, V3{} );
		}
		require( w.broken().size() == ( cascade ? 2 : 1 ) && w.broken()[0] == 11 &&
					 ( !cascade || w.broken()[1] == 12 ),
				 "Unreported redistribution of joint loads" );
		for ( const auto& b : w.bodies() ) {
			const auto* untouched = control.find( b.id );
			near( b.velocityMps, untouched->velocityMps, 0, "Provisional joint impulse survived a release" );
			near( b.positionCm, untouched->positionCm, 0, "Provisional joint displacement survived a release" );
		}
		require( w.contacts().size() == 1 && control.contacts().size() == 1, "Control island changed" );
		near( w.contacts()[0].dissipatedJ, control.contacts()[0].dissipatedJ, 0,
			  "Unrelated break changed contact heat" );
		w.step( { &floor, 1 }, V3{} );
		require( w.broken().empty(), "Duplicate cascade notification" );
	}
	// A supported block and its tie compete for the same closing speed.
	// Releasing the tie must restore the floor's complete impact work.
	auto w = RigidWorld{};
	auto body = cube( 7, V3{ 0, 0, 5 } );
	body.velocityMps.z = -2.f;
	w.add( body );
	const auto floor = floorPlane();
	auto control = w;
	w.attach( { 81, 7, 0, {}, body.positionCm, 0, .3f } );
	w.stepActive( { &floor, 1 }, V3{} );
	control.stepActive( { &floor, 1 }, V3{} );
	require( w.broken().size() == 1 && w.contacts().size() == 1 && control.contacts().size() == 1,
			 "Released tie hid contact" );
	near( w.contacts()[0].impulseNs, control.contacts()[0].impulseNs, 0, "Broken pin kept support load" );
	near( w.contacts()[0].dissipatedJ, control.contacts()[0].dissipatedJ, 0, "Provisional tie charged heat" );
	near( w.contacts()[0].dissipatedJ, 2.f, .00001f, "Pinned block impact did not close" );
	printf( "chain unloaded 0 releases, redistributed 2, competing support %.8g J\n",
			w.contacts()[0].dissipatedJ );
}

float warmProbe( V4 first, V4 second, V3 ra, V3 rb, bool driven, bool separateNormal = false ) {
	const V3 a{ .03f, 0, -.05f }, b{ .03f, 0, .05f };
	Body pair[]{ cube( 1, V3{ 0, 0, 5 } ), cube( 2, V3{ 0, 0, -5 } ) };
	pair[0].rotation = first;
	pair[1].rotation = second;
	rigid::Motion ma{}, mb{};
	ma.set( pair[0], rigid::frame( pair[0].positionCm, pair[0].shape, first ) );
	if ( !driven )
		mb.set( pair[1], rigid::frame( pair[1].positionCm, pair[1].shape, second ) );
	rigid::Target other;
	other.set( pair[1] );
	rigid::Support old{};
	old.a = 1;
	old.b = 2;
	old.count = 1;
	old.normal = separateNormal ? V3{ 1, 0, 0 } : V3{ 0, 0, 1 };
	old.samples[0] = { a, b, V3{ .9f, 0, 1 } };
	rigid::Contact current{};
	current.a = 0;
	current.b = driven ? rigid::fixed : 1;
	current.other = 2;
	current.surface = driven ? &other : nullptr;
	current.count = 2;
	current.n = { 0, 0, 1 };
	for ( unsigned i = 0; i < 2; ++i ) {
		auto& p = current.samples[i];
		p.ra = ra;
		p.rb = rb;
		p.friction = .25f;
	}
	current.prepare( { ma, mb }, rigid::engine_rows::ParallelSolverConfig{}, &old, pair, true );
	require( !current.samples[1].load, "Warm point matched twice" );
	require( simd_length( current.samples[0].tangent ) <= .250001f, "Warm load ignored current material" );
	return current.samples[0].load;
}
void supportCharts() {
	const V3 a{ .03f, 0, -.05f }, b{ .03f, 0, .05f };
	const auto quarter = rotation( .5f * std::numbers::pi_v<float>, V3{ 0, 0, 1 } );
	const auto rotateArm = [&]( V3 v ) { return simd_act( simd_quaternion( quarter ), v ); };
	for ( bool driven : { false, true } ) {
		near( warmProbe( identity, identity, a, b, driven ), 1, 0, "Stable anchor lost warm support" );
		near( warmProbe( identity, identity, a, b + V3{ .009f, 0, 0 }, driven ), 1, 0,
			  "Small drift lost support" );
		near( warmProbe( identity, identity, a, b + V3{ .011f, 0, 0 }, driven ), 0, 0,
			  "Warm load crossed second arm boundary" );
		near( warmProbe( quarter, identity, a, b, driven ), 0, 0, "Warm load followed an old first chart" );
		near( warmProbe( identity, quarter, a, b, driven ), 0, 0, "Warm load followed an old second chart" );
		near( warmProbe( quarter, quarter, rotateArm( a ), rotateArm( b ), driven ), 1, 0,
			  "Corotating material point lost support" );
		near( warmProbe( identity, identity, a, b, driven, true ), 0, 0,
			  "Warm load crossed incompatible normal" );
	}
	printf( "charts support %zu B, state %zu B, solver scratch %zu B\n", sizeof( rigid::Support ),
			sizeof( rigid::State ), sizeof( rigid::Scratch ) );
}

} // namespace
int main() {
	// Install the same settings as the game before a tree can request a lane.
	auto profiles = ::game::orra::runtime::projectRegistry( nullptr, "OrraMetal" );
	namespace core = ::engine::core;
	namespace jobs = ::engine::jobs;
	const auto* team = core::requireConfigOrThrow( core::AllCoreRuntimeConfig::loadDefaultConfig( *profiles ) );
	const auto* workers = core::requireConfigOrThrow( jobs::JobsConfig::loadDefaultConfig( *profiles ) );
	::engine::physics::collision::qbvh4Settings( core::requireConfigOrThrow(
		::engine::physics::collision::Qbvh4Config::loadDefaultConfig( *profiles ) ) );
	auto& crew = core::allCoreTeam( team );
	const auto& scheduler = jobs::globalScheduler( workers );
	const auto active = jobs::workerCeiling();
	require( active == std::min<size_t>( crew.resolveThreads( 0u ), scheduler.workerCount() ),
			 "solver ignored session worker cap" );
	std::printf( "Rigid startup team=%u cap=%u tasks=%zu\n", crew.maxThreads(), active,
				 scheduler.workerCount() );
	int failures = 0;
	auto run = [&]( const char* name, const auto& check ) {
		try {
			check();
			std::printf( "rigid %s ok\n", name );
		} catch ( const std::exception& e ) {
			++failures;
			std::fprintf( stderr, "rigid %s failed %s\n", name, e.what() );
		}
	};
	run( "units", units );
	run( "ballistic", ballistic );
	run( "casts", casts );
	run( "impacts", impacts );
	run( "stack", [&] {
		const auto* solver = core::requireConfigOrThrow(
			rigid::engine_rows::ParallelSolverConfig::loadDefaultConfig( *profiles ) );
		stack( *solver );
	} );
	run( "traction", traction );
	run( "joints", joints );
	run( "breakLoad", breakLoad );
	run( "supportCharts", supportCharts );
	run( "replay", replay );
	run( "forces", forces );
	run( "validation", validation );
	run( "supportLoss", supportLoss );
	run( "castFamily", castFamily );
	run( "offAxis", offAxis );
	run( "axialRotation", axialRotation );
	run( "tangentRotation", tangentRotation );
	run( "rapidRotation", rapidRotation );
	run( "offsetPin", offsetPin );
	run( "dormant", dormant );
	run( "mixedIslands", mixedIslands );
	run( "endpointProxy", endpointProxy );
	run( "contactWork", contactWork );
	run( "supportPrecision", supportPrecision );
	run( "siteMaterials", siteMaterials );
	run( "showers", showers );
	run( "secondaryContacts", secondaryContacts );
	run( "fullTree", fullTree );
	run( "orderedBatch", orderedBatch );
	run( "independentSolves", independentSolves );
	run( "stableRows", stableRows );
	run( "detachedTraction", detachedTraction );
	run( "gentleSlip", gentleSlip );
	run( "pushCoastFlight", pushCoastFlight );
	run( "movingRebound", movingRebound );
	run( "endpointBounce", endpointBounce );
	run( "reboundRunout", reboundRunout );
	return failures ? 1 : 0;
}
