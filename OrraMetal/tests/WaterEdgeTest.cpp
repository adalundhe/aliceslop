#include "Game/City/City.hpp"
#include "Game/Environment/StormRelief.hpp"
#include "Game/City/Backwater.hpp"
#include <cassert>
#include <cstdio>
#include <map>

using namespace orra;
namespace {
using Edge = City::WaterEdge;
struct Segment {
	V2 a, b;
};
using Sections = std::array<std::vector<Segment>, 2>;
constexpr float level = -57;

// Slice the submitted contact surfaces independently of the hydraulic data.
// Include the actual triangle diagonal through each non-planar hull panel.
Sections waterline( const Mesh& mesh ) {
	Sections s;
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const auto& first = mesh.vertices.at( mesh.indices.at( i ) );
		if ( first.p.w != 47 && first.p.w != 43 )
			continue;
		auto v = [&]( size_t k ) { return mesh.vertices.at( mesh.indices.at( i + k ) ).p.xyz; };
		V2 q[3]{};
		unsigned count = 0;
		for ( unsigned j = 0; j < 3; j++ ) {
			V3 x = v( j ), y = v( ( j + 1 ) % 3 );
			if ( ( x.z > level ) != ( y.z > level ) )
				q[count++] = x.xy + ( y.xy - x.xy ) * ( ( level - x.z ) / ( y.z - x.z ) );
		}
		if ( count == 2 )
			s[first.p.w == 47].push_back( { q[0], q[1] } );
	}
	return s;
}

float gap( V2 p, const std::vector<Segment>& parts ) {
	float best = 1e10f;
	for ( auto r : parts ) {
		V2 e = r.b - r.a;
		const float d = simd_length_squared( e );
		if ( d > 1.e-8f )
			best = std::min( best,
							 simd_distance( p, r.a + e * std::clamp( simd_dot( p - r.a, e ) / d, 0.f, 1.f ) ) );
	}
	return best;
}

void measure( int x, int y ) {
	City city;
	const auto reach = City::reach( x, y );
	assert( reach.right > reach.left );
	const V3 low{ x * City::block, y * City::block, 0 };
	const bool west = reach.left > 0, east = reach.right < City::block;
	std::vector<Edge> baseline;
	for ( int lod : { 0, 1, 2, 0 } ) {
		const V3 observation = low + V3{ 2500, 2500 + lod * City::block, 0 };
		Sections parts;
		bool built = false;
		city.stream( observation, [&]( const City::Parcel& p, const Mesh& m ) {
			if ( p.x == x && p.y == y ) {
				assert( p.lod == lod );
				parts = waterline( m );
				built = true;
			}
		} );
		bool seen = false;
		for ( const auto& p : city.parcels() ) {
			if ( p.x != x || p.y != y )
				continue;
			seen = true;
			const auto all = city.waterEdges( p );
			if ( lod >= 2 ) {
				assert( all.empty() );
				continue;
			}
			const auto offset = low.xy - p.origin.xy;
			const bool head = environment::Backwater::present( reach );
			const bool hull = std::any_of( all.begin(), all.end(),
										   []( const Edge& e ) { return unsigned( e.owner ) == 10; } );
			if ( west )
				assert( hull );
			using S = environment::StormRelief;
			const bool served = S::present( x, y, reach );
			unsigned mouths = 0;
			assert( all.size() == size_t( 6 + west + east + 48 * hull + 26 * head + 2 * served ) );
			if ( baseline.empty() )
				baseline.assign( all.begin(), all.end() );
			assert( baseline.size() == all.size() );
			std::map<unsigned, std::vector<const Edge*>> loops;
			float worst = 0;
			for ( size_t k = 0; k < all.size(); ++k ) {
				const auto& e = all[k];
				const auto& ref = baseline[k];
				const unsigned id = unsigned( e.owner );
				assert( ( e.owner >> 32 ) == uint64_t( ( y + 150 ) * 400 + x + 200 ) );
				assert( e.owner == ref.owner && e.material == ref.material );
				assert( simd_equal( e.a, ref.a ) && simd_equal( e.b, ref.b ) &&
						simd_equal( e.topA, ref.topA ) && simd_equal( e.topB, ref.topB ) );
				assert( simd_equal( e.intoWater, ref.intoWater ) );
				assert( e.a.z < level && e.b.z < level && e.topA.z > level && e.topB.z > level );
				const V2 a = e.atA( level ), b = e.atB( level );
				const V2 delta = b - a;
				assert( simd_length( delta ) > 5 );
				assert( simd_dot( e.intoWater, simd_normalize( V2{ delta.y, -delta.x } ) ) > .99999f );
				const auto centre = .5f * ( a + b ) - offset;
				if ( id == S::member ) {
					++mouths;
					assert( served && e.material == City::Matter::Iron );
					assert( e.a.z == S::seat.z && e.b.z == S::seat.z );
					assert( e.topA.z == S::crown && e.topB.z == S::crown );
					assert( simd_distance( centre, S::seat.xy ) < .001f );
					assert( simd_distance( delta, V2{ S::clear, 0 } ) < .001f );
					assert( simd_equal( e.intoWater, S::toward.xy ) );
					// The hydraulic seat spans the port even when the
					// leaf swings outwards. ReliefTest probes the plate.
					continue;
				}
				if ( id <= 4 ) {
					const bool crossing = id <= 2 && std::abs( centre.x - 2500 ) < 202.5f;
					const float coping = crossing ? -30.f : 13.f;
					assert( e.material == City::Matter::Stone && e.a.z == -257 && e.b.z == -257 &&
							e.topA.z == coping && e.topB.z == coping );
					if ( crossing )
						assert( std::abs( std::abs( delta.x ) - 405 ) < .001f );
					assert( simd_dot( e.intoWater, V2{ 2500, 2535 } - centre ) > 0 );
					if ( id == 1 )
						assert( centre.y == 1765.5f );
					if ( id == 2 )
						assert( centre.y == 3304.5f );
					if ( id == 3 )
						assert( west && centre.x == 820.5f );
					if ( id == 4 )
						assert( east && centre.x == 4179.5f );
				} else {
					assert( e.material == City::Matter::Wood );
					loops[id].push_back( &e );
				}
				if ( built ) {
					for ( int i = 0; i <= 16; i++ ) {
						const float error = gap( a + delta * ( float( i ) / 16 ), parts[id > 4] );
						worst = std::max( worst, error );
						if ( !( error < .11f ) )
							std::printf( "gap at (%d %d) #%u %zu %d, %.5f cm\n", x, y, id, k, i, error );
						assert( error < .11f );
					}
				}
			}
			assert( mouths == unsigned( served ) );
			assert( loops.size() == size_t( 5 * hull + 6 * head ) );
			for ( const auto& [id, loop] : loops ) {
				assert( loop.size() == ( id == 10 ? 32 : id == 204 ? 6 : 4 ) );
				V2 c{};
				for ( auto* e : loop )
					c += e->atA( level );
				c /= float( loop.size() );
				for ( size_t i = 0; i < loop.size(); ++i ) {
					const Edge& e = *loop[i];
					const Edge& next = *loop[( i + 1 ) % loop.size()];
					assert( simd_equal( e.b, next.a ) && simd_equal( e.topB, next.topA ) );
					if ( id != 204 )
						assert( simd_dot( e.intoWater, e.atA( level ) - c ) > 0 );
					else {
						// At a concave corner the vertex mean can lie outside.
						const V2 q = ( e.atA( level ) + e.atB( level ) ) * .5f - offset;
						auto in = []( V2 p ) {
							using B = environment::Backwater;
							return B::west.contains( p ) || B::north.contains( p );
						};
						assert( in( q - e.intoWater ) && !in( q + e.intoWater ) );
					}
				}
			}
			std::printf( "Water %d %d LOD%d, %zu faces %zu loops, max mesh error %.5f cm, rebuilt %d\n", x, y,
						 lod, all.size(), loops.size(), worst, int( built ) );
		}
		assert( seen );
	}
}
} // namespace
int main() {
	for ( int x : { 2, 3, 38, 102, 199 } )
		measure( x, 0 );
	// The river district is east of the origin. Test both signs of Y.
	for ( int sign : { -1, 1 } ) {
		bool found = false;
		for ( int i = 2; i <= 195 && !found; i++ )
			if ( City::hasBasin( i, 2 * sign ) ) {
				measure( i, 2 * sign );
				found = true;
			}
		assert( found );
	}
	City land;
	land.stream( V3{ 0, 0, 0 } );
	for ( auto& p : land.parcels() )
		if ( !City::hasBasin( p.x, p.y ) )
			assert( land.waterEdges( p ).empty() );
}
