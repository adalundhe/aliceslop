#include "Game/Characters/Nell/ActorPose.hpp"
#include "Game/Enemies/RookSurface.hpp"
#include "Game/Enemies/RookContact.hpp"
#include <cmath>
#include <cstdio>
#include <source_location>
#include <stdexcept>

namespace {
using namespace orra;
constexpr float dt = 1.f / 120.f;
void require( bool ok, std::source_location loc = std::source_location::current() ) {
	if ( !ok )
		throw std::runtime_error( "Storm Rook failed at line " + std::to_string( loc.line() ) );
}
float phase( int tick ) {
	return tick <= 408 ? .65f * float( tick ) / 408.f : .65f + .35f * float( tick - 408 ) / 216.f;
}
void damagedInput( Mesh& mesh ) {
	auto expect = [&] {
		bool rejected = false;
		try {
			rook::validate( mesh.vertices, mesh.indices );
		} catch ( const std::runtime_error& ) {
			rejected = true;
		}
		require( rejected );
	};
	auto v = mesh.vertices;
	for ( auto& a : mesh.vertices )
		if ( a.uv.z == 75 )
			a.uv.z = 74;
	expect();
	mesh.vertices = v;
	for ( auto& a : mesh.vertices )
		if ( a.uv.z == 31 && a.p.w == 58 )
			a.p.w = 55;
	expect();
	mesh.vertices = v;
	for ( auto& a : mesh.vertices )
		if ( a.uv.z == 33 && a.p.w == 57 )
			a.p.z += 3.f;
	expect();
	mesh.vertices = v;
	auto saved = mesh.indices[0];
	mesh.indices[0] = uint32_t( mesh.vertices.size() );
	expect();
	mesh.indices[0] = saved;
	bool rejected = false;
	try {
		rook::append( mesh, "Art/Anatomy/StormRook/absent-ORK1-fixture.orra" );
	} catch ( const std::runtime_error& ) {
		rejected = true;
	}
	require( rejected && mesh.vertices.size() == v.size() );
}
void contacts( bool reverse, bool sidestep, bool live = true ) {
	rook::Drive motion{};
	constexpr uint32_t id = 540032;
	impact::Exchange exchange;
	exchange.select( id );
	Receiver recipient{};
	for ( auto& m : recipient.frame )
		m = matrix_identity_float4x4;
	if ( live )
		recipient.gloves.body.put( applause::Receipt::Head, V3{ 0, 0, 155.3f }, 8.63f, anatomy::Head );
	V3 target{ 640, 0, 164 };
	int count = 0, first = -1;
	bool latched = false;
	float recoil = 0, bend = 0, extension = 0;
	uint64_t previous = 0;
	for ( int i = 1; i <= 624; ++i ) {
		if ( sidestep && i >= 215 )
			target.y = std::min( 83.f, target.y + 1.4f );
		exchange.begin( recipient, rook::turn( target - V3{ 640, 0, 164 } ), dt );
		const auto load = motion.advance( dt, phase( i ), reverse, target, false, exchange.injuries( id ), {} );
		const bool hit = rook::rake( exchange, recipient, motion, id, V3{ 640, 0, 0 } );
		require( hit == ( exchange.delivered().count == 1 ) );
		if ( hit )
			require( exchange.delivered().records[0].site.part == anatomy::Head );
		require( motion.digest() != previous );
		previous = motion.digest();
		if ( i >= 155 ) {
			require( motion.fixed );
			require( std::abs( load.pressure.x ) < .001f && std::abs( load.pressure.y - 640.f ) < .01f );
		}
		if ( motion.struck() && !latched ) {
			++count;
			first = i;
		}
		latched = motion.struck();
		bend = std::max( bend, std::abs( load.strain.x - load.strain.y ) );
		recoil = std::max( recoil, load.pressure.w );
		if ( i == 237 || i == 311 || i == 395 ) {
			const auto f = rook::joints( load, phase( i ) + float( reverse ) );
			auto dry = load;
			dry.strain = {};
			const auto unladen = rook::joints( dry, phase( i ) + float( reverse ) );
			const V3 quill{ 99, 0, 1.4f };
			extension = std::max(
				extension, simd_distance( rook::site( f, 76, quill ), rook::site( unladen, 76, quill ) ) );
		}
	}
	require( bend > .012f && extension > 1.f );
	const bool hit = live && !sidestep;
	require( motion.landed == hit && motion.missed != hit && count == int( hit ) );
	if ( hit )
		require( first >= 381 && first <= 406 && recoil > .08f );
	else
		require( recoil == 0 && first == -1 );
	require( simd_length( motion.frame.strain ) < 1.e-5f );
	const auto frozen = motion.digest();
	motion.advance( 0, 1, reverse, target, false, exchange.injuries( id ), {} );
	require( motion.digest() == frozen );
	std::printf( "Rook %s %s receiver=%d contact=%d recoil=%.3f missing load=%.3f cm\n",
				 reverse ? "second" : "first", sidestep ? "miss lane" : "held lane", live, first, recoil,
				 extension );
}
void flight( const Mesh& mesh, bool reverse ) {
	std::vector<const Vertex*> foot;
	for ( const auto& a : mesh.vertices ) {
		int k = int( a.uv.z );
		if ( ( k >= 16 && k <= 23 ) || ( k >= 32 && k <= 35 ) )
			foot.push_back( &a );
	}
	require( !foot.empty() );
	rook::Drive drive{};
	float clearance = 1.e5f, span = 0, maxMove = 0, gap = 0, high = 0;
	V3 old{};
	for ( int i = 0; i <= 624; ++i ) {
		const float t = phase( i );
		const auto load = drive.advance( i ? dt : 0.f, t, reverse, V3{ 640, 0, 164 }, false, {}, {} );
		const auto f = rook::joints( load, t + float( reverse ) );
		auto claw = rook::site( f, 33, rook::claws[2].end );
		if ( i )
			maxMove = std::max( maxMove, simd_distance( old, claw ) );
		old = claw;
		high = std::max( high, claw.z );
		span = std::max(
			span, simd_distance( rook::site( f, 56, V3{ 125, 0, 0 } ), rook::site( f, 76, V3{ 125, 0, 0 } ) ) );
		for ( int j = 0; j < 2; ++j ) {
			auto edge = [&]( int a, int b, V3 end ) {
				gap = std::max( gap, simd_distance( rook::site( f, a, end ), rook::site( f, b, V3{} ) ) );
			};
			edge( 6 + 3 * j, 7 + 3 * j, V3{ 47, 0, 0 } );
			edge( 7 + 3 * j, 8 + 3 * j, V3{ 50, 0, 0 } );
			edge( 12 + j, 14 + j, V3{ 0, 0, -29 } );
			edge( 14 + j, 16 + j, V3{ 0, 0, -37 } );
			edge( 16 + j, 18 + j, V3{ 0, 0, -26 } );
			if ( t < .255f || t > .962f ) {
				const auto seat = rook::site( f, 18 + j, V3{} );
				require( simd_distance( seat, V3{ 0, ( j ? 13.2f : -13.2f ), rook::toeHeight } ) < .005f );
			}
		}
		if ( i == 0 || i == 624 || ( t > .244f && t < .352f ) || ( t > .836f && t < .976f ) ) {
			for ( auto v : foot ) {
				const V3 p = rookPoint( v->p.xyz, v->n.xyz, v->uv, f, false );
				if ( std::abs( p.y ) < 42.f )
					clearance =
						std::min( clearance, std::hypot( p.x, p.z - rook::barHeight ) - rook::barRadius );
			}
		}
	}
	std::printf( "Rook %d clearance=%.5f max step=%.3f span=%.2f high=%.2f gap=%.6f cm\n", reverse, clearance,
				 maxMove, span, high, gap );
	require( clearance >= -.001f && clearance < .06f && maxMove < 17.f && span > 445.f && high > 244.f &&
			 gap < .006f );
}
void lossAndAnswer() {
	Procession sim;
	sim.load();
	const Receiver target{ V3{ 0, 0, 164 }, {}, 0 };
	sim.review( 31 );
	for ( int k = 0; k < 313; ++k )
		sim.step( dt, {}, target );
	const float before = sim.visible.front().phase;
	require( before > .44f && before < .56f );
	sim.step( dt, V3{ -441, 0, 0 }, target );
	require( sim.current() < 0 && sim.visible.size() == 1 && sim.visible.front().phase > before );
	float old = sim.visible.front().phase;
	int release = 0;
	while ( old > 0 ) {
		require( ++release < 400 );
		sim.step( dt, {}, target );
		const auto t = sim.visible.front().phase;
		require( t > old || t == 0 );
		require( !sim.Snapshot().eligible && !sim.struckPlayer() );
		old = t;
	}
	sim.review( 31 );
	for ( int side : { 1, -1 } ) {
		V3 p{ 0, 64.f * side, 0 };
		int wait = 0;
		do {
			sim.step( dt, p, target );
			require( ++wait < 645 && sim.current() == 31 );
		} while ( !sim.Snapshot().eligible );
		require( wait >= 407 && sim.interact( p ) );
	}
	require( sim.current() < 0 && sim.afterimage() );
	float t = sim.afterimage()->actor.phase;
	for ( int frame = 1; frame <= Procession::dismissalTicks; ++frame ) {
		sim.step( dt, {}, target );
		require( !sim.struckPlayer() && !sim.Snapshot().eligible );
		if ( auto a = sim.afterimage() ) {
			require( a->actor.action == 31 && a->actor.phase >= t );
			t = a->actor.phase;
		}
	}
	require( !sim.afterimage() && t > 1.98f && sim.victories() == 1 );
}
} // namespace
int main() {
	using namespace orra;
	try {
		Mesh mesh;
		rook::append( mesh );
		damagedInput( mesh );
		for ( bool reverse : { false, true } ) {
			flight( mesh, reverse );
			contacts( reverse, false );
			contacts( reverse, true );
			contacts( reverse, false, false );
		}
		lossAndAnswer();
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "%s\n", e.what() );
		return 1;
	}
}
