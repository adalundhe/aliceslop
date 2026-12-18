// Verify the complete indexed span in its body frame and the continuous
// angular sweep of every real corner. The fixed contacts remain attached
// until the physics and drawing owners can consume a single pose.
#include "Game/City/City.hpp"
#include "Resources/Generated/Factors.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
using namespace orra;
namespace {
struct Sweep {
	float jamb = 999, meet = 999, toe = 999, head = 999;
	unsigned hands = 0, wood = 0, iron = 0;
	// Exact extrema of a*cos(t)+b*sin(t) on the closed quarter turn.
	static float peak( float a, float b ) { return ( a > 0 && b > 0 ) ? std::hypot( a, b ) : std::max( a, b ); }
	void observe( const City::Hinge& h, V3 point, int mat ) {
		const auto up = h.localVector( point - h.pivot );
		const auto a = h.lowerRad < 0 ? -up.x : up.x, b = up.y;
		jamb = std::min( jamb, 7.f - peak( -a, b ) );
		meet = std::min( meet, 90.f - peak( a, -b ) );
		head = std::min( head, 319.f - point.z );
		toe = std::min( toe, point.z - 5.f );
		if ( mat == 47 )
			++wood;
		if ( mat == 44 )
			++iron;
		if ( h.hasPull && mat == 44 && simd_distance( point, h.grip ) < 13.f )
			++hands;
		const auto offset = h.localPoint( point );
		const V3 actual = h.centre + h.across * offset.x + h.into * offset.y + h.axis * offset.z;
		assert( simd_distance( point, actual ) < .001f );
	}
	bool clears() const { return jamb > .15f && meet > .5f && toe > .91f && head > .42f; }
};
struct Witness {
	V3 pivot, centre, grip;
	bool pull;
	float lower, upper;
	bool same( const Witness& w ) const {
		return simd_equal( pivot, w.pivot ) && simd_equal( centre, w.centre ) && simd_equal( grip, w.grip ) &&
			   pull == w.pull && lower == w.lower && upper == w.upper;
	}
};
std::set<uint64_t> street;
void inspect( int x, int y ) {
	const V3 low = { x * City::block, y * City::block, 0 };
	City city;
	std::map<uint64_t, Witness> earlier;
	City copy;
	for ( int level : { 0, 1, 2 } ) {
		bool visited = false;
		auto at = low + V3{ 2500 + City::block * level, 2500, 0 };
		city.stream( at, [&]( const City::Parcel& p, const Mesh& m ) {
			if ( p.x != x || p.y != y )
				return;
			assert( !visited && p.lod == level );
			visited = true;
			auto row = city.hinges( p );
			auto solids = city.boundaries( p );
			assert( row.size() == ( level < 2 ? 4u : 0u ) );
			if ( row.empty() )
				return;
			unsigned count = 0, pulls = 0;
			float minGap = 2;
			std::set<uint32_t> owned;
			for ( const auto& h : row ) {
				assert( h.id && ( h.id & 15 ) == ( count % 2 ) + 1 );
				const auto address = unsigned( h.id >> 4 ) & 4095u;
				assert( address <= 8 );
				const float side = ( count % 2 ) ? 1.f : -1.f;
				const float shaft =
					2500.f + ( int( address ) - 4 ) * resources::Factors::Canal.data.yard + side * 90.f;
				assert( h.boundaryCount == 1 && h.wallCount == 1 && h.boundaryFirst < solids.size() );
				auto& b = solids[h.boundaryFirst];
				assert( b.matter == h.matter && b.matter == City::Matter::Wood );
				assert( simd_equal( h.halfSize, b.half ) &&
						simd_equal( h.halfSize, V3{ 44.4375f, 2.5f, 155.5f } ) );
				assert( simd_equal( h.centre + p.origin, low + b.centre ) );
				assert( h.pivot.x + p.origin.x == low.x + shaft && h.pivot.z == 6.f );
				assert( h.pivot.y == h.centre.y - 4.25f );
				assert( simd_equal( h.across, V3{ 1, 0, 0 } ) && simd_equal( h.into, V3{ 0, 1, 0 } ) &&
						simd_equal( h.axis, simd_cross( h.across, h.into ) ) );
				assert( std::abs( h.upperRad - h.lowerRad - 1.57079633f ) < .00001f );
				assert( side > 0 ? h.upperRad == 0 : h.lowerRad == 0 );
				assert( h.first == b.opticalFirst && h.count == b.opticalCount && h.count % 3 == 0 &&
						h.count >= 72 );
				assert( h.first + h.count <= m.indices.size() );
				const Witness witness{ h.pivot, h.centre, h.grip, h.hasPull, h.lowerRad, h.upperRad };
				if ( level )
					assert( earlier.at( h.id ).same( witness ) );
				else {
					assert( street.insert( h.id ).second );
					earlier.emplace( h.id, witness );
				}
				Sweep sweep;
				for ( unsigned i = h.first; i < h.first + h.count; ++i ) {
					const auto index = m.indices[i];
					const auto v = m.vertices.at( index );
					assert( v.p.w == 44 || v.p.w == 47 );
					sweep.observe( h, v.p.xyz, int( v.p.w ) );
					owned.insert( index );
				}
				if ( !sweep.clears() )
					fprintf( stderr, "Hinge %llu gap %f seam %f toe %f head %f\n", (unsigned long long)h.id,
							 sweep.jamb, sweep.meet, sweep.toe, sweep.head );
				assert( sweep.clears() && sweep.wood && sweep.iron );
				if ( level == 0 )
					assert( h.hasPull == ( sweep.hands > 0 ) );
				minGap = std::min( minGap, sweep.jamb );
				pulls += h.hasPull;
				++count;
				auto bent = sweep;
				bent.observe( h, h.pivot + 8.f * h.into, 47 );
				assert( !bent.clears() );
			}
			assert( pulls == 2 && count == 4 );
			for ( unsigned i = 0; i < m.indices.size(); ++i ) {
				if ( !owned.contains( m.indices[i] ) )
					continue;
				unsigned owners = 0;
				for ( const auto& h : row )
					owners += i >= h.first && i < h.first + h.count;
				assert( owners == 1 );
			}
			printf( "Hinges at %d %d L%d. %u closures %u pulls %zu separate vertices, tightest jamb %.3f cm.\n",
					x, y, level, count, pulls, owned.size(), minGap );
		} );
		assert( visited );
		if ( level == 0 )
			copy = city;
		for ( const auto& p : city.parcels() ) {
			if ( p.x != x || p.y != y )
				continue;
			for ( const auto& h : city.hinges( p ) ) {
				bool hit = false;
				city.forEachBoundary( StaticTile::at( V2( h.centre.xy + p.origin.xy ) ),
									  [&]( const City::Parcel& f, uint32_t i, const auto& b ) {
										  if ( p.slot == f.slot && h.boundaryFirst == i )
											  hit = &b == &city.boundaries( p )[i];
									  } );
				assert( hit );
			}
		}
	}
	// Deliberately evict all lots and re-enter in reverse. The fixture
	// address, closed pose and branch identity must survive the cache.
	city.stream( V3{ -555550, 395000, 0 } );
	city.stream( low + V3{ 2500, 2500, 0 } );
	for ( const auto* table : { &city, &copy } ) {
		unsigned restored = 0;
		for ( const auto& p : table->parcels() )
			if ( p.x == x && p.y == y ) {
				for ( const auto& h : table->hinges( p ) ) {
					assert( earlier.at( h.id ).same(
						{ h.pivot, h.centre, h.grip, h.hasPull, h.lowerRad, h.upperRad } ) );
					++restored;
				}
			}
		assert( restored == 4 );
	}
}
} // namespace
int main() {
	inspect( 2, 0 );
	inspect( 7, -2 );
	inspect( 12, -1 );
	assert( street.size() == 12 );
}
