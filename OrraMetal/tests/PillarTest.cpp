// Exercise both outcomes on the same indexed surface used by the street.
// TissueTest checks submitted Metal vertices and retained normals separately.
#include "Game/Characters/Nell/ActorPose.hpp"
#include "Game/Enemies/PillarSurface.hpp"
#include "Game/Enemies/PillarContact.hpp"
#include <array>
#include <cstdio>
#include <limits>
#include <source_location>
using namespace orra;
namespace {
constexpr float dt = 1.f / 120.f;
constexpr int ticks = 672;
static_assert( pillar::period * 120.f == ticks );
void require( bool ok, const std::source_location& at = std::source_location::current() ) {
	if ( !ok )
		throw std::runtime_error( "Broken Pillar failed line " + std::to_string( at.line() ) );
}
template <class F> void rejected( F test ) {
	try {
		test();
	} catch ( const std::exception& ) {
		return;
	}
	throw std::logic_error( "Accepted a broken effigy" );
}
void absence( const Mesh& model ) {
	auto bad = model;
	const auto verify = [&] { pillar::verify( bad.vertices, bad.indices ); };
	const auto cut = [&]( int id, int kind ) {
		auto& ix = bad.indices;
		ix.clear();
		for ( size_t i = 0; i < model.indices.size(); i += 3 ) {
			const auto uv = model.vertices[model.indices[i]].uv;
			if ( uv.w == id && uv.x == kind )
				continue;
			ix.insert( ix.end(), model.indices.begin() + i, model.indices.begin() + i + 3 );
		}
	};
	for ( const auto& pair : std::array<std::array<int, 2>, 6>{
			  { { 30, 7 }, { 30, 8 }, { 3, 2 }, { 26, 10 }, { 28, 5 }, { 5, 10 } } } ) {
		cut( pair[0], pair[1] );
		rejected( verify );
	}
	pillar::Face absent;
	rejected( [&] { absent.bind( bad, 0, uint32_t( bad.indices.size() ) ); } );
	bad.indices = model.indices;
	bad.indices[1] = uint32_t( model.vertices.size() );
	rejected( verify );
	bad.indices[1] = model.indices[1];
	bad.vertices[0].n.x = std::numeric_limits<float>::quiet_NaN();
	rejected( verify );
	bad.vertices[0] = model.vertices[0];
	bad.vertices[0].p.w = 67;
	rejected( verify );
	rejected( [&] { pillar::append( bad, "Art/Anatomy/Pillar/__missing__.orra" ); } );
	require( bad.indices.size() == model.indices.size() && bad.vertices.size() == model.vertices.size() );
	rejected( [] { pillar::joints( {}, -.4f ); } );
	rejected( [] {
		BodyLoad bad{};
		bad.strain.z = 2;
		pillar::joints( bad, .5f );
	} );
}
struct ContactSites {
	std::vector<Vertex> sample;
	explicit ContactSites( const Mesh& mesh ) {
		for ( const auto& v : mesh.vertices )
			if ( v.uv.x == 5 || ( v.uv.x == 10 && ( v.uv.w == 9 || v.uv.w == 26 ) ) )
				sample.push_back( v );
		require( sample.size() > 200 );
	}
	float floor( const Fingers& pose, float t ) const {
		float ground = 1.e6f, palm = ground, knee = ground;
		for ( const auto& v : sample ) {
			const auto z = pillarPoint( v.p.xyz, v.uv, pose, false ).z;
			require( std::isfinite( z ) && z >= -.005f );
			if ( v.uv.w == 9 )
				palm = std::min( palm, z );
			else if ( v.uv.w == 26 )
				knee = std::min( knee, z );
			else
				ground = std::min( ground, z );
		}
		require( std::abs( ground ) < .005f );
		if ( t == 0 || t == 1 )
			require( std::abs( knee ) < .005f );
		return palm;
	}
};
void chains( const Fingers& pose, float t ) {
	// Keep the nearest gauntlet outside the sliding knee and the thigh.
	const auto gap = []( V3 point, V3 a, V3 b ) {
		const auto line = b - a;
		const float f = std::clamp( simd_dot( point - a, line ) / simd_length_squared( line ), 0.f, 1.f );
		return simd_distance( point, a + line * f );
	};
	const auto& near = pose.pad[0];
	require( gap( near.up.xyz, near.front.xyz, near.side.xyz ) > 27.f );
	require( gap( near.front.xyz, near.up.xyz, pose.link[19].shift.xyz ) > 27.f );
	for ( int side = 0; side < 2; side++ ) {
		const int leg = 19 + side * 3;
		const auto ankle = pose.link[leg + 2];
		const auto knee = pose.pad[side].up.xyz;
		const auto& p = pose.pad[side];
		const auto anchor = moveLink( V3{ 16, 0, -14 }, ankle, false );
		require( simd_distance( anchor, pillar::step( t, side ).ball ) < .001f );
		require( simd_distance( anchor, pose.link[27 + side].shift.xyz ) < .001f );
		require( std::abs( simd_distance( ankle.shift.xyz, knee ) - 78 ) < .001f );
		require( std::abs( simd_distance( pose.link[leg].shift.xyz, knee ) - 78 ) < .001f );
		require( simd_distance( knee, pose.link[25 + side].shift.xyz ) < 5.f );
		require( std::abs( simd_distance( p.side.xyz, p.front.xyz ) - 73 ) < .001f );
		require( std::abs( simd_distance( p.side.xyz, p.centre.xyz ) - 77 ) < .001f );
	}
}
void checkFrame( const Mesh& mesh, const Fingers& pose ) {
	float floor = 1.e6f;
	for ( const auto& v : mesh.vertices ) {
		auto p = pillarPoint( v.p.xyz, v.uv, pose, false );
		auto n = pillarPoint( v.n.xyz, v.uv, pose, true );
		require( std::isfinite( simd_length_squared( p ) ) &&
				 std::abs( simd_length_squared( n ) - 1 ) < .001f );
		floor = std::min( floor, p.z );
	}
	require( std::abs( floor ) < .005f );
}
Receiver target() {
	Receiver r{};
	for ( auto& bone : r.frame )
		bone = matrix_identity_float4x4;
	r.gloves.body.put( applause::Receipt::Head, V3{ 8, 0, 139 }, 11.f, anatomy::Head );
	return r;
}
struct StreetPair {
	pillar::Drive body;
	pillar::Ruins ruins;
	impact::Exchange exchange;
	Actor actor{};
	Receiver recipient = target();
	StreetPair() {
		actor.instance = 240013;
		actor.action = 2;
		actor.pos = V3{ 640, 0, 0 };
		exchange.select( actor.instance );
	}
	BodyLoad advance( float seconds, float t, const pillar::Face& patch, float side ) {
		actor.phase = t;
		exchange.begin( recipient, V3{ 0, side, 0 }, seconds );
		ruins.advance( seconds, patch.support(), exchange );
		actor.load = body.advance( seconds, t, exchange.injuries( actor.instance ), {},
								   ruins.pose( actor.instance ), false );
		if ( seconds > 0 )
			patch.deliver( exchange, recipient, body, actor, ruins, false );
		return actor.load;
	}
};
void call( const Mesh& model, const ContactSites& sites, const pillar::Face& patch, float side ) {
	StreetPair live, twin;
	int struck = -1, received = 0;
	float seated = 0, split = 0, tension = 0, lift = 0, clear = 1.e6f;
	Fingers previous{};
	const auto rest = pillar::joints( {}, 0 );
	for ( int i = 0; i <= ticks; i++ ) {
		float t = float( i ) / ticks;
		const float seconds = i ? dt : 0;
		auto a = live.advance( seconds, t, patch, side );
		twin.advance( seconds, t, patch, side );
		require( twin.body.digest() == live.body.digest() && twin.exchange.digest() == live.exchange.digest() );
		auto pose = pillar::joints( a, t );
		require( live.body.live() == ( i > 0 ) );
		if ( live.body.touching() ) {
			if ( struck < 0 ) {
				struck = i;
				require( live.exchange.delivered().count == 1 && live.exchange.returns().empty() );
				const auto& event = live.exchange.delivered().records[0];
				require( event.site.part == anatomy::Head && event.shape.object == impact::Object::Steel &&
						 event.valid() );
				require( a.pressure.x == t );
			}
			++received;
		}
		chains( pose, t );
		float palm = sites.floor( pose, t );
		if ( i % 32 == 0 || i == struck || i == 437 || i == 455 )
			checkFrame( model, pose );
		if ( i >= 440 && i <= 469 ) {
			if ( side != 0 ) {
				require( std::abs( palm ) < .005f );
				require( simd_distance( pose.pad[0].front.xyz, V3{ 600, -77, 8 } ) < .005f );
			} else
				clear = std::min( clear, palm );
		}
		if ( i ) {
			for ( int id = 0; id < 30; id++ ) {
				auto& link = pose.link[id];
				require( simd_distance( link.shift.xyz, previous.link[id].shift.xyz ) < 13.f );
				require( std::abs( simd_dot( link.rotation, previous.link[id].rotation ) ) > .993f );
				if ( i == ticks ) {
					require( simd_distance( link.shift.xyz, rest.link[id].shift.xyz ) < .001f );
					require( std::abs( simd_dot( link.rotation, rest.link[id].rotation ) ) > .99999f );
				}
			}
		}
		seated = std::max( seated, a.pressure.y );
		split = std::max( split, std::abs( a.strain.y - a.strain.x ) );
		tension = std::max( tension, a.strain.z );
		auto point = [&]( const Fingers& f ) {
			return pillarPoint( V3{ 0, 0, 32 }, V4{ 6, .5f, 0, 30 }, f, false );
		};
		auto slack = pose;
		slack.sheet[1].w = 0;
		lift = std::max( lift, simd_distance( point( pose ), point( slack ) ) );
		previous = pose;
	}
	require( split > .005f && tension > .00001f && lift > 1 );
	if ( side == 0 ) {
		require( struck >= 419 && struck <= 433 && received > 0 && received < 29 && clear > 9 &&
				 seated > .56f );
	} else
		require( struck < 0 && !received && seated > .15f );
	live.advance( dt, .001f, patch, side );
	require( !live.body.struck() && !live.body.touching() );
	printf( "Pillar y %+.1f cm, contact tick %d, cup %.2f, web %.2f cm, differential %.3f cm, thread %.5f\n",
			side, struck, seated, lift, split, tension );
}
void leaveAisle( Procession& game, int tick ) {
	game.review( 2 );
	game.step( 0, {} );
	for ( int i = 0; i < tick; i++ )
		game.step( dt, {} );
	const float last = game.visible.front().phase;
	game.step( dt, V3{ -395, 0, 0 } );
	require( game.current() < 0 && game.visible.size() == 1 && !game.struckPlayer() );
	const bool committed = tick > 116;
	float t = game.visible.front().phase;
	require( committed ? t > last : t < last );
	// Return immediately. A missed finishing step must not produce a hit.
	for ( int i = 0; i < ticks && t > 0; i++ ) {
		game.step( dt, {} );
		require( game.current() == 2 && !game.struckPlayer() && !game.Snapshot().eligible );
		float next = game.visible.front().phase;
		if ( next > 0 ) {
			require( committed ? next > t : next < t );
			require( std::abs( next - t ) < .002f );
		}
		t = next;
	}
	require( t == 0 );
}
void street() {
	Procession game;
	game.load();
	for ( int k : { 76, 242, 404, 430, 493 } )
		leaveAisle( game, k );
	game.review( 2 );
	game.step( 0, {} );
	require( game.reviewFrames( 2 ) == 337 && game.current() == 2 && game.visible.size() == 1 );
	bool struck = false;
	const auto body = target();
	int count = 0;
	float expected = 0;
	for ( int i = 0; i < 466; i++ ) {
		game.step( dt, {}, body );
		expected = std::max( 0.f, expected - .055f * dt );
		struck |= game.struckPlayer();
		for ( const auto& h : game.incoming() ) {
			auto r = impact::evaluate( h, anatomy::tissue( h.site.part ) );
			++count;
			expected += .34f * r.body;
			require( h.site.part == anatomy::Head && r.body > .30f && r.local > .1f );
			printf( "Pillar arrival %d impulse %.5f local %.5f body %.5f pressure %.5f\n", i + 1,
					r.transfer.normalNs, r.local, r.body, game.dread() );
		}
	}
	printf( "Pillar settle %d %d %.5f\n", struck, game.struckPlayer(), game.dread() );
	require( struck && !game.struckPlayer() && game.motionDigest() && count == 1 &&
			 std::abs( game.dread() - expected ) < .00001f );
	game.review( 2 );
	// The encounter serial survives review. Expiry must restore this
	// idle motion digest without reusing a contact identity.
	const auto idle = game.motionDigest();
	game.step( 0, {} );
	V3 p{};
	for ( int i = 0; i < 452; i++ ) {
		p.y = std::min( 79.f, p.y + .62f );
		game.step( dt, p );
		require( !game.struckPlayer() );
	}
	require( game.interact( p ) && game.motionDigest() == idle && game.dismissalDigest() && game.afterimage() );
	auto initial = game.dismissalDigest();
	game.step( dt, p );
	require( game.afterimage() && game.dismissalDigest() != initial && game.visible.empty() &&
			 game.current() < 0 );
	for ( int i = 1; i < Procession::dismissalTicks; i++ )
		game.step( dt, p );
	require( !game.afterimage() && !game.dismissalDigest() && game.CampaignVictories().none() );
}
} // namespace
int main() {
	try {
		Mesh model;
		makeMourner( 2, model );
		pillar::verify( model.vertices, model.indices );
		absence( model );
		pillar::Face patch;
		patch.bind( model, 0, uint32_t( model.indices.size() ) );
		const ContactSites support( model );
		for ( float y : { 0.f, -56.1f, 56.1f } )
			call( model, support, patch, y );
		street();
	} catch ( const std::exception& ex ) {
		fprintf( stderr, "%s\n", ex.what() );
		return 1;
	}
}
