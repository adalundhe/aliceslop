#include "Game/City/City.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <set>

using namespace orra;
namespace {
using Key = std::array<float, 3>;
using Points = std::set<Key>;
Key exact( V3 p ) {
	return { p.x, p.y, p.z };
}
const Vertex& get( const Mesh& m, size_t i ) {
	return m.vertices.at( m.indices.at( i ) );
}
V3 cap( const Mesh& m, size_t i ) {
	return .5f * ( get( m, i ).p.xyz + get( m, i + 2 ).p.xyz );
}

// The first pair of faces in a Mason beam are the end and start caps.
// Locate the mount at the actual contact rather than matching an ID.
size_t locate( const Mesh& m, V3 eye ) {
	for ( size_t i = 6; i < m.indices.size(); i += 3 )
		if ( get( m, i ).p.w == 44 && simd_distance( cap( m, i ), eye ) < .01f )
			return i - 6;
	return m.indices.size();
}

void valid( const Mesh& m, size_t first, size_t end ) {
	assert( first < end && end <= m.indices.size() );
	for ( size_t i = first; i < end; i += 3 ) {
		const auto& a = get( m, i );
		const auto& b = get( m, i + 1 );
		const auto& c = get( m, i + 2 );
		assert( simd_length( simd_cross( b.p.xyz - a.p.xyz, c.p.xyz - a.p.xyz ) ) > .001f );
		for ( const auto* p : { &a, &b, &c } ) {
			assert( p->p.w == a.p.w && ( p->p.w == 40 || p->p.w == 44 ) );
			assert( !p->c.w && !p->uv.w && !p->uv.z && p->n.w == a.n.w );
			assert( std::isfinite( simd_length( p->p + p->c + p->uv ) ) );
			assert( std::abs( simd_length( p->n.xyz ) - 1 ) < .001f );
		}
	}
}

struct Arrangement {
	Points leaves, blooms, binding, seats, knot;
	unsigned hooks = 0, moss = 0, heads = 0, hearts = 0, stems = 0, folds = 0, blades = 0;

	// The root must be a shared physical position at both levels.
	bool complete( unsigned item, bool close ) const {
		const bool spray = item == 1;
		const unsigned roots[]{ 23, 10, 22 };
		const auto flowers = heads / ( close ? 20 : 16 );
		if ( hooks != 24 || moss != ( close ? 4u : 3u ) * ( spray ? 26u : 48u ) ||
			 folds != ( item == 2 ? 60u : 76u ) || seats.size() != roots[item] ||
			 ( spray ? ( flowers < 6 || flowers > 7 ) : flowers != 9 ) ||
			 heads != flowers * ( close ? 20 : 16 ) || hearts != ( close ? flowers * 10 : 0 ) ||
			 stems != ( spray ? flowers * 12 : 0 ) )
			return false;
		for ( const auto& p : seats )
			if ( !leaves.contains( p ) || !binding.contains( p ) )
				return false;
		if ( !spray ) {
			unsigned anchored = 0;
			for ( const auto& p : blooms )
				anchored += binding.contains( p );
			if ( anchored != flowers )
				return false;
		}
		if ( !close )
			return blades == 4 * roots[item];
		return item == 0 ? blades == 204 || blades == 210 : blades == ( spray ? 120u : 198u );
	}

	void collect( const Mesh& m, size_t first, size_t end, unsigned item ) {
		const V3 pin = cap( m, first );
		assert( simd_distance( pin, cap( m, first + 42 ) ) < .01f );
		for ( size_t i = first; i < end; i += 3 ) {
			const auto& a = get( m, i );
			const float r = a.n.w;
			if ( a.p.w == 44 )
				++hooks;
			else if ( r == .81f )
				++moss;
			else if ( r == .46f )
				++blades;
			else if ( r == .51f )
				++heads;
			else if ( r == .73f )
				++hearts;
			else if ( r == .49f )
				++folds;
			else {
				assert( r == .58f && item == 1 );
				++stems;
			}
			for ( int j = 0; j < 3; ++j ) {
				const V3 p = get( m, i + j ).p.xyz;
				if ( item == 2 ) {
					assert( p.x > 2510 && p.y < -485 && p.y > -618 && p.z > 36 && p.z < 176 );
					if ( a.p.w != 44 ) {
						// West of the octagonal shaft, with the full round
						// radius as a conservative obstruction.
						const float radial = 33 - 10.f * ( p.z - 12 ) / 180;
						assert( p.x < 2568 - radial );
					}
				} else
					assert( p.y > 474 && p.y < 553 && p.z > 25 && p.z < 185 );
				if ( r == .81f )
					binding.insert( exact( p ) );
				if ( r == .46f )
					leaves.insert( exact( p ) );
				if ( r == .51f )
					blooms.insert( exact( p ) );
				if ( r == .49f )
					knot.insert( exact( p ) );
			}
		}
		float gap = 100;
		for ( const auto& s : binding ) {
			if ( leaves.contains( s ) )
				seats.insert( s );
			gap = std::min( gap, simd_distance( V3{ s[0], s[1], s[2] }, pin ) );
		}
		assert( gap < 1 );
		// Each spray stem runs from a binding seat to an actual calyx.
		auto meets = []( V3 p, const Points& candidates ) {
			for ( const auto& s : candidates )
				if ( simd_distance( p, V3{ s[0], s[1], s[2] } ) < .01f )
					return true;
			return false;
		};
		for ( size_t i = first; i < end; ) {
			const auto& a = get( m, i );
			if ( a.p.w == 40 && a.n.w == .58f ) {
				assert( meets( cap( m, i ), blooms ) && meets( cap( m, i + 6 ), seats ) );
				i += 36;
			} else
				i += 3;
		}
	}
};
} // namespace

int main() {
	City city;
	constexpr V3 eyes[]{ { 760, 549, 146 }, { 1264, 549, 146 }, { 2549, -551, 157 }, { 646, 549, 110 },
						 { 949, 549, 110 }, { 972, 549, 110 },	{ 1148, 549, 110 } };
	Arrangement fine[3];
	for ( int level : { 0, 1, 2 } ) {
		bool seen = false;
		city.stream( V3{ 2500.f + 5000.f * level, 2500, 0 }, [&]( const City::Parcel& p, const Mesh& m ) {
			if ( p.x || p.y )
				return;
			assert( !seen && p.lod == level );
			seen = true;
			std::array<size_t, 8> start{};
			for ( size_t i = 0; i < 7; ++i ) {
				start[i] = locate( m, eyes[i] );
				assert( ( start[i] == m.indices.size() ) == ( level == 2 ) );
			}
			if ( level == 2 )
				return;
			const bool close = !level;
			const unsigned card = close ? 17 : 16;
			start[7] = start[6] + 3 * card;
			valid( m, start[0], start[7] );
			const auto cost = ( start[7] - start[0] ) / 3;
			assert( cost <= ( close ? 2202u : 1418u ) );
			for ( unsigned j = 0; j < 3; ++j ) {
				Arrangement a;
				a.collect( m, start[j], start[j + 1], j );
				assert( a.complete( j, close ) );
				if ( close )
					fine[j] = a;
				else
					assert( a.seats == fine[j].seats && a.knot == fine[j].knot );
				a.leaves.erase( *a.seats.begin() );
				assert( !a.complete( j, close ) );
			}
			for ( unsigned j = 3; j < 7; ++j ) {
				assert( start[j + 1] - start[j] == 3 * card );
				for ( size_t i = start[j] + 36; i < start[j + 1]; ++i ) {
					const auto& v = get( m, i );
					assert( v.p.w == 40 && v.n.y < 0 && v.p.z > 84 && v.p.y < 537 );
				}
			}
			for ( const auto& v : m.vertices )
				if ( v.p.x > 2500 && v.p.x < 2590 && v.p.y > 470 && v.p.y < 615 && v.p.z > 50 && v.p.z < 210 )
					assert( v.p.w != 40 || ( v.n.w != .81f && v.n.w != .51f && v.n.w != .49f ) );
			std::printf( "Tributes and cards, level %d, %zu triangles\n", level, cost );
		} );
		assert( seen );
		if ( level < 2 ) {
			const V3 a{ 550, 0, 0 }, b{ 3050, 0, 0 };
			assert( simd_equal( city.travel( a, b, 28, 170 ), b ) );
			assert( simd_equal( city.travel( b, a, 28, 131 ), a ) );
			// Check the incoming landing and both edges of the first physical tread.
			const auto landing = city.approach( { 484, 720, 0 } );
			assert( landing.count == 32 && landing.start.x == 500 && landing.rise == -16 );
			assert( !city.approach( { 516, 720, 0 } ).count );
			assert( city.approach( { 500, 720, -16 } ).count == 32 );
			assert( city.approach( { 532, 720, -32 } ).count == 32 );
			assert( !city.approach( { 532, 720, -16 } ).count );
			const auto stair = city.approach( { 516, 720, -16 } );
			assert( stair.count == 32 && stair.start.x == 500 && stair.rise == -16 );
		}
	}
}
