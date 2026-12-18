#include "Game/Physics/Surface.hpp"
#include "Game/Physics/SurfacePacking.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <memory>
#include <stdexcept>

namespace {
using namespace orra;
using namespace orra::physics;
namespace sf = orra::physics::surface;
namespace grid = orra::chart_grid;
static_assert( grid::capacity == 1024 && sf::Ledger::capacity > grid::capacity );

constexpr uint64_t town = 1ull << 60, freeId = 5ull << 60;
constexpr unsigned busy = 879;
void require( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}
SurfaceStamp stamp( V3 p, float r = 2.f ) {
	return { simd_make_float4( p, r ), { 0, 0, 1, .004f }, { .1f, .3f, 0, .4f * r } };
}
// A sorted brute-force trace of all rows with non-zero radial and
// orientational support. Compare identities and order before the BRDF.
struct Hits {
	std::array<unsigned short, grid::capacity> row;
	unsigned n = 0;
	void append( unsigned i ) {
		require( n < row.size(), "Duplicate lookup exceeded source count" );
		row[n++] = static_cast<unsigned short>( i );
	}
};
bool accepts( const SurfaceStamp& s, V3 p, V3 geometric ) {
	const V3 axis = s.normalDepthCm.xyz;
	const V3 delta = p - s.centreRadiusCm.xyz;
	const float h = simd_dot( delta, axis );
	return simd_dot( geometric, axis ) > .55f && std::abs( h ) < s.response.w &&
		   simd_length_squared( delta - axis * h ) < s.centreRadiusCm.w * s.centreRadiusCm.w;
}
struct Case {
	grid::Atlas atlas{};
	grid::Packing pack{ atlas };
	std::array<SurfaceStamp, grid::capacity> input;
	std::array<unsigned, grid::capacity> slot;
	unsigned n = 0, peak = 0, checks = 0, hits = 0;
	void add( uint64_t id, unsigned owner, const SurfaceStamp& s ) {
		require( pack.append( id, s ) == grid::Append::Accepted, "Valid row refused" );
		slot[n] = owner;
		input[n++] = s;
	}
	unsigned check( V3 p, V3 normal, unsigned owner ) {
		Hits all, tree;
		for ( unsigned i = 0; i < n; ++i )
			if ( slot[i] == owner && accepts( input[i], p, normal ) )
				all.append( i );
		const auto r = grid::lookup( atlas, p, owner );
		unsigned trials = 0;
		require( r.first <= r.last && r.last <= atlas.used, "Bucket exceeded valid rows" );
		for ( auto i = r.first; i < r.last; ++i ) {
			const unsigned code = atlas.codes[i];
			if ( !grid::belongs( r, code ) )
				break;
			++trials;
			const unsigned j = code & grid::rowMask;
			require( j < n, "Uninitialized row entered range" );
			if ( atlas.frameSlot[j] == owner && accepts( atlas.rows[j], p, normal ) )
				tree.append( j );
		}
		require( tree.n == all.n && std::equal( all.row.begin(), all.row.begin() + all.n, tree.row.begin() ),
				 "Different signed or ordered support from brute force" );
		peak = std::max( peak, trials );
		++checks;
		hits += all.n;
		return all.n;
	}
	void report( const char* what ) const {
		std::printf( "atlas %s %u rows, %u refs, %u unbound, %u sorted checks %u real hits, max %u tested\n",
					 what, n, atlas.used, atlas.unbound, checks, hits, peak );
	}
};

// Use a real event-fed ledger, visited through the solved coordinate
// frame. Even the cold case contains 879 distinct shaded charts.
void signedGrid( V3 origin, bool hot ) {
	auto s = std::make_unique<Case>();
	auto ledger = std::make_unique<sf::Ledger>();
	Registry registry;
	const auto e = registry.create();
	require( registry.attach( e, sf::Layer{} ), "No layer" );
	const Shape panel{ Geometry::Box, { 125, 120, 2 } };
	const sf::Parcel ember{ FieldKind::Ember, .0000002, .18, .0005f };
	for ( unsigned i = 0; i < busy; ++i ) {
		const unsigned j = ( 139u * i + 17u ) % busy;
		const V3 p{ float( j % 31 ) * 2.f - 30.f, float( j / 31 ) * 2.f - 28.f, -2 };
		const auto site = sf::localSite( town + 1, Material::Wood, panel, p );
		if ( hot && ( i % 9 == 0 ) ) {
			auto accepted = sf::settle( registry, e, *ledger, site, ember, { 8, 0, 18 } );
			require( accepted.retainedKg == ember.kg, "Ledger refused hot chart" );
		} else {
			require( sf::apply( registry, e, *ledger, sf::Contact{ site, .1f } ).changed,
					 "Cold chart unchanged" );
		}
	}
	require( ledger->size() == busy, "Expected crowded distinct charts" );
	const auto before = ledger->digest();
	const auto q = simd_quaternion( .71f, simd_normalize( V3{ 0, 1, -1 } ) );
	const auto frame = sf::orientedFrame( origin, panel, q.vector );
	ledger->visit(
		town + 1, frame, [&]( const auto& row ) { s->add( town + 1, 0, row ); }, sf::Climate{ 8, 0, 18 } );
	s->pack.finish();
	require( s->atlas.count == busy && s->atlas.town == busy && s->atlas.used <= 8 * busy &&
				 !s->atlas.unbound && ledger->digest() == before,
			 "Chart submission changed matter" );
	unsigned glowing = 0;
	for ( unsigned i = 0; i < busy; ++i ) {
		const auto& row = s->input[i];
		const V3 c = row.centreRadiusCm.xyz, n = row.normalDepthCm.xyz;
		glowing += row.pigment.glow.x > 0;
		require( s->check( c, n, 0 ) > 0, "Missing centre" );
		const V3 radial = simd_act( q, V3{ 1.91f, 0, 0 } );
		require( s->check( c - radial + .77f * n, n, 0 ) > 0, "Signed support clipped" );
		if ( i % 13 == 0 ) {
			require( !s->check( c, -n, 0 ) && !s->check( c + 1.1f * n, n, 0 ) && !s->check( c, n, 1 ),
					 "Wrong plane, owner or normal" );
		}
	}
	require( s->peak < busy / 3 && bool( glowing ) == hot, "Lookup became a full scan or lost heat" );
	s->report( hot ? "inclined hot" : "inclined cold" );
}

void corners() {
	auto s = std::make_unique<Case>();
	constexpr unsigned count = grid::capacity;
	const auto target = []( unsigned i ) { return ( 413u * i + 117u ) & grid::rowMask; };
	for ( unsigned i = 0; i < count; ++i )
		s->add( freeId + i, target( i ) + 1u, stamp( V3{} ) );
	require( s->pack.append( freeId + count, stamp( V3{} ) ) == grid::Append::Capacity,
			 "Silent truncation after maximum density" );
	for ( unsigned i = count; i-- > 0; )
		s->pack.place( freeId + i, target( i ) );
	s->pack.finish();
	require( s->atlas.count == count && s->atlas.used == grid::entries && !s->atlas.town && !s->atlas.unbound,
			 "Eight-way bound" );
	for ( unsigned i = 0; i < count; ++i ) {
		const V3 p{ ( i & 1 ) ? .1f : -.1f, ( i & 2 ) ? .1f : -.1f, ( i & 4 ) ? .1f : -.1f };
		require( s->check( p, V3{ 0, 0, 1 }, target( i ) + 1 ) == 1, "Owner alias" );
	}
	require( !s->check( V3{}, V3{ 0, 0, 1 }, 0 ) && s->peak == 1, "Full owner scan" );
	s->report( "1024 co-located moving owners" );
	// Reuse this exact upload with only the compact source path and then empty.
	grid::Packing compact( s->atlas );
	sf::Writer ordinary( V3{} );
	for ( unsigned i = 0; i < 32; ++i ) {
		const auto v = stamp( V3{} );
		require( compact.append( town + i, v ) == grid::Append::Accepted, "Compact append refused" );
		ordinary.add( town + i, v );
	}
	compact.finish();
	const auto small = ordinary.finish();
	require( !s->atlas.count && !s->atlas.used && !s->atlas.town && small.count == 32 &&
				 surfaceCandidates( small, V3{} ) == ~0u,
			 "Stale expanded page shadowed compact page" );
	grid::Packing empty( s->atlas );
	empty.finish();
	require( !grid::lookup( s->atlas, V3{}, 1 ).last && !s->atlas.count, "Stale rows after empty page" );
}

void signedCollisions() {
	require( surfaceCellKey( -1, -1, 1 ) == surfaceCellKey( 1, 1, 1 ) &&
				 grid::code( -1, -1, 1, 0 ) != grid::code( 1, 1, 1, 0 ),
			 "Opposed signed cells alias" );
	require( grid::cell( -.01f ) == -1 && grid::cell( -8.f ) == -1 && grid::cell( -8.001f ) == -2 &&
				 grid::cell( 8.f ) == 1 && grid::cell( .0f ) == 0,
			 "Signed cell floor" );
	auto s = std::make_unique<Case>();
	const V3 first{ 4, 4, 4 }, up{ 0, 0, 1 };
	// Construct an exact full-hash collision between two different
	// owner slots. A lookup must still reject the opposite mark.
	const unsigned k = ( 1024u | ( 1024u << 11u ) | ( 512u << 22u ) ) - 2654435761u;
	const int x = int( k & 2047u ) - 1024, y = int( ( k >> 11u ) & 2047u ) - 1024, z = int( k >> 22u ) - 512;
	const V3 second = V3{ float( x ), float( y ), float( z ) } * 8.f + 4.f;
	require( grid::code( 0, 0, 0, 0 ) == grid::code( x, y, z, 1 ), "Missing intentional alias" );
	for ( unsigned i = 0; i < busy - 2; ++i )
		s->add( town + i, 0, stamp( first ) );
	s->add( freeId, 1, stamp( second ) );
	s->add( freeId + 1, grid::unassigned, stamp( first ) );
	// The last dynamic owner disappears before frame-slot binding.
	s->pack.place( freeId, 0 );
	s->pack.finish();
	require( s->atlas.unbound == 1 && s->atlas.town == busy - 2 && s->check( first, up, 0 ) == busy - 2 &&
				 s->check( second, up, 1 ) == 1 && !s->check( first, up, 1 ) && !s->check( second, up, 0 ) &&
				 s->peak == busy - 1,
			 "Coincident mark duplication, missing owner leaked or wrong full-hash rejection" );
	s->report( "true coincident overlap and exact hash collision" );
}
// Before the cell guard, an empty pixel could enter every chart in a
// distant full-hash alias and reject all of them only at the owner test.
void coverage() {
	const V3 up{ 0, 0, 1 }, first{ 4, 4, 4 };
	auto s = std::make_unique<Case>();
	for ( unsigned i = 0; i < busy - 2; ++i )
		s->add( town + i, 0, stamp( first ) );
	s->add( freeId, 1, stamp( first ) );
	// This owner retires before binding. An unbound outlier must not
	// disable rejection of empty pixels for the visible slots.
	s->add( freeId + 1, grid::unassigned, stamp( V3{ 610000, -330000, 0 } ) );
	s->pack.place( freeId, 0 );
	s->pack.finish();
	const auto box = s->atlas.bounds;
	require( !box.minX && !box.minY && !box.minZ && !box.maxX && !box.maxY && !box.maxZ &&
				 s->atlas.unbound == 1,
			 "Empty or unbound cells enlarged the box" );
	const unsigned k = ( 1024u | ( 1024u << 11u ) | ( 512u << 22u ) ) - 2654435761u;
	const int x = int( k & 2047u ) - 1024, y = int( ( k >> 11u ) & 2047u ) - 1024, z = int( k >> 22u ) - 512;
	const V3 alias = V3{ float( x ), float( y ), float( z ) } * 8.f + 4.f;
	require( grid::code( 0, 0, 0, 0 ) == grid::code( x, y, z, 1 ), "Expected exact distant alias" );
	s->atlas.bounds = { 1, 0, 0, 0, 0, 0 };
	const auto before = grid::lookup( s->atlas, alias, 1 );
	unsigned previous = 0;
	for ( auto i = before.first; i < before.last && grid::belongs( before, s->atlas.codes[i] ); ++i )
		++previous;
	require( previous == busy - 2 && !s->check( alias, up, 1 ), "Missing cold-query control" );
	s->atlas.bounds = box;
	const auto after = grid::lookup( s->atlas, alias, 1 );
	require( after.last == after.first && !s->check( alias, up, 1 ) && s->check( first, up, 0 ) == busy - 2 &&
				 s->check( first, up, 1 ) == 1 && !s->check( first, up, 2 ),
			 "Bounded lookup changed visible coverage" );
	std::printf( "Coverage guard distant cell %u prior candidates, %u now, visible 877 town + 1 moving\n",
				 previous, after.last - after.first );
	// Probe both sides of the short range in all three lanes. Eight
	// signed cells share each exact corner, even for a shifted origin.
	for ( const float pos :
		  { -262152.f, -262144.f, -262136.f, -2504.f, 0.f, 2496.f, 262136.f, 262144.f, 262152.f } ) {
		for ( int axis = 0; axis < 3; ++axis ) {
			auto scene = std::make_unique<Case>();
			V3 corner{ -24, 32, -8 };
			corner[axis] = pos;
			for ( unsigned i = 0; i < 33; ++i )
				scene->add( town + i, 0, stamp( corner ) );
			scene->pack.finish();
			const auto& b = scene->atlas.bounds;
			require( ( b.minX > b.maxX ) == ( pos <= -262144.f || pos >= 262144.f ),
					 "Coverage narrowed a distant upload" );
			for ( unsigned i = 0; i < 8; ++i ) {
				const V3 p =
					corner + V3{ ( i & 1 ) ? .25f : -.25f, ( i & 2 ) ? .25f : -.25f, ( i & 4 ) ? .25f : -.25f };
				require( scene->check( p, up, 0 ) == 33 && !grid::lookup( scene->atlas, p, 1 ).last,
						 "Signed corner or absent slot lost its class" );
			}
		}
	}
	std::puts( "Coverage signed cells, escaped ranges, unbound and active owners passed" );
}
void seams() {
	auto s = std::make_unique<Case>();
	const V3 up{ 0, 0, 1 };
	const int transitions[]{ -8192, -4096, 0, 4096, 8192 };
	auto invalid = stamp( V3{} );
	invalid.normalDepthCm.xyz = V3{};
	require( s->pack.append( town, invalid ) == grid::Append::Invalid, "Missing normal accepted" );
	for ( unsigned i = 0; i < busy; ++i ) {
		const V3 p{ float( transitions[i % 5] ), float( transitions[( i / 5 ) % 5] ),
					float( transitions[( i / 25 ) % 5] ) };
		s->add( town + i, 0, stamp( p ) );
	}
	require( s->pack.append( town, stamp( V3{} ) ) == grid::Append::Unsorted, "Unsorted receiver accepted" );
	s->pack.finish();
	require( s->atlas.used == busy * 8, "Region seam lost overlap references" );
	for ( unsigned i = 0; i < 125; ++i ) {
		const auto c = s->input[i].centreRadiusCm.xyz;
		for ( unsigned j = 0; j < 8; ++j ) {
			const V3 p = c + V3{ ( j & 1 ) ? .1f : -.1f, ( j & 2 ) ? .1f : -.1f, ( j & 4 ) ? .1f : -.1f };
			require( s->check( p, up, 0 ) >= 7, "Region seam lost a row" );
		}
	}
	s->report( "signed region corners" );
}
} // namespace
int main() {
	std::setbuf( stdout, nullptr );
	signedGrid( V3{}, false );
	signedGrid( V3{ 2500, -2500, 239 }, true );
	signedCollisions();
	coverage();
	seams();
	corners();
	std::printf( "Atlas passed %zu B upload, %zu B host scratch\n", sizeof( grid::Atlas ),
				 sizeof( grid::Packing ) );
	return 0;
}
