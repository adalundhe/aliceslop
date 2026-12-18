// Run from the project root:
// xcrun clang++ -std=c++20 -O2 -Wall -Wextra -Werror OrraMetal/tests/CityTest.cpp OrraMetal/City.cpp -o
// /tmp/orra-city-check && /tmp/orra-city-check
#include "Game/City/City.hpp"
#include "Game/Lighting/LightRoles.hpp"
#include "tests/FlightRail.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <stdexcept>

using namespace orra;
static_assert( City::width * double( City::depth ) / 1e10 == 300 );

namespace {

// Probe the same signed static metre index used by contact, at the two
// sides of the applied strip and directly in front of the exposed iron.
void checkRungFaces( const City& city ) {
	unsigned n = 0;
	for ( const auto& site : city.supports() ) {
		if ( site.form != TravelSurface::Form::Ladder )
			continue;
		for ( float top = site.origin.z; top > site.baseZ; top -= site.rung ) {
			const auto probe = [&]( float x, float y, float offset ) {
				const auto q = site.point( x, y, top - site.origin.z + offset );
				int hits = 0;
				city.forEachBoundary( StaticTile::at( q.xy ), [&]( const City::Parcel& cell, uint32_t index,
																   const City::Boundary& b ) {
					const V3 local = q - V3{ float( cell.x ) * City::block, float( cell.y ) * City::block, 0 };
					if ( b.matter != City::Matter::Iron || simd_any( simd_abs( local - b.centre ) > b.half ) )
						return;
					assert( &city.boundaries( cell )[index] == &b );
					++hits;
				} );
				return hits;
			};
			for ( float side : { -1.f, 1.f } ) {
				assert( probe( -3.1f, side * 27, -2 ) == 1 );
				assert( probe( -3.3f, side * 27, -2 ) == 0 );
				assert( probe( -3.1f, side * 28, -2 ) == 0 );
				assert( probe( -2.9f, side * 28, -2 ) == 1 );
				assert( probe( -3.1f, side * 27, -.75f ) == 0 );
				assert( probe( -3.1f, side * 27, -3.25f ) == 0 );
			}
			++n;
		}
	}
	assert( n );
	printf( "Service ladder %u iron rungs, applied band and exposed edges verified through metre index\n", n );
}

struct Hash {
	uint64_t value = 14695981039346656037ull;
	void add( uint64_t w ) { value = ( value ^ w ) * 1099511628211ull; }
	void add( V4 v ) {
		for ( int i = 0; i < 4; ++i )
			add( std::bit_cast<uint32_t>( v[i] ) );
	}
};

// Simulate a renderer that copies each parcel once and retires unused slots.
// Retain just its digest so the route check never needs a district-sized mesh.
struct District {
	struct Batch {
		City::Parcel parcel{};
		uint64_t hash = 0;
		size_t vertices = 0, indices = 0;
	};
	City city;
	std::array<Batch, City::capacity> batches{};
	size_t builds = 0;
	bool stream( V3 centre ) {
		builds = 0;
		bool changed = city.stream( centre, [&]( const City::Parcel& p, const Mesh& m ) {
			++builds;
			assert( p.slot < City::capacity && !city.resident( p.slot ) );
			assert( m.indices.size() % 3 == 0 && m.indices.empty() == m.vertices.empty() );
			if ( m.indices.empty() )
				assert( simd_all( p.low == V3{} ) && simd_all( p.high == V3{} ) );
			Hash digest;
			for ( auto v : m.vertices ) {
				assert( simd_all( v.p.xyz >= p.low ) && simd_all( v.p.xyz <= p.high ) );
				v.p.xyz += p.origin;
				assert( std::abs( simd_length( v.n.xyz ) - 1 ) < .02f );
				assert( v.p.w >= 40 && v.p.w <= 49 );
				if ( v.p.w == 48.f )
					assert( v.uv.w > 0.f );
				assert( std::isfinite( simd_reduce_add( v.p + v.n + v.c + v.uv ) ) );
				digest.add( v.p );
				digest.add( v.n );
				digest.add( v.c );
				digest.add( v.uv );
			}
			for ( auto i : m.indices ) {
				assert( i < m.vertices.size() );
				digest.add( i );
			}
			batches[p.slot] = { p, digest.value, m.vertices.size(), m.indices.size() };
		} );
		if ( changed ) {
			for ( size_t i = 0; i < batches.size(); ++i )
				if ( !city.resident( i ) )
					batches[i] = {};
		} else
			assert( !builds );
		return changed;
	}
	uint64_t fingerprint() const {
		Hash digest;
		int last = -1;
		for ( const auto& p : city.parcels() ) {
			assert( city.resident( p.slot ) );
			int order = ( p.y + 150 ) * 400 + p.x + 200;
			assert( order > last );
			last = order;
			const auto& batch = batches[p.slot];
			const auto& q = batch.parcel;
			assert( q.x == p.x && q.y == p.y && q.lod == p.lod && batch.hash );
			assert( simd_all( p.origin == q.origin ) && simd_all( p.low == q.low ) &&
					simd_all( p.high == q.high ) );
			digest.add( batch.hash );
		}
		assert( !city.lights.empty() );
		for ( auto light : city.lights )
			digest.add( light );
		return digest.value;
	}
};

void gaslight( City& city ) {
	const V3 street{ 6, 0, 155 }, ahead{ 1, 0, 0 };
	const float total = city.gasAtEye( street, ahead );
	// Isolate actual streamed sources while leaving every obstruction in place.
	auto lamps = std::move( city.lights );
	auto sources = std::move( city.fixtures );
	auto placement = std::move( city.placement );
	auto isolate = [&]( V3 position ) {
		auto match =
			std::find_if( lamps.begin(), lamps.end(), [&]( V4 l ) { return simd_all( l.xyz == position ); } );
		assert( match != lamps.end() );
		const auto ord = size_t( match - lamps.begin() );
		city.lights.assign( 1, *match );
		city.fixtures.assign( 1, sources.at( ord ) );
		city.placement.assign( 1, placement.at( ord ) );
	};
	isolate( V3{ 385, -470, 291 } );
	const float key = city.gasAtEye( street, ahead );
	assert( key > 0 && total >= key );
	assert( city.gasAtEye( street, -ahead ) == 0 && city.gasAtEye( street, {} ) == 0 );
	assert( city.gasAtEye( { 385, -470, 291 }, ahead ) == 0 );
	assert( city.gasAtEye( { 4500, -470, 155 }, -ahead ) == 0 );
	assert( city.gasAtEye( { -1300, -470, 155 }, ahead ) == 0 );	  // Arch pier.
	assert( city.gasAtEye( { 385, -410, -80 }, { 0, -1, 0 } ) == 0 ); // Intact paving.

	// At close range the ray cuts the top of this lamp's post. The cosine
	// of the vertical angle still reduces the direct stimulus.
	constexpr double d2 = 60 * 60 + 136 * 136;
	const auto& source = city.placement.front();
	assert( source.role == fixture::Role::Street && source.axis.z == -1.f );
	const auto beam = fixture::beam( source.role );
	const double angular =
		1. + beam.fraction * ( 2. * ( beam.power + 1 ) * std::pow( 136. / std::sqrt( d2 ), beam.power ) - 1. );
	const double expected =
		angular * 120000. / ( d2 + 30000. ) * ( 1. - d2 / 16000000. ) * 60 / std::sqrt( d2 );
	assert( std::abs( city.gasAtEye( { 385, -410, 155 }, { 0, -2, 0 } ) - expected ) < 1.e-6 );
	isolate( V3{ -475, 420, 291 } );
	// The first lamp's post must still block light from a different lamp.
	assert( city.gasAtEye( { 557, -648, 155 }, -ahead ) == 0 );
	assert( city.gasAtEye( street, -ahead ) > 0 );

	isolate( V3{ 1516, 550, 222 } ); // Bell stair lantern embedded in its collision post.
	assert( city.gasAtEye( { 1516, 400, 155 }, { 0, 1, 0 } ) > 0 );
	isolate( V3{ 3750, 1860, 590 } ); // The gallery floor blocks the high sconce.
	assert( city.gasAtEye( { 3450, 1860, 225 }, ahead ) == 0 );
	assert( city.gasAtEye( { 3450, 1860, 539 }, ahead ) > 0 );
	isolate( V3{ 1890, 596, -305 } );
	assert( city.gasAtEye( { 1890, 720, -357 }, { 0, -1, 0 } ) > 0 );
	city.lights = std::move( lamps );
	city.fixtures = std::move( sources );
	city.placement = std::move( placement );
	assert( city.gasAtEye( street, ahead ) == total );
}

void boundary( District& scene ) {
	const V3 west = { 1249, 0, 0 }, east = { 1251, 0, 0 };
	assert( !scene.stream( west ) );
	auto initial = scene.fingerprint();
	try {
		scene.stream( V3{ std::numeric_limits<float>::quiet_NaN(), 0, 0 } );
		assert( false );
	} catch ( const std::invalid_argument& ) {
		assert( scene.fingerprint() == initial );
	}
	// An interrupted upload must not publish a partial window or report
	// missing batches as hits when the same transition is retried.
	int attempts = 0;
	try {
		scene.city.stream( east, [&]( const City::Parcel&, const Mesh& ) {
			if ( ++attempts == 3 )
				throw std::runtime_error( "interrupted upload" );
		} );
		assert( false );
	} catch ( const std::runtime_error& ) {
		assert( attempts == 3 && !scene.stream( west ) && scene.fingerprint() == initial );
	}
	District cold;
	assert( cold.stream( east ) && cold.builds == 110 );
	auto other = cold.fingerprint();
	assert( initial != other );
	for ( int trip = 0; trip < 10; ++trip ) {
		assert( scene.stream( east ) && scene.builds == ( trip ? 0 : 22 ) );
		assert( scene.fingerprint() == other );
		assert( scene.city.collide( V3{ 3500, 2500, 0 }, V3{ 4700, 2500, 0 }, 27 ).x == 3880 - 27 );
		assert( scene.stream( west ) && !scene.builds );
		assert( scene.fingerprint() == initial );
		assert( scene.city.ceiling( V3{ 3500, 2500, 0 } ) == 356 );
	}
	// Exercise two disjoint maximum windows and eviction after a replay
	// copy. The original must still have both Bell Street windows.
	District replay = scene;
	assert( replay.stream( V3{ -751250, -551250, 0 } ) && replay.builds == 121 );
	assert( replay.city.parcels().size() == 121 );
	assert( replay.stream( V3{ 752500, 552500, 0 } ) && replay.builds == 121 );
	for ( size_t i = 0; i < City::capacity; ++i )
		assert( replay.city.resident( i ) );
	assert( replay.stream( west ) && replay.builds == 100 );
	assert( replay.fingerprint() == initial );
	assert( scene.stream( east ) && !scene.builds && scene.fingerprint() == other );
	assert( scene.stream( west ) && !scene.builds && scene.fingerprint() == initial );
}

void landingFloors( const City& city ) {
	// Walk the probe across every riser and both ends of each flight at
	// 480 cm/s. Hold the collision body above the probe to exercise the
	// distinction between its current height and the floor under it.
	auto flight = [&]( V3 start, V2 axis, int count, float rise ) {
		V3 support = start;
		support.xy -= axis * 4.f;
		auto advance = [&]( int cm ) {
			V3 root = support;
			root.z += 48;
			V3 desired = root;
			desired.xy = start.xy + axis * float( cm );
			const V3 next = city.collide( root, desired, 28 );
			assert( simd_all( next == desired ) );
			float floor = city.landingFloor( support, next.xy );
			int index = cm < 0 ? 0 : std::min( count, cm / 32 + 1 );
			assert( floor == start.z + rise * index );
			support = { next.x, next.y, floor };
			assert( city.landingFloor( support, support.xy ) == floor );
		};
		for ( int cm = 0; cm <= count * 32 + 4; cm += 4 )
			advance( cm );
		for ( int cm = count * 32; cm >= -4; cm -= 4 )
			advance( cm );
	};
	flight( V3{ 500, 720, 0 }, V2{ 1, 0 }, 32, -16 );
	flight( V3{ 2300, 880, -512 }, V2{ 0, 1 }, 32, -16 );
	flight( V3{ 1560, 3370, 0 }, V2{ 1, 0 }, 24, 16 );

	// At the same XY, the paving spans the second flight. In the chapel
	// there is a street-level route under the gallery and its high treads.
	assert( city.landingFloor( { 2300, 876, 0 }, { 2300, 880 } ) == 0 );
	assert( city.landingFloor( { 2300, 1904, 0 }, { 2300, 1900 } ) == 0 );
	for ( float z : { 0.f, 384.f, -1024.f } )
		assert( city.landingFloor( { 3500, 2500, z }, { 3504, 2499 } ) == z );
	assert( city.landingFloor( { 2329, 3370, 0 }, { 2325, 3370 } ) == 0 );
	assert( city.floor( { 2325, 3370, 0 } ) == 0 );
	assert( city.landingFloor( { 2329, 3370, 384 }, { 2325, 3370 } ) == 384 );
	auto under = city.collide( { 2329, 3370, 0 }, { 1560, 3370, 0 }, 28 );
	assert( under.x == 1944 + 28 && city.ceiling( under ) == 180 );

	// Approach both cheeks obliquely. The wall clips the normal motion
	// while the other axis advances toward the opening.
	for ( float side : { -1.f, 1.f } ) {
		V3 start = { 478, 720 + side * 140, 32 };
		V3 desired = start + V3{ 4, -2 * side, 0 };
		V3 hit = city.collide( start, desired, 28 );
		assert( hit.x > start.x && hit.x < desired.x && hit.y == desired.y );
		assert( city.landingFloor( { start.x, start.y, 0 }, hit.xy ) == 0 );
	}
	const float nan = std::numeric_limits<float>::quiet_NaN();
	try {
		city.landingFloor( {}, { nan, 720 } );
		assert( false );
	} catch ( const std::invalid_argument& ) {
	}
	try {
		city.landingFloor( { 2300, 880, nan }, { 2300, 884 } );
		assert( false );
	} catch ( const std::invalid_argument& ) {
	}
}

// Integrate a boot-height probe. No jump, teleport, goal snapping, or alternate
// stair path. Only horizontal input, the live collision and the previous Z.
void walk( District& scene, V3& p, V3 target ) {
	auto& city = scene.city;
	int steps = std::max( 1, int( std::ceil( simd_distance( p.xy, target.xy ) / 8 ) ) );
	const V2 start = p.xy;
	const V2 v = ( target.xy - start ) / float( steps );
	for ( int i = 0; i < steps; ++i ) {
		scene.stream( p );
		V2 next = start + v * float( i + 1 );
		V3 q = city.collide( p, V3{ next.x, next.y, p.z }, 27 );
		assert( simd_distance( q.xy, next ) < .01f );
		q.z = city.floor( q );
		assert( city.landingFloor( p, q.xy ) == q.z );
		assert( simd_distance( ( q - p ).xy, v ) < .1f );
		assert( std::abs( q.z - p.z ) <= 16 );
		assert( city.ceiling( q ) - q.z >= 168 );
		p = q;
	}
	assert( simd_distance( p, target ) < 1 );
}
} // namespace

int main() {
	auto root = std::filesystem::current_path();
	std::filesystem::current_path( root / "OrraMetal" );
	bool missing = false;
	try {
		City empty;
		empty.stream( V3{} );
	} catch ( const std::runtime_error& e ) {
		missing = std::string( e.what() ).find( "district.orra" ) != std::string::npos;
	}
	std::filesystem::current_path( root );
	assert( missing );

	District scene;
	auto& city = scene.city;
	V3 p{};
	assert( !city.canStand( p ) );
	assert( !city.hasWindow() );
	assert( city.gasAtEye( { 0, 0, 155 }, { 1, 0, 0 } ) == 0 );
	assert( scene.stream( p ) && scene.builds == 100 );
	gaslight( city );
	const V3 gaze{ 1, 0, 0 };
	assert( city.hasWindow() );
	const float inStreet = city.windowAtEye( { 6, 0, 155 }, gaze );
	assert( inStreet > .1f && inStreet < 1.f );
	assert( city.windowAtEye( { 6, 0, 155 }, -gaze ) == 0.f );
	assert( city.windowAtEye( { 6, 0, -357 }, gaze ) == 0.f );
	assert( city.windowAtEye( { -4000, 0, 155 }, gaze ) == 0.f );
	assert( city.windowAtEye( { 1500, 1800, 155 }, -gaze ) == 0.f );
	assert( city.canStand( p ) && !city.canStand( V3{ 0, 0, 1 } ) );
	for ( float y : { -575.f, 575.f } ) {
		const V3 pillar{ -880, y, 0 };
		assert( city.floor( pillar ) == 0 && !city.canStand( pillar ) );
		const V3 edge = city.collide( { 0, y, 0 }, pillar, 28.f );
		assert( city.canStand( edge ) && !city.canStand( edge - V3{ .5, 0, 0 } ) );
	}
	assert( !scene.stream( p ) );
	// Sixteen oriented pew caps and two successive lips plus one ladder.
	assert( city.supports().size() == 19 );
	auto support = city.supports()[16];
	assert( support.valid() && support.form == TravelSurface::Form::Lip );
	assert( city.floor( support.point( 51, 0 ) ) == 202 );
	assert( city.floor( support.point( 51, 0, -202 ) ) == 0 );
	assert( city.room( support.point( 51, 0 ), 28, 169 ) );
	assert( !city.room( support.point( 51, 0, -202 ), 28, 169 ) );
	assert( city.collide( support.point( 1, 0 ), support.point( -3, 0 ), 28 ).x >= support.origin.x );
	assert( city.travel( support.point( 1, 0 ), support.point( -3, 0 ), 28, 131 ).x >= support.origin.x );
	assert( city.landingFloor( support.point( 51, 0 ), support.point( 95, 0 ).xy ) == 202 );
	auto initial = scene.fingerprint();
	size_t vertices = 0, indices = 0;
	for ( const auto& parcel : city.parcels() ) {
		vertices += scene.batches[parcel.slot].vertices;
		indices += scene.batches[parcel.slot].indices;
	}
	assert( vertices == 1099206 && indices == 1759755 && city.lights.size() == 138 );
	// Each detailed parcel joins four full-width channels with one
	// central square. Check wet area and depth independently of indices.
	for ( const auto& parcel : city.parcels() ) {
		if ( parcel.lod > 1 )
			continue;
		double area = 0;
		unsigned channels = 0;
		for ( const auto& b : city.boundaries( parcel ) ) {
			if ( b.matter != City::Matter::Water || b.centre.z >= -512 )
				continue;
			assert( std::abs( b.centre.z + b.half.z + 1023.9f ) < .001f );
			assert( std::abs( b.centre.z - b.half.z + 1024.f ) < .001f );
			area += 4. * b.half.x * b.half.y;
			++channels;
		}
		assert( channels == 5 && area == 2. * 122. * City::block - 122. * 122. );
	}
	printf( "Bell Street %zu vertices, %zu faces, %zu fixtures\n", vertices, indices / 3, city.lights.size() );
	boundary( scene );
	assert( city.supports()[16].id == support.id );
	landingFloors( city );
	checkFlightRails( city );
	checkRungFaces( city );
	walk( scene, p, V3{ 0, 720, 0 } );
	walk( scene, p, V3{ 2300, 720, -512 } );
	walk( scene, p, V3{ 2300, 2500, -1024 } );
	walk( scene, p, V3{ 3660, 2500, -1024 } );
	walk( scene, p, V3{ 3660, 7500, -1024 } );
	walk( scene, p, V3{ 2300, 7500, -1024 } );
	walk( scene, p, V3{ 2300, 5720, -512 } );
	walk( scene, p, V3{ 0, 5720, 0 } );
	walk( scene, p, V3{ 0, 2500, 0 } );
	walk( scene, p, V3{ 1400, 2500, 0 } );
	walk( scene, p, V3{ 1400, 3370, 0 } );
	walk( scene, p, V3{ 3500, 3370, 384 } );
	walk( scene, p, V3{ 3500, 1800, 384 } );
	walk( scene, p, V3{ 3500, 3370, 384 } );
	walk( scene, p, V3{ 1400, 3370, 0 } );
	walk( scene, p, V3{ 1400, 2500, 0 } );
	walk( scene, p, V3{ 3500, 2500, 0 } );
	// Three overlapping navigable levels separated by the bridge and vault.
	for ( float z : { 0.f, 384.f, -1024.f } )
		assert( city.floor( V3{ 3500, 2500, z } ) == z );
	assert( city.ceiling( p ) == 356 );
	assert( city.collide( p, V3{ 4700, 2500, 0 }, 27 ).x == 3880 - 27 );
	assert( city.camera( p + V3{ 0, 0, 115 }, V3{ 4550, 2500, 115 } ).x == 3880 - 10 );
	assert( city.collide( V3{ 2300, 2500, -1024 }, V3{ 2300, 3070, -1024 }, 27 ).y < 2740 );

	// A descending camera looks back uphill. At z=109 the 112 cm
	// tread at x=1752 can be missed by the foot-height floor probe.
	const V3 aim{ 1576, 3370, 109 };
	assert( city.camera( aim, { 2033, 3370, 109 } ).x == 1742 );
	assert( city.camera( aim, { 2033, 3370, 109 }, 0 ).x == 1752 );
	for ( int i = 0; i < 17; ++i ) {
		const V3 foot{ 1576.f + 32 * i, 3370, 16.f * ( i + 1 ) };
		for ( float angle : { -.14f, 0.f, .128f, .28f } ) {
			const V3 focus = foot + V3{ 0, 0, 93 };
			const V3 desired = focus + V3{ 457.f * cosf( angle ), 0, 457.f * sinf( angle ) };
			const V3 eye = city.camera( focus, desired );
			assert( eye.x > focus.x + 75 );
			for ( int t = 0; t <= 128; ++t ) {
				auto point = focus + ( eye - focus ) * ( t / 128.f );
				auto top = std::min( 384.f, ( floorf( ( point.x - 1560 ) / 32 ) + 1 ) * 16 );
				assert( point.z >= top + 9.99f );
			}
		}
	}
	// A clear view through the gap underneath must remain unobstructed.
	assert( city.camera( { 2450, 3370, 115 }, { 2040, 3370, 115 } ).x == 2040 );

	// Quayside end-to-end iron bridge and its fenced retaining wall.
	p = { 12500, 1490, 0 };
	walk( scene, p, V3{ 12500, 3490, 0 } );
	assert( city.collide( V3{ 12500, 2200, 0 }, V3{ 13800, 2200, 0 }, 27 ).x < 12700 );

	// All four primary encounters and the Provost have street approaches,
	// an underground route, and a usable western gallery.
	for ( V3 site : { V3{ -750000, 550000, 0 }, V3{ 750000, 550000, 0 }, V3{ -750000, -550000, 0 },
					  V3{ 750000, -550000, 0 }, V3{ 550000, -300000, 0 } } ) {
		p = site - V3{ 1800, 0, 0 };
		walk( scene, p, site + V3{ 1800, 0, 0 } );
		p = site + V3{ 420, 720, 0 };
		walk( scene, p, site + V3{ 2300, 720, -512 } );
		walk( scene, p, site + V3{ 2300, 2500, -1024 } );
		p = site + V3{ -3550, 3370, 0 };
		walk( scene, p, site + V3{ -2130, 3370, 384 } );
	}

	// The choir’s lantern and side window belong to its streamed
	// architecture. Replacing the cell must replace both eye evidence
	// and the light used by the renderer.
	const V3 chapel{ City::choirX * City::block, City::choirY * City::block, 0 };
	assert( scene.stream( chapel + V3{ 2980, 3370, 384 } ) );
	assert( city.hasWindow() && simd_equal( city.window().sill, City::choirWindow.sill ) &&
			city.window().strength == City::choirWindow.strength );
	const V3 playerEye = chapel + V3{ 2986, 3370, 539 };
	const float choirPower = city.windowAtEye( playerEye, gaze );
	checkRungFaces( city );
	assert( choirPower > .01f && choirPower < 1.f );
	assert( city.windowAtEye( playerEye, -gaze ) == 0.f );
	assert( city.windowAtEye( playerEye - V3{ 0, 0, 384 }, gaze ) == 0.f );
	assert( city.windowAtEye( { 6, 0, 155 }, gaze ) == 0.f );
	assert( scene.stream( V3{} ) );
	assert( simd_equal( city.window().sill, City::bellWindow.sill ) &&
			city.window().strength == City::bellWindow.strength &&
			city.windowAtEye( { 6, 0, 155 }, gaze ) == inStreet );
	auto southeast = V3{ 999944, -749944, 0 };
	auto northwest = V3{ -999944, 749944, 0 };
	assert( scene.stream( southeast ) );
	assert( city.collide( southeast, V3{ 1100000, -850000, 0 }, 27 ).x == 1000000 - 27 );
	auto right = scene.fingerprint();
	assert( scene.stream( northwest ) );
	assert( city.collide( northwest, V3{ -1100000, 850000, 0 }, 27 ).y == 750000 - 27 );
	assert( right != scene.fingerprint() );
	assert( scene.stream( V3{} ) );
	assert( initial == scene.fingerprint() );
	puts( "Street, sewer loop, chapel, balcony, wall, camera, boundaries and return passed" );
}
