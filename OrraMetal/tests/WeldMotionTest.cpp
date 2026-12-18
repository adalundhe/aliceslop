#include "Game/Physics/Rigid.hpp"
#include <cstdio>
#include <memory>
#include <numbers>

namespace {
using namespace orra;
using namespace orra::physics;
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}
void near( float actual, float expected, float tolerance, const char* why ) {
	if ( !( std::abs( actual - expected ) <= tolerance ) ) {
		std::printf( "expected %.9g actual %.9g tolerance %.9g\n", expected, actual, tolerance );
		throw std::logic_error( why );
	}
}
Body member( uint64_t id, V3 centre, V3 spin = {} ) {
	Body b;
	b.id = id;
	b.positionCm = centre;
	b.shape.halfCm = { 5, 5, 5 };
	b.densityKgM3 = 1000.f;
	b.friction = .65f;
	b.restitution = 0;
	b.angularRadS = spin;
	b.velocityMps = simd_cross( spin, .01f * centre );
	return b;
}
void bind( RigidWorld& w, const Body& a, const Body& b, bool reverse = false ) {
	w.add( reverse ? b : a );
	w.add( reverse ? a : b );
	w.weld( a.id, { a.id, a.positionCm } );
	w.weld( b.id, { a.id, b.positionCm } );
}
struct Metrics {
	V3 linear{}, angular{};
	float energy = 0;
	explicit Metrics( const RigidWorld& w ) {
		for ( const auto& b : w.bodies() ) {
			const auto q = simd_quaternion( b.rotation );
			const V3 p = massKg( b ) * b.velocityMps;
			const V3 l = simd_act( q, inertiaKgM2( b ) * simd_act( simd_conjugate( q ), b.angularRadS ) );
			linear += p;
			angular += l + simd_cross( .01f * b.positionCm, p );
			energy += .5f * ( simd_dot( p, b.velocityMps ) + simd_dot( l, b.angularRadS ) );
		}
	}
};
void freeBody() {
	const V3 w{ 1.2f, -.75f, 2.35f };
	auto a = member( 1, V3{ -13, 0, 0 }, w );
	auto b = member( 2, V3{ 13, 0, 0 }, w );
	b.densityKgM3 = 3100.f;
	b.poreKg = .09;
	RigidWorld s, r;
	bind( s, a, b );
	bind( r, a, b, true );
	const Metrics initial( s );
	float gap = 0;
	for ( unsigned i = 0; i < 120; ++i ) {
		s.step( {}, V3{} );
		r.step( {}, V3{} );
		const auto& x = *s.find( 1 );
		const auto& y = *s.find( 2 );
		gap =
			std::max( gap, simd_distance( y.positionCm, x.positionCm + simd_act( simd_quaternion( x.rotation ),
																				 V3{ 26, 0, 0 } ) ) );
		check( simd_all( x.velocityMps == r.find( 1 )->velocityMps ) &&
				   simd_all( y.positionCm == r.find( 2 )->positionCm ) && s.contacts().empty() &&
				   simd_all( x.angularRadS == y.angularRadS ),
			   "Component depended on insertion order or touched itself" );
	}
	const Metrics final( s );
	std::printf( "weld free gap %.8g cm, momentum drift %.8g Ns, angular drift %.8g Nms, energy drift %.8g J\n",
				 gap, simd_distance( initial.linear, final.linear ),
				 simd_distance( initial.angular, final.angular ), std::abs( final.energy - initial.energy ) );
	check( gap < .001f, "Component stretched" );
	near( simd_distance( initial.linear, final.linear ), 0, .0002f, "Free linear momentum" );
	near( simd_distance( initial.angular, final.angular ), 0, .0002f, "Free angular momentum" );
	near( final.energy, initial.energy, .00015f, "Free rotational energy" );
	auto clone = s;
	clone.step( {}, V3{} );
	s.step( {}, V3{} );
	check( clone.digest() == s.digest(), "Weld copy diverged" );
}
void load() {
	RigidWorld w;
	auto a = member( 1, V3{ -25, 0, 0 } );
	auto b = member( 2, V3{ 25, 0, 0 } );
	bind( w, a, b );
	auto* x = w.find( 2 );
	impulse( *x, V3{ 0, 2, 0 }, x->positionCm );
	w.step( {}, V3{} );
	const auto expected = .5f / ( 2.f * ( .25f * .25f + ( .1f * .1f ) / 6.f ) );
	const Metrics after( w );
	near( w.find( 1 )->angularRadS.z, expected, .00002f, "Child impulse missed compound inertia" );
	near( simd_distance( after.linear, V3{ 0, 2, 0 } ), 0, .00002f, "Child impulse missed aggregate mass" );
	near( simd_distance( after.angular, V3{ 0, 0, .5f } ), 0, .00002f, "Child impulse missed aggregate lever" );
	std::printf( "weld incoming 2 Ns, angular %.8g vs %.8g rad/s, kinetic %.8g J\n", w.find( 1 )->angularRadS.z,
				 expected, after.energy );
	auto broken = w;
	broken.weld( 1, {} );
	broken.weld( 2, {} );
	check( !broken.welded() && w.welded() == 2 && broken.digest() != w.digest(),
		   "Weld state absent from replay" );
}
void skewAssembly() {
	const V4 frame = simd_quaternion( .79f, simd_normalize( V3{ 1, -2, 3 } ) ).vector;
	const V4 localA = simd_quaternion( .63f, V3{ 0, 1, 0 } ).vector;
	const V4 localB = simd_quaternion( -.84f, V3{ 0, 0, 1 } ).vector;
	const V3 x{ -20, -10, 0 }, y{ 5, 17, 20 }, delta{ 2125, -50, 152 };
	Body a = member( 1, simd_act( simd_quaternion( frame ), x ) );
	Body b = member( 2, simd_act( simd_quaternion( frame ), y ) );
	a.shape.halfCm = { 9, 5, 3 };
	b.shape.halfCm = { 6, 4, 8 };
	a.rotation = rigid::compose( frame, localA );
	b.rotation = rigid::compose( frame, localB );
	a.material = Material::Wood;
	a.densityKgM3 = 670;
	a.poreKg = .21;
	RigidWorld w;
	w.add( b );
	w.add( a );
	w.weld( 1, { 1, x, localA } );
	w.weld( 2, { 1, y, localB } );
	const V3 point = b.positionCm + V3{ 3, -4, 5 }, j{ 1.1f, -1.7f, .9f };
	const auto response = w.pointResponse( b.id, point );
	w.impulse( b.id, j, point );
	const auto velocity =
		w.find( b.id )->velocityMps + .01f * simd_cross( w.find( b.id )->angularRadS, point - b.positionCm );
	near( simd_distance( velocity, response.deltaMps( j ) ), 0, .00002f, "Skew group leverage" );
	const Metrics start( w );
	near( simd_distance( start.angular, simd_cross( .01f * point, j ) ), 0, .00002f, "Skew angular response" );
	w.shift( delta );
	for ( unsigned i = 0; i < 48; ++i )
		w.step( {}, V3{} );
	w.shift( -delta );
	const auto& first = *w.find( 1 );
	const auto& second = *w.find( 2 );
	const auto q = simd_mul( simd_quaternion( first.rotation ), simd_conjugate( simd_quaternion( localA ) ) );
	const auto relative = simd_mul( q, simd_quaternion( localB ) );
	const float error = simd_distance( second.positionCm - first.positionCm, simd_act( q, y - x ) );
	const Metrics finish( w );
	std::printf( "weld skew translated %.8g cm positional error, angular %.8g Nms, energy %.8g J\n", error,
				 simd_distance( start.angular, finish.angular ), std::abs( finish.energy - start.energy ) );
	check( error < .001f && std::abs( simd_dot( relative.vector, second.rotation ) ) > .999999f,
		   "Skew rest frame drift" );
	near( simd_distance( start.angular, finish.angular ), 0, .0002f, "Skew angular drift" );
	near( start.energy, finish.energy, .0002f, "Skew energy drift" );
}
void openingWork() {
	RigidWorld w;
	auto a = member( 1, V3{ 0, 0, 5 } ), b = member( 2, V3{ 0, 0, 15 } );
	a.restitution = b.restitution = 1;
	a.velocityMps.z = -2;
	b.velocityMps.z = 2;
	bind( w, a, b );
	Collider plane;
	plane.id = 9;
	plane.positionCm.z = -1;
	plane.shape.halfCm = { 50, 50, 1 };
	plane.restitution = 1;
	w.step( { &plane, 1 }, V3{} );
	const Metrics after( w );
	std::printf( "weld opening opposed 2 Ns, result %.9g Ns, %.9g J, events %zu\n", after.linear.z,
				 after.energy, w.contacts().size() );
	near( simd_length( after.linear ), 0, .000002f, "A local preload generated net bounce" );
	near( after.energy, 0, 1.e-8f, "Preload generated collision work" );
	check( w.contacts().empty(), "Static preload manufactured an external contact" );
}
void sharedResponse() {
	RigidWorld w;
	const V3 offset{ 25, 0, 0 }, point{ 25, 0, 4 }, load{ 0, 2, 0 };
	bind( w, member( 1, -offset ), member( 2, offset ) );
	const auto response = w.pointResponse( 2, point );
	const auto before = w.digest();
	w.impulse( 2, V3{}, point );
	check( w.digest() == before, "Zero point impulse changed state" );
	bool denied = false;
	try {
		w.impulse( 2, V3{ 0, 1.e9f, 0 }, point );
	} catch ( const std::invalid_argument& ) {
		denied = true;
	}
	check( denied && w.digest() == before, "Invalid load partly applied" );
	w.impulse( 2, load, point );
	const auto& b = *w.find( 2 );
	const auto speed = b.velocityMps + simd_cross( b.angularRadS, .01f * ( point - b.positionCm ) );
	near( simd_distance( speed, response.deltaMps( load ) ), 0, .00002f, "Point response missed leverage" );
	near( speed.y, 2 * response.along( V3{ 0, 1, 0 } ), .00002f, "Point inverse mass mismatch" );
	const Metrics post( w );
	near( simd_distance( post.linear, load ), 0, .00002f, "Point momentum lost" );
	near( simd_distance( post.angular, simd_cross( .01f * point, load ) ), 0, .00002f,
		  "Point angular momentum lost" );
	near( response.inverseKg, .5f, .00001f, "Compound inverse mass" );
	w.weld( 1, {} );
	w.weld( 2, {} );
	const auto split = w.pointResponse( 2, point );
	near( split.inverseKg, 1.f, .00001f, "Post split response retained an old mass" );
	std::printf( "weld point response effective %.9g -> %.9g 1/kg after split\n", response.along( { 0, 1, 0 } ),
				 split.along( { 0, 1, 0 } ) );
}

struct Runout {
	float speedMps, lostJ, slip;
};
Runout conveyor( float scale, bool joined ) {
	RigidWorld w;
	if ( joined ) {
		bind( w, member( 1, V3{ -5, 0, 5 } ), member( 2, V3{ 5, 0, 5 } ) );
	} else {
		auto b = member( 1, V3{ 0, 0, 5 } );
		b.shape.halfCm.x = 10;
		w.add( b );
	}
	Collider surface;
	surface.id = 98;
	surface.shape.halfCm = { 200, 80, 1 };
	surface.positionCm.z = -1;
	surface.velocityMps.x = 2;
	surface.friction = .65f;
	surface.restitution = 0.f;
	float work = 0, slip = 0;
	for ( unsigned i = 0; i < 24; ++i ) {
		w.stepActive(
			{ &surface, 1 }, earth, []( Body& ) {}, rigid::InlineBatch{},
			[&]( const rigid::CollisionSite& ) { return scale; } );
		for ( const auto& event : w.contacts() ) {
			check( event.b == surface.id && event.slidingJ >= 0 && event.slidingJ <= event.dissipatedJ,
				   "Unexpected sliding receipt" );
			work += event.slidingJ;
		}
		if ( joined ) {
			const auto& a = *w.find( 1 );
			const auto& b = *w.find( 2 );
			const auto common = .5f * ( a.positionCm + b.positionCm );
			auto speed = [&]( const Body& v ) {
				return v.velocityMps + simd_cross( v.angularRadS, .01f * ( common - v.positionCm ) );
			};
			slip = std::max( slip, simd_distance( speed( a ), speed( b ) ) );
		}
	}
	const auto speed = Metrics( w ).linear.x * .5f;
	std::printf( "weld conveyor group %d traction %.5g speed %.8g m/s sliding %.8g J seam %.8g m/s\n",
				 int( joined ), scale, speed, work, slip );
	const float expected = .65f * scale * gravityMps2 * ( 24.f * SimulationTick );
	near( speed, expected, .002f, "Moving support missed group load" );
	near( work, 4.f - ( 2.f - speed ) * ( 2.f - speed ), .005f, "Moving-frame tangential work drift" );
	check( slip < .0001f, "Traction opened a welded joint" );
	return { speed, work, slip };
}
void movingSupport() {
	const auto dry = conveyor( 1, true ), wet = conveyor( .42f, true ), bare = conveyor( 0, true );
	const auto box = conveyor( 1, false );
	check( dry.speedMps > wet.speedMps && wet.speedMps > bare.speedMps && !bare.lostJ,
		   "Traction could not change the motion of a rigid group" );
	near( box.speedMps, dry.speedMps, .002f, "Unequal velocity for equivalent footprints" );
}

void dynamicOrbit( bool reverse ) {
	// A moving freely supported sphere meets an orbiting endpoint.
	// Swap stable pair ordering so either child can be the B side.
	const auto spin = V3{ 0, 0, std::numbers::pi_v<float> * SimulationHz };
	auto a = member( 11, V3{ 30, 0, 0 }, spin ), b = member( 12, V3{ -30, 0, 0 }, spin );
	auto other = member( reverse ? 1u : 25u, V3{ 0, 30, 0 } );
	a.shape = b.shape = other.shape = { Geometry::Sphere, { 1, 1, 1 } };
	a.friction = b.friction = other.friction = 0;
	other.velocityMps.x = .8f;
	RigidWorld w;
	bind( w, a, b, reverse );
	w.add( other );
	const Metrics initial( w );
	w.step( {}, V3{} );
	const Metrics final( w );
	check( !w.contacts().empty(), "Free neighbour missed orbital motion" );
	const auto& c = w.contacts().front();
	check( c.a == ( reverse ? other.id : a.id ) && c.b == ( reverse ? a.id : other.id ),
		   "Dynamic pair identity" );
	const auto reaction = w.reaction( c, !reverse );
	check( simd_length( reaction.impulseNs ) > .001f && w.find( other.id )->velocityMps.x < 0,
		   "Dynamic neighbour got no reaction" );
	const float linear = simd_distance( final.linear, initial.linear );
	const float angular = simd_distance( final.angular, initial.angular );
	std::printf( "weld dynamic receiver reverse %d hit %.8g, drift %.8g Ns, %.8g Nms\n", int( reverse ),
				 c.fraction, linear, angular );
	check( linear < .0002f && angular < .0002f && final.energy <= initial.energy + .0002f,
		   "Free dynamic impact lost momentum or added energy" );
}
void prune() {
	RigidWorld w;
	for ( unsigned id : { 3u, 1u, 2u } ) {
		const V3 position{ 12.f * id, 0, 0 };
		w.add( member( id, position, V3{ 0, 0, 1 } ) );
		w.weld( id, { 1, position } );
	}
	w.step( {}, V3{} );
	check( w.remove( 1 ) && w.welded() == 2 && w.weld( 2 )->group == 2 && w.weld( 3 )->group == 2,
		   "Removing a root orphaned a survivor" );
	w.step( {}, V3{} );
	near( simd_distance( w.find( 2 )->positionCm, w.find( 3 )->positionCm ), 12, .0001f,
		  "Survivors changed rest pose" );
	check( w.remove( 3 ) && !w.welded() && !w.weld( 2 ), "A singleton retained a group" );
	w.step( {}, V3{} );
}
void sleepAndTie() {
	RigidWorld w;
	bind( w, member( 1, V3{ -5, 0, 5 } ), member( 2, V3{ 5, 0, 5 } ) );
	Collider floor;
	floor.id = 3;
	floor.shape.halfCm = { 100, 100, 1 };
	floor.positionCm.z = -1;
	for ( unsigned i = 0; i < 240 && w.needsStep(); ++i )
		w.stepActive( { &floor, 1 }, earth );
	check( !w.needsStep() && w.bodies()[0].asleep && w.bodies()[1].asleep, "Welded block did not sleep" );
	for ( const auto& c : w.contacts() )
		check( c.b == 3, "Internal face produced a contact" );
	check( w.wake( 2 ) && !w.find( 1 )->asleep && !w.find( 2 )->asleep, "Wake lost another member" );
	w.stepActive( {}, earth );
	near( w.find( 1 )->velocityMps.z, -gravityMps2 * SimulationTick, .00002f,
		  "Removed support retained pressure" );
	RigidWorld pin;
	auto a = member( 1, V3{ -25, 0, 0 } ), b = member( 2, V3{ 25, 0, 0 } );
	a.velocityMps.x = b.velocityMps.x = 2;
	bind( pin, a, b );
	pin.attach( { 11, 2, 0, {}, b.positionCm } );
	pin.attach( { 12, 1, 2, {}, {}, 50.f } );
	pin.step( {}, V3{} );
	check( pin.constraints().size() == 2 && pin.broken().empty(),
		   "Independent pin or internal tie disappeared" );
	near( simd_length( pin.find( 1 )->velocityMps ), 0, .00002f, "Fixed tie ignored aggregate mass" );
	pin.weld( 1, {} );
	pin.weld( 2, {} );
	pin.find( 1 )->velocityMps.x = -1;
	pin.step( {}, V3{} );
	check( pin.constraints().size() == 2 && simd_length( pin.find( 1 )->velocityMps ) < .01f,
		   "Non-weld ties were lost at split" );
}
float orbit( float speed, float originX = 0 ) {
	const float angle = std::numbers::pi_v<float>;
	const V3 spin{ 0, 0, angle * SimulationHz };
	auto a = member( 1, V3{ 30, 0, 0 }, spin ), b = member( 2, V3{ -30, 0, 0 }, spin );
	a.shape = b.shape = { Geometry::Sphere, { 1, 1, 1 } };
	a.friction = b.friction = 0;
	RigidWorld scene;
	bind( scene, a, b );
	Collider edge;
	edge.id = 3;
	edge.positionCm = { originX, 30, 0 };
	edge.shape.halfCm = { .05f, 1, 4 };
	edge.restitution = 0;
	edge.velocityMps.x = speed;
	scene.step( { &edge, 1 }, V3{} );
	check( !scene.contacts().empty(), "Thin receiver at the orbital extreme was skipped" );
	const auto& c = scene.contacts().front();
	check( c.a == 1 && c.b == edge.id && c.impulseNs.x > 0.f, "Receiver got wrong child or reaction" );
	float left = 0, right = .6f;
	for ( int i = 0; i < 24; ++i ) {
		const float t = .5f * ( left + right );
		if ( 30.f * std::cos( angle * t ) > originX + 1.05f + 100.f * SimulationTick * speed * t )
			left = t;
		else
			right = t;
	}
	std::printf( "weld orbital moving %.7g m/s, hit %.9g vs %.9g, impulse %.8g Ns\n", speed, c.fraction, left,
				 c.impulseNs.x );
	near( c.fraction, left, .00005f, "Swept witness left exact orbit" );
	near( simd_distance( scene.find( 1 )->positionCm, scene.find( 2 )->positionCm ), 60.f, .001f,
		  "Hit separated welded bodies" );
	return c.fraction;
}
} // namespace
int main() {
	freeBody();
	load();
	skewAssembly();
	openingWork();
	sharedResponse();
	movingSupport();
	dynamicOrbit( false );
	dynamicOrbit( true );
	prune();
	sleepAndTie();
	const float fixed = orbit( 0 );
	check( orbit( 0, -1.056f ) > .5f, "Subinterval skin skipped a collision" );
	check( orbit( .8f ) < fixed, "Moving receiver did not close sooner" );
	std::printf( "Weld motion passed, state %zu B scratch %zu B\n", sizeof( rigid::State ),
				 sizeof( rigid::Scratch ) );
	return 0;
}
