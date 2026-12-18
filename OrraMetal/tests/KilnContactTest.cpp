#include "tests/KilnFixture.hpp"
#include <cstdio>
#include <source_location>
namespace {
using namespace orra;
using namespace orra::kiln;
using tests::actor;
constexpr float dt = tests::step;
void require( bool ok, std::source_location loc = std::source_location::current() ) {
	if ( !ok )
		throw std::runtime_error( "Kiln Maw contact regression at line " + std::to_string( loc.line() ) );
}
void reject( auto attempt ) {
	try {
		attempt();
	} catch ( const std::exception& ) {
		return;
	}
	throw std::logic_error( "Kiln Maw accepted incomplete contact geometry" );
}

void surfaces( Mesh& mesh, const Bite& b ) {
	// A nonzero append offset is necessary. All mounts refer to actual
	// indexed vertices, never to a local id from an earlier creature.
	for ( const auto& w : b.sites ) {
		const auto& v = mesh.vertices.at( w.index );
		require( w.index > 0 && simd_all( v.p.xyz == w.source.bindCm ) &&
				 simd_all( v.n.xyz == w.source.facing ) && simd_all( v.uv == w.uv ) &&
				 kilnSite( v.uv ) == w.source.part );
	}
	for ( int k = 0; k < b.fitted; k++ ) {
		const auto& w = b.cast( k + Bite::features );
		const auto& v = mesh.vertices.at( w.index );
		require( w.index > 0 && simd_all( v.p.xyz == b.guards[k].point ) &&
				 simd_all( v.p.xyz == w.source.bindCm ) && simd_all( v.n.xyz == w.source.facing ) &&
				 simd_all( v.uv == w.uv ) && kilnSite( v.uv ) == w.source.part );
	}
	auto& marker = mesh.vertices.at( b.sites[3].index );
	marker.uv.y = .45f;
	reject( [&] { Bite{}.bind( mesh, 3, uint32_t( mesh.indices.size() - 3 ) ); } );
	marker.uv.y = 1;
	auto raw = tests::receive();
	raw.gloves.body.put( applause::Receipt::Legs, {}, 6.f, anatomy::ThighL );
	reject( [&] { pivots( raw.gloves.body ); } );
	reject( [&] {
		BodyLoad load{};
		load.loss.y = 1.f;
		joints( load, .5f );
	} );
	const auto intact = joints( {}, .59f );
	BodyLoad load{};
	load.loss.x = load.loss.y = 1.f;
	const auto damaged = joints( load, .59f );
	unsigned caps = 0, moved = 0;
	std::array<V3, 15> cap{};
	for ( size_t i = 3; i < mesh.indices.size(); i += 3 ) {
		const auto& a = mesh.vertices.at( mesh.indices[i] );
		if ( a.uv.x != 9 )
			continue;
		const int slice = kilnSlice( a.uv );
		const auto slot = kilnSite( a.uv );
		const float before = kilnRetainedCm( a.uv, intact );
		const float after = kilnRetainedCm( a.uv, damaged );
		require( ( before > 0 ) == ( slice != 2 ) );
		require( ( after > 0 ) == ( slot == 0 ? slice != 1 : slice != 2 ) );
		for ( size_t j = i + 1; j < i + 3; ++j ) {
			const auto& v = mesh.vertices[mesh.indices[j]];
			require( kilnRetainedCm( v.uv, damaged ) == after && kilnSite( v.uv ) == slot );
		}
		if ( before != after )
			++moved;
		if ( !slot && slice == 2 )
			cap.at( caps++ ) = a.p.xyz;
	}
	require( caps == cap.size() && moved > caps );
	for ( auto p : cap ) {
		// Exact shared edge between the surviving and broken surfaces.
		unsigned sides = 0;
		for ( const auto& v : mesh.vertices )
			if ( v.uv.x == 9 && !kilnSite( v.uv ) && simd_all( v.p.xyz == p ) )
				sides |= 1u << kilnSlice( v.uv );
		require( sides == 7 );
	}
	require( !b.sites[0].armed( damaged ) && b.sites[1].armed( damaged ) );
}

enum class Variant { Straight, Turn, WrongActor, Leave, Skip, Late, Dodge };
struct Trial {
	Drive d{};
	tests::Arena arena{};
	V3 player{};
	Receiver r{};
	V3 trajectory[5]{}, target[5]{};
	float phase = 0;
	unsigned frame = 0;
	bool returnedVapour = false;
	Trial( const Bite& b, unsigned probe, uint8_t part, Variant mode, bool wet = false ) {
		const auto& w = b.sites[probe];
		frame = w.paw() ? 237 : 245;
		arena.root = { 1875, -732, 3 };
		player = arena.root - X * 640.f;
		auto& x = arena.exchange;
		if ( wet ) {
			weather::Exposure rain{};
			rain.rain = 1;
			rain.windMps = { 1.9f, -2.7f, 0 };
			arena.coat.advance( rain, .8f, .3f );
			require( arena.coat.water > .5f );
		}
		for ( unsigned k = 1; k <= frame - 5; ++k )
			arena.move( d, b, dt, phaseAt( k / 120.f ), Trace{ X * 640.f } );
		// Position the moving receiving station across a real, unimpeded
		// point trajectory. Neither the animation nor the hit is injected.
		auto ahead = d;
		auto study = arena;
		for ( int i = 0; i < 5; ++i ) {
			const float t = phaseAt( ( frame - 4 + i ) / 120.f );
			auto pose = study.move( ahead, b, dt, t, Trace{ X * 640.f } );
			trajectory[i] = arena.root + halfTurn * w.posed( joints( pose, t ) );
		}
		const auto delta = trajectory[4] - trajectory[3];
		for ( int i = 0; i < 5; ++i ) {
			r = tests::receive();
			r.parryTarget = mode == Variant::Straight ? 0 : mode == Variant::WrongActor ? actor + 1 : actor;
			target[i] = .5f * ( trajectory[3] + trajectory[4] ) + .89f * delta * ( 3.5f - i );
			if ( part == anatomy::Carried )
				target[i] += simd_normalize( simd_cross( delta, Z ) ) * .18f;
			if ( mode == Variant::Dodge )
				target[i] += 81.f * Y;
			if ( mode != Variant::Late || i == 4 )
				r.gloves.body.put( part == anatomy::Carried ? applause::Receipt::Edging
															: applause::Receipt::Free,
								   target[i] - player, .4f, part );
			float elapsed = mode == Variant::Skip && i == 4 ? 2 * dt : dt;
			x.begin( r, player, elapsed );
			x.select( actor );
			phase = phaseAt( ( frame - 4 + i ) / 120.f );
			d.advance( elapsed, phase, player, mode == Variant::Leave && i == 4, b,
					   { x, r, actor, arena.root, arena.coat } );
			if ( i != 4 )
				require( x.returns().empty() && !x.delivered().count && !d.landed );
		}
		const auto unchanged = d.digest() ^ x.digest();
		d.advance( 0, phase, player, false, b, { x, r, actor, arena.root, arena.coat } );
		require( unchanged == ( d.digest() ^ x.digest() ) );
		for ( const auto& p : d.plume.drops )
			if ( p.age == .001f ) {
				require( !x.returns().empty() &&
						 simd_distance( arena.root + halfTurn * p.centre,
										x.returns().begin()->hit.contact.pointCm ) < .001f );
				returnedVapour = true;
			}
	}
	void settle( const Bite& b ) {
		auto& x = arena.exchange;
		for ( unsigned k = frame + 1; k <= 480; ++k ) {
			x.begin( r, player, dt );
			x.select( actor );
			d.advance( dt, phaseAt( k / 120.f ), player, false, b, { x, r, actor, arena.root, arena.coat } );
			require( x.returns().empty() && !x.delivered().count );
		}
		const auto parkedLoad = parked( x.injuries( actor ) );
		require( simd_all( d.load.impairment == parkedLoad.impairment ) &&
				 simd_all( d.load.loss == parkedLoad.loss ) );
		const auto a = joints( parkedLoad, 0 ), z = joints( d.load, 1 );
		for ( int i = 0; i < charts; ++i )
			require( simd_distance( site( a, i ), site( z, i ) ) < .002f );
	}
};

void pair( const Trial& trial, const impact::Hit& h, const Witness& w ) {
	const auto& p = trial.trajectory;
	const auto& r = trial.target;
	const V3 a = p[2] - r[2], b = p[3] - r[3], c = p[4] - r[4];
	const auto velocity = ( c - b ) * ( .01f / dt );
	const auto acceleration = ( ( c - b ) - ( b - a ) ) * ( .01f / ( dt * dt ) );
	const auto expected = ( simd_length( b ) - .4f - w.radius() ) / simd_length( c - b );
	require( h.valid() && simd_distance( velocity, h.contact.velocityMps ) < .002f &&
			 simd_distance( acceleration, h.contact.accelerationMps2 ) < .19f );
	require( expected > 0 && expected < 1 && std::abs( h.contact.fraction - expected ) < .0002f );
}
void response( const Bite& b ) {
	Trial blocked( b, 0, anatomy::ForearmL, Variant::Turn );
	const auto& flesh = blocked.arena.exchange;
	require( blocked.d.landed && blocked.d.struck() && !blocked.returnedVapour );
	require( flesh.delivered().count == 1 && flesh.returns().empty() );
	const auto& h = flesh.delivered().records[0];
	require( h.site.part == anatomy::ForearmL && h.shape.action == impact::Action::Pierce &&
			 h.shape.object == impact::Object::Porcelain );
	pair( blocked, h, b.sites[0] );
	blocked.settle( b );
	for ( auto mode : { Variant::Leave, Variant::Skip, Variant::Late, Variant::Dodge } ) {
		Trial miss( b, 0, anatomy::Carried, mode );
		require( !miss.d.landed && !miss.arena.exchange.delivered().count &&
				 miss.arena.exchange.returns().empty() );
	}
	for ( auto mode : { Variant::Straight, Variant::WrongActor } ) {
		Trial touch( b, 19, anatomy::Carried, mode );
		const auto& x = touch.arena.exchange;
		require( x.delivered().count == 1 && x.returns().size() == 1 && touch.d.struck() );
		const auto& h = x.delivered().records[0];
		const auto& e = *x.returns().begin();
		require( h.shape.action == impact::Action::Sweep && e.hit.shape.action == impact::Action::Graze &&
				 h.serial == e.hit.serial && e.hit.site.part == Mandible );
		require( simd_all( e.hit.contact.normal == -h.contact.normal ) &&
				 simd_all( e.hit.contact.velocityMps == -h.contact.velocityMps ) );
	}
	for ( unsigned i : { 0, 9, 12, 19, 30 } ) {
		const auto& w = b.sites[i];
		Trial turn( b, i, anatomy::Carried, Variant::Turn );
		const auto& x = turn.arena.exchange;
		require( x.returns().size() == 1 && !x.delivered().count && turn.d.landed && !turn.d.struck() );
		const auto& e = *x.returns().begin();
		const auto slot = e.hit.site.part;
		require( slot == w.source.part && e.turned() && e.hit.recipient == actor && !turn.returnedVapour );
		require( simd_all( e.hit.site.bindCm == w.source.bindCm ) &&
				 simd_all( e.hit.site.facing == w.source.facing ) );
		const auto posed = joints( turn.d.load, turn.phase );
		const auto contact = e.hit.contact;
		const auto tangent =
			contact.velocityMps - contact.normal * simd_dot( contact.normal, contact.velocityMps );
		require( simd_length( tangent ) > .1f );
		const auto again = halfTurn * kilnPoint( e.hit.slideInBind, w.uv, posed, true );
		require( simd_distance( again, tangent ) < .009f );
		const auto& injury = x.injuries( actor );
		require( !x.injuries( actor + 1 ).active() && injury.part( slot ).integrityLoss > 0 );
		const auto& mark = injury.marks().front();
		require( mark.active() && mark.site.part == slot && mark.material == w.material().surface );
		require( e.response.debris == ( w.tooth() ? impact::Debris::Chip : impact::Debris::Spark ) );
		require( e.separated == w.tooth() );
		if ( w.tooth() ) {
			require( injury.detached() == ( 1u << slot ) && injury.disabled() == injury.detached() );
			require( !w.armed( joints( turn.d.load, turn.phase ) ) );
		}
		const auto jaw = turn.d.swing.speed;
		if ( w.paw() )
			require( e.disabled && !jaw && turn.d.legs[1].plunger.speed < turn.d.legs[0].plunger.speed );
		else
			require( std::abs( jaw ) > .01f );
		turn.settle( b );
		const auto parkedLoad = parked( injury );
		require( parkedLoad.loss.w > 0 && simd_length( parkedLoad.impairment ) > 0 );
		if ( w.tooth() )
			require( !w.armed( joints( parkedLoad, 0 ) ) );
		if ( w.paw() )
			require( parkedLoad.impairment.w > 0 && parkedLoad.impairment.z == 0 );
	}
	Trial dry( b, 19, anatomy::Carried, Variant::Turn );
	Trial wet( b, 19, anatomy::Carried, Variant::Turn, true );
	Trial clay( b, 0, anatomy::Carried, Variant::Turn, true );
	require( !dry.returnedVapour && wet.returnedVapour && !clay.returnedVapour );
	require( wet.d.heat < dry.d.heat && wet.d.digest() != dry.d.digest() );
	Trial replay( b, 19, anatomy::Carried, Variant::Turn, true );
	require( wet.d.digest() == replay.d.digest() &&
			 wet.arena.exchange.digest() == replay.arena.exchange.digest() );
}
} // namespace

int main( int argc, const char* argv[] ) {
	try {
		require( argc <= 2 );
		Mesh mesh;
		mesh.vertices.resize( 1 );
		mesh.indices.resize( 3 );
		append( mesh, argc == 2 ? argv[1] : source );
		Bite b;
		b.bind( mesh, 3, uint32_t( mesh.indices.size() - 3 ) );
		surfaces( mesh, b );
		response( b );
		puts( "Kiln Maw indexed contacts, returns, fracture seams, persistent damage, weather and omissions "
			  "passed" );
		return 0;
	} catch ( const std::exception& error ) {
		fprintf( stderr, "%s\n", error.what() );
		return 1;
	}
}
