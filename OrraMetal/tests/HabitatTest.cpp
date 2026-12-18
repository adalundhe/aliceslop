// Link like DoveTest. Inspect the actual streamed mesh and articulated
// bird, independently of both the roof query and the movement envelope.
#include "Game/Wildlife/DovePose.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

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
		assert( p.z >= -.02f && p.z <= 282.f );
		if ( joint == 2 )
			toe = std::min( toe, p.z );
	}
	if ( b.altitude() == 0 )
		assert( std::abs( toe ) < .07f );
}
void route( int x, int y, const Mesh& body, size_t split ) {
	const V3 base{ x * City::block, y * City::block, 0 };
	const auto kind = City::landUse( x, y );
	std::array<Dove, 2> pair{};
	for ( unsigned i : { 0u, 1u } ) {
		Habitat::layout( pair[i], x, y, i );
		pair[i].id = 2 * Habitat::address( x, y ) + 1 + i;
		assert( pair[i].roostLight > 0 );
	}
	City city;
	auto uncommitted = pair[0];
	assert( !Habitat::clear( city, uncommitted ) );
	city.sky = weather::Sky::at( 0, true );
	city.sky.daylight = 1;
	city.sky.airMps = { 2, 3, 0 };
	bool seen = false;
	const V3 centre = base + V3{ 2500, 2500, 0 };
	city.stream( centre, [&]( const City::Parcel& page, const Mesh& mesh ) {
		if ( page.x != x || page.y != y )
			return;
		assert( !seen && page.lod == 0 );
		seen = true;
		for ( const auto& b : pair ) {
			const V3 low = b.site[West] - page.origin + V3{ -72, -72, .15f };
			const V3 high = b.site[East] - page.origin + V3{ 72, 72, 282 };
			auto point = [&]( size_t i ) -> V3 { return mesh.vertices.at( mesh.indices.at( i ) ).p.xyz; };
			for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
				if ( !intersects( point( i ), point( i + 1 ), point( i + 2 ), low, high ) )
					continue;
				std::fprintf( stderr, "Hit parcel %d %d, bird %u triangle %zu, material %.0f\n", x, y, b.id,
							  i / 3, mesh.vertices.at( mesh.indices[i] ).p.w );
				for ( unsigned j = 0; j < 3; ++j ) {
					const auto& v = mesh.vertices.at( mesh.indices.at( i + j ) );
					std::fprintf( stderr, "Offending vertex %.4f %.4f %.4f chart %.2f\n", v.p.x, v.p.y, v.p.z,
								  v.uv.w );
				}
				assert( false );
			}
		}
	} );
	assert( seen );
	for ( auto& b : pair ) {
		assert( Habitat::clear( city, b ) );
		assert( b.north() == ( kind == City::Use::Quay ) );
		const auto& species = resources::Bird::RockDove.data;
		const V3 g = b.site[Grain], below = g - V3{ 0, 0, 384 };
		const V3 step = b.north() ? V3{ 0, 80, 0 } : V3{ 80, 0, 0 };
		auto approaching = b;
		approaching.advance( city, below, 600, species );
		assert( !approaching.active() );
		approaching.advance( city, g - step, 0, species );
		assert( approaching.active() && approaching.to == East );
		if ( kind == City::Use::Quay )
			assert( approaching.wind == -6 );
		if ( kind == City::Use::Chapel )
			assert( g.z == 384 && b.cover[Grain] && approaching.wind == 0 );
		if ( kind == City::Use::Court ) {
			assert( b.cover[West] && !b.cover[Grain] && b.cover[East] );
			city.sky.precipitation = .9f;
			auto wet = b;
			wet.advance( city, below, 0, species );
			assert( wet.active() && wet.to == West );
			city.sky.precipitation = 0;
		}
		// Occupied final approach. Inspect every posed vertex through the
		// uninterrupted turn, opposite leg and recovery on the same level.
		const unsigned arrival = approaching.duration + approaching.settings.liftTicks;
		for ( unsigned t = 0; t < 560 && approaching.active(); ++t ) {
			inspect( approaching, body, split );
			approaching.advance( city, t < arrival ? b.site[East] : below, 0, species );
			if ( t + 1 == arrival )
				assert( approaching.flyIn && approaching.to == West );
		}
		assert( !approaching.active() && approaching.from == West );
		auto retiring = b;
		city.sky.daylight = 0;
		auto blocked = b;
		const Station end = b.restWest() ? West : East;
		blocked.advance( city, b.site[end], 0, species );
		assert( !blocked.active() );
		for ( unsigned k = 0; k < 1000; ++k )
			retiring.advance( city, below, 0, species );
		assert( !retiring.active() && retiring.from == end && !retiring.quiet && !retiring.feed );
		city.sky.daylight = 1;
		for ( unsigned k = 0; k < 1000; ++k )
			retiring.advance( city, below, 0, species );
		assert( !retiring.active() && retiring.from == Grain );
	}
	if ( kind == City::Use::Quay ) {
		auto blocked = pair[0];
		for ( auto& p : blocked.site )
			p.x = base.x + 1770;
		assert( !Habitat::clear( city, blocked ) );
		// A much closer, but still walkable, path would sweep the
		// inside of the iron railing, before reaching open water.
		for ( auto& p : blocked.site )
			p.x = base.x + City::reach( x, y ).west - 60;
		assert( city.room( blocked.site[Grain], 28, 170 ) );
		assert( !Habitat::clear( city, blocked ) );
	}
	Registry world;
	Flock flock;
	flock.locate( world, city, centre );
	const size_t slot = ( unsigned( x ) & 1 ) * 4 + ( unsigned( y ) & 1 ) * 2;
	const bool occupied = Habitat::admits( x, y );
	assert( flock.count <= Flock::capacity && bool( flock.birds[slot] ) == occupied );
	if ( occupied ) {
		const auto& bird = flock.state( world, slot );
		assert( bird.id == pair[0].id && simd_all( bird.root() == pair[0].site[Grain] ) );
		auto copy = flock;
		auto duplicate = world;
		const auto phase = bird.phase;
		History history;
		history.prepare( world, flock, base, false );
		assert( history.entries[slot].now.id == bird.id );
		copy.observe( duplicate, city, centre - V3{ 0, 0, 1024 }, 0, .5 );
		history.prepare( duplicate, copy, base, false );
		assert( copy.suspended && !history.entries[slot].now.id &&
				copy.state( duplicate, slot ).phase == phase );
		copy.locate( duplicate, city, centre );
		history.prepare( duplicate, copy, base, false );
		assert( !copy.suspended && !history.entries[slot].valid );
		assert( copy.digest( duplicate ) == flock.digest( world ) );
		Registry nightWorld;
		Flock night;
		city.sky.daylight = 0;
		night.locate( nightWorld, city, centre );
		const auto& nightBird = night.state( nightWorld, slot );
		assert( !nightBird.active() && nightBird.from == ( bird.restWest() ? West : East ) );
		city.sky.daylight = 1;
		for ( int k = 0; k < 240; ++k ) {
			const auto feet = pair[0].site[Grain];
			flock.observe( world, city, feet, 300, 1. / SimulationHz );
			for ( int i = 0; i < 2; ++i )
				copy.observe( duplicate, city, feet, 300, .5 / SimulationHz );
			assert( copy.digest( duplicate ) == flock.digest( world ) );
		}
	}
	std::printf( "Habitat %d %d admitted %d, streamed count %zu\n", x, y, int( occupied ), flock.count );
}
} // namespace

int main() {
	assert( Habitat::admits( 0, 0 ) && Habitat::admits( 2, 0 ) );
	assert( !Habitat::admits( -200, 0 ) && !Habitat::admits( 200, 0 ) && !Habitat::admits( 0, 150 ) );
	Mesh mesh;
	Plumage plumage;
	plumage.build( mesh );
	const size_t split = mesh.indices.at( plumage.wingStart );
	route( 2, 0, mesh, split );
	route( 0, 1, mesh, split );
	route( -199, 3, mesh, split );
	bool loft = false, court = Habitat::admits( 0, 1 ), cemetery = Habitat::admits( -199, 3 );
	for ( int y : { -23, -8, 0, 1, 3, 11, 38 } )
		for ( int first = 1 - Habitat::halfX; first < Habitat::halfX; first += Habitat::width ) {
			int pairs = 0;
			for ( int x = first; x < first + Habitat::width; ++x ) {
				if ( !Habitat::admits( x, y ) )
					continue;
				++pairs;
				if ( !loft && City::landUse( x, y ) == City::Use::Chapel && Habitat::lane( x, y ) % 7 >= 2 ) {
					route( x, y, mesh, split );
					loft = true;
				}
				if ( !court && City::landUse( x, y ) == City::Use::Court ) {
					route( x, y, mesh, split );
					court = true;
				}
				if ( !cemetery && City::landUse( x, y ) == City::Use::Cemetery ) {
					route( x, y, mesh, split );
					cemetery = true;
				}
			}
			assert( pairs <= 2 );
		}
	assert( loft && court && cemetery );
}
