// Link like ViaductTest. Reconstruct the two paths between their
// sockets, then test the anchors against both submitted facades.
#include "Game/City/City.hpp"
#include "Game/City/WorldAddress.hpp"
#include "Game/City/Wharf.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
using namespace orra;
using Use = City::Use;
struct Lot {
	int x, y;
	V3 origin() const { return V3{ x * City::block, y * City::block, 0 }; }
};

struct Link {
	V3 a, b;
};

// Each triangular section has a top at +2 and a bottom corner at
// (-1.73,-1). Recover this edge on the submitted, indexed side faces.
std::vector<Link> links( const Mesh& m, V3 shift ) {
	std::vector<Link> spans;
	for ( size_t i = 0; i + 5 < m.indices.size(); i += 3 ) {
		const auto at = [&]( size_t j ) -> const Vertex& { return m.vertices.at( m.indices[i + j] ); };
		if ( at( 0 ).p.w != 44 || m.indices[i] != m.indices[i + 3] || m.indices[i + 2] != m.indices[i + 4] )
			continue;
		const V3 a = at( 0 ).p.xyz - shift, b = at( 1 ).p.xyz - shift;
		if ( a.x < 3380 || a.x > 3980 || a.z < 480 || a.z > 740 || a.y < -810 || b.y > 3600 || b.y - a.y < 28 )
			continue;
		const V3 corner{ -1.73f, 0, -3 };
		if ( simd_distance( at( 5 ).p.xyz - at( 0 ).p.xyz, corner ) > .1f ||
			 simd_distance( at( 2 ).p.xyz - at( 1 ).p.xyz, corner ) > .1f )
			continue;
		assert( at( 0 ).c.w == 0 );
		spans.push_back( { a - V3{ 0, 0, 2 }, b - V3{ 0, 0, 2 } } );
	}
	return spans;
}

bool bears( const Mesh& m, V3 p, int mat ) {
	const auto det = []( V2 a, V2 b ) { return a.x * b.y - a.y * b.x; };
	for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
		const auto& v = m.vertices[m.indices[i]];
		if ( v.p.w != mat || std::abs( v.n.y ) < .99f || std::abs( v.p.y - p.y ) > .1f )
			continue;
		const V2 a = v.p.xz, u = m.vertices[m.indices[i + 1]].p.xz - a;
		const V2 w = m.vertices[m.indices[i + 2]].p.xz - a, r = p.xz - a;
		const float area = det( u, w );
		if ( std::abs( area ) < .001f )
			continue;
		const float x = det( r, w ) / area, z = det( u, r ) / area;
		if ( x >= -.0001f && z >= -.0001f && x + z < 1.0001f )
			return true;
	}
	return false;
}

// Check the loaded cheek of the actual ceramic and the top of its arm,
// including at the distance where the turned head becomes four-sided.
bool touches( const Mesh& mesh, V3 centre, V3 half, int material ) {
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const auto& a = mesh.vertices[mesh.indices[i]];
		if ( a.p.w != material )
			continue;
		const V3 u = mesh.vertices[mesh.indices[i + 1]].p.xyz - a.p.xyz;
		const V3 v = mesh.vertices[mesh.indices[i + 2]].p.xyz - a.p.xyz;
		const V3 d = centre - a.p.xyz;
		const V3 c = simd_cross( half, v ), h = simd_cross( d, u );
		const float area = simd_dot( c, u );
		if ( std::abs( area ) < .0001f )
			continue;
		const float x = simd_dot( d, c ) / area, y = simd_dot( half, h ) / area;
		if ( x > -.001f && y > -.001f && x + y < 1.001f && std::abs( simd_dot( v, h ) / area ) <= 1 )
			return true;
	}
	return false;
}

void landing( const Mesh& wall, V3 p, const Mesh& pair, V3 bracket, float sign, float stagger ) {
	for ( int k : { 0, 1 } ) {
		const float x = k ? stagger : -stagger;
		const V3 pin = bracket + V3{ x, 64 * sign, 44.f * k };
		const V3 seat = pin + V3{ x > 0 ? -5.5f : 5.5f, .2f, -11 };
		assert( touches( pair, pin + V3{ 0, .2f, 0 }, V3{ .85f, 0, 0 }, 43 ) );
		assert( touches( pair, seat, V3{ 0, 0, .25f }, 44 ) );
		assert( touches( pair, seat, V3{ 7, 0, 0 }, 43 ) );
	}
	for ( float dx : { -25.f, 25.f } )
		for ( float dz : { -52.f, 52.f } ) {
			const V3 sample{ dx, 0, dz };
			assert( bears( wall, p + sample, 42 ) );
			assert( bears( pair, bracket + sample + V3{ 0, 6 * sign, 0 }, 44 ) );
			assert( bears( pair, bracket + sample - V3{ 0, 2 * sign, 0 }, 44 ) );
		}
	// Reject even a pane whose four corners happen to miss the shoe.
	for ( size_t i = 0; i < wall.indices.size(); i += 3 ) {
		const auto& v = wall.vertices[wall.indices[i]];
		if ( v.p.w != 45 )
			continue;
		const V3 a = v.p.xyz - p, b = wall.vertices[wall.indices[i + 1]].p.xyz - p;
		const V3 c = wall.vertices[wall.indices[i + 2]].p.xyz - p;
		const V3 r{ 40, 82, 60 };
		assert( simd_any( simd_min( a, simd_min( b, c ) ) > r ) ||
				simd_any( simd_max( a, simd_max( b, c ) ) < -r ) );
	}
}

struct Pair {
	V3 south, north, trough;
	float stagger;
};

Pair path( std::vector<Link> spans, int cuts ) {
	assert( int( spans.size() ) == 2 * ( cuts + 4 ) );
	const auto less = []( const Link& a, const Link& b ) {
		return a.a.y == b.a.y ? a.a.z < b.a.z : a.a.y < b.a.y;
	};
	std::sort( spans.begin(), spans.end(), less );
	for ( int i = 0; i < cuts + 4; ++i ) {
		const auto lower = spans.at( 2 * i ), upper = spans.at( 2 * i + 1 );
		assert( lower.a.y == upper.a.y && lower.a.z >= 500 && std::abs( upper.a.z - lower.a.z - 44 ) < .1f );
		if ( i ) {
			assert( simd_equal( spans.at( 2 * i - 2 ).b, lower.a ) );
			assert( simd_equal( spans.at( 2 * i - 1 ).b, upper.a ) );
		}
	}
	const V3 a = spans.at( 4 ).a, b = spans.at( 2 * cuts + 4 ).a;
	const V3 c = spans.at( cuts + 4 ).a;
	const float sag = ( a.z - c.z ) / simd_distance( a.xy, b.xy );
	assert( sag > .012f && sag < .020f && a.z == b.z );
	assert( std::abs( spans.at( 5 ).a.x - a.x ) == 32 );
	// The second wall can lie at fractional centimetres. Account for
	// the float centre after changing between world and parcel spaces.
	assert( std::abs( spans.front().a.y - ( a.y - 66 ) ) < .01f &&
			std::abs( spans.back().b.y - ( b.y + 66 ) ) < .01f );
	const V3 step{ .5f * ( spans.at( 5 ).a.x - a.x ), 0, 0 }, offset{ 0, 64, 0 };
	return { a + step - offset, b + step + offset, c, step.x };
}

void survey( Lot site, bool active, bool all ) {

	Pair first{}, firstWater{};
	const V3 base = site.origin();
	const bool dock = City::hasBasin( site.x, site.y );
	for ( int lod = 0; lod < ( all ? 4 : 1 ); ++lod ) {
		// Recreate the cache so an unchanged far neighbour also publishes its mesh.
		City city;
		struct Copy {
			Mesh m;
			V3 shift{};
		};
		Copy a, b;
		// Approach from the north so the rear wall resolves one level
		// farther away than its service, including the LOD 2 to 3 seam.
		city.stream( base + V3{ 2500, 2500 + City::block * lod, 0 },
					 [&]( const City::Parcel& page, const Mesh& m ) {
						 if ( page.x == site.x && ( page.y == site.y || page.y == site.y - 1 ) ) {
							 assert( page.lod == ( page.y == site.y ? lod : std::min( 3, lod + 1 ) ) );
							 ( page.y == site.y ? b : a ) = Copy{ m, base - page.origin };
						 }
					 } );
		assert( !a.m.indices.empty() && !b.m.indices.empty() );
		const auto spans = links( b.m, b.shift );
		if ( !active || lod == 3 ) {
			assert( spans.empty() );
			continue;
		}
		const int cuts = lod == 0 ? ( dock ? 12 : 8 ) : lod == 1 ? 6 : 4;
		std::vector<Link> road, quay;
		float takeoff = 0;
		if ( dock ) {
			const auto wharf = environment::Wharf::at( base, City::reach( site.x, site.y ) );
			const auto& store = wharf.range[1].state;
			takeoff = store.street - 17.f;
			auto clear = [&]( const Link& seg ) { return seg.b.y < store.street || seg.a.y > store.water; };
			// Restore the old through-building segment as a failing control.
			assert( !clear( { V3{ store.centre().x, 0, 605 }, V3{ store.centre().x, 3500, 605 } } ) );
			for ( auto seg : spans ) {
				assert( clear( seg ) );
				( seg.b.y < store.street ? road : quay ).push_back( seg );
			}
			const auto second = path( quay, cuts );
			assert( std::abs( second.south.y - ( store.water + 17 ) ) < .01f && second.north.y == 3583.5f );
			if ( !lod )
				firstWater = second;
			assert( simd_equal( firstWater.south, second.south ) &&
					simd_equal( firstWater.north, second.north ) );
			assert( simd_distance( firstWater.trough, second.trough ) < .1f );
			landing( b.m, b.shift + second.south, b.m, b.shift + second.south, 1, second.stagger );
			landing( b.m, b.shift + second.north, b.m, b.shift + second.north, -1, second.stagger );
		}
		const auto pair = path( dock ? road : spans, cuts );
		assert( pair.south.y >= -786 && pair.south.y <= -720 );
		assert( dock ? std::abs( pair.north.y - takeoff ) < .01f
					 : pair.north.y >= 1080 && pair.north.y <= 1203 );
		if ( !lod ) {
			first = pair;
			std::printf( "Owner %d %d, elevation %.1f, trough %.1f, south x%.1f, north x%.1f\n", site.x, site.y,
						 pair.south.z, pair.trough.z, pair.south.x, pair.north.x );
		}
		assert( simd_equal( first.south, pair.south ) && simd_equal( first.north, pair.north ) );
		assert( simd_distance( first.trough, pair.trough ) < .1f );
		landing( a.m, a.shift + pair.south, b.m, b.shift + pair.south, 1, pair.stagger );
		landing( b.m, b.shift + pair.north, b.m, b.shift + pair.north, -1, pair.stagger );
		if ( lod == 0 ) {
			const V3 street = base + V3{ pair.south.x, 0, 0 };
			assert( city.room( street, 28, 169 ) && city.floor( street ) == 0 );
			assert( city.ceiling( street, 28 ) > 1000 );
		}
	}
	if ( all ) {
		Mesh sky;
		City::appendSkyline( sky, site.x, site.y );
		assert( links( sky, base ).empty() );
	}
}

Lot court() {
	for ( int n = 2; n <= 40; ++n )
		for ( int x = 1 - n; x < 0; ++x ) {
			const Lot place{ x, -n - x };
			const int y = place.y;
			if ( City::landUse( x, y ) != Use::Court || City::landUse( x, y - 1 ) != Use::Terrace )
				continue;
			const auto f = City::forecourt( x, y - 1 );
			if ( f.side > 0 && f.end > 0 )
				continue;
			const auto address =
				environment::Address::local( place.origin(), V3{ 700 + 2.5f * ( 3580.f / 3 ), 0, 0 } );
			const auto lot =
				Variation::at( City::source.uuid, City::source.data.seed, address.owner, address.key );
			if ( !lot.part( 0x4c494e45u ).pick( 1, 3 ) )
				return place;
		}
	throw std::logic_error( "No signed service court" );
}
} // namespace

int main() {
	survey( Lot{ 1, 0 }, true, true );
	survey( court(), true, true );
	for ( int x = 2; x < 80; ++x ) {
		const auto south = City::landUse( x, -1 );
		const auto f = City::forecourt( x, -1 );
		if ( ( south == Use::Terrace || south == Use::Court ) && !( f.side > 0 && f.end > 0 ) ) {
			survey( Lot{ x, 0 }, true, true );
			break;
		}
		assert( x < 79 );
	}
	survey( Lot{ 0, 0 }, false, false );
}
