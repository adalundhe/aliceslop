// The separating axes and articulated envelope checks follow HabitatTest.
// Street birds have the larger 290 cm flight clearance.
#include "Game/Wildlife/DovePose.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace orra;
using namespace orra::doves;
namespace {
bool intersects( V3 a, V3 b, V3 c, V3 low, V3 high ) {
	if ( !simd_all( simd_max( a, simd_max( b, c ) ) >= low ) ||
		 !simd_all( simd_min( a, simd_min( b, c ) ) <= high ) )
		return false;
	const V3 centre = ( low + high ) * .5f, half = ( high - low ) * .5f;
	auto outside = [&]( V3 n ) {
		const float u = simd_dot( a - centre, n ), v = simd_dot( b - centre, n ), w = simd_dot( c - centre, n );
		const float r = simd_dot( half, simd_abs( n ) );
		return std::min( { u, v, w } ) > r || std::max( { u, v, w } ) < -r;
	};
	if ( outside( simd_cross( b - a, c - a ) ) )
		return false;
	for ( V3 e : { b - a, c - b, a - c } )
		for ( V3 axis : { V3{ 1, 0, 0 }, V3{ 0, 1, 0 }, V3{ 0, 0, 1 } } )
			if ( outside( simd_cross( e, axis ) ) )
				return false;
	return true;
}
void inspect( const Dove& b, const Mesh& mesh, size_t split ) {
	const auto pose = doves::Pose::at( b, b.site[West] );
	auto model = pose.model;
	for ( int i = 0; i < 3; ++i )
		model.columns[i] *= 1.04f;
	std::array<M4, 8> link{};
	for ( size_t i = 0; i < link.size(); ++i )
		link[i] = simd_mul( model, pose.link[i] );
	const V2 far = ( b.site[East] - b.site[West] ).xy + 72.f;
	float toe = 1000.f;
	for ( size_t i = 0; i < mesh.vertices.size(); ++i ) {
		const auto& v = mesh.vertices[i];
		const unsigned joint = unsigned( v.uv.w ) - 1 + ( i >= split ? 4 : 0 );
		const V3 p = simd_mul( link.at( joint ), simd_make_float4( v.p.xyz, 1 ) ).xyz;
		assert( simd_all( p.xy >= -72.f ) && simd_all( p.xy <= far ) );
		assert( p.z >= -.02f && p.z <= 290.f );
		if ( joint == 2 )
			toe = std::min( toe, p.z );
	}
	if ( b.altitude() == 0 )
		assert( std::abs( toe ) < .07f );
}

constexpr double dt = 1. / SimulationHz;
const auto& species = resources::Bird::RockDove.data;

// Exercise both street crossings at both detailed ranges. Query actual
// coverage after commit. The second street is a structural control only.
void crossings( City& city ) {
	std::array<Dove, 2> first{};
	unsigned masks[2]{};
	for ( int pass = 0; pass < 2; ++pass ) {
		struct Face {
			int parcel;
			size_t index;
			V3 a, b, c;
		};
		std::vector<Face> candidates;
		city.stream( V3{ pass * 10000.f, 0, 0 }, [&]( const City::Parcel& page, const Mesh& mesh ) {
			if ( page.x < 0 || page.x > 1 || page.y < -1 || page.y > 0 || page.lod > 1 )
				return;
			if ( page.y == 0 )
				masks[page.x] |= 1u << page.lod;
			const V3 base{ page.x * City::block, 0, 0 };
			const V3 low = base + V3{ 2128, 52, .15f }, high = base + V3{ 3742, 214, 290 };
			auto p = [&]( size_t i ) -> V3 {
				return page.origin + mesh.vertices.at( mesh.indices.at( i ) ).p.xyz;
			};
			for ( size_t i = 0; i < mesh.indices.size(); i += 3 )
				if ( intersects( p( i ), p( i + 1 ), p( i + 2 ), low, high ) )
					candidates.push_back( { page.x, i / 3, p( i ), p( i + 1 ), p( i + 2 ) } );
		} );
		for ( int x = 0; x < 2; ++x ) {
			Dove b{};
			Habitat::layout( b, x, 0, 1 );
			assert( Habitat::crossing( city, b, x, 0, 1 ) );
			assert( b.cover[West] && !b.cover[Grain] && !b.cover[East] );
			const float leg = b.site[Grain].x - b.site[West].x;
			assert( leg >= 455 && leg <= 485 && b.site[East].x - b.site[Grain].x == leg );
			for ( unsigned k = West; k <= East; ++k ) {
				assert( b.cover[k] == city.climate( b.site[k] ).sheltered );
				if ( pass )
					assert( simd_all( first[x].site[k] == b.site[k] ) );
			}
			first[x] = b;
			const V3 low = b.site[West] + V3{ -72, -72, .15f }, high = b.site[East] + V3{ 72, 72, 290 };
			assert( low.y >= 52.f && high.y <= 214.f );
			for ( const auto& f : candidates )
				if ( intersects( f.a, f.b, f.c, low, high ) ) {
					std::fprintf( stderr, "Crossing %d hit page X %d triangle %zu\n", x, f.parcel, f.index );
					assert( false );
				}
			std::printf( "Crossing %d pass %d roof %.0f food %.0f landing %.0f Y %.0f cm\n", x, pass,
						 b.site[West].x, b.site[Grain].x, b.site[East].x, b.site[West].y );
		}
	}
	assert( masks[0] == 3 && masks[1] == 3 );
	city.stream( V3{} );
	for ( int x : { -1, 0, 2 } ) {
		Dove b{};
		const unsigned member = x == 0 ? 0u : 1u;
		Habitat::layout( b, x, 0, member );
		const auto original = b;
		assert( !Habitat::crossing( city, b, x, 0, member ) );
		for ( unsigned k = West; k <= East; ++k )
			assert( simd_all( b.site[k] == original.site[k] ) );
	}
}

void admission( City& city ) {
	city.startWeather( 0, true );
	Dove base{};
	Habitat::layout( base, 0, 0, 0 );
	base.id = 2 * Habitat::address( 0, 0 ) + 1;
	assert( Habitat::clear( city, base ) );
	const auto w = base.site[West], g = base.site[Grain];
	auto cold = [&]( V3 feet, float rain, float speed = 0.f ) {
		city.sky.precipitation = rain;
		auto b = base;
		b.admit( city, feet, speed );
		assert( !b.active() && b.age == 0 && b.phase == 0 && !b.quiet && !b.turn );
		return b;
	};
	assert( cold( V3{}, .54f ).from == Grain );
	assert( cold( V3{}, .541f ).from == West );
	assert( cold( w + V3{ 375, 0, 0 }, 1 ).from == Grain );
	assert( cold( w + V3{ 376, 0, 0 }, 1 ).from == West );
	assert( cold( w + V3{ 400, 0, 0 }, 1, 540 ).from == Grain );
	assert( cold( g - V3{ 0, 0, 51 }, 1 ).from == West );
	for ( float speed : { 0.f, 540.f } ) {
		const auto feet = g - V3{ speed == 0 ? 80.f : 400.f, 0, 0 };
		auto b = cold( feet, 1, speed );
		assert( b.from == Grain );
		b.advance( city, feet, speed, species );
		assert( b.active() && b.to == East && b.age == 0 );
	}
	base.cover[Grain] = true;
	assert( cold( V3{}, 1 ).from == Grain );
	base.cover = {};
	assert( cold( V3{}, 1 ).from == Grain );
	base.cover[East] = true;
	assert( cold( V3{}, 1 ).from == East );

	// A new storm reaches birds already resident. The same identities
	// must show their entire departure rather than changing station.
	Registry world;
	Flock flock;
	city.startWeather( 0 );
	flock.locate( world, city, V3{} );
	const auto owners = flock.birds;
	const auto a = flock.state( world, 0 ), b = flock.state( world, 1 );
	auto retained = flock;
	auto copy = world;
	city.startWeather( 104 );
	flock.observe( world, city, V3{}, 0, dt );
	assert( owners == flock.birds );
	for ( const auto& old : { a, b } ) {
		const auto& now = flock.state( world, old.id == a.id ? 0 : 1 );
		assert( now.from == Grain && now.to == West && now.age == 0 );
		assert( simd_all( now.root() == old.root() ) && now.yaw() == old.yaw() );
	}
	// Exercise the cold slot on the same wet frame. This previously
	// resident bird must resume at its earlier station, then launch.
	const V3 edge{ City::block + flock.settings.territoryOffsetXCm, 0, 0 }, step{ 1, 0, 0 };
	city.stream( edge );
	retained.locate( copy, city, edge + step );
	assert( !copy.alive( owners[1] ) );
	retained.locate( copy, city, edge - step );
	const auto restored = retained.state( copy, 1 );
	assert( restored.id == b.id && restored.phase == b.phase && restored.from == Grain );
	for ( unsigned k = West; k <= East; ++k )
		assert( simd_all( restored.site[k] == b.site[k] ) );
	retained.observe( copy, city, edge - step, 118, dt );
	assert( retained.state( copy, 1 ).to == West && retained.state( copy, 1 ).age == 0 );
}

// Analytical observer paths test the native receivers, independent of
// locomotion. Retain both the centre walk and the promenade's side offset.
void approach( City& city, bool wet, float y, float speed, const Mesh& mesh, size_t split ) {
	city.startWeather( wet ? 104 : 0 );
	Registry world;
	Flock flock;
	const V3 start{ 0, y, 0 };
	city.stream( start );
	flock.locate( world, city, start );
	assert( flock.count <= Flock::capacity );
	const auto owners = flock.birds;
	auto bird = [&]() { return flock.state( world, 1 ); };
	const auto anchor = bird();
	assert( anchor.from == ( wet ? West : Grain ) && anchor.site[West].x > 2000 );
	assert( flock.state( world, 0 ).from == anchor.from );
	assert( ( city.climate( anchor.site[Grain] ).precipitation() > .54f ) == wet );
	for ( unsigned k = 0; k < SimulationHz; ++k ) {
		flock.observe( world, city, start, 0, dt );
		assert( !bird().active() && !flock.state( world, 0 ).active() );
	}
	const auto spot = anchor.root();
	auto twin = flock;
	auto replay = world;
	V3 feet = start;
	bool first = false, launch = false;
	const float limit =
		species.startleCm + std::min( speed, 500.f ) * species.speedLeadSeconds + float( anchor.id % 16 );
	const float stop = spot.x - 150.f;
	for ( int i = 1; feet.x < stop && i < 5000; ++i ) {
		feet.x = std::min( i * speed / SimulationHz, stop );
		city.stream( feet );
		const auto before = bird();
		flock.observe( world, city, feet, speed, dt );
		for ( int j = 0; j < 2; ++j )
			twin.observe( replay, city, feet, speed, dt * .5 );
		assert( flock.digest( world ) == twin.digest( replay ) );
		assert( flock.birds[0] == owners[0] && flock.birds[1] == owners[1] );
		first = first || flock.state( world, 0 ).active();
		const auto b = bird();
		if ( !launch ) {
			const float distance = simd_distance( feet.xy, before.root().xy );
			assert( b.active() == ( distance < limit ) );
			if ( !b.active() )
				continue;
			launch = true;
			assert( b.age == 0 && b.to == East && b.from == anchor.from );
			assert( b.duration >= unsigned( b.settings.climbTicks + b.settings.descentTicks ) );
			assert( b.yaw() == before.yaw() && simd_all( b.root() == before.root() ) );
			std::printf( "Wet %d Y %.2f speed %.1f bird %u launch at X %.2f range %.2f cm\n", int( wet ), y,
						 speed, b.id, feet.x, distance );
		}
		inspect( b, mesh, split );
	}
	assert( feet.x == stop && launch && first == !wet );
	for ( int i = 0; i < 360 && bird().active(); ++i ) {
		flock.observe( world, city, feet, 0, dt );
		inspect( bird(), mesh, split );
	}
	assert( !bird().active() && bird().from == East );
	if ( wet ) {
		flock.observe( world, city, feet, 0, dt );
		assert( !bird().active() );
		feet.x = spot.x - 420.f;
		flock.observe( world, city, feet, 0, dt );
		assert( bird().to == West && bird().age == 0 );
	}
}
} // namespace

int main() {
	Mesh mesh;
	Plumage plumage;
	plumage.build( mesh );
	const size_t split = mesh.indices.at( plumage.wingStart );
	City city;
	crossings( city );
	admission( city );
	for ( bool wet : { false, true } ) {
		approach( city, wet, 0, 118, mesh, split );
		approach( city, wet, -159.99f, 540, mesh, split );
	}
}
