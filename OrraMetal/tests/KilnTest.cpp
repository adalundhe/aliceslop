// From the project root, run Saved/OrraMetal/KilnTest. Two optional
// paths name a candidate OKH1 and an unused Blender mount table.
#include "tests/KilnFixture.hpp"
#include <cstdio>
#include <filesystem>
#include <source_location>

namespace {
using namespace orra;
using namespace orra::kiln;
constexpr float dt = 1.f / 120;
void require( bool ok, std::source_location loc = std::source_location::current() ) {
	if ( !ok )
		throw std::runtime_error( "Kiln Maw regression at line " + std::to_string( loc.line() ) );
}
void reject( auto attempt ) {
	try {
		attempt();
	} catch ( const std::exception& ) {
		return;
	}
	throw std::logic_error( "Kiln Maw accepted a broken input" );
}
void negative( Mesh& mesh, const Bite& bite ) {
	const auto size = mesh.vertices.size(), length = mesh.indices.size();
	reject( [&] { append( mesh, "" ); } );
	require( mesh.vertices.size() == size && mesh.indices.size() == length );
	reject( [&] { Bite{}.bind( mesh, 0, uint32_t( length ) - 1 ); } );
	auto missing = [&]( auto drop ) {
		auto it = std::find_if( mesh.vertices.begin(), mesh.vertices.end(), drop );
		require( it != mesh.vertices.end() );
		auto old = *it;
		it->uv.y = .4f;
		reject( [&] { validate( mesh.vertices, mesh.indices ); } );
		if ( old.uv.y == 1 )
			reject( [&] { Bite{}.bind( mesh, 0, uint32_t( length ) ); } );
		*it = old;
	};
	missing( []( const Vertex& a ) { return a.uv.y == 1; } );
	auto v = mesh.vertices.front();
	auto& one = mesh.vertices.front();
	one.n.xyz = V3{};
	reject( [&] { validate( mesh.vertices, mesh.indices ); } );
	one = v;
	one.uv.z = 47;
	reject( [&] { validate( mesh.vertices, mesh.indices ); } );
	one = v;
	one.p.w = 66;
	reject( [&] { validate( mesh.vertices, mesh.indices ); } );
	one = v;
	std::swap( mesh.indices[0], mesh.indices[1] );
	reject( [&] { validate( mesh.vertices, mesh.indices ); } );
	std::swap( mesh.indices[0], mesh.indices[1] );
	Drive drive;
	tests::Arena arena;
	require( !drive.digest() );
	reject( [&] { arena.move( drive, bite, dt, -.1f, {} ); } );
	reject( [&] { arena.move( drive, bite, -dt, .6f, {} ); } );
	reject( [&] { arena.move( drive, bite, dt, .6f, Trace{ V3{ NAN, 0, 0 } } ); } );
	Trace bad{};
	bad.legs.present = true;
	reject( [&] { arena.move( drive, bite, dt, .1f, bad ); } );
	reject( [&] { arena.move( drive, Bite{}, dt, .1f, {} ); } );
	reject( [&] { joints( BodyLoad{ V4{ 0, 5.f, 0, 0 }, {} }, .5f ); } );
	reject( [&] { joints( {}, NAN ); } );
	require( !drive.digest() );
}
enum Case { Still, Withdraw, Aside, Close, TooFar, Overhead, Turn, Unregistered, Cut };
Trace target( Case sample, float t ) {
	float yaw = sample == Turn ? rest + pi : 0.f;
	float distance = sample == Close ? 320.f : sample == TooFar ? 840.f : 640.f;
	if ( sample == Withdraw )
		distance += 65 * rise( t, 1.93f, 2.18f );
	float side = sample == Aside ? 41 * rise( t, 1.327f, 1.81f ) : 0.f;
	float floor = sample == Overhead ? 87.f * rise( t, 1.544f, 2.165f ) : 0.f;
	auto aim = rotate( yaw, V3{ distance, side, floor } );
	Trace trace{ aim };
	if ( sample == Unregistered )
		return trace;
	trace.legs.present = true;
	for ( int i = 0; i < 6; i++ ) {
		constexpr float z[] = { 86, 49.3f, 10 };
		constexpr float x[] = { 0, -1.2f, .8f };
		// The actor half-turn reverses the world lateral sign.
		const auto q = V3{ x[i % 3], i < 3 ? 8.8f : -8.8f, z[i % 3] };
		trace.legs.sites[i] = aim + rotate( yaw, q );
	}
	return trace;
}
void connections( const Fingers& pose, const Ground& ground, const Fingers& old, BodyLoad load ) {
	auto joins = [&]( int a, V3 end, int b ) {
		require( simd_distance( site( pose, a, end ), site( pose, b ) ) < .001f );
	};
	joins( 0, V3{ 46, 0, 0 }, 46 );
	joins( 46, V3{ 50, 0, 0 }, 1 );
	require( simd_distance( site( pose, 1, V3{ 21, 0, 1 } ) -
								Lane( load ).forward * ( sleeve * std::max( 0.f, load.pressure.w ) ),
							site( pose, 3 ) ) < .001f );
	joins( 3, V3{ 36, 0, 0 }, 4 );
	joins( 4, V3{ 1, 0, -3 }, 5 );
	joins( 4, V3{ -4, -14, 20 }, 6 );
	joins( 1, V3{ -5, 20, 17 }, 7 );
	joins( 2, V3{ -16, 0, 5 }, 24 );
	for ( int i = 24; i < 29; i++ )
		joins( i, V3{ 18, 0, 0 }, i + 1 );
	for ( int k = 0; k < 4; k++ ) {
		const int leg = 8 + 4 * k;
		const float s = k % 2 ? 1.f : -1.f;
		bool front = k < 2;
		require( ground.misses[k] < .001f );
		joins( front ? 1 : 2, socket( k ), leg );
		joins( leg, X * ( front ? arm : thigh ), leg + 1 );
		joins( leg + 1, X * ( front ? forearm : shin ), leg + 2 );
		joins( leg + 2, X * ( front ? carpus : hock ), leg + 3 );
		joins( leg, V3{ 3.f, 9.f * s, front ? -7.f : 7.f }, 30 + 2 * k );
		joins( leg + 1, V3{ 14.f, 8.f * s, front ? -6.f : 6.f }, 31 + 2 * k );
		// A full reversal once drove the front pastern through
		// 22 degrees in a single tick to make a late landing.
		for ( int i = leg; i < leg + 4; ++i )
			require( std::abs( simd_dot( pose.link[i].rotation, old.link[i].rotation ) ) > .9862f );
		auto toe = leg + 3;
		require( ground.contact[k] == ( pose.link[toe].shift.w == 0 ) );
		if ( ground.contact[k] ) {
			auto p = site( pose, toe, -Z * shoe );
			require( std::abs( p.z ) < .001f );
			if ( old.link[toe].shift.w == 0 )
				require( simd_distance( p, site( old, toe, -Z * shoe ) ) < .001f );
		}
	}
	for ( int i = 0; i < 2; i++ ) {
		const float s = i ? 1.f : -1.f;
		joins( 2, V3{ 12.f, s * 12.f, -5.f }, 38 + 2 * i );
		joins( 1, V3{ -23.f, s * 14.f, -14.f }, 39 + 2 * i );
		joins( 4, V3{ -5, s * 14.41f, 11.8f }, 42 + 2 * i );
		joins( 5, V3{ 13.6f, s * 14.2f, -.41f }, 43 + 2 * i );
	}
	for ( int i = 0; i < charts; i++ ) {
		V4 uv{ 0, 0, float( i ), 0 };
		auto a = kilnPoint( X, uv, pose, true ), b = kilnPoint( Y, uv, pose, true ),
			 c = kilnPoint( Z, uv, pose, true );
		require( std::abs( simd_dot( simd_cross( a, b ), c ) - 1.f ) < .00001f );
		if ( i >= 30 && i < 46 && !( i % 2 ) ) {
			auto axis = simd_normalize( site( pose, i + 1 ) - site( pose, i ) );
			require( simd_distance( axis, a ) < .0001f );
		}
	}
}
void anchors( const char* path ) {
	require( !std::filesystem::exists( path ) );
	std::ofstream out( path, std::ios::binary );
	const auto f = joints( {}, 0 );
	for ( int i = 0; i < charts; i++ ) {
		const V4 key{ 0, 0, float( i ), 0 };
		for ( auto p : { kilnPoint( X, key, f, true ), kilnPoint( Y, key, f, true ),
						 kilnPoint( Z, key, f, true ), site( f, i ) } )
			out.write( reinterpret_cast<const char*>( &p ), 3 * sizeof( float ) );
	}
	out.close();
	require( out.good() );
}
struct Report {
	float firstHit = 0, returnJaw = 0;
	uint64_t sum = 0;
};
Report sample( Case which, const Mesh& mesh, const Bite& bite ) {
	Drive drive;
	tests::Arena arena;
	Report report;
	const auto start = joints( {}, 0 );
	auto old = start;
	int events = 0, vents = 0;
	bool received = false, seen = false;
	float fore = 1.e4f, aft = 1.e4f, arch = 0, coil = 0, flight = 0;
	float maxLift = 0;
	for ( int tick = 1; tick <= 480; tick++ ) {
		const float t = tick / 120.f;
		const float phase = phaseAt( t );
		const auto trace = target( which, t );
		const auto load = arena.move( drive, bite, dt, phase, trace, which == Cut && tick >= 212 );
		const auto digest = drive.digest() ^ arena.exchange.digest();
		require( digest != 0 );
		report.sum = report.sum * 1099511628211ull + digest;
		arena.move( drive, bite, 0, phase, trace );
		require( digest == ( drive.digest() ^ arena.exchange.digest() ) );
		require( arena.exchange.delivered().count == unsigned( drive.struck() && !received ) );
		if ( drive.struck() && !received ) {
			++events;
			report.firstHit = t;
		}
		received = drive.struck();
		Ground ground{};
		const auto pose = joints( load, phase, &ground );
		connections( pose, ground, old, load );
		auto proximal = site( pose, 2 ), distal = site( pose, 1 );
		auto mid = site( pose, 46 );
		if ( t < 1.52f ) {
			fore = std::min( fore, distal.z );
			aft = std::min( aft, proximal.z );
			arch = std::max( arch, mid.z - .5f * ( distal.z + proximal.z ) );
			coil = std::max( coil, simd_length( mid.xy - .5f * ( distal.xy + proximal.xy ) ) );
		}
		if ( t > lift && t < receive ) {
			flight = std::max( flight, distal.z );
			require( std::none_of( ground.contact.begin(), ground.contact.end(), []( bool c ) { return c; } ) );
		}
		if ( tick == 286 )
			report.returnJaw = site( pose, 5, V3{ 45, 0, 0 } ).z;
		auto cloud = drive.plume.field( { 640, 0, 0 }, {} );
		bool active = cloud.bounds.w > 0;
		if ( !seen && active )
			++vents;
		seen = active;
		if ( active ) {
			auto posed = site( pose, 7, V3{ 35.5f, -4.f, 14.55f } );
			require( t > .396f && t < 2.452f );
			require( !drive.plume.field( { 640, 0, 0 }, { -3200, 0, 0 } ).bounds.w );
			for ( auto q : cloud.steam )
				if ( q.w > 0 ) {
					require( q.w < 1 && q.z - kilnRadius( q.w ) > 70.f );
					require( simd_distance( cloud.bounds.xyz, q.xyz ) + kilnRadius( q.w ) <=
							 cloud.bounds.w + .001f );
					if ( q.w < .02f )
						require( simd_distance( q.xyz, V3{ 640 - posed.x, -posed.y, posed.z } ) < .01f );
				}
		}
		if ( which == Still && ( tick == 1 || tick == 164 || tick == 207 || tick == 254 || tick == 276 ||
								 tick == 286 || tick == 364 || tick == 480 ) ) {
			for ( const auto& v : mesh.vertices ) {
				auto point = kilnPoint( v.p.xyz, v.uv, pose, false );
				auto normal = kilnPoint( v.n.xyz, v.uv, pose, true );
				auto original = kilnPoint( v.p.xyz, v.uv, start, false );
				require( point.z > -.001f && std::abs( simd_length( normal ) - 1.f ) < .00002f );
				if ( v.uv.y == 0 && pose.link[int( v.uv.z )].shift.w == 0 )
					require( std::abs( point.z ) < .001f );
				if ( tick == 480 )
					require( simd_distance( original, point ) < .002f );
				maxLift = std::max( maxLift, point.z - original.z );
			}
		}
		old = pose;
	}
	require( vents == 2 && !seen );
	require( fore < 60 && aft < 70 && arch > 10 && coil > 4 && flight > 100 );
	for ( int i = 0; i < charts; i++ )
		require( simd_distance( site( old, i ), site( start, i ) ) < .002f );
	const bool hit = which == Still || which == Close || which == Turn;
	require( events == int( hit ) && drive.landed == hit && drive.missed == !hit );
	require( !hit || ( report.firstHit > 2.12f && report.firstHit <= first ) );

	if ( which == Still )
		require( maxLift > 47.f );
	return report;
}
// Project every indexed vertex of both jaws back onto the actual leg
// lines, independently of the reduced 248-site support representation.
// Removing the sleeve correction must reproduce the original overlap.
float clearance( Case which, const Mesh& mesh, const Bite& bite, float offset ) {
	std::vector<Vertex> face;
	for ( const auto& v : mesh.vertices )
		if ( v.uv.z == 4 || v.uv.z == 5 )
			face.push_back( v );
	float low = 100.f, disabled = 100.f;
	Drive drive;
	tests::Arena arena;
	for ( int tick = 1; tick <= 344; tick++ ) {
		const float t = tick / 120.f;
		auto prey = target( which, t );
		for ( auto& p : prey.legs.sites )
			p.y += offset * rise( t, 1.23f, 1.9f );
		const float phase = phaseAt( t );
		auto load = arena.move( drive, bite, dt, phase, prey );
		if ( t < 2.03f )
			continue;
		const auto pose = joints( load, phase );
		const auto travel = Lane( load ).forward * ( sleeve * std::max( 0.f, load.pressure.w ) );
		for ( int k : { 0, 1, 3, 4 } ) {
			const auto a = prey.legs.sites[k], d = prey.legs.sites[k + 1] - a;
			const auto length = simd_length_squared( d );
			auto gap = [&]( V3 q ) {
				const auto u = std::clamp( simd_dot( q, d ) / length, 0.f, 1.f );
				return simd_length( q - u * d ) - ( k % 3 ? 5.78f : 7.84f );
			};
			for ( const auto& v : face ) {
				const auto point = kilnPoint( v.p.xyz, v.uv, pose, false );
				const auto relative = point - a;
				low = std::min( low, gap( relative ) );
				if ( which == Still && offset == 0 )
					disabled = std::min( disabled, gap( relative + travel ) );
			}
		}
	}
	if ( which == Still && offset == 0 )
		require( disabled < -5.f );
	require( low >= .025f );
	return low;
}
void check( const char* path ) {
	Mesh mesh;
	append( mesh, path );
	Bite bite;
	bite.bind( mesh, 0, uint32_t( mesh.indices.size() ) );
	negative( mesh, bite );
	require( bite.fitted == 248 );
	float tight = clearance( Still, mesh, bite, 0 );
	for ( float y : { -7.f, 7.f, 12.f, 41.f } )
		tight = std::min( tight, clearance( Still, mesh, bite, y ) );
	for ( auto c : { Close, Turn } )
		tight = std::min( tight, clearance( c, mesh, bite, 0 ) );
	printf( "Kiln Maw tightest sampled clearance %.4f cm\n", tight );
	// Check the actual two ends of the spine through both support
	// transitions. A hard switch to a ballistic phase breaks this test.
	for ( float t : { lift, receive } ) {
		constexpr float delta = .0005f;
		auto a = joints( {}, phaseAt( t - delta ) );
		auto b = joints( {}, phaseAt( t ) );
		auto c = joints( {}, phaseAt( t + delta ) );
		for ( int chart : { 1, 2 } ) {
			V3 before = site( b, chart ) - site( a, chart );
			V3 after = site( c, chart ) - site( b, chart );
			require( simd_distance( before, after ) < .008f );
		}
	}
	auto live = sample( Still, mesh, bite );
	require( sample( Still, mesh, bite ).sum == live.sum );
	auto missed = sample( Withdraw, mesh, bite );
	require( missed.sum != live.sum && std::abs( missed.returnJaw - live.returnJaw ) > 2.f );
	for ( auto which : { Aside, Close, TooFar, Overhead, Turn, Unregistered, Cut } )
		sample( which, mesh, bite );
	printf( "Kiln Maw %zu vertices, %zu triangles, first contact %.4f s, jaw hit vs miss %.2f cm\n",
			mesh.vertices.size(), mesh.indices.size() / 3, live.firstHit,
			std::abs( missed.returnJaw - live.returnJaw ) );
}
} // namespace
int main( int argc, const char* argv[] ) {
	try {
		require( argc >= 1 && argc <= 3 );
		check( argc > 1 ? argv[1] : orra::kiln::source );
		if ( argc == 3 )
			anchors( argv[2] );
		return 0;
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "%s\n", e.what() );
		return 1;
	}
}
