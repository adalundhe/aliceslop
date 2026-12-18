#include "Game/Physics/Rigid.hpp"
#include <cstdio>
#include <numbers>
#include <stdexcept>

namespace {
using namespace orra;
using namespace orra::physics;
constexpr float pi = std::numbers::pi_v<float>;
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}
template <class Fn> void reject( Fn run ) {
	try {
		run();
	} catch ( const std::logic_error& ) {
		return;
	}
	throw std::logic_error( "Accepted a stale trajectory" );
}
void near( float actual, float want, float tolerance, const char* why ) {
	if ( !( std::abs( actual - want ) <= tolerance ) ) {
		std::printf( "expected %.9g got %.9g tolerance %.9g\n", want, actual, tolerance );
		throw std::logic_error( why );
	}
}
Body ball( uint64_t id, V3 p, float radius = 2 ) {
	Body b;
	b.id = id;
	b.positionCm = p;
	b.shape = { Geometry::Sphere, { radius, radius, radius } };
	b.friction = 0;
	b.restitution = 1;
	return b;
}
Collider wall( uint64_t id, float x ) {
	Collider c;
	c.id = id;
	c.shape.halfCm = { 1, 50, 50 };
	c.positionCm.x = x;
	c.friction = 0;
	c.restitution = 1;
	return c;
}
struct Run {
	RigidWorld world;
	RigidIndex observed{ RigidIndex::Capture{} };
	void take( std::span<const Collider> fixed = {}, V3 gravity = {} ) {
		auto prior = world;
		prior.stepActive( fixed, gravity );
		world.stepActive(
			fixed, gravity, []( Body& ) {}, rigid::InlineBatch{}, rigid::DrySurface{}, observed.recording() );
		check( world.digest() == prior.digest(), "Travel observation changed the solve" );
		observed.buildSolved( {}, world.bodies() );
	}
	Collision probe( V3 p, float radius = .5f, float lo = 0.f, float hi = 1.f ) const {
		return observed.sweepSphere( p, p, radius, ~0u, 0, lo, hi );
	}
};

void rebound() {
	Run r;
	auto b = ball( 10, V3{ -30, 0, 0 } );
	b.velocityMps.x = 72;
	r.world.add( b );
	const auto screen = wall( 11, 1 );
	r.take( { &screen, 1 } );
	const auto proxy = rigid::motionBetween( b, *r.world.find( b.id ) );
	const V3 p{ -10, 0, 0 };
	const auto old = sweepSphere( p, p, .5f, {}, { &proxy, 1 } );
	const auto a = r.probe( p ), back = r.probe( p, .5f, .5f, .8f );
	std::printf( "travel rebound old %llu, entry %.9g return %.9g velocity %.7g %.7g m/s\n",
				 static_cast<unsigned long long>( old.b ), a.fraction, back.fraction, a.relativeMps.x,
				 back.relativeMps.x );
	check( !old.b && a.b == b.id && back.b == b.id, "Lost pre- or post-impact travel" );
	near( a.fraction, 17.5f / 60, .000003f, "Incoming time" );
	near( back.fraction, 33.5f / 60, .000003f, "Outgoing time" );
	near( a.relativeMps.x, -72, .0001f, "Incoming velocity" );
	near( back.relativeMps.x, 72, .0001f, "Outgoing velocity" );
	near( a.localPointBCm.x, 2, .00001f, "Incoming material address" );
	near( back.localPointBCm.x, -2, .00001f, "Returning material address" );
	check( !r.probe( V3{ 1, 0, 0 } ).b && !r.probe( p, .5f, .36f, .49f ).b,
		   "Observer retained the rejected trial path" );
	check( !r.observed.sweepSphere( p, p, .5f, 0 ).b && !r.observed.sweepSphere( p, p, .5f, ~0u, b.id ).b,
		   "Travel ignored a query filter" );
	check( a.materialB == b.material && a.frictionB == 0 && a.restitutionB == 1,
		   "Travel dropped receiver data" );
	unsigned visits = 0;
	r.observed.visit( rigid::Bounds{ { 10, -1, -1 }, { 11, 1, 1 } }, [&]( const auto& ) { ++visits; } );
	check( !visits, "Retained abandoned linear travel in candidate tree" );
	auto changed = *r.world.find( b.id );
	changed.shape.halfCm *= 2.f;
	reject( [&] { r.observed.buildSolved( {}, { &changed, 1 } ); } );
	changed = *r.world.find( b.id );
	changed.rotation = simd_quaternion( .6f, V3{ 0, 1, 0 } ).vector;
	reject( [&] { r.observed.buildSolved( {}, { &changed, 1 } ); } );
	auto copy = r.observed;
	r.world.shift( V3{ 100, 0, 0 } );
	reject( [&] { r.observed.buildSolved( {}, r.world.bodies() ); } );
	r.observed.build( {} );
	check( !r.probe( p ).b && copy.sweepSphere( p, p, .5f ).b == b.id, "Expired or shared interval" );
	RigidIndex ordinary;
	reject( [&] { (void)ordinary.recording(); } );
	reject( [&] { r.observed.buildSolved( {}, {} ); } );
	r.observed = copy;
	check( r.probe( p ).fraction == a.fraction, "Travel copy assigned another time" );
}

void orbit( bool reverse ) {
	Run r;
	const V3 origin = reverse ? V3{ 1850, -2000, 75 } : V3{};
	const V3 offset{ 30, 0, 0 }, spin{ 0, 0, pi * SimulationHz };
	auto a = ball( 1, origin + offset, 1 ), b = ball( 2, origin - offset, 1 );
	a.angularRadS = b.angularRadS = spin;
	a.velocityMps = simd_cross( spin, .01f * offset );
	b.velocityMps = -a.velocityMps;
	r.world.add( reverse ? b : a );
	r.world.add( reverse ? a : b );
	r.world.weld( a.id, { 1, offset } );
	r.world.weld( b.id, { 1, -offset } );
	r.take();
	const V3 top = origin + V3{ 0, 30, 0 };
	const auto chord = rigid::motionBetween( a, *r.world.find( a.id ) );
	const auto prior = sweepSphere( top, top, .5f, {}, { &chord, 1 } );
	const auto fake = sweepSphere( origin, origin, .5f, {}, { &chord, 1 } );
	const auto hit = r.probe( top ), clipped = r.probe( top, .5f, .45f, .65f );
	const auto wanted = .5f - 2 * asinf( 1.5f / 60.f ) / pi;
	std::printf( "travel orbit shifted %d chord hit %d false %d, arc %.9g clipped %.9g expected %.9g\n",
				 int( reverse ), int( bool( prior.b ) ), int( bool( fake.b ) ), hit.fraction, clipped.fraction,
				 wanted );
	check( !prior.b && fake.b && hit.b == a.id && clipped.b == a.id && !r.probe( origin ).b,
		   "Motion reconstructed a chord" );
	near( hit.fraction, wanted, .000012f, "Orbital time" );
	near( clipped.fraction, wanted, .000012f, "Partial orbit" );
	const auto expected = simd_cross( spin, .01f * ( hit.pointCm - origin ) );
	near( simd_length( hit.relativeMps + expected ), 0, .002f, "Orbital point velocity" );
	const auto q = simd_quaternion( pi * hit.fraction, V3{ 0, 0, 1 } );
	const auto chart = simd_act( simd_conjugate( q ), hit.pointCm - origin ) - offset;
	near( simd_distance( hit.localPointBCm, chart ), 0, .0008f, "Orbital local material address" );
}
void spinner() {
	Run r;
	auto bar = ball( 117, V3{} );
	bar.shape = { Geometry::Box, { 24, .5f, 1 } };
	bar.angularRadS.z = 4 * pi * SimulationHz;
	r.world.add( bar );
	r.take();
	const V3 p{ 0, 20, 0 };
	const auto early = r.probe( p, .2f ), late = r.probe( p, .2f, .46f, .72f );
	const auto expected = acosf( .7f / 20.f ) / ( 4 * pi );
	std::printf( "travel spinner entry %.9g late %.9g expected %.9g\n", early.fraction, late.fraction,
				 expected );
	check( early.b == bar.id && late.b == bar.id, "Two-turn passage lost rotation" );
	near( early.fraction, expected, .00001f, "First spinner passage" );
	near( late.fraction, .5f + expected, .00001f, "Second revolution" );
	near( early.localPointBCm.y, .5f, .0002f, "Rotating face address" );
	check( !r.probe( V3{ 0, 24.5f, 0 }, .2f ).b, "Radial clearance became a collision" );
	unsigned visits = 0;
	r.observed.visit( rigid::Bounds{ { -1, 27, -1 }, { 1, 28, 1 } }, [&]( const auto& ) { ++visits; } );
	check( !visits, "Whole turns expanded broadphase beyond the orbit" );
}
void pair() {
	Run r;
	auto first = ball( 88, V3{ -30, 0, 0 } ), second = ball( 65, V3{} );
	first.velocityMps.x = 120;
	r.world.add( first );
	r.world.add( second );
	r.take();
	const auto old = rigid::motionBetween( second, *r.world.find( second.id ) );
	const V3 p{ 35, 0, 0 };
	const auto hit = r.probe( p );
	const auto before = sweepSphere( p, p, .5f, {}, { &old, 1 } );
	std::printf( "travel indirect before %.9g accepted %.9g expected .585\n", before.fraction, hit.fraction );
	check( before.b == second.id && hit.b == second.id && !r.probe( p, .5f, 0, .5f ).b,
		   "Indirect strike reached too early" );
	near( hit.fraction, .585f, .000005f, "Post-impact flight" );
	near( hit.relativeMps.x, -120, .0002f, "Momentum handoff" );
}
void dormant() {
	Run r;
	const auto sleeper = ball( 65, V3{} );
	r.world.add( sleeper );
	for ( unsigned i = 0; i < unsigned( r.world.solverSettings().sleepTicksRequired ) + 1; ++i )
		r.world.stepActive( {}, V3{} );
	check( !r.world.needsStep(), "Idle free body did not sleep" );
	r.take();
	const V3 p{ 0, 2, 0 };
	const auto idle = r.probe( p, 0, .1f, .2f );
	check( idle.b == sleeper.id && idle.fraction == .1f && !r.world.needsStep(),
		   "Query woke or skipped a resting receiver" );
	auto striker = ball( 88, V3{ -30, 0, 0 } );
	striker.velocityMps.x = 120;
	r.world.add( striker );
	r.take();
	const auto held = r.probe( p, 0, .1f, .2f ), hit = r.probe( V3{ 35, 0, 0 } );
	std::printf( "travel resting %.7g held %.7g awakened %.9g\n", idle.fraction, held.fraction, hit.fraction );
	check( held.b == sleeper.id && held.fraction == idle.fraction && simd_all( held.relativeMps == V3{} ) &&
			   hit.b == sleeper.id,
		   "An island wake erased stationary contact in the earlier interval" );
	near( hit.fraction, .585f, .000005f, "Post-wake flight" );
}
void sharedTime() {
	Run r;
	auto b = ball( 17, V3{ -50, 0, 0 }, 1 );
	b.velocityMps.x = 120;
	r.world.add( b );
	r.take();
	const V3 start{ 20, 0, 0 }, stop{};
	auto cast = [&] { return r.observed.sweepSphere( start, stop, .5f, ~0u, 0, .3f, .7f ); };
	const auto original = cast();
	// Target x = -50 + 100t, probe x = 35 - 50t in this absolute window.
	near( original.fraction, 83.5f / 150.f, .000003f, "Moving query used a local fraction" );
	near( original.relativeMps.x, -180, .0001f, "Moving query got the duration wrong" );
	Collider c;
	c.id = 16;
	c.shape = b.shape;
	c.positionCm = b.positionCm;
	c.velocityMps = b.velocityMps;
	r.observed.buildSolved( { &c, 1 }, r.world.bodies() );
	const auto lower = cast();
	c.id = 18;
	r.observed.buildSolved( { &c, 1 }, r.world.bodies() );
	const auto higher = cast();
	std::printf( "travel moving query %.9g relative %.7g m/s, ties %llu %llu\n", original.fraction,
				 original.relativeMps.x, static_cast<unsigned long long>( lower.b ),
				 static_cast<unsigned long long>( higher.b ) );
	check( original.b == b.id && lower.b == 16 && higher.b == b.id,
		   "Driven and free paths did not share a stable order" );
	const Body unrelated = ball( 88, r.world.find( b.id )->positionCm, 1 );
	reject( [&] { r.observed.buildSolved( {}, { &unrelated, 1 } ); } );
}
void tumble() {
	Run r;
	auto b = ball( 44, V3{ 0, 0, 0 } );
	b.shape = { Geometry::Box, { 45, 3, 1.5f } };
	b.velocityMps = { 5, 3, -2 };
	b.angularRadS = { 170, 420, 90 };
	b.rotation = simd_quaternion( .5f, V3{ 0, 0, 1 } ).vector;
	r.world.add( b );
	r.take();
	// Compare against material positions obtained from the solver's
	// independent drift evaluator. No sweep, orbit or broadphase here.
	rigid::Drift trajectory{};
	trajectory.prepare( b, SimulationTick );
	auto point = [&]( float time, V3 local ) {
		auto state = b;
		trajectory.advance( state, time );
		return state.positionCm + simd_act( simd_quaternion( state.rotation ), local );
	};
	const auto p = point( .65f, V3{ 42, 1, 0 } );
	constexpr float radius = .2f;
	auto exterior = [&]( float time ) {
		auto state = b;
		trajectory.advance( state, time );
		const V3 local = simd_act( simd_conjugate( simd_quaternion( state.rotation ) ), p - state.positionCm );
		return simd_length( simd_max( V3{}, simd_abs( local ) - state.shape.halfCm ) ) > radius;
	};
	float lo = 0, hi = 0;
	for ( unsigned i = 0; i <= 2048; ++i ) {
		hi = float( i ) / 2048.f;
		if ( !exterior( hi ) )
			break;
		lo = hi;
	}
	check( lo > 0 && hi < 1 && lo < hi, "Missing independent tumble contact" );
	for ( unsigned i = 0; i < 20; ++i ) {
		const float middle = ( lo + hi ) * .5f;
		if ( exterior( middle ) )
			lo = middle;
		else
			hi = middle;
	}
	const auto hit = r.probe( p, radius );
	const auto q = hit.localPointBCm;
	constexpr float epsilon = .00025f;
	const V3 speed =
		( point( hi + epsilon, q ) - point( hi - epsilon, q ) ) * ( .01f * SimulationHz / ( 2 * epsilon ) );
	const float drift = simd_distance( hit.pointCm, point( hit.fraction, q ) );
	const float error = simd_length( speed + hit.relativeMps );
	std::printf( "travel tumble expected %.9g hit %.9g address drift %.9g cm rate error %.7g m/s\n", hi,
				 hit.fraction, drift, error );
	check( hit.b == b.id && drift < .001f && error < .2f, "Tumbling surface left its chart" );
	near( hit.fraction, hi, .00002f, "Tumble crossing time" );
}
void reentry() {
	for ( const float direction : { 1.f, -1.f } ) {
		Run r;
		auto bar = ball( 17, V3{} );
		bar.shape = { Geometry::Box, { 24, .5f, 1 } };
		bar.angularRadS.z = direction * 12 * pi * SimulationHz;
		r.world.add( bar );
		r.take();
		// At t=0 a probe on the long face is moving out of contact.
		// Before the first angular stage ends the opposite end sweeps back.
		const V3 p{ 20, -.7f * direction, 0 };
		const auto hit = r.probe( p, .2f );
		const auto direct = sweepSphere( p, p, .2f, {}, { &bar, 1 } );
		const float expected = 2.f * atan2f( 20.f, .7f ) / ( 12.f * pi );
		RigidWorld solver;
		solver.add( bar );
		Collider fixed;
		fixed.id = 4;
		fixed.shape = { Geometry::Sphere, { .2f, .2f, .2f } };
		fixed.positionCm = p;
		fixed.friction = 0;
		solver.step( { &fixed, 1 }, V3{} );
		const float time = solver.contacts().empty() ? -1.f : solver.contacts().front().fraction;
		std::printf( "travel receding %+.0f turn direct %.9g observed %.9g solver %.9g expected %.9g\n",
					 direction, direct.b ? direct.fraction : -1, hit.b ? hit.fraction : -1, time, expected );
		check( direct.b == bar.id && hit.b == bar.id, "Ignored angular return" );
		near( direct.fraction, expected, .000002f, "First direct return" );
		near( hit.fraction, expected, .000002f, "First observed return" );
		near( time, expected, .000002f, "First resolved return" );
		check( !r.probe( p, .2f, 0, .07f ).b && !sweepSphere( p, p, .2f, {}, { &bar, 1 }, ~0u, 0, 0, .07f ).b,
			   "Counted departing contact" );
		const V3 other{ p.x, -p.y, p.z };
		const auto closing = r.probe( other, .2f );
		check( closing.b == bar.id && closing.fraction == 0.f, "Ignored initially closing contact" );
	}
}
void cap() {
	Run r;
	auto b = ball( 10, V3{}, .4f );
	b.velocityMps.x = 48;
	r.world.add( b );
	const Collider walls[]{ wall( 31, -2 ), wall( 32, 2 ) };
	r.take( walls );
	const auto end = r.world.find( b.id )->positionCm;
	const auto occupied = r.probe( end, 0, .81f, .99f );
	std::printf( "travel clamped stop %.9g cm, observer late speed %.8g m/s\n", end.x,
				 simd_length( occupied.relativeMps ) );
	check( std::abs( end.x ) > .59f && occupied.b == b.id && !r.probe( V3{}, .05f, .8f, 1 ).b &&
			   simd_all( occupied.relativeMps == V3{} ),
		   "Clamp invented late motion" );
}
} // namespace
int main() {
	rebound();
	orbit( false );
	orbit( true );
	spinner();
	pair();
	cap();
	reentry();
	dormant();
	sharedTime();
	tumble();
	std::printf( "Travel passed, observer %zu B, terrain index handle %zu B\n", sizeof( rigid::Travel ),
				 sizeof( RigidIndex ) );
	return 0;
}
