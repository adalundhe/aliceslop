#include "Game/Physics/Surface.hpp"
#include "Game/Physics/Rigid.hpp"
#include <cstdio>
#include <cstring>

namespace {
using namespace orra;
using namespace orra::physics;
namespace sf = orra::physics::surface;
void check( bool pass, const char* why ) {
	if ( !pass )
		throw std::logic_error( why );
}
void near( float a, float b, float epsilon = 1.e-6f ) {
	check( std::abs( a - b ) <= epsilon, "Unexpected coating response" );
}
constexpr Shape panel{ Geometry::Box, { 30, 20, .5f } };
const V3 up{ 0, 0, 1 };
const auto front = sf::localSite( 12, Material::Wood, panel, { 2, 3, .5f } );
struct Scene {
	Registry world;
	Entity e = world.create();
	sf::Ledger ledger;
	Scene() { check( world.attach( e, sf::Layer{} ), "Missing coating receiver" ); }
	sf::Reply apply( sf::Contact c ) { return sf::apply( world, e, ledger, c ); }
	sf::Sample sample( sf::Site s = front, float wet = 0, float snow = 0 ) const {
		return ledger.sample( s, wet, snow );
	}
};
void dispatch() {
	Scene w;
	const auto other = w.world.create();
	const sf::Contact c{ front, .2f, 0, .000001f };
	auto r = sf::apply( w.world, other, w.ledger, c );
	check( r.status == sf::Status::Unhandled && !r.changed && r.rejectedKg == c.depositKg,
		   "Missing component changed a surface" );
	w.world.destroy( other );
	r = sf::apply( w.world, other, w.ledger, c );
	check( r.status == sf::Status::Stale && !r.changed, "Stale entity changed a surface" );
	check( w.apply( { front } ).status == sf::Status::Unchanged, "Idle advance" );
	check( w.apply( { front, -1 } ).status == sf::Status::Invalid, "Negative work" );
	check( w.apply( { front, 0, NAN } ).status == sf::Status::Invalid, "Nonfinite work" );
	check( w.apply( { {}, 1 } ).status == sf::Status::Invalid, "Invalid shape" );
	auto bad = front;
	bad.material = Material::Dust;
	check( w.apply( { bad, 1 } ).status == sf::Status::Unsupported, "Loose dust became a substrate" );
	auto deferred = w.e.send( sf::Request{ c } );
	auto result = deferred.run( Context<sf::Read>{ w.world, { w.ledger } } );
	check( result && !w.ledger.size() && !w.ledger.digest(), "Effects modified a read service" );
	check( w.ledger.commit( result.value() ).changed, "Missing contact commit" );
	auto hash = w.ledger.digest();
	check( w.ledger.commit( result.value() ).status == sf::Status::Stale && hash == w.ledger.digest(),
		   "Duplicate contact commit" );
	auto stale = deferred.run( Context<sf::Read>{ w.world, { w.ledger } } );
	auto otherSite = front;
	otherSite.receiver++;
	check( w.apply( { otherSite, .3f } ).changed, "Missing independent commit" );
	check( stale && w.ledger.commit( stale.value() ).status == sf::Status::Stale,
		   "Outdated snapshot changed a surface" );
}
void work() {
	Scene normal, sliding, split;
	const auto& f = sf::finish( front.material )->data;
	const auto area = front.areaM2();
	const float thicknessM = f.skinUm * 1.e-6f;
	const float press = area * thicknessM * f.crushPa * .25f;
	const float slide = area * thicknessM * .25f / f.wearM3PerJ;
	check( normal.apply( { front, press } ).changed && sliding.apply( { front, 0, slide } ).changed,
		   "Missing work" );
	near( normal.sample().wear, 0 );
	near( normal.sample().compression, .25f );
	near( sliding.sample().wear, .25f );
	near( sliding.sample().compression, 0 );
	for ( unsigned k = 0; k < 4; ++k )
		check( split.apply( { front, press * .25f, slide * .25f } ).changed, "Split work lost" );
	near( split.sample().wear, .25f );
	near( split.sample().compression, .25f );
	check( split.apply( { front, press * 8.f, slide * 8.f } ).changed, "No saturation" );
	near( split.sample().wear, .5f );
	near( split.sample().compression, .5f );
	near( split.sample().gripRatio, f.wornGripRatio );
	auto hash = split.ledger.digest();
	check( !split.apply( { front, 1, 1 } ).changed && hash == split.ledger.digest(),
		   "Saturated finish still consuming work" );
	check( !split.apply( { front } ).changed && hash == split.ledger.digest(), "Idle support drift" );
	auto back = sf::localSite( 12, Material::Wood, panel, { 2, 3, -.5f } );
	near( split.sample( back ).gripRatio, 1 );
	auto moved = front;
	moved.receiver++;
	near( split.sample( moved ).gripRatio, 1 );
	auto changed = front;
	changed.material = Material::Iron;
	check( split.apply( { changed, 0, 1 } ).status == sf::Status::Invalid, "Silently changed finish UUID" );
	for ( const auto& base : resources::Surface::all ) {
		const auto m = Material( resources::Matter::find( base.data.substance )->data.materialSlot );
		auto s = sf::localSite( 100 + uint64_t( m ), m, panel, { 0, 0, .5f } );
		check( sf::finish( m ) == &base, "UUID join by ordinal" );
		near( normal.sample( s ).gripRatio, 1 );
		near( normal.sample( s, 1 ).gripRatio, base.data.wetGripRatio );
		near( normal.sample( s, 1, 1 ).gripRatio, 1 );
		check( normal.apply( { s, press * .25f, slide * .1f } ).changed, "Second surface ignored contact" );
		check( normal.sample( s ).compression > 0 && normal.sample( s ).wear > 0,
			   "Missing mixed material response" );
	}
}
void dust() {
	Scene w;
	const auto& f = sf::finish( front.material )->data;
	const float cap = front.areaM2() * f.dustLimitKgM2;
	const auto r = w.apply( { front, 0, 0, 2 * cap } );
	check( r.status == sf::Status::Partial && r.retainedKg == cap && r.rejectedKg == cap && !r.scouredKg,
		   "Lost excess deposit" );
	near( w.sample().gripRatio, f.dryDustGripRatio );
	near( w.sample( front, 1 ).gripRatio, f.wetDustGripRatio * f.wetGripRatio );
	check( !w.apply( { front, 0, 0, cap } ).changed, "Deposit stole a second slot" );
	const float half = front.areaM2() * f.scourJm2 * std::log( 2.f );
	auto wipe = w.apply( { front, 0, half } );
	near( wipe.scouredKg, cap * .5f, 1.e-10f );
	near( w.sample().coverage, .5f );
	auto fill = w.apply( { front, 0, half, cap } );
	near( fill.retainedKg, cap * .75f, 1.e-10f );
	near( fill.scouredKg, cap * .25f, 1.e-10f );
	near( fill.rejectedKg, cap * .25f, 1.e-10f );
	near( w.sample().coverage, 1 );
	auto hash = w.ledger.digest();
	auto copy = w.ledger;
	for ( int i = 0; i < 50; ++i ) {
		(void)copy.sample( front, i % 2, 0 );
		(void)w.sample( front, 1, .2f );
	}
	check( hash == copy.digest() && hash == w.ledger.digest(), "Read changed held mass" );
}

void anchors() {
	Scene w;
	const Shape sphere{ Geometry::Sphere, { 4, 4, 4 } };
	auto a = sf::orientedFrame( { 2, 3, 4.5f }, sphere, identity );
	auto b = sf::orientedFrame( {}, panel, identity );
	const V3 p = front.pointCm;
	const auto top = sf::site( 12, Material::Wood, b, p, up );
	auto ball = sf::localSite( 37, Material::Glass, sphere, { 0, 0, -4 } );
	const auto hit = rigid::CollisionSite{ 37, 12, p, up, .3f, a, b, Material::Glass, Material::Wood, 0, 0 };
	near( sf::grip( w.ledger, hit, 0, 0 ), 1 );
	check( w.apply( { top, .4f, 0 } ).changed && w.apply( { ball, 0, .5f } ).changed, "Moving mark missing" );
	const auto scale = std::sqrt( w.sample( front ).gripRatio * w.sample( ball ).gripRatio );
	near( sf::grip( w.ledger, hit, 0, 0 ), scale );
	auto reverse = rigid::CollisionSite{ 12, 37, p, -up, .3f, b, a, Material::Wood, Material::Glass, 0, 1 };
	near( sf::grip( w.ledger, reverse, 0, 0 ),
		  std::sqrt( w.sample( front ).gripRatio * w.sample( ball, 1 ).gripRatio ) );
	const V3 origin{ -200, -300, 40 };
	const V4 rotation = simd_quaternion( std::numbers::pi_v<float> * .5f, V3{ 1, 0, 0 } ).vector;
	const auto rebased = sf::orientedFrame( origin, sphere, rotation );
	const auto current = sf::site( 37, Material::Glass, rebased, origin + V3{ 0, 4, 0 }, { 0, 1, 0 } );
	near( w.sample( current ).wear, w.sample( ball ).wear );
	unsigned n = 0;
	w.ledger.receivers( [&]( uint64_t id ) {
		check( id == ( n ? 37 : 12 ), "Unordered visitor" );
		w.ledger.visit( id, id == 37 ? rebased : b, [&]( const SurfaceStamp& stamp ) {
			++n;
			if ( id == 37 ) {
				near( simd_length( stamp.centreRadiusCm.xyz - origin - V3{ 0, 4, 0 } ), 0, 1.e-4f );
				near( simd_length( stamp.normalDepthCm.xyz - V3{ 0, 1, 0 } ), 0 );
				near( stamp.response.x, w.sample( ball ).wear );
				near( stamp.normalDepthCm.w,
					  sf::finish( Material::Glass )->data.skinUm * 1.e-4f * w.sample( ball ).wear );
			}
		} );
	} );
	check( n == 2, "Crossed recipient boundary" );
}
void spatial() {
	sf::Writer left( {} ), right( {} );
	std::array<uint64_t, 32> owners{};
	owners.fill( 99 );
	const auto empty = left.finish( &owners );
	check( !surfaceCandidates( empty, {} ) && !empty.spare[0] && owners == std::array<uint64_t, 32>{},
		   "Stale empty receiver mask" );
	check( surfaceMetre( -.01f ) == -1 && surfaceMetre( -100 ) == -1 && surfaceMetre( -100.01f ) == -2 &&
			   surfaceMetre( 0 ) == 0 && surfaceMetre( 100 ) == 1,
		   "Negative cell edges" );
	auto stamp = []( int i ) {
		return SurfaceStamp{ { float( i ) * 100, -100, 0, 2 }, { 0, 1, 0, .001f }, { .2f, 0, .5f, .4f } };
	};
	auto id = []( unsigned i ) { return ( ( i & 1 ? 1ull : 4ull ) << 60 ) | ( i + 1u ); };
	for ( int i = 0; i < 40; ++i ) {
		left.add( id( i ), stamp( i ) );
		right.add( id( 39 - i ), stamp( 39 - i ) );
	}
	const auto a = left.finish( &owners ), b = right.finish();
	check( a.spare[0] == 0xaaaaaaaau && !a.spare[1], "Town mask includes a moving receiver" );
	check( a.count == 32 && a.dropped == 8 && std::memcmp( &a, &b, sizeof( a ) ) == 0,
		   "Page depends on receiver iteration" );
	for ( unsigned i = 0; i < 32; ++i ) {
		auto p = a.rows[i].centreRadiusCm.xyz;
		check( p.x == 100.f * i && owners[i] == id( i ), "Surface lost its receiver after sorting" );
		for ( auto k : { -1.f, 1.f } )
			for ( auto j : { -1.f, 1.f } )
				for ( auto h : { -1.f, 1.f } )
					check( surfaceCandidates( a, p + V3{ k, j * .3f, h } ) & ( 1u << i ),
						   "Cell boundary missed" );
	}
}
void coupling() {
	Scene w;
	Collider floor;
	floor.id = front.receiver;
	floor.material = Material::Wood;
	floor.shape = panel;
	floor.friction = substance( floor.material ).friction;
	floor.restitution = 0;
	const std::span contacts{ &floor, 1 };
	Body ball;
	ball.id = 43;
	ball.shape = { Geometry::Sphere, { 4, 4, 4 } };
	ball.positionCm = { 0, 0, 4.5f };
	ball.velocityMps = { .9f, 0, 0 };
	ball.material = Material::Glass;
	ball.friction = substance( ball.material ).friction;
	ball.densityKgM3 = substance( ball.material ).densityKgM3;
	ball.restitution = 0;
	auto solve = [&]( float wet, float x = 0 ) {
		RigidWorld world;
		ball.positionCm.x = x;
		world.add( ball );
		const auto before = w.ledger.digest();
		world.stepActive(
			contacts, earth, []( Body& ) {}, rigid::InlineBatch{},
			[&]( const rigid::CollisionSite& s ) { return sf::grip( w.ledger, s, wet, 0 ); } );
		check( world.contacts().size() == 1 && w.ledger.digest() == before, "Rigid solver mutated a coating" );
		return world;
	};
	// A resting sphere must not spend a vertical cancellation residual.
	for ( auto material : { Material::Glass, Material::Wood, Material::Limestone } ) {
		RigidWorld quiet;
		auto still = ball;
		still.material = material;
		still.densityKgM3 = substance( material ).densityKgM3;
		still.friction = substance( material ).friction;
		still.velocityMps = {};
		quiet.add( still );
		for ( int i = 0; i < 64 && quiet.needsStep(); ++i ) {
			quiet.stepActive(
				contacts, earth, []( Body& ) {}, rigid::InlineBatch{},
				[&]( const rigid::CollisionSite& s ) { return sf::grip( w.ledger, s, 0, 0 ); } );
			for ( const auto& event : quiet.contacts() ) {
				const auto s = sf::localSite( event.b, floor.material, floor.shape, event.localPointBCm );
				check( !w.apply( { s, event.dissipatedJ - event.slidingJ, event.slidingJ } ).changed,
					   "Support granted coating work" );
			}
		}
		check( !quiet.needsStep() && !w.ledger.size(), "Static support prevented sleep" );
	}
	{
		// A small real slip perpendicular to the support reaction must
		// still reach the surface. No global energy threshold can decide this.
		Scene moving;
		RigidWorld roll;
		auto movingBall = ball;
		movingBall.velocityMps = { 1.e-6f, 0, 0 };
		roll.add( movingBall );
		roll.stepActive(
			contacts, earth, []( Body& ) {}, rigid::InlineBatch{},
			[&]( const rigid::CollisionSite& s ) { return sf::grip( moving.ledger, s, 0, 0 ); } );
		check( roll.contacts().size() == 1 && roll.contacts()[0].slidingJ > 0,
			   "Local support rule erased real sliding" );
		const auto& c = roll.contacts()[0];
		const auto s = sf::localSite( c.b, floor.material, floor.shape, c.localPointBCm );
		check( moving.apply( { s, 0, .5f * c.slidingJ } ).changed && moving.sample( s ).wear > 0,
			   "Small slip failed to reach the finish" );
	}
	const auto dry = solve( 0 );
	RigidWorld control;
	control.add( ball );
	control.stepActive( contacts, earth );
	check( dry.digest() == control.digest(), "Clean dry coating changed the reference solve" );
	const auto hit = dry.contacts()[0];
	const auto site = sf::localSite( hit.b, floor.material, floor.shape, hit.localPointBCm );
	const float limit = site.areaM2() * sf::finish( site.material )->data.dustLimitKgM2;
	check( site.normal.z == 1 && hit.slidingJ > 0 && hit.slidingJ <= hit.dissipatedJ,
		   "Solver lost slip work or face" );
	check( w.apply( { site, 0, 0, limit } ).changed, "Deposit lost" );
	const auto dusty = solve( 0 ), wet = solve( 1 ), aside = solve( 0, 8 );
	const auto speed = []( const auto& world ) { return world.find( 43 )->velocityMps.x; };
	check( speed( dry ) < speed( dusty ) && speed( dusty ) < speed( wet ),
		   "Deposited material did not feed back into sliding" );
	near( speed( aside ), speed( dry ) );
	const auto r = w.apply( { site, .5f * ( hit.dissipatedJ - hit.slidingJ ), .5f * hit.slidingJ } );
	check( r.changed && r.scouredKg > 0 && w.sample( site ).wear > 0 && w.sample( site ).coverage < 1,
		   "Solver work did not scour deposited powder" );
	std::printf( "Sliding speed after contact in m/s dry %.7f, dusty %.7f, wet dusty %.7f, nearby %.7f\n",
				 speed( dry ), speed( dusty ), speed( wet ), speed( aside ) );
}

// A saturated coating can exchange old and new powder without a net
// change in local depth or held mass. The transfer still commits once.
void exchange() {
	Scene w;
	const auto& f = sf::finish( front.material )->data;
	const float cap = front.areaM2() * f.dustLimitKgM2;
	const float half = front.areaM2() * f.scourJm2 * std::log( 2.f );
	check( w.apply( { front, 0, 1000, cap } ).changed, "No saturated coating" );
	const auto hash = w.ledger.digest();
	const auto event =
		w.e.send( sf::Request{ { front, 0, half, cap } } ).run( Context<sf::Read>{ w.world, { w.ledger } } );
	check( bool( event ), "Missing exchange event" );
	const auto first = w.ledger.commit( event.value() );
	const auto repeated = w.ledger.commit( event.value() );
	check( !first.changed && first.scouredKg > 0 && first.retainedKg > 0 && hash == w.ledger.digest(),
		   "Equal transfer dirtied a surface" );
	near( first.scouredKg, first.retainedKg, 1.e-10f );
	check( repeated.status == sf::Status::Stale && !repeated.retainedKg && !repeated.scouredKg,
		   "A zero-net mass exchange was committed twice" );
}

void capacity() {
	Scene w;
	const auto cap = sf::Ledger::capacity;
	for ( unsigned i = 0; i < cap; ++i ) {
		auto s = front;
		s.receiver = cap - i;
		check( w.apply( { s, .1f } ).changed, "Premature refusal" );
	}
	auto extra = front;
	extra.receiver = cap + 1;
	auto hash = w.ledger.digest();
	auto r = w.apply( { extra, 0, 0, .000003f } );
	check( r.status == sf::Status::Full && r.rejectedKg == .000003f && hash == w.ledger.digest(),
		   "Unreported mass loss under pressure" );
	check( w.apply( { front, 0, .1f } ).changed && w.ledger.size() == cap,
		   "Existing coating blocked at capacity" );
}
} // namespace
int main() {
	dispatch();
	work();
	dust();
	anchors();
	spatial();
	capacity();
	exchange();
	coupling();
	std::printf(
		"Surface passed delivery, work, dust, grip, frame, bin and capacity checks with %zu byte ledger\n",
		sizeof( sf::Ledger ) );
}
