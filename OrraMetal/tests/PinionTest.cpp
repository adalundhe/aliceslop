#include "Game/Wildlife/DovePose.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <vector>

using namespace orra;
using namespace orra::doves;
namespace {
V3 point( const M4& m, V3 p ) {
	return simd_mul( m, simd_make_float4( p, 1 ) ).xyz;
}

struct Wing {
	float span = 0, back = 0, top = 0, flank = 0, handArea = 0, armArea = 0;
	float dorsal() const { return top / handArea; }
	float outward() const { return flank / armArea; }
	bool folded() const {
		return handArea > 0 && armArea > 0 && dorsal() > .6f && outward() > .69f && span < 8.5f && back > 13.5f;
	}
};

// Measure the actual triangles, including the overlap of individual
// feather surfaces. These are area-weighted normals, not pixel coverage.
Wing inspect( const Mesh& mesh, uint32_t start, const Object& packet, unsigned i ) {
	Wing result;
	const float side = i ? 1.f : -1.f;
	const auto& arm = packet.joints.now[2 * i];
	const auto& hand = packet.joints.now[2 * i + 1];
	assert( simd_distance( point( arm, V3{ 0, 10.f * side, 0 } ), point( hand, V3{} ) ) < .001f );
	for ( size_t k = start; k < mesh.indices.size(); k += 3 ) {
		const auto& a = mesh.vertices.at( mesh.indices[k] );
		const unsigned link = unsigned( a.uv.w ) - 1;
		if ( i != link / 2 || a.n.w != .64f )
			continue;
		const auto& b = mesh.vertices.at( mesh.indices[k + 1] );
		const auto& c = mesh.vertices.at( mesh.indices[k + 2] );
		assert( b.uv.w == a.uv.w && c.uv.w == a.uv.w );
		const auto& m = packet.joints.now[link];
		const V3 p = point( m, a.p.xyz ), q = point( m, b.p.xyz ), r = point( m, c.p.xyz );
		const V3 area = simd_cross( q - p, r - p ) * .5f;
		const V3 points[]{ p, q, r };
		for ( V3 v : points ) {
			result.span = std::max( result.span, v.y * side );
			if ( link & 1 )
				result.back = std::max( result.back, -v.x );
		}
		if ( link & 1 ) {
			result.top += area.z;
			result.handArea += simd_length( area );
		} else {
			result.flank += side * area.y;
			result.armArea += simd_length( area );
		}
	}
	return result;
}

void cycle( City& city, const Mesh& mesh, uint32_t start, int x, unsigned member, Station end ) {
	Dove bird{};
	Habitat::layout( bird, x, 0, member );
	assert( bird.north() == ( x == 2 ) );
	bird.id = 2 * Habitat::address( x, 0 ) + member + 1;
	bird.heading = .28f + ( bird.north() ? .5f * doves::pi : 0.f );
	city.stream( bird.site[Grain] );
	assert( Habitat::clear( city, bird ) );
	bird.go( end, member ? 4.f : -4.f );
	const unsigned plant = unsigned( bird.settings.liftTicks ) + bird.duration;
	const V3 target = bird.site[end];
	Registry world;
	Flock flock;
	flock.place( world, 0, bird );
	const Entity owner = flock.birds[0];
	const Air service{ city };
	const Context<Air> context{ world, service };
	const Observe event{ target - V3{ 0, 0, 512 }, 0.f, 1 };
	const Visibility all( matrix_identity_float4x4 );
	doves::History history;
	std::vector<V3> prior( mesh.vertices.size() );
	std::array<float, 2> widths{};
	float low = 100.f, most = 0, worst = 1, asymmetry = 0;
	for ( unsigned age = 0; age <= plant + unsigned( bird.settings.settleTicks ); ++age ) {
		const auto& state = world.get<Memory>( owner )->instance;
		assert( state.base == &resources::Bird::RockDove && state.state.id == bird.id );
		const bool landed = age == plant + unsigned( bird.settings.settleTicks );
		assert( state.state.active() != landed && state.mutation.landings == unsigned( landed ) );
		// Rebase during the gathering phase. Previous samples are still
		// expressed relative to their original origin.
		const V3 origin = age < plant + 10 ? target : target + V3{ -2500, 2500, 0 };
		history.prepare( world, flock, origin, false );
		assert( history.entries[0].valid == ( age > 0 ) );
		unsigned draws = 0;
		const auto check = [&]( const Object& packet, uint32_t first, uint32_t count ) {
			assert( first == ( draws ? start : 0 ) );
			++draws;
			const bool wing = first == start;
			const auto firstVertex = wing ? mesh.indices.at( start ) : 0u;
			const auto limit = wing ? mesh.vertices.size() : mesh.indices.at( start );
			assert( count == ( wing ? mesh.indices.size() - start : start ) );
			float feet[]{ 1000, 1000 };
			for ( size_t k = firstVertex; k < limit; ++k ) {
				const auto& v = mesh.vertices[k];
				const unsigned j = unsigned( v.uv.w ) - 1;
				const V3 local = point( packet.joints.now[j], v.p.xyz );
				const V3 p = point( packet.model, local );
				assert( p.z >= -.005f );
				if ( !wing && j == 2 ) {
					const auto side = unsigned( v.p.y > 0 );
					feet[side] = std::min( feet[side], float( p.z ) );
				}
				if ( age ) {
					const V3 old = point( packet.joints.prev[j], v.p.xyz );
					assert( simd_distance( prior[k], point( packet.prior, old ) ) < .001f );
					if ( age > plant && wing )
						most = std::max( most, float( simd_distance( old, local ) ) );
					if ( age > plant && !wing && j == 2 )
						assert( simd_distance( old, local ) < .001f );
					if ( landed && ( wing || j != 1 ) )
						assert( simd_distance( old, local ) < .002f );
				}
				prior[k] = p;
			}
			if ( !wing ) {
				for ( float z : feet ) {
					if ( age <= unsigned( bird.settings.liftTicks ) || age >= plant )
						assert( std::abs( z ) < .001f );
					else
						assert( z > 0 );
				}
				return;
			}
			assert( packet.joints.response.w == 0 && packet.joints.response.y > 0 );
			for ( unsigned i : { 0u, 1u } ) {
				const auto w = inspect( mesh, start, packet, i );
				if ( !age || landed )
					assert( w.folded() );
				if ( age < plant )
					continue;
				if ( age == plant || age == plant + 4 )
					assert( w.span > 25.f );
				worst = std::min( worst, w.dorsal() );
				low = std::min( low, w.span );
				widths[i] = w.span;
				if ( landed ) {
					auto broken = packet;
					auto& hand = broken.joints.now[2 * i + 1];
					hand = simd_mul( hand, doves::Pose::pitch( V3{}, V3{}, doves::pi * .5f ) );
					assert( !inspect( mesh, start, broken, i ).folded() );
				}
			}
			if ( age >= plant )
				asymmetry = std::max( asymmetry, std::abs( widths[0] - widths[1] ) );
		};
		history.submit( all, true, true, start, uint32_t( mesh.indices.size() ), check );
		assert( draws == 2 );
		if ( landed )
			break;
		const auto reply = owner.send( event ).run( context );
		assert( reply && reply.value().next && reply.value().integrated );
		assert( world.replace<Memory>( owner, Memory{ *reply.value().next } ) );
	}
	std::printf( "Pinion %u to %u, min half-span %.2f cm, min dorsal %.3f, gather offset %.2f cm, "
				 "max travel %.2f cm/tick\n",
				 bird.id, unsigned( end ), low, worst, asymmetry, most );
	assert( worst > .47f && most > 1.f && most < 5.5f && asymmetry > .4f && asymmetry < 5.f );
}
} // namespace

int main() {
	Mesh mesh;
	Plumage coat;
	coat.build( mesh );
	assert( mesh.indices.size() <= 4612 * 3 );
	float green = 0;
	for ( size_t k = 0; k < mesh.indices.at( coat.wingStart ); ++k ) {
		const auto& v = mesh.vertices[k];
		if ( v.uv.w == 1 && v.p.x < -5 )
			green = std::max( green, float( v.c.y ) );
	}
	assert( green > .17f && green < .28f );
	City city;
	city.startWeather( 2180 );
	for ( Station target : { East, West } ) {
		cycle( city, mesh, coat.wingStart, 0, 0, target );
		cycle( city, mesh, coat.wingStart, 2, 1, target );
	}
}
