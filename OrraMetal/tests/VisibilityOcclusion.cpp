#include "Game/Lighting/Updates.hpp"
#include "Game/Visibility/PageSource.hpp"
#include "Game/Visibility/Occlusion.hpp"
#include "Game/Visibility/Skyline.hpp"
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <algorithm>
#include <limits>
using namespace orra;
namespace {
constexpr V2 size{ 3840, 2160 };
constexpr float aspect = 3840.f / 2160.f;
constexpr float scale = 1.54f;
constexpr V2 phase[] = { { 0, -.1667 },	  { -.25, .1667 },	 { .25, -.389 },  { -.375, -.0556 },
						 { .125, .2778 }, { -.125, -.2778 }, { .375, .0556 }, { -.4375, .389 } };
struct Eye {
	V3 p, f, r, u;
	Eye( V3 position, V3 dir ) : p( position ), f( simd_normalize( dir ) ) {
		const V3 up = std::abs( f.z ) > .9999f ? V3{ 0, 1, 0 } : V3{ 0, 0, 1 };
		r = simd_normalize( simd_cross( up, f ) );
		u = simd_cross( f, r );
	}
	M4 clip( bool guard = true, V2 jitter = V2{}, float near = 2.f ) const {
		auto row = [&]( V3 v ) { return simd_make_float4( v, -simd_dot( v, p ) ); };
		auto x = row( r ) * scale + row( f ) * ( 2.f * jitter.x / size.x );
		auto y = row( u ) * scale * aspect + row( f ) * ( 2.f * jitter.y / size.y );
		if ( guard ) {
			x *= size.x / ( size.x + 2.f );
			y *= size.y / ( size.y + 2.f );
		}
		auto z = row( f ) * ( -near / ( 100000.f - near ) );
		z.w += near * 100000.f / ( 100000.f - near );
		return simd_transpose( simd_matrix( x, y, z, row( f ) ) );
	}
	OccludedView camera() const { return { clip(), p, size, 2.f }; }
};
void rectangle( Mesh& mesh, V3 p, V3 r, V3 u, float mat = 42 ) {
	const uint32_t first = uint32_t( mesh.vertices.size() );
	for ( auto v : { p - r - u, p + r - u, p + r + u, p - r + u } )
		mesh.vertices.push_back( { simd_make_float4( v, mat ), {}, {}, {} } );
	for ( unsigned i : { 0u, 1u, 2u, 0u, 2u, 3u } )
		mesh.indices.push_back( first + i );
}
VisibilityPanels panels( const Mesh& m ) {
	return VisibilityPanels::compile( m, City::opaqueForCamera );
}
// A wall can disappear while the eye and all light projections stay fixed.
// Exercise the production resource handles and publication barrier as well
// as the geometric tests. The parcels share a render origin across x = 0.
void publication() {
	using lighting::LightView;
	struct Batch {
		unsigned mask = 0;
		uint32_t count = 0;
	};
	pages::Streets<Batch> streets;
	Skyline<Batch> skyline;
	lighting::Views views;
	lighting::Projections requests{};
	const V3 origin{ -2500, 0, 0 };
	const Eye eye( V3{ -700, 500, 125 } - origin, V3{ 1, 0, 0 } );
	for ( auto& request : requests )
		request = { eye.clip(), true, eye.p, size, 2.f };
	std::array<City::Parcel, 2> parcels{};
	auto bind = [&]( size_t i, int lod, float material, bool empty = false ) {
		auto& p = parcels.at( i );
		const V3 centre{ i ? 300.f : -240.f, 500.f, 125.f };
		const float radius = i ? 20.f : 200.f;
		const V3 span{ 0, radius, radius };
		p = City::Parcel{
			int( i ) - 1, 0, lod, i + 1, {}, empty ? V3{} : centre - span, empty ? V3{} : centre + span };
		Mesh mesh;
		if ( !empty )
			rectangle( mesh, centre, radius * eye.r, radius * eye.u, material );
		return streets.bind( p, mesh,
							 [&]( const Mesh& m ) { return Batch{ 1u << i, uint32_t( m.indices.size() ) }; } );
	};
	auto prepare = [&]( uint64_t generation, bool all = false, jobs::StopToken stop = {} ) {
		return views.prepare( requests, generation, all, parcels, origin, streets, streets.tiles(), skyline,
							  stop );
	};
	auto compare = [&]( const auto& pages, const auto& geometry, uint64_t generation, unsigned camera,
						unsigned lights ) {
		for ( unsigned i = 0; i < requests.size(); ++i ) {
			unsigned mask = 0;
			views.submit( LightView( i ), generation, geometry, origin, pages, skyline,
						  [&]( const Batch& batch, V3 shift, uint32_t first, uint32_t n ) {
							  assert( simd_equal( shift, -origin ) && !first && n == 6 &&
									  !( mask & batch.mask ) );
							  mask |= batch.mask;
						  } );
			assert( mask == ( LightView( i ) == LightView::Camera ? camera : lights ) );
		}
	};
	assert( bind( 0, 0, 42 ) && bind( 1, 0, 42 ) );
	assert( !bind( 0, 0, 42 ) );
	assert( prepare( 1 ) );
	compare( streets, parcels, 1, 1, 3 );
	const auto retained = streets;
	const auto previous = parcels;
	assert( prepare( 1 ) );
	assert( views.testedViews == 1 && views.maskedViews == 1 && views.builds( LightView::Primary ) == 1 );
	assert( bind( 0, 0, 42, true ) );
	assert( !streets.tiles().panels( 1 ).size() && retained.tiles().panels( 1 ).size() == 1 );
	jobs::StopSource cancel;
	cancel.requestStop();
	assert( !prepare( 2, false, cancel.token() ) );
	compare( retained, previous, 1, 1, 3 );
	assert( views.testedViews == 1 && views.maskedViews == 1 );
	assert( prepare( 2 ) );
	compare( streets, parcels, 2, 2, 2 );
	assert( bind( 0, 0, 45 ) && prepare( 3 ) );
	compare( streets, parcels, 3, 3, 3 );
	assert( bind( 0, 2, 42 ) && prepare( 4 ) );
	compare( streets, parcels, 4, 3, 3 );
	assert( bind( 0, 1, 42 ) && prepare( 5 ) );
	compare( streets, parcels, 5, 1, 3 );
	assert( prepare( 5, true ) );
	compare( streets, parcels, 5, 3, 3 );
	assert( prepare( 5 ) );
	compare( streets, parcels, 5, 1, 3 );
	assert( views.testedViews == 7 && views.maskedViews == 3 );
}

void synthetic() {
	const V3 shift{ 5000, -7500, 0 };
	for ( int axis = 0; axis < 3; ++axis )
		for ( float s : { -1.f, 1.f } ) {
			V3 f{};
			f[axis] = s;
			Eye eye( shift + V3{ 311, 754, -80 }, f );
			const V3 local = eye.p - shift;
			const auto front = eye.p + 450.f * f, far = eye.p + 900.f * f;
			Mesh wall;
			rectangle( wall, local + 450.f * f, 210.f * eye.r, 210.f * eye.u );
			auto page = panels( wall );
			assert( page.size() == 1 );
			auto volume = eye.camera();
			volume.consider( page, shift );
			assert( volume.size() == 1 );
			auto sees = [&]( V3 p, float r ) { return volume.intersects( p - r, p + r ); };
			assert( sees( front, .01f ) && sees( front + .1f * f, .01f ) ); // ties
			assert( sees( front - 100.f * f, 2.f ) && sees( front, 40 ) );
			assert( !sees( far, 3.f ) );
			assert( volume.intersects( far + 1.f, far - 1.f ) );
			assert( volume.intersects( far - NAN, far + 1.f ) );
			// Overlaps a side at each infinitesimal displacement. Keep the
			// whole box if even one corner can see past the panel.
			for ( float sign : { -1.f, 1.f } ) {
				assert( sees( far + sign * 420.f * eye.r, 1.f ) );
				assert( sees( far + sign * 407.f * eye.r, 26.f ) );
				assert( !sees( far + sign * 350.f * eye.r, 3.f ) );
			}
			// For each rejected box that overlaps the ordinary frustum, project
			// all eight corners independently back to the original wall. A point
			// on its outline or nearer than the wall invalidates the rejection.
			unsigned blocked = 0;
			for ( float radius : { .01f, 2.f, 16.f, 100.f } )
				for ( float z : { 449.f, 450.f, 460.f, 900.f, 4000.f } ) {
					for ( int i = -14; i <= 14; ++i )
						for ( int j = -8; j <= 8; ++j ) {
							const V3 centre =
								eye.p + z * ( eye.f + ( .05f * i ) * eye.r + ( .05f * j ) * eye.u );
							if ( sees( centre, radius ) ||
								 !volume.frustum().intersects( centre - radius, centre + radius ) )
								continue;
							++blocked;
							for ( int mask = 0; mask < 8; ++mask ) {
								const auto q = centre - eye.p +
											   V3{ mask & 1 ? radius : -radius, mask & 2 ? radius : -radius,
												   mask & 4 ? radius : -radius };
								const double d = simd_dot( q, eye.f );
								assert( d > 450. );
								assert( std::abs( 450. * simd_dot( q, eye.r ) / d ) < 210. );
								assert( std::abs( 450. * simd_dot( q, eye.u ) / d ) < 210. );
							}
						}
				}
			assert( blocked );
			// The same static guarded volume must cover every jittered frustum.
			for ( auto j : phase ) {
				const Visibility exact( eye.clip( false, j ) );
				for ( int i = -30; i <= 30; ++i ) {
					V3 p = far + eye.r * ( 900.f / scale + .12f * i );
					if ( exact.intersects( p - .1f, p + .1f ) )
						assert( sees( p, .1f ) );
				}
			}
			// A near-plane crossing on either side of the eye cannot occlude.
			for ( float d : { -1.f, 0.f, 1.99f, 2.f, 2.01f, 3.f } ) {
				Mesh cut;
				rectangle( cut, local + d * f, 210.f * eye.r, 210.f * eye.u );
				auto v = eye.camera();
				v.consider( panels( cut ), shift );
				assert( !v.size() && v.intersects( far - 2.f, far + 2.f ) );
			}
			Mesh slotted;
			for ( float sign : { -1.f, 1.f } )
				rectangle( slotted, local + 450.f * f + sign * 180.125f * eye.r, 180.f * eye.r, 220.f * eye.u );
			auto door = eye.camera();
			door.consider( panels( slotted ), shift );
			assert( door.size() == 2 && door.intersects( far - .01f, far + .01f ) );
			const V3 hidden = far + 200.f * eye.r;
			assert( !door.intersects( hidden - 1.f, hidden + 1.f ) );
			for ( float label : { 45.f, 48.f, 40.5f, 125.f, NAN } ) {
				Mesh glass;
				rectangle( glass, local + 450.f * f, 210.f * eye.r, 210.f * eye.u, label );
				assert( !panels( glass ).size() );
			}
			auto invalid = wall;
			invalid.vertices[1].p.w = 45;
			assert( !panels( invalid ).size() );
			invalid = wall;
			invalid.vertices[1].p[axis] += .01f;
			assert( !panels( invalid ).size() );
			invalid = wall;
			invalid.vertices[1].p[axis] = NAN;
			assert( !panels( invalid ).size() );
			invalid = wall;
			invalid.indices[5] = invalid.indices[1];
			assert( !panels( invalid ).size() );
			invalid = wall;
			invalid.indices.resize( 3 );
			assert( !panels( invalid ).size() );
			invalid = wall;
			invalid.indices.pop_back();
			try {
				(void)panels( invalid );
				assert( false );
			} catch ( const std::invalid_argument& ) {
			}
			invalid = wall;
			invalid.indices[0] = invalid.indices[3] = UINT32_MAX;
			try {
				(void)panels( invalid );
				assert( false );
			} catch ( const std::out_of_range& ) {
			}
			auto check = [&]( OccludedView v ) {
				v.consider( page, shift );
				assert( !v.size() );
			};
			check( { matrix_identity_float4x4, eye.p, size, 2.f } );
			check( { eye.clip(), eye.p + V3{ 15, 0, 0 }, size, 2.f } );
			check( { eye.clip(), eye.p, V2{}, 2.f } );
			check( { eye.clip(), eye.p, size, 52.f } );
			check( { M4{}, eye.p, size, 2.f } );
			auto invalidCamera = eye.clip();
			invalidCamera.columns[2].x = NAN;
			check( { invalidCamera, eye.p, size, 2.f } );
			// Eviction and restoration with the eye and lens held fixed.
			const auto snapshot = page;
			for ( int i = 0; i < 4; ++i ) {
				page = i % 2 ? snapshot : panels( {} );
				auto changed = eye.camera();
				changed.consider( page, shift );
				assert( changed.intersects( far - 1.f, far + 1.f ) == ( i % 2 == 0 ) );
			}
		}
	// Move the eye across a rectangle that also crosses the camera's
	// near plane obliquely. Only the exterior of the enclosing near
	// sphere can hide the target. The eye reverses over the same path.
	Mesh oblique;
	rectangle( oblique, V3{}, V3{ 0, 210, 0 }, V3{ 0, 0, 210 } );
	const auto page = panels( oblique );
	for ( float x : { -12.f, -8.f, -3.f, -1.f, 0.f, 1.f, -1.f, -3.f, -8.f, -12.f } ) {
		const Eye eye( shift + V3{ x, 0, 0 }, V3{ .5f, .8660254f, 0 } );
		const V3 far = eye.p + 900.f * eye.f;
		const V3 left = shift + V3{ 0, -210, 0 }, right = shift + V3{ 0, 210, 0 };
		assert( simd_dot( eye.f, left - eye.p ) < 2.f && simd_dot( eye.f, right - eye.p ) > 2.f );
		auto v = eye.camera();
		v.consider( page, shift );
		assert( v.size() == unsigned( x < -3.f ) );
		assert( v.intersects( far - 1.f, far + 1.f ) == ( x >= -3.f ) );
	}
	Mesh many;
	for ( int i = 0; i < 1024; ++i )
		rectangle( many, V3{ 450.f + i, 0, 0 }, V3{ 0, 210, 0 }, V3{ 0, 0, 210.f + i } );
	auto full = panels( many );
	assert( full.size() == 64 );
	auto limited = Eye( V3{}, V3{ 1, 0, 0 } ).camera();
	limited.consider( full, V3{} );
	assert( limited.size() == 8 );
}

// Sparse geometric differential. Cast direct rays at 4K pixel centres
// and the default Apple four-sample positions documented in the corpus.
// Repeat through every temporal phase, retaining the original source ordinal
// independently in the full and selected streams. The projection of a
// triangle restricts only the CPU test's work, never the production plan.
using D = simd_double3;
D precise( V3 p ) {
	return D{ p.x, p.y, p.z };
}
struct Rays {
	static constexpr V2 positions[] = {
		{ .5f, .5f }, { .375f, .125f }, { .875f, .375f }, { .125f, .625f }, { .625f, .875f } };
	static constexpr int nx = 25, ny = 15, phases = std::size( phase ) * std::size( positions );
	struct Hit {
		double t = 100000;
		unsigned id = 0;
	};
	struct Probe {
		D v;
		Hit full, selected;
	};
	D eye, f, r, u;
	unsigned total = 0, retained = 0;
	std::vector<Probe> probes;
	explicit Rays( Eye camera )
		: eye( precise( camera.p ) ), f( precise( camera.f ) ), r( precise( camera.r ) ),
		  u( precise( camera.u ) ) {
		for ( int j = 0; j < ny; ++j )
			for ( int i = 0; i < nx; ++i )
				for ( auto jitter : phase )
					for ( auto pos : positions ) {
						const double x = std::round( ( size.x - 1. ) * i / ( nx - 1 ) ) + pos.x;
						const double y = std::round( ( size.y - 1. ) * j / ( ny - 1 ) ) + pos.y;
						probes.push_back(
							{ f + ( ( x - jitter.x ) * 2. / size.x - 1. ) / scale * r +
								  ( 1. - ( y + jitter.y ) * 2. / size.y ) / ( scale * aspect ) * u,
							  {},
							  {} } );
					}
	}
	void trace( const Mesh& m, V3 delta, unsigned first, unsigned count, const std::vector<uint8_t>& keep ) {
		for ( size_t i = first; i < first + count; i += 3 ) {
			++total;
			retained += keep.at( i / 3 );
			auto pos = [&]( size_t k ) {
				return precise( m.vertices.at( m.indices[i + k] ).p.xyz + delta ) - eye;
			};
			const D a = pos( 0 ), b = pos( 1 ), c = pos( 2 );
			auto project = [&]( D axis ) {
				return D{ simd_dot( a, axis ), simd_dot( b, axis ), simd_dot( c, axis ) };
			};
			D z = project( f );
			if ( simd_reduce_max( z ) < 1.99 || simd_reduce_min( z ) > 100001. )
				continue;
			int x0 = 0, y0 = 0, x1 = nx - 1, y1 = ny - 1;
			if ( simd_reduce_min( z ) > 1. ) {
				auto interval = [&]( D axis, int& lo, int& hi ) {
					const auto p = project( axis ) / z;
					const double n = .5 * hi;
					// Covers all jitters, sample positions and pixel-centre snaps.
					lo = int(
						std::ceil( std::clamp( ( 1. + simd_reduce_min( p ) - .004 ) * n, 0., 2 * n + 1. ) ) );
					hi =
						int( std::floor( std::clamp( ( 1. + simd_reduce_max( p ) + .004 ) * n, -1., 2 * n ) ) );
				};
				interval( r * double( scale ), x0, x1 );
				if ( x0 > x1 )
					continue;
				interval( u * double( -scale * aspect ), y0, y1 );
				if ( y0 > y1 )
					continue;
			}
			const D n = simd_cross( b - a, c - a );
			const double h = simd_dot( n, a );
			if ( std::abs( h ) < 1.e-10 )
				continue;
			const double sign = h > 0 ? 1. : -1.;
			const D ab = simd_cross( a, b ) * sign, bc = simd_cross( b, c ) * sign,
					ca = simd_cross( c, a ) * sign;
			for ( int y = y0; y <= y1; ++y )
				for ( int j = ( y * nx + x0 ) * phases; j < ( y * nx + x1 + 1 ) * phases; ++j ) {
					auto& probe = probes[j];
					const D v = probe.v;
					if ( simd_dot( v, ab ) < 0 || simd_dot( v, bc ) < 0 || simd_dot( v, ca ) < 0 )
						continue;
					const double denom = simd_dot( n, v );
					if ( !denom )
						continue;
					const double t = h / denom;
					if ( t < 2. || t > 100000. )
						continue;
					if ( t <= probe.full.t )
						probe.full = { t, total };
					if ( keep[i / 3] && t <= probe.selected.t )
						probe.selected = { t, total };
				}
		}
	}
	size_t different() const {
		return std::count_if( probes.begin(), probes.end(),
							  []( const Probe& p ) { return p.full.id != p.selected.id; } );
	}
	void compare() {
		assert( !different() );
		auto seen =
			std::find_if( probes.begin(), probes.end(), []( const Probe& p ) { return p.full.id != 0; } );
		assert( seen != probes.end() );
		// Negative control proves a dropped frontmost primitive would fail.
		seen->selected.id = 0;
		assert( different() == 1 );
	}
};

struct Piece {
	Mesh mesh;
	std::vector<uint8_t> retained;
	void accept( uint32_t first, uint32_t count ) {
		assert( !( first % 3 ) && !( count % 3 ) && first + count <= mesh.indices.size() );
		for ( unsigned i = first; i < first + count; i += 3 ) {
			assert( !retained.at( i / 3 ) );
			retained[i / 3] = 1;
		}
	}
	void reset() { retained.assign( mesh.indices.size() / 3, 0 ); }
};
void district( V3 feet, V3 offset, V3 toward ) {
	City city;
	const V3 origin{ std::round( feet.x / 2500.f ) * 2500.f, std::round( feet.y / 2500.f ) * 2500.f, 0 };
	std::array<VisibilityPanels, City::capacity> walls;
	std::array<RenderTiles, City::capacity> tiles;
	std::array<Piece, City::capacity> pages;
	bool changed = city.stream( feet, [&]( const City::Parcel& p, const Mesh& m ) {
		pages[p.slot].mesh = m;
		tiles[p.slot].build( m, p.origin );
		if ( p.lod < 2 )
			walls[p.slot] = panels( m );
	} );
	assert( changed );
	Skyline<size_t> sky;
	std::vector<Piece> distant;
	sky.stream( origin, city.parcels(), [&]( const Mesh& m ) {
		distant.push_back( { m, {} } );
		return distant.size() - 1;
	} );
	size_t saved = 0, seen = 0, stored = 0;
	for ( const auto& q : walls )
		stored += q.bytes();
	// One held eye and a changed eye. One plan per projection covers
	// all eight subpixel phases in the independent nearest-hit test.
	for ( float move : { 0.f, 37.f } ) {
		Eye e( feet - origin + offset + V3{ move, -.125f * move, 0 },
			   toward + V3{ .0003f * move, .0005f * move, 0 } );
		auto v = e.camera();
		const Visibility bounds( e.clip() );
		for ( const auto& p : city.parcels() ) {
			const V3 shift = p.origin - origin;
			if ( bounds.intersects( p.low + shift, p.high + shift ) )
				v.consider( walls[p.slot], shift );
		}
		assert( v.size() );
		Rays rays( e );
		unsigned baseline = 0;
		for ( const auto& p : city.parcels() ) {
			const V3 shift = p.origin - origin;
			auto& part = pages[p.slot];
			part.reset();
			const auto n = uint32_t( part.mesh.indices.size() );
			if ( bounds.intersects( p.low + shift, p.high + shift ) )
				for ( auto r : tiles[p.slot].plan( bounds, shift, false, n ) )
					baseline += r.count / 3;
			if ( v.intersects( p.low + shift, p.high + shift ) )
				for ( auto r : tiles[p.slot].plan( v, shift, false, n ) )
					part.accept( r.first, r.count );
			rays.trace( part.mesh, shift, 0, n, part.retained );
		}
		for ( auto& page : distant )
			page.reset();
		sky.submit( bounds, origin, false, [&]( size_t, V3, uint32_t, uint32_t n ) { baseline += n / 3; } );
		sky.submit( v, origin, false,
					[&]( size_t id, V3, unsigned begin, unsigned n ) { distant.at( id ).accept( begin, n ); } );
		sky.submit( bounds, origin, true, [&]( size_t id, V3 shift, unsigned begin, unsigned n ) {
			const auto& part = distant.at( id );
			rays.trace( part.mesh, shift, begin, n, part.retained );
		} );
		if ( rays.different() )
			fprintf( stderr, "Mismatch at %.0f,%.0f,%.0f moving %.0f: %zu / %zu\n", feet.x, feet.y, feet.z,
					 move, rays.different(), rays.probes.size() );
		rays.compare();
		seen += rays.probes.size();
		if ( baseline > rays.retained )
			saved += baseline - rays.retained;
	}
	printf(
		"District %.0f %.0f %.0f  %zu nearest comparisons, %zu additional triangles suppressed, %zu bytes\n",
		feet.x, feet.y, feet.z, seen, saved, stored );
	assert( saved > 0 );
}
} // namespace
int main() {
	synthetic();
	publication();
	district( V3{}, V3{ -280, 55, 197 }, V3{ 280, -55, -48 } );
	district( V3{ 1680, 720, -512 }, V3{ 0, 0, 160 }, V3{ 0, -1, 0 } );
	district( V3{ 2300, 2500, -1024 }, V3{ 0, 0, 160 }, V3{ 0, -1, .75f } );
	district( V3{ 2500, 2500, 0 }, V3{ 0, 0, 160 }, V3{ 1, 0, 0 } );
	district( V3{ -495000, 140000, 0 }, V3{ 0, 0, 160 }, V3{ 1, 0, 0 } );
}
