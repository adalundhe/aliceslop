#include "Game/Physics/Coating.hpp"
#include "Game/Physics/AirCargo.hpp"
#include <cstdio>
#include <memory>
#include <stdexcept>

namespace {
using namespace orra;
using namespace orra::physics;
namespace sf = orra::physics::surface;
namespace air = orra::physics::field;
constexpr uint64_t firstID = ( uint64_t( 4 ) << 60 ) + 5;
constexpr Shape plate{ Geometry::Box, { 32, 16, 1 } };
const air::Forcing weather{ {}, earth, 0, 0, 0, 22.f, .8f };
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}
sf::Receipt keep( uint64_t, V3, const sf::Parcel& p ) {
	return { sf::Status::Applied, p.kg, 0., p.heatJ, 0. };
}
Collider crossing( float x ) {
	Collider screen;
	screen.id = 92;
	screen.shape.halfCm = { .5f, 2, 4 };
	screen.positionCm = { x, 0, 1 };
	screen.velocityMps.x = 60;
	return screen;
}
struct Trial {
	Registry registry;
	Coating field;
	Members members;
	District district;
	RigidWorld world;
	Coating::Commit coat{ field, district, world, members, registry, 8 };
	air::AirCargo cargo;
	Trial() { members.reserve( registry ); }
	void add( const Body& b ) {
		world.add( b );
		members.add( registry, b, {} );
	}
	double deposit( uint64_t receiver, V3 local, FieldKind kind = FieldKind::Dust ) {
		const auto& b = *world.find( receiver );
		const auto site = sf::localSite( b.id, b.material, b.shape, local );
		const double kg = .1 * site.areaM2() * sf::finish( b.material )->data.dustLimitKgM2;
		const double heatJ = kind == FieldKind::Ember ? kg * grain( kind ).heatJkgK * 700 : 0.;
		const auto held = coat.deposit( receiver, local, { kind, kg, heatJ, sf::settled::referenceM( kind ) } );
		check( held.retainedKg == kg && kg > 0., "Deposit refused" );
		return kg;
	}
};
void endpoint( bool identified ) {
	auto t = std::make_unique<Trial>();
	Body b;
	b.id = firstID;
	b.shape = plate;
	b.material = Material::Wood;
	t->add( b );
	const V3 local{ 0, 0, 1 };
	const double kg = t->deposit( b.id, local );
	Collision event;
	event.a = b.id;
	event.fraction = identified ? 1.f : .25f;
	event.workAtContact = identified;
	event.localPointACm = local;
	event.pointCm = local;
	event.dissipatedJ = .75f;
	event.slidingJ = .5f;
	sf::Lift offer;
	t->coat.pair( event, 0, [&]( const sf::Lift& q ) {
		offer = q;
		return t->cargo.lift( q );
	} );
	check( offer.birthFraction == 1 && offer.kg > 0 && t->cargo.active().size() == 1,
		   "Undated pair work financed a premature lift" );
	// A second, independent event at the same point does exist when the
	// prescribed receiver passes at t=0.1. It must still be captured.
	auto earlier = offer;
	earlier.birthFraction = 0;
	air::AirCargo different;
	check( different.lift( earlier ) && different.digest() != t->cargo.digest(),
		   "Pending birth missing from replay signature" );
	check( t->cargo.lift( earlier ), "Earlier packet refused" );
	const auto before = t->cargo.active().front();
	auto copy = t->cargo;
	RigidIndex scene;
	const auto screen = crossing( -5 );
	scene.build( { &screen, 1 } );
	for ( auto* cargo : { &t->cargo, &copy } )
		cargo->step( scene, t->district.shelter, weather, {}, keep );
	const auto& totals = t->cargo.balance();
	std::printf( "lift endpoint witness %d %.9g kg released, %.9g kg of independent early mass settled, "
				 "%llu hit\n",
				 int( identified ), t->field.removedKg, totals.settled.kg,
				 static_cast<unsigned long long>( totals.collisions ) );
	check( copy.digest() == t->cargo.digest() && totals.collisions == 1 && totals.settled.kg == earlier.kg &&
			   t->cargo.active().size() == 1 && std::abs( kg - offer.kg - t->field.heldKg ) < 1.e-16,
		   "End-of-step carrier met an earlier receiver or lost mass" );
	const auto& last = t->cargo.active().front();
	check( last.id == before.id && !last.age && last.heatJ == before.heatJ && last.kg == before.kg &&
			   !last.birthFraction && simd_all( last.localCm == before.localCm ),
		   "Endpoint carrier moved, cooled or aged early" );
	scene.build( {} );
	t->cargo.step( scene, t->district.shelter, weather, {}, keep );
	check( t->cargo.active().size() == 1 && t->cargo.active()[0].age == SimulationTick &&
			   t->cargo.active()[0].localCm.z > before.localCm.z,
		   "Endpoint carrier failed to start next interval" );
}
void fractional() {
	Shelter cover;
	air::AirCargo cargo;
	const sf::Lift lift{ firstID, {},	 V3{ 0, 0, 1 }, V3{ 0, 0, 1 }, FieldKind::Dust, .000001, .012,
						 .000002, .0001, .00002f,		.625f };
	check( cargo.lift( lift ), "Interior birth" );
	const auto source = cargo.active()[0];
	auto bad = lift;
	for ( float f : { -.001f, 1.001f, std::numeric_limits<float>::quiet_NaN() } ) {
		bad.birthFraction = f;
		const auto digest = cargo.digest();
		check( !cargo.lift( bad ) && cargo.digest() == digest, "Invalid birth was accepted" );
	}
	RigidIndex scene;
	const auto early = crossing( -5 ), late = crossing( -38 );
	scene.build( { &early, 1 } );
	cargo.step( scene, cover, weather, {}, keep );
	const float duration = ( 1.f - lift.birthFraction ) * SimulationTick;
	check( !cargo.balance().collisions && cargo.active().size() == 1 && cargo.active()[0].age == duration &&
			   cargo.active()[0].heatJ < source.heatJ,
		   "Premature surface or delayed heat" );
	auto hit = source;
	const float rho = airDensityKgM3( weather.airC, weather.humidity );
	scene.build( { &late, 1 } );
	const auto passage = air::trace( hit, scene, cover, weather, rho, V3{} );
	const float expected = ( 38.f - .5f - 100.f * lift.radiusM ) / 50.f;
	std::printf( "lift clipped birth %.7g arrival %.9g expected %.9g age %.8g s\n", lift.birthFraction,
				 hit.age / SimulationTick + lift.birthFraction, expected, hit.age );
	check( passage.receiver == late.id &&
			   std::abs( hit.age / SimulationTick + lift.birthFraction - expected ) < .000002f &&
			   !hit.birthFraction,
		   "Absolute hit applied as local travel" );
}

air::Carrier flake( float speed, float start ) {
	air::Carrier c{};
	c.kind = FieldKind::Ash;
	c.velocityMps.x = speed;
	c.kg = .000001;
	c.radiusM = .0002f;
	c.widthM = .006f;
	c.lifetime = 1.f;
	c.birthFraction = start;
	return c;
}
void receivingVelocity() {
	Shelter cover;
	RigidIndex clear;
	clear.build( {} );
	const auto checkHit = [&]( air::Carrier c, const RigidIndex& scene, const air::Forcing& wind,
							   float expected, bool reversal ) {
		const auto start = c.birthFraction;
		const float rho = airDensityKgM3( wind.airC, wind.humidity );
		const V3 v0 = c.velocityMps;
		auto end = c;
		air::trace( end, clear, cover, wind, rho, V3{} );
		const auto h = air::trace( c, scene, cover, wind, rho, V3{} );
		const float f = c.age / ( SimulationTick * ( 1 - start ) );
		const auto actual = c.velocityMps - h.relative;
		const V3 predicted = v0 + ( end.velocityMps - v0 ) * f;
		std::printf( "lift host expected %.7g actual %.9g m/s carrier %.7g -> %.7g at %.9g\n", expected,
					 actual.x, v0.x, c.velocityMps.x, start + c.age / SimulationTick );
		check( h.receiver && f > 0 && f < 1 && simd_distance( actual, V3{ expected, 0, 0 } ) < .00002f &&
				   simd_distance( predicted, c.velocityMps ) < .00001f,
			   "Carrier acceleration leaked into the receiving surface" );
		if ( reversal )
			check( c.velocityMps.x < 0 && v0.x > 0 && h.relative.x > 0 && actual.x < 0,
				   "Changed sign after both paths reversed" );
	};
	for ( float speed : { 0.f, -3.f } ) {
		Collider wall;
		wall.id = 93;
		wall.shape.halfCm = { .5f, 5, 5 };
		wall.positionCm.x = 2.5f;
		wall.velocityMps.x = speed;
		RigidIndex scene;
		scene.build( { &wall, 1 } );
		checkHit( flake( 8.f, 0.f ), scene, weather, speed, false );
	}
	// A late birth sees the target returning from the wall. Drag also
	// reverses the grain before contact. Relative velocity remains positive.
	RigidIndex scene{ RigidIndex::Capture{} };
	Body b;
	b.id = 12;
	b.shape = { Geometry::Sphere, { 2, 2, 2 } };
	b.positionCm.x = -30;
	b.velocityMps.x = 72;
	b.restitution = 1;
	b.friction = 0;
	Collider wall;
	wall.id = 11;
	wall.shape.halfCm = { 1, 50, 50 };
	wall.positionCm.x = 1;
	wall.restitution = 1;
	wall.friction = 0;
	RigidWorld world;
	world.add( b );
	world.stepActive(
		{ &wall, 1 }, V3{}, []( Body& ) {}, rigid::InlineBatch{}, rigid::DrySurface{}, scene.recording() );
	scene.buildSolved( {}, world.bodies() );
	auto c = flake( 2.f, .3f );
	c.localCm.x = -16;
	auto wind = weather;
	wind.gravityMps2 = {};
	wind.windMps.x = -12;
	checkHit( c, scene, wind, -72, true );
}
void movingPair( bool reverse ) {
	auto t = std::make_unique<Trial>();
	Body a;
	a.id = firstID;
	a.shape = { Geometry::Sphere, { 2, 2, 2 } };
	a.material = Material::Wood;
	a.positionCm = { -12, 0, 4 };
	a.velocityMps.x = 24;
	a.angularRadS.z = 90;
	a.friction = .7f;
	a.restitution = .65f;
	Body b = a;
	b.id = firstID + 1;
	b.positionCm.x = 12;
	b.velocityMps.x = -24;
	b.angularRadS.z = 45;
	t->add( reverse ? b : a );
	t->add( reverse ? a : b );
	// The first loaded points are (+2,0,0) and (-2,0,0) cm in
	// nonrotating coordinates. Use two distinct nearby material points.
	const auto atHit = []( const Body& x ) {
		return simd_quaternion( .5f * SimulationTick * x.angularRadS.z, V3{ 0, 0, 1 } );
	};
	const auto local = [&]( const Body& x ) {
		const float sign = x.id == a.id ? 1.f : -1.f;
		return simd_act( simd_conjugate( atHit( x ) ), V3{ 2.f * sign, 0, .07f } );
	};
	const double ash = t->deposit( a.id, local( a ), FieldKind::Ash );
	const double dust = t->deposit( b.id, local( b ) );
	const double ember = t->deposit( a.id, local( a ), FieldKind::Ember );
	t->world.step( {}, V3{} );
	check( t->world.contacts().size() == 1, "Unresolved moving pair" );
	const auto& e = t->world.contacts()[0];
	std::printf( "lift moving reversed %d t %.9g single %d sliding %.9g J, ", int( reverse ), e.fraction,
				 int( e.workAtContact ), e.slidingJ );
	check( e.workAtContact && e.slidingJ > 0 && std::abs( e.fraction - .5f ) < .000003f, "Lost unique timing" );
	unsigned onA = 0, onB = 0;
	float worst = 0;
	t->coat.pair( e, 0, [&]( const sf::Lift& offer ) {
		const auto& source = offer.receiver == a.id ? a : b;
		( source.id == a.id ? onA : onB )++;
		const V3 centre = source.positionCm + source.velocityMps * ( 50.f * SimulationTick );
		const V3 arm = simd_act( atHit( source ), offer.localCm );
		const V3 normal = simd_normalize( arm );
		worst = std::max( worst, simd_distance( centre + arm, offer.pointCm ) );
		check( simd_distance( offer.normal, normal ) < .00001f && offer.birthFraction == e.fraction,
			   "Wrong moving receiver pose" );
		return t->cargo.lift( offer );
	} );
	std::printf( "%u/%u launches worst %.9g cm\n", onA, onB, worst );
	check( onA == 2 && onB == 1 && worst < .0001f && t->cargo.active().size() == 3,
		   "Pair lost a lift or selected the final material chart" );
	const auto& totals = t->cargo.balance();
	check( std::abs( totals.offered.kg + t->field.heldKg - ash - dust - ember ) < 1.e-16 &&
			   std::abs( totals.offered.heatJ - t->field.carriedHeatJ ) < 1.e-14,
		   "Pair lift lost heat or mass" );
	RigidIndex clear;
	clear.build( {} );
	t->cargo.step( clear, t->district.shelter, weather, {}, keep );
	for ( const auto& c : t->cargo.active() )
		check( c.age == ( 1.f - e.fraction ) * SimulationTick, "Mixed packet escaped in a different phase" );
}
void accumulated() {
	auto t = std::make_unique<Trial>();
	Body b;
	b.id = firstID;
	b.shape = plate;
	b.positionCm.z = 1;
	b.velocityMps.x = 2;
	b.friction = .5f;
	b.restitution = 0;
	b.material = Material::Wood;
	t->add( b );
	Collider ground;
	ground.id = 88;
	ground.shape.halfCm = { 1000, 1000, 5 };
	ground.positionCm.z = -5;
	ground.friction = .5f;
	ground.restitution = 0;
	t->world.step( { &ground, 1 }, earth );
	check( t->world.contacts().size() == 1, "Lost sliding support" );
	const auto& e = t->world.contacts()[0];
	const auto& body = *t->world.find( b.id );
	std::printf( "lift aggregate first %.9g single %d sliding %.9g J\n", e.fraction, int( e.workAtContact ),
				 e.slidingJ );
	check( !e.workAtContact && e.fraction == 0 && e.slidingJ > .001f,
		   "Boundary work charged at the first support" );
	t->deposit( b.id, e.localPointACm );
	t->coat.pair( e, 0, [&]( const sf::Lift& q ) {
		const V3 final = body.positionCm + simd_act( simd_quaternion( body.rotation ), q.localCm );
		check( q.birthFraction == 1 && simd_distance( q.pointCm, final ) < .0001f,
			   "Aggregated work lacks endpoint pose" );
		return t->cargo.lift( q );
	} );
	check( t->cargo.active().size() == 1 && t->cargo.active()[0].birthFraction == 1,
		   "Closed aggregate packet missing" );
}
} // namespace
int main() {
	endpoint( false );
	endpoint( true );
	fractional();
	receivingVelocity();
	movingPair( false );
	movingPair( true );
	accumulated();
	std::printf( "Travel lift passed. Collision %zu B state %zu B carrier %zu B Lift %zu B\n",
				 sizeof( Collision ), sizeof( rigid::State ), sizeof( air::Carrier ), sizeof( sf::Lift ) );
	return 0;
}
