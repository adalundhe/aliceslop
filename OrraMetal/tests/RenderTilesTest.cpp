#include "Game/City/City.hpp"
#include "Game/Visibility/RenderTiles.hpp"
#include "Game/Visibility/Skyline.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <type_traits>

using namespace orra;
namespace {
using Clock = std::chrono::steady_clock;
using D2 = simd_double2;
using D4 = simd_double4;
static_assert( sizeof( RenderTiles ) == sizeof( std::shared_ptr<const void> ) );
static_assert( std::is_trivially_copyable_v<RenderTiles::Plan> );

template <class Error = std::invalid_argument, class F> void invalid( F f ) {
	try {
		f();
		assert( false );
	} catch ( const Error& ) {
	}
}
void face( Mesh& mesh, V3 a, V3 b, V3 c ) {
	for ( V3 p : { a, b, c } ) {
		mesh.indices.push_back( uint32_t( mesh.vertices.size() ) );
		mesh.vertices.push_back( { simd_make_float4( p, 40.f ), {}, {}, {} } );
	}
}

// Independent separating-axis oracle for closed 2D tile/triangle overlap.
bool covers( const Mesh& mesh, uint32_t start, D2 low ) {
	auto point = [&]( int j ) {
		const V3 a = mesh.vertices.at( mesh.indices.at( start + j ) ).p.xyz;
		return D2{ a.x, a.y } - low;
	};
	const D2 a = point( 0 ), b = point( 1 ), c = point( 2 );
	constexpr double unit = StaticTile::centimetres;
	if ( simd_any( simd_min( a, simd_min( b, c ) ) > unit ) ||
		 simd_any( simd_max( a, simd_max( b, c ) ) < 0. ) )
		return false;
	for ( D2 e : { b - a, c - b, a - c } ) {
		const D2 n{ -e.y, e.x };
		const double p = simd_dot( a, n ), q = simd_dot( b, n ), r = simd_dot( c, n );
		const double first = std::min( { p, q, r } ), last = std::max( { p, q, r } );
		const double lo = unit * ( std::min( n.x, 0. ) + std::min( n.y, 0. ) );
		const double hi = unit * ( std::max( n.x, 0. ) + std::max( n.y, 0. ) );
		if ( last < lo || first > hi )
			return false;
	}
	return true;
}

size_t verifyTile( const RenderTiles& ranges, const Mesh& mesh, V3 origin, StaticTile key ) {
	std::vector<uint8_t> hits( mesh.indices.size() / 3 );
	unsigned stop = 0;
	ranges.each( key, [&]( uint32_t first, uint32_t count ) {
		assert( first >= stop && count && first % 3 == 0 && count % 3 == 0 &&
				first + count <= mesh.indices.size() );
		for ( uint32_t j = first; j < first + count; j += 3 )
			++hits[j / 3];
		stop = first + count;
	} );
	const V2 lo = key.lowCm() - origin.xy;
	size_t total = 0;
	for ( uint32_t i = 0; i < mesh.indices.size(); i += 3 ) {
		bool expected = covers( mesh, i, D2{ lo.x, lo.y } );
		if ( hits[i / 3] != expected ) {
			std::fprintf( stderr, "Tile (%d,%d) local %.6g %.6g triangle %u expected %d got %d\n", key.x, key.y,
						  lo.x, lo.y, i / 3, int( expected ), int( hits[i / 3] ) );
			for ( int j = 0; j < 3; ++j ) {
				const V3 p = mesh.vertices[mesh.indices[i + j]].p.xyz;
				std::fprintf( stderr, " (%.10g,%.10g,%.10g)", p.x, p.y, p.z );
			}
			std::fprintf( stderr, "\n" );
		}
		assert( hits[i / 3] == expected );
		total += expected;
	}
	return total;
}

M4 orthographic( V3 centre, float half ) {
	const float s = 1.f / half;
	return simd_transpose( simd_matrix( V4{ s, 0, 0, -centre.x * s }, V4{ 0, s, 0, -centre.y * s },
										V4{ 0, 0, .5f * s, .5f - .5f * s * centre.z }, V4{ 0, 0, 0, 1 } ) );
}
M4 perspective( V3 eye, V3 aim, float scale, float near, float far ) {
	const V3 f = simd_normalize( aim - eye ), r = simd_normalize( simd_cross( V3{ 0, 0, 1 }, f ) ),
			 u = simd_cross( f, r );
	auto row = [&]( V3 d ) { return simd_make_float4( d, -simd_dot( d, eye ) ); };
	V4 z = row( f ) * ( -near / ( far - near ) );
	z.w += near * far / ( far - near );
	return simd_transpose( simd_matrix( row( r ) * scale + row( f ) * .00038f,
										row( u ) * ( scale * 16.f / 9.f ) - row( f ) * .00064f, z, row( f ) ) );
}

// Clip the original triangle in homogeneous coordinates, independently
// of both Visibility::intersects and the world tile implementation.
bool visible( M4 clip, V3 translate, const Mesh& mesh, uint32_t start ) {
	std::array<D4, 12> a{}, b{};
	unsigned common = 63;
	for ( int j = 0; j < 3; ++j ) {
		const V3 point = mesh.vertices[mesh.indices[start + j]].p.xyz + translate;
		const V4 p = simd_mul( clip, simd_make_float4( point, 1.f ) );
		common &= unsigned( p.x < -p.w ) | ( unsigned( p.x > p.w ) << 1 ) | ( unsigned( p.y < -p.w ) << 2 ) |
				  ( unsigned( p.y > p.w ) << 3 ) | ( unsigned( p.z < 0.f ) << 4 ) |
				  ( unsigned( p.z > p.w ) << 5 );
		a[j] = D4{ p.x, p.y, p.z, p.w };
	}
	if ( common )
		return false;
	int count = 3;
	for ( int k = 0; k < 6; ++k ) {
		auto distance = [&]( D4 p ) { return k == 4 ? p.z : p.w + ( k % 2 ? -p[k / 2] : p[k / 2] ); };
		int next = 0;
		for ( int j = 0; j < count; ++j ) {
			const D4 q = a[j], r = a[( j + 1 ) % count];
			const double u = distance( q ), v = distance( r );
			if ( u >= 0. )
				b.at( next++ ) = q;
			if ( ( u < 0. ) != ( v < 0. ) )
				b.at( next++ ) = q + ( r - q ) * ( u / ( u - v ) );
		}
		if ( next == 0 )
			return false;
		count = next;
		std::swap( a, b );
	}
	return true;
}

struct Counts {
	size_t total = 0, kept = 0, draws = 0, visited = 0, actual = 0;
	void verify( const RenderTiles& ranges, const Mesh& mesh, V3 delta, M4 clip ) {
		const auto n = uint32_t( mesh.indices.size() );
		const Visibility volume( clip );
		uint32_t cursor = 0, calls = 0;
		auto reject = [&]( uint32_t stop ) {
			assert( cursor <= stop && stop <= n && stop % 3 == 0 );
			for ( ; cursor < stop; cursor += 3 )
				assert( !visible( clip, delta, mesh, cursor ) );
		};
		const auto plan = ranges.plan( volume, delta, false, n );
		ranges.submit( volume, delta, false, n, [&]( uint32_t first, uint32_t count ) {
			assert( first == plan.draws.at( calls ).first && count == plan.draws.at( calls ).count );
			reject( first );
			assert( count && count % 3 == 0 && count <= n - cursor );
			cursor += count;
			kept += count / 3;
			++calls;
		} );
		reject( n );
		total += n / 3;
		draws += calls;
		assert( calls <= RenderTiles::maxDraws && calls == plan.size );
		const auto all = ranges.plan( volume, delta, true, n );
		assert( all.size == unsigned( n != 0 ) );
		if ( n )
			assert( all.draws.front().first == 0 && all.draws.front().count == n );
	}
};

void synthetic() {
	RenderTiles packets;
	Mesh mesh;
	const V3 origin{ -750000, 550000, 0 };
	const auto tile = StaticTile::at( origin.xy );
	const Visibility view( orthographic( {}, 1.f ) );
	assert( !packets.bytes() && !packets.plan( view, {}, false, 0 ).size );
	// A crossing fraction far below one binary64 ulp at 100 cm.
	// The determinant must retain the sign of the tiny local offset.
	for ( float offset : { -0x1p-80f, 0.f, 0x1p-80f } ) {
		Mesh sliver;
		face( sliver, V3{ offset, -100, 0 }, V3{ 200, 100, 0 }, V3{ offset, -100, 200 } );
		const auto strip = RenderTiles::compile( sliver, origin );
		unsigned lower = 0, upper = 0;
		strip.each( { tile.x + 1, tile.y - 1 }, [&]( uint32_t, uint32_t count ) { lower += count; } );
		strip.each( tile, [&]( uint32_t, uint32_t count ) { upper += count; } );
		assert( ( lower == 3 ) == ( offset >= 0.f ) && ( upper == 3 ) == ( offset <= 0.f ) );
	}

	// Exact corners, edges on signed boundaries, vertical walls, degenerate
	// points and long overhanging triangles with no vertex in the test tile.
	face( mesh, V3{ 0, 0, 0 }, V3{ 100, 0, 0 }, V3{ 0, 100, 0 } );
	face( mesh, V3{ -100, -100, 0 }, V3{ 0, 0, 0 }, V3{ -100, 0, 0 } );
	face( mesh, V3{ -400, 300, 0 }, V3{ 300, -400, 0 }, V3{ -400, 300, 900 } );
	face( mesh, V3{ 100, 100, 0 }, V3{ 100, 100, 900 }, V3{ 100, 100, 300 } );
	face( mesh, V3{ -2000, -2200, 0 }, V3{ 2800, -900, 0 }, V3{ -150, 2900, 500 } );
	const float below = std::nextafter( -100.f, -200.f ), above = std::nextafter( -100.f, 0.f );
	face( mesh, V3{ below, -100, 1 }, V3{ -100, above, 2 }, V3{ above, below, 3 } );
	for ( int i = 0; i < 600; ++i ) {
		auto point = [&]( int k ) {
			return V3{ float( ( i * ( 13 + k ) + k ) % 17 - 8 ) * 50.f,
					   float( ( i * ( 23 - k ) - k + 25 ) % 19 - 9 ) * 50.f, float( i % 21 ) };
		};
		face( mesh, point( 2 ), point( 9 ), point( 12 ) );
	}
	packets.build( mesh, origin );
	for ( int x = -6; x <= 6; ++x )
		for ( int y = -6; y <= 6; ++y )
			verifyTile( packets, mesh, origin, { tile.x + x, tile.y + y } );
	const auto copy = packets;
	assert( copy.sharesStorageWith( packets ) );
	auto visibility = copy.plan( view, {}, false, uint32_t( mesh.indices.size() ) );
	assert( visibility.size > 0 && copy.bytes() > 0 && copy.runCount() > 0 );
	packets = {};
	assert( copy.bytes() && !packets.bytes() && !copy.sharesStorageWith( packets ) );
	assert( verifyTile( copy, mesh, origin, tile ) > 0 );
	invalid<std::logic_error>( [&] { copy.plan( view, {}, false, 3 ); } );
	invalid( [&] { RenderTiles::compile( mesh, V3{ 1, 0, 0 } ); } );
	invalid( [&] { RenderTiles::compile( mesh, V3{ 0, 0, 1 } ); } );
	invalid( [&] { RenderTiles::compile( mesh, V3{ NAN, 0, 0 } ); } );
	mesh.indices.pop_back();
	invalid( [&] { RenderTiles::compile( mesh, {} ); } );
	mesh.indices.push_back( UINT32_MAX );
	invalid<std::out_of_range>( [&] { RenderTiles::compile( mesh, {} ); } );
	mesh.indices.back() = 0;
	mesh.vertices.front().p.x = INFINITY;
	invalid( [&] { RenderTiles::compile( mesh, {} ); } );

	// Centroid and projected bounds straddle the camera through empty air.
	// Both tile runs lie outside. One shared page must submit no triangles.
	Mesh split;
	for ( float side : { -1.f, 1.f } ) {
		const float x = side * 550.f;
		face( split, V3{ x, -120.f, 0 }, V3{ x, 180.f, 0 }, V3{ x, 180.f, 400 } );
	}
	packets.build( split, origin );
	assert( !packets.plan( view, {}, false, 6 ).size );
	const auto old = packets;
	packets.build( {}, origin );
	assert( !packets.bytes() && old.bytes() > 0 );
	assert( old.plan( view, V3{ -550, 0, 0 }, false, 6 ).size == 1 );

	Mesh longWall;
	face( longWall, V3{ -120000, 0, 0 }, V3{ 120000, 0, 0 }, V3{ 120000, 0, 550 } );
	const auto wall = RenderTiles::compile( longWall, {} );
	assert( wall.runCount() == 2 ); // One span either side of y=0.
	assert( verifyTile( wall, longWall, {}, { -1201, -1 } ) == 1 );
	assert( verifyTile( wall, longWall, {}, { -1202, -1 } ) == 0 );
	assert( verifyTile( wall, longWall, {}, { 1199, -1 } ) == 1 );
	assert( verifyTile( wall, longWall, {}, { 1199, -2 } ) == 0 );
	assert( verifyTile( wall, longWall, {}, { 1199, 0 } ) == 1 );
	assert( verifyTile( wall, longWall, {}, { 1200, 0 } ) == 1 );
	assert( verifyTile( wall, longWall, {}, { 1201, 0 } ) == 0 );

	// Every corner contact is present without inventing an extra city ID.
	Mesh point;
	face( point, V3{ 0, 0, 0 }, V3{ 0, 0, 800 }, V3{ 0, 0, 200 } );
	const auto corner = RenderTiles::compile( point, {} );
	assert( ( StaticTile::at( V2{} ) == StaticTile{ 0, 0 } ) );
	for ( int x = -1; x <= 0; ++x )
		for ( int y = -1; y <= 0; ++y )
			assert( verifyTile( corner, point, {}, { x, y } ) == 1 );
	const V3 edge{ City::width * .5f, City::depth * .5f, 0 };
	const auto outside = RenderTiles::compile( point, edge );
	assert( verifyTile( outside, point, edge, { StaticTile::halfWidth - 1, StaticTile::halfDepth - 1 } ) == 1 );
	outside.each( StaticTile::at( edge.xy ), []( auto, auto ) { assert( false ); } );

	Mesh line;
	for ( int n = 0; n < 13; ++n ) {
		for ( int i = 0; i < 64; ++i )
			face( line, V3{ -90, 0, 0 }, V3{ 90, 0, 0 }, V3{ 0, 0, 90 } );
		for ( int i = 0; i < 64 * ( 2 + n ); ++i )
			face( line, V3{ 300, 0, 0 }, V3{ 390, 0, 0 }, V3{ 320, 0, 90 } );
	}
	Counts count;
	count.verify( RenderTiles::compile( line, {} ), line, {}, orthographic( {}, 1 ) );
	assert( count.draws == RenderTiles::maxDraws && count.kept < count.total );
}

void district( V3 origin ) {
	City city;
	Counts counts;
	const M4 views[]{
		perspective( V3{ -265, 55, 194 }, V3{ 0, 0, 146 }, 1.54f, 2, 100000 ),
		perspective( V3{ -265, 55, 194 }, V3{ 0, 0, 146 }, 6.5f, 2, 100000 ),
		perspective( V3{ 0, 0, 146 }, V3{ -265, 55, 194 }, 1.6f, 2, 100000 ),
		perspective( V3{ 1340, 1158, 702 }, V3{ 120, 0, 149 }, WindowScale, WindowNearCm, WindowFarCm ),
		orthographic( V3{ 0, 0, -300 }, 4000 ),
		orthographic( V3{ -160, 44, 130 }, 140 ) };
	const bool changed = city.stream( origin, [&]( const City::Parcel& p, const Mesh& mesh ) {
		auto page = RenderTiles::compile( mesh, p.origin );
		for ( auto clip : views )
			counts.verify( page, mesh, p.origin - origin, clip );
		if ( mesh.indices.empty() )
			return;
		const StaticTile base = StaticTile::at( p.origin.xy );
		for ( int i = 0; i < 6; ++i ) {
			const auto& vertex = mesh.vertices.at( mesh.indices[i * mesh.indices.size() / 6] );
			const auto cell = StaticTile::at( vertex.p.xy );
			const StaticTile key{ base.x + cell.x, base.y + cell.y };
			counts.visited += mesh.indices.size() / 3;
			const auto n = verifyTile( page, mesh, p.origin, key );
			counts.actual += n;
			assert( n );
		}
	} );
	assert( changed && counts.kept > 0 && counts.kept < counts.total && counts.actual > 0 );
	std::fprintf( stderr,
				  "Tiles (%.0f,%.0f) %zu/%zu triangles, %zu draws, %zu memberships over %zu independent "
				  "triangle/tile tests\n",
				  origin.x, origin.y, counts.kept, counts.total, counts.draws, counts.actual, counts.visited );
}

void slopeChanges() {
	Mesh mesh;
	// Both orders, integral endpoint deltas -3..3, fractional controls,
	// a partial first strip, a shared corner and a slope change in the middle.
	for ( int transpose = 0; transpose < 2; ++transpose )
		for ( float phase : { -23.f, 0.f, .5f, 79.f } )
			for ( int slope = -2; slope <= 2; ++slope )
				for ( int turn = -1; turn <= 1; ++turn ) {
					auto p = [&]( int row, int col ) {
						const float x = float( col ) + phase, y = float( row ) + phase;
						return transpose ? V3{ y, x, 1 } : V3{ x, y, 1 };
					};
					auto a = p( -1200, -1200 * slope ), b = p( 0, 1200 * turn ), c = p( 1200, 1200 * slope );
					face( mesh, a, b, c );
					face( mesh, c, b, a );
				}
	const auto page = RenderTiles::compile( mesh, {} );
	for ( int x = -26; x <= 26; ++x )
		for ( int y = -26; y <= 26; ++y )
			verifyTile( page, mesh, {}, { x, y } );
}
void longStrips() {
	Mesh mesh;
	// Long diagonal, transposed, reverse winding and discontinuous slope
	// changes. Exercise count rollover and spans wider than the delta field.
	face( mesh, V3{ -30000, -30000, 0 }, V3{ 32000, -30000, 0 }, V3{ 32000, 32000, 200 } );
	face( mesh, V3{ 32000, 32000, 200 }, V3{ -30000, -30000, 0 }, V3{ 32000, -30000, 0 } );
	face( mesh, V3{ -12500, 32000, 400 }, V3{ 12500, -32000, 200 }, V3{ 17000, 12500, 100 } );
	face( mesh, V3{ -32000, 13850, 0 }, V3{ 32000, 13850, 0 }, V3{ 8000, 13851, 150 } );
	const auto page = RenderTiles::compile( mesh, {} );
	for ( int y = -321; y <= 320; ++y ) {
		for ( int x : { -301, -300, -190, 0, 128, 319, 320, y - 1, y, y + 1 } )
			verifyTile( page, mesh, {}, { x, y } );
	}
	Counts check;
	for ( float y : { -29000.f, 0.f, 13850.f, 30200.f } )
		check.verify( page, mesh, {}, orthographic( V3{ y, y, 100 }, 300 ) );
}

void skyline() {
	using Far = Skyline<int>;
	for ( int px : { -3, 8 } ) {
		const int py = px < 0 ? 2 : -10;
		const V3 origin{ ( px + int( px < 0 ) ) * Far::pageCm, ( py + int( py < 0 ) ) * Far::pageCm, 0 };
		Mesh page;
		for ( int y = 0; y < Far::pageSide; ++y )
			for ( int x = 0; x < Far::pageSide; ++x )
				City::appendSkyline( page, px * Far::pageSide + x, py * Far::pageSide + y );
		for ( auto& v : page.vertices )
			v.p.xyz -= origin;
		assert( !page.indices.empty() );
		const auto ranges = RenderTiles::compile( page, origin );
		const auto base = StaticTile::at( origin.xy );
		for ( int j = 0; j < 6; ++j ) {
			const V3 p = page.vertices.at( page.indices[j * page.indices.size() / 6] ).p.xyz;
			const auto local = StaticTile::at( p.xy );
			assert( verifyTile( ranges, page, origin, { base.x + local.x, base.y + local.y } ) > 0 );
		}
		Counts checks;
		const V3 shift{ 2500.f, -2500.f, 0 };
		checks.verify( ranges, page, shift, orthographic( page.vertices.front().p.xyz + shift, 2500.f ) );
		assert( checks.kept > 0 && checks.kept <= checks.total );
		std::fprintf( stderr, "Tiles skyline signed page %d %d, %zu runs and %zu bytes for %zu triangles\n", px,
					  py, ranges.runCount(), ranges.bytes(), checks.total );
	}
}

// The real skyline page already owns its tile resource. The mock batch
// retains the source index count only, so there is no second compilation.
void skylineWindow() {
	using Far = Skyline<uint32_t>;
	Far horizon;
	City city;
	auto load = [&]( V3 origin, int expected ) {
		city.stream( origin );
		int pages = 0;
		size_t added = 0;
		const size_t before = horizon.tileBytes();
		const auto begin = Clock::now();
		horizon.stream( origin, city.parcels(), [&]( const Mesh& mesh ) {
			added += mesh.indices.size() / 3;
			++pages;
			return uint32_t( mesh.indices.size() );
		} );
		const auto ms = std::chrono::duration<double, std::milli>( Clock::now() - begin ).count();
		const size_t after = horizon.tileBytes();
		assert( pages == expected && added > 0 && after > before );
		size_t active = 0;
		horizon.submit( Visibility( matrix_identity_float4x4 ), origin, true,
						[&]( uint32_t n, V3, uint32_t first, uint32_t count ) {
							assert( first <= n && count <= n - first );
							active += count;
						} );
		assert( active == horizon.indexCount() );
		std::fprintf( stderr,
					  "Tiles skyline %d new pages, %zu triangles, %zu added tile bytes (%zu resident), %.3f ms "
					  "including mesh construction\n",
					  pages, added, after - before, after, ms );
	};
	load( {}, Far::window * Far::window );
	load( V3{ Far::pageCm, 0, 0 }, Far::window );
}
void stream() {
	City city;
	std::array<RenderTiles, City::capacity> pages;
	std::vector<double> changes, copyUs, lookupMs;
	std::array<uint32_t, City::capacity> indices{};
	size_t visibleIndices = 0;
	const Visibility views[]{
		Visibility( perspective( V3{ -265, 55, 194 }, V3{ 0, 0, 146 }, 1.54f, 2, 100000 ) ),
		Visibility( orthographic( {}, 4000.f ) ) };
	size_t peak = 0, initial = 0, runs = 0, triangles = 0;
	auto move = [&]( V3 p ) {
		double ms = 0.;
		bool changed = city.stream( p, [&]( const City::Parcel& parcel, const Mesh& mesh ) {
			indices[parcel.slot] = uint32_t( mesh.indices.size() );
			const auto start = Clock::now();
			pages.at( parcel.slot ) = RenderTiles::compile( mesh, parcel.origin );
			ms += std::chrono::duration<double, std::milli>( Clock::now() - start ).count();
			if ( changes.empty() ) {
				triangles += mesh.indices.size() / 3;
				runs += pages[parcel.slot].runCount();
			}
		} );
		assert( changed );
		size_t bytes = 0;
		for ( size_t i = 0; i < pages.size(); ++i ) {
			if ( !city.resident( i ) )
				pages[i] = {};
			bytes += pages[i].bytes();
		}
		if ( changes.empty() )
			initial = bytes;
		peak = std::max( peak, bytes );
		changes.push_back( ms );
		const auto begin = Clock::now();
		const auto snapshot = pages;
		const auto copied = Clock::now();
		for ( size_t i = 0; i < pages.size(); ++i )
			assert( snapshot[i].sharesStorageWith( pages[i] ) == ( snapshot[i].bytes() > 0 ) );
		const auto lookup = Clock::now();
		for ( const auto& volume : views )
			for ( const auto& parcel : city.parcels() ) {
				const V3 delta = parcel.origin - p;
				if ( !volume.intersects( parcel.low + delta, parcel.high + delta ) )
					continue;
				const auto plan = snapshot[parcel.slot].plan( volume, delta, false, indices[parcel.slot] );
				for ( const auto& span : plan )
					visibleIndices += span.count;
			}
		lookupMs.push_back( std::chrono::duration<double, std::milli>( Clock::now() - lookup ).count() );
		copyUs.push_back( std::chrono::duration<double, std::micro>( copied - begin ).count() );
	};
	for ( int i = 0; i <= 12; ++i )
		move( V3{ 2500.f * i, 0, 0 } );
	auto unchanged = []( const auto&, const auto& ) { assert( false ); };
	assert( !city.stream( V3{ 30001, 0, 0 }, unchanged ) );
	for ( int i = 0; i < 10; ++i )
		assert( city.stream( V3{ i % 2 ? 30000.f : 27500.f, 0, 0 }, unchanged ) );
	std::sort( copyUs.begin(), copyUs.end() );
	std::sort( lookupMs.begin(), lookupMs.end() );
	assert( visibleIndices > 0 );
	std::fprintf( stderr,
				  "Tiles 13 ownership copies median %.3f us max %.3f, paired camera and light queries %.3f ms "
				  "max %.3f (%zu indices)\n",
				  copyUs[6], copyUs.back(), lookupMs[6], lookupMs.back(), visibleIndices );

	std::sort( changes.begin() + 1, changes.end() );
	std::fprintf( stderr,
				  "Tiles initial %zu triangles, %zu spans, %zu bytes. Cache peak %zu bytes, copy handles %zu. "
				  "Cold %.3f ms, 12 changes median %.3f ms, max %.3f ms\n",
				  triangles, runs, initial, peak, sizeof( pages ), changes.front(),
				  .5 * ( changes[6] + changes[7] ), changes.back() );
}

} // namespace

int main() {
	synthetic();
	slopeChanges();
	longStrips();
	stream();
	skyline();
	skylineWindow();
	district( {} );
	district( V3{ -750000, 550000, 0 } );
	district( V3{ 750000, -550000, 0 } );
}
