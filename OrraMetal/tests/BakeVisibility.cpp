// Numerical transport and reconstruction checks. No simulation or renderer.
#include "Game/Lighting/Bake/Bounce.hpp"
#include "Game/Runtime/LightGrid.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>

using namespace orra;
using namespace orra::bake;
namespace {
using Grid = transfer::Geometry;
using Weights = std::array<double, 8>;
constexpr V3 offset{ Width / 2, Width / 2, Height / 2 };
constexpr float reach = 3900.f;
void panel( Mesh& mesh, V3 o, V3 u, V3 v, V3 tint = {}, bool emitter = false ) {
	const uint32_t i = uint32_t( mesh.vertices.size() );
	const V3 n = simd_normalize( simd_cross( u, v ) );
	for ( V3 p : { o - u - v, o + u - v, o + u + v, o - u + v } )
		mesh.vertices.push_back( { simd_make_float4( p, emitter ? 45.f : 43.f ),
								   simd_make_float4( n, 0.f ),
								   simd_make_float4( tint, emitter ? .9f : 0.f ),
								   {} } );
	mesh.indices.insert( mesh.indices.end(), { i, i + 1, i + 2, i, i + 2, i + 3 } );
}
void floorAt( Mesh& mesh, float z ) {
	panel( mesh, V3{ 0, 0, z }, V3{ reach, 0, 0 }, V3{ 0, reach, 0 }, V3{ .4f, .2f, .1f } );
}
void rise( Mesh& mesh, float slope, float d = 37.5f ) {
	panel( mesh, V3{ 0, 0, d }, V3{ reach, 0, slope * reach }, V3{ 0, reach, 0 } );
}
void wall( Mesh& mesh, float x, float y = -reach, float Y = reach, float z = -1800.f, float Z = 1800.f ) {
	panel( mesh, V3{ x, ( Y + y ) * .5f, ( Z + z ) * .5f }, V3{ 0, ( Y - y ) * .5f, 0 },
		   V3{ 0, 0, ( Z - z ) * .5f } );
}
struct Opening {
	float x, y, Y, z, Z;
	void install( Mesh& mesh ) const {
		wall( mesh, x, -reach, y );
		wall( mesh, x, Y, reach );
		wall( mesh, x, y, Y, -1800, z );
		wall( mesh, x, y, Y, Z, 1800 );
	}
};
Grid grid( const Mesh& mesh ) {
	Grid g;
	std::vector<transfer::Panel> panels;
	for ( size_t i = 0; i < mesh.indices.size(); i += 6 ) {
		const auto* k = mesh.indices.data() + i;
		assert( transfer::Panel::capture( panels, mesh.vertices.at( k[0] ), mesh.vertices.at( k[1] ),
										  mesh.vertices.at( k[2] ), mesh.vertices.at( k[5] ) ) );
	}
	for ( const auto& q : panels )
		g.append( q, offset );
	return g;
}
Prepared prepare( const Mesh& mesh, V3 lamp, int mode = 0 ) {
	const std::array<City::Parcel, 1> parcels{};
	Cache cache;
	cache.capture( parcels[0], mesh );
	std::vector<V4> lights;
	if ( mode != 1 )
		lights.push_back( simd_make_float4( lamp, 1.f ) );
	auto result = cache.prepareLight( parcels, lights, {} );
	assert( !result.visibility.empty() &&
			result.visibility.size() * sizeof( uint32_t ) <= transfer::Visibility::maxBytes );
	return result;
}
// Independently intersect the original two-sided triangles in centimetres.
// Do not use projected normals, a lattice crossing, or the candidate list.
double reference( const Mesh& mesh, V3 p, V3 direction ) {
	using D = simd_double3;
	auto precise = []( V3 x ) { return __builtin_convertvector( x, D ); };
	const D d = precise( direction );
	double closest = INFINITY;
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		auto point = [&]( int j ) { return precise( mesh.vertices.at( mesh.indices[i + j] ).p.xyz ); };
		const D a = point( 0 ), u = point( 1 ) - a, v = point( 2 ) - a, h = simd_cross( d, v ),
				w = precise( p ) - a, r = simd_cross( w, u );
		const double det = simd_dot( u, h );
		if ( std::abs( det ) <= 1.e-12 )
			continue;
		const double x = simd_dot( w, h ) / det, y = simd_dot( d, r ) / det;
		if ( x < 0 || y < 0 || x + y > 1 )
			continue;
		const double t = simd_dot( v, r ) / det;
		if ( t >= 0 && t < LightReachCm )
			closest = std::min( closest, t );
	}
	return closest;
}
void rays() {
	Mesh m;
	Opening{ 31.25f, 31.25f, 203.125f, 93.75f, 328.125f }.install( m );
	rise( m, -.25f, -125.f );
	floorAt( m, 500.f );
	auto g = grid( m );
	std::mt19937 rng( 791 );
	int hit = 0, miss = 0;
	auto sample = [&]() { return float( rng() ) * ( 2.f / 4294967296.f ) - 1.f; };
	double worst = 0.;
	for ( int i = 0; i < 8192; i++ ) {
		const V3 p{ sample() * 600.f, sample() * 600.f, sample() * 300.f };
		const V3 d = simd_normalize( V3{ sample(), sample(), sample() } );
		const auto answer = reference( m, p, d );
		const auto query =
			g.trace<false>( nullptr, p / PitchCm + offset, d, float( LightReachCm ) / PitchCm, V4{} );
		if ( std::isfinite( answer ) ) {
			++hit;
			assert( query.panel );
			worst = std::max( worst, std::abs( query.distance * PitchCm - answer ) );
		} else {
			++miss;
			assert( !query.panel );
		}
	}
	std::fprintf( stderr, "Triangle reference %d hits %d misses, max distance error %.6f cm\n", hit, miss,
				  worst );
	assert( hit > 100 && miss > 100 && worst < .1 );
}
void conservation() {
	for ( bool sloped : { false, true } ) {
		Mesh m;
		if ( sloped )
			rise( m, .125f );
		else
			wall( m, 37.5f );
		auto geometry = grid( m );
		auto v = geometry.volumes();
		std::vector<V4> constant( transfer::count ), different( transfer::count );
		constexpr V4 flat{ 1.f, .5f, .25f, -.125f };
		for ( int i = 0; i < transfer::count; ++i ) {
			const V3 p = transfer::probe( i );
			for ( int axis = 0; axis < 3; axis++ )
				if ( p[axis] == 1.5f || p[axis] == transfer::limit[axis] - .5f )
					geometry.cells[i].wall[axis] = 1;
			constant[i] = flat;
			float wave = sinf( i * .125f );
			different[i] = constant[i] * ( .25f + .75f * wave * wave );
		}
		double before = 0., after = 0.;
		for ( int z = 1; z < Height - 1; z++ )
			for ( int y = 1; y < Width - 1; y++ )
				for ( int x = 1; x < Width - 1; x++ ) {
					int i = transfer::address( x, y, z );
					auto sample = [&]( const auto& mass ) {
						return Grid::redistribute( geometry.cells.data(), mass.data(), v.data(), i );
					};
					assert( simd_all( sample( constant ) == flat ) );
					before += double( different[i].x ) * v[i];
					after += double( sample( different ).x ) * v[i];
				}
		if ( !sloped ) {
			assert( std::abs( v[transfer::address( 31, 32, 10 )] - 1.3f ) < .0002f );
			assert( std::abs( v[transfer::address( 32, 32, 10 )] - .7f ) < .0002f );
		}
		std::fprintf( stderr, "Closed volume, slope %d, relative mass error %.9g\n", int( sloped ),
					  std::abs( after - before ) / before );
		assert( std::abs( after - before ) < before * 1.e-7 );
	}
}
void verifySide( const Volume& f, V3 n, float d, int sign ) {
	double correct = 0., wrong = 0.;
	for ( int i = 0; i < transfer::count; i++ )
		if ( f[i].x > 0 ) {
			V3 p = ( transfer::probe( i ) - offset ) * PitchCm;
			( ( simd_dot( n, p ) - d ) * sign < 0 ? wrong : correct ) += f[i].x;
		}
	if ( wrong > 0 || correct == 0 )
		std::fprintf( stderr, "Split %.2f slope %.3f side %d red %.8f wrong %.8f\n", d, -n.x, sign, correct,
					  wrong );
	assert( correct > 0 && wrong == 0 );
}
bool equalFields( const Volume& a, const Volume& b ) {
	return a.size() == b.size() && !std::memcmp( a.data(), b.data(), a.size() * sizeof( Texel ) );
}
void proxies() {
	enum class Barrier { None, Trim, Backing, Full };
	const std::array<V4, 1> lights{ { { 25, 0, 296, 1 } } };
	const LampPair dynamic( lights, {}, V3{ 212, 15, 188 } );
	const auto none = Prepared::dynamicOnly();
	assert( none.visibility.size() == 1 && none.visibility[0] == 0 && none.field.size() == 1 );
	assert( !std::bit_cast<uint64_t>( none.field[0] ) );
	assert( !lookup::code( none.visibility.data(), 31, 31, 9 ) );
	auto run = [&]( Barrier kind, float intensity, bool gas, bool reverse ) {
		std::array<City::Parcel, 2> parcels{};
		parcels[1].slot = 1;
		Mesh glass, structure;
		panel( glass, V3{ -25, 0, 296 }, V3{ 0, -380.f, 0 }, V3{ 0, 0, 200 }, V3{ 1, .5f, .2f }, true );
		for ( auto& vertex : glass.vertices )
			vertex.c.w *= intensity;
		floorAt( structure, 0.f );
		if ( kind == Barrier::Full )
			wall( structure, 0.f );
		if ( kind == Barrier::Trim )
			wall( structure, 0.f, -10.f, 10.f );
		if ( kind == Barrier::Backing )
			wall( structure, -25.f );
		Cache cache;
		cache.capture( parcels.front(), glass );
		cache.capture( parcels.back(), structure );
		if ( reverse )
			std::swap( parcels[0], parcels[1] );
		auto field = cache.prepareLight( parcels, std::span<const V4>( lights.data(), size_t( gas ) ), {} );
		assert( field.field.size() == size_t( transfer::count ) );
		return field.field;
	};
	for ( auto kind : { Barrier::None, Barrier::Trim, Barrier::Backing, Barrier::Full } ) {
		const auto combined = run( kind, 1.f, true, false );
		const auto dim = run( kind, .5f, true, false );
		const auto independent = run( kind, 1.f, false, false );
		const auto bare = run( kind, 0.f, true, false );
		assert( equalFields( combined, run( kind, 1.f, true, true ) ) );
		assert( !equalFields( independent, bare ) && !equalFields( combined, bare ) );
		if ( kind == Barrier::Full ) {
			verifySide( independent, V3{ 1, 0, 0 }, 0.f, -1 );
			verifySide( bare, V3{ 1, 0, 0 }, 0.f, 1 );
			assert( !equalFields( combined, dim ) );
			for ( size_t i = 0; i < combined.size(); ++i ) {
				const V4 both = __builtin_convertvector( combined[i], V4 );
				assert( simd_all( both == __builtin_convertvector( independent[i], V4 ) +
											  __builtin_convertvector( bare[i], V4 ) ) );
			}
		} else
			assert( equalFields( combined, dim ) );
	}
	const LampPair hybrid( lights, {}, V3{ 212, 15, 188 } );
	assert( dynamic.ids == hybrid.ids && dynamic.lights[0].w > 0 && dynamic.lights[1].w == 0 );
	assert( simd_all( dynamic.weight == hybrid.weight ) && simd_all( dynamic.hair == hybrid.hair ) );
	for ( size_t i = 0; i < hybrid.lights.size(); ++i )
		assert( simd_all( dynamic.lights[i] == hybrid.lights[i] ) );
	// A sloping wall separates the small box, but not a wider pane
	// whose edge passes through its plane. Neither cue depends on a name.
	Mesh slope;
	panel( slope, {}, V3{ 100, 800, 0 }, V3{ 0, 0, 1300 } );
	auto g = grid( slope );
	const auto& sheet = g.panels.at( 0 );
	auto point = []( V3 p ) { return p / PitchCm + offset; };
	assert( sheet.obscures( point( V3{ 25, 0, 296 } ), point( V3{ -25, -150, 96 } ),
							point( V3{ -25, 150, 496 } ) ) );
	assert( !sheet.obscures( point( V3{ 25, 0, 296 } ), point( V3{ -25, -380, 96 } ),
							 point( V3{ -25, 380, 496 } ) ) );
}

void sources() {
	for ( int mode : { 0, 1, 2 } )
		for ( float at : { 37.5f, -37.5f } )
			for ( int side : { -1, 1 } ) {
				Mesh mesh;
				floorAt( mesh, 0 );
				wall( mesh, at - .5f );
				wall( mesh, at + .5f );
				V3 lamp{ at + side, 0, 296 };
				if ( mode )
					panel( mesh, lamp, V3{ 0, side * 380.f, 0 }, V3{ 0, 0, 200 }, V3{ 1, .5f, .2f }, true );
				verifySide( prepare( mesh, lamp, mode ).field, V3{ 1, 0, 0 }, at, side );
			}
	for ( float slope : { -.25f, -.125f, .125f, .25f } )
		for ( float x : { -125.f, -62.5f, 0.f, 62.5f, 125.f } )
			for ( int side : { -1, 1 } )
				for ( float d : { 1.f, 10.f } ) {
					Mesh m;
					floorAt( m, -500.f );
					floorAt( m, 500.f );
					rise( m, slope );
					V3 lamp{ x, 0, 37.5f + x * slope + side * d };
					verifySide( prepare( m, lamp ).field, V3{ -slope, 0, 1 }, 37.5f, side );
				}
}

// A launch aimed at an adjacent absorbing wall deposits the short
// visible segment on its original side. Crossing an aligned full face
// for the historical snapped launch would light the entire far side.
void contact() {
	for ( float wallX : { 0.f, -125.f, 37.5f, -37.5f } )
		for ( int side : { -1, 1 } ) {
			Mesh m;
			wall( m, wallX );
			V3 lamp{ wallX + side, 0, 296 };
			panel( m, lamp, V3{ 0, -side * 380.f, 0 }, V3{ 0, 0, 200 }, V3{ 1, .5f, .2f }, true );
			verifySide( prepare( m, lamp, 1 ).field, V3{ 1, 0, 0 }, wallX, side );
		}
	for ( int reverse : { 0, 1 } ) {
		Mesh m;
		if ( reverse )
			wall( m, 37.5f );
		wall( m, 0.f, -800.f, 800.f );
		if ( !reverse )
			wall( m, 37.5f );
		const auto g = grid( m );
		V3 middle = offset + V3{ .1f, .2f, .25f };
		auto donor = g.recipient( transfer::address( 32, 32, 10 ), middle );
		assert( donor < 0 );
		auto first = g.trace<false>( nullptr, middle, V3{ -1.f, 0, 0 }, 1.f, V4{} );
		assert( first.panel && std::abs( first.distance - .1f ) < .0001f );
		Volume units( transfer::count, Texel{ 1, 1, 1, 0 } );
		auto words = transfer::Visibility( g ).build( units );
		auto tag = lookup::code( words.data(), 31, 31, 9 );
		const V3 base{ 31.5f, 31.5f, 9.5f };
		assert( tag && lookup::evaluate( words.data(), tag, base, middle - base ).n == 0 );
		assert( lookup::evaluate( words.data(), tag, base, V3{ .25f, .25f, .5f } ).n == 1 );
		assert( lookup::evaluate( words.data(), tag, base, V3{ .9f, .25f, .5f } ).n == 1 );
	}
}

double trilinear( int i, V3 f ) {
	double t = 1.;
	for ( int k = 0; k < 3; k++ )
		t *= ( i & ( 1 << k ) ) ? double( f[k] ) : 1. - double( f[k] );
	return t;
}
// Integrate each corner footprint against the subset of blocked
// quadrants directly. This uses scalar double precision and independent
// face coordinates instead of the shader's transposed four-wide rows.
void quadrants() {
	std::mt19937 random( 9083 );
	double worst = 0;
	const V3 samples[] = {
		{ 0.f, .5f, 1.f }, { 1.f, 0.f, .5f }, { .5f, 1.f, 0.f }, { .17f, .81f, .36f }, { .9f, .12f, .07f } };
	for ( unsigned mask = 1; mask < 4096; mask++ ) {
		int n = 0;
		for ( int a = 0; a < 3; a++ )
			n += ( ( mask >> ( a * 4 ) ) & 15u ) != 0;
		int bits = n == 3 ? 6 : 9;
		unsigned end = ( 1u << bits ) - 1u;
		for ( unsigned sample = 0; sample < std::size( samples ); sample++ ) {
			unsigned descriptor = 0xc0000000u | mask, shift = 12;
			const auto p = samples[sample];
			double phase[3]{};
			for ( int a = 0; a < 3; a++ )
				if ( ( mask >> ( 4 * a ) ) & 15u ) {
					const unsigned q = sample == 0 ? 0 : sample == 1 ? end : unsigned( random() ) & end;
					descriptor |= q << shift;
					shift += bits;
					phase[a] = double( q ) / end;
				}
			auto kernel = lookup::filterEdges( descriptor, p );
			for ( int i = 0; i < 8; i++ ) {
				double expected = trilinear( i, p );
				for ( int a = 0; a < 3; a++ ) {
					unsigned face = ( mask >> ( a * 4 ) ) & 15u;
					const double donor = ( i >> a ) & 1;
					if ( !face || ( p[a] >= phase[a] ) == ( donor >= phase[a] ) )
						continue;
					double t = ( phase[a] - p[a] ) / ( donor - p[a] );
					auto coverage = [&]( int axis, int upper ) {
						const double centre = p[axis] * ( 1. - t ) + double( ( i >> axis ) & 1 ) * t;
						if ( t == 0. )
							return centre == .5 ? .5 : double( ( centre > .5 ) == bool( upper ) );
						const double low = centre - .5 * t, high = centre + .5 * t;
						double width = upper ? high - std::max( .5, low ) : std::min( .5, high ) - low;
						return std::clamp( width / t, 0., 1. );
					};
					double opaque = 0.;
					for ( unsigned k = 0; k < 4; k++ )
						if ( face & ( 1u << k ) )
							opaque += coverage( ( a + 1 ) % 3, k & 1 ) * coverage( ( a + 2 ) % 3, k >> 1 );
					expected *= 1. - opaque;
				}
				double actual = i < 4 ? kernel.lower[i] : kernel.upper[i - 4];
				worst = std::max( worst, std::abs( actual - expected ) );
			}
		}
	}
	std::fprintf( stderr, "4,095 nonempty edge masks, largest absolute error %.9g\n", worst );
	assert( worst < .00001 );
}
void boundedLog() {
	auto log = std::make_unique_for_overwrite<transfer::Traces>();
	auto writer = transfer::Traces::Writer{ log.get() };
	V4 energy{ 1.f, 2.f, .5f, -.125f };
	assert( writer.begin( energy ) );
	auto reject = [&]( int key, float d ) {
		bool failed = false;
		try {
			writer.add( key, energy, d );
		} catch ( const std::invalid_argument& ) {
			failed = true;
		}
		assert( failed && log->size == 0 );
	};
	reject( 0, 0.f );
	reject( 0, -1.f );
	reject( 0, INFINITY );
	reject( 0, NAN );
	reject( -1, 1.f );
	reject( transfer::count, 1.f );
	for ( int key : { 0, 65535, 65536, transfer::count - 1 } )
		writer.add( key, energy, .03125f );
	std::vector<V4> check( transfer::count );
	log->commit( transfer::Immediate{ check.data() } );
	for ( int key = 0; key < transfer::count; key++ ) {
		bool set = key == 0 || key == 65535 || key == 65536 || key == transfer::count - 1;
		assert( simd_all( check[key] == ( set ? energy * .03125f : V4{} ) ) );
	}
	log = std::make_unique_for_overwrite<transfer::Traces>();
	writer = { log.get() };
	assert( writer.begin( energy ) );
	for ( unsigned i = 0; i < transfer::Traces::segments; i++ )
		writer.add( 0, energy, .5f );
	assert( !log->full );
	V4 sum{};
	log->commit( transfer::Immediate{ &sum } );
	assert( simd_all( sum == energy * ( float( transfer::Traces::segments ) * .5f ) ) );
	writer.add( 0, energy, .5f );
	assert( log->full && !writer.begin( energy ) );
	bool refused = false;
	try {
		log->commit( transfer::Immediate{ &sum } );
	} catch ( const std::logic_error& ) {
		refused = true;
	}
	assert( refused && simd_all( sum == energy * ( float( transfer::Traces::segments ) * .5f ) ) );
	log = std::make_unique_for_overwrite<transfer::Traces>();
	writer = { log.get() };
	for ( unsigned i = 0; i < transfer::Traces::rays; i++ )
		assert( writer.begin( energy ) );
	assert( !log->full && !writer.begin( energy ) && log->full );
}

struct Read {
	unsigned taps{};
	Weights donor{};
	double red{};
	Read( const Prepared& scene, V3 p, V3 geometric = {} ) {
		const V3 size{ Width, Width, Height };
		V3 r = lookup::coordinates( p * ( 1.f / PitchCm ), geometric ) * size - .5f;
		const int x = int( r.x ), y = int( r.y ), z = int( r.z );
		const auto* words = scene.visibility.data();
		const auto tag = lookup::code( words, x, y, z );
		V3 base{ float( x ), float( y ), float( z ) };
		const auto plan = lookup::evaluate( words, tag, base + .5f, r - base );
		taps = plan.n;
		assert( taps <= 4 );
		double sum = 0.;
		for ( unsigned k = 0; k < taps; ++k ) {
			auto value = plan.tap[k];
			assert( simd_all( value >= 0.f ) && simd_all( value <= 1.00001f ) );
			for ( int i = 0; i < 8; ++i )
				donor[i] += double( value.w ) * trilinear( i, value.xyz );
			sum += value.w;
		}
		assert( taps == 0 || std::abs( sum - 1. ) < 1.e-5 );
		for ( int i = 0; i < 8; ++i ) {
			int key = transfer::address( x + ( i & 1 ), y + ( ( i >> 1 ) & 1 ), z + ( i >> 2 ) );
			red += donor[i] * scene.field[key].x;
		}
	}
};
// Direct area integration of a projected square against a rectangular
// opening. Its result is independent of packed visibility and tap grouping.
Weights expected( V3 p, Opening aperture ) {
	V3 t = p / PitchCm - .5f, f{}, origin{};
	for ( int i = 0; i < 3; i++ ) {
		origin[i] = ( floorf( t[i] ) + .5f ) * PitchCm;
		f[i] = t[i] - floorf( t[i] );
	}
	Weights w{};
	double mass = 0.;
	for ( int i = 0; i < 8; i++ ) {
		V3 q = origin + V3{ float( i & 1 ), float( ( i >> 1 ) & 1 ), float( i >> 2 ) } * PitchCm;
		double through = 1.;
		if ( ( p.x < aperture.x ) != ( q.x < aperture.x ) ) {
			const double s = ( aperture.x - double( p.x ) ) / ( q.x - double( p.x ) );
			auto area = [&]( int axis, double lo, double hi ) {
				const double y = p[axis] + s * ( double( q[axis] ) - p[axis] ), half = .5 * s * PitchCm;
				return std::max( 0., std::min( y + half, hi ) - std::max( y - half, lo ) ) / ( 2. * half );
			};
			through = area( 1, aperture.y, aperture.Y ) * area( 2, aperture.z, aperture.Z );
		}
		w[i] = trilinear( i, f ) * through;
		mass += w[i];
	}
	assert( mass > 0 );
	for ( auto& e : w )
		e /= mass;
	return w;
}

// Move the receiver independently of raster depth, pose, temporal
// history and the direct beam. Any change comes from static transport.
void normals() {
	const V3 size{ Width, Width, Height };
	const V3 lamp{ -289, 0, 296 };
	Mesh m;
	floorAt( m, 0 );
	auto open = prepare( m, lamp );
	for ( int i = 0; i < 400; i++ ) {
		V3 p{ -300.f + i * .75f, 23.f, 190.f };
		V3 cell = p * ( 1.f / float( PitchCm ) );
		V3 n = simd_normalize( V3{ 1.f, sinf( i * .1f ), cosf( i * .1f ) } );
		for ( bool masonry : { false, true } ) {
			V3 previous = .5f + ( cell + ( masonry ? .51f * n : V3{} ) ) / size;
			V3 offsetNormal = masonry ? n : V3{};
			const V3 actual = lookup::coordinates( cell, offsetNormal );
			assert( simd_all( actual == previous ) );
			const Read r( open, p, offsetNormal );
			V3 f = previous * size - .5f;
			for ( int k = 0; k < 3; k++ )
				f[k] -= floorf( f[k] );
			for ( int k = 0; k < 8; k++ )
				assert( std::abs( r.donor[k] - trilinear( k, f ) ) < 1.e-6 );
		}
	}
	wall( m, 37.5f );
	auto scene = prepare( m, lamp );
	double left = 0, right = 0;
	for ( int i = -200; i <= 200; i++ ) {
		V3 p{ 37.5f, float( i ), 187.5f };
		left = std::max( left, Read( scene, p, V3{ -1.f, 0, 0 } ).red );
		right = std::max( right, Read( scene, p, V3{ 1.f, 0, 0 } ).red );
	}
	assert( left > 0. && right == 0. );
}
void motion() {
	for ( float risePerUnit : { 0.f, .125f, -.125f } )
		for ( int side : { -1, 1 } ) {
			Mesh m;
			V3 lamp;
			if ( risePerUnit != 0.f ) {
				floorAt( m, -500 );
				floorAt( m, 500 );
				rise( m, risePerUnit );
				lamp = { 0, 0, 37.5f + side };
			} else {
				floorAt( m, 0 );
				wall( m, 37.5f );
				lamp = { 37.5f + side, 0, 296 };
			}
			auto view = prepare( m, lamp );
			double near = 0., far = 0.;
			for ( float d : { 1.f, 10.f, 44.f } )
				for ( int i = -1600; i <= 1600; i++ ) {
					const float across = .25f * i;
					auto read = [&]( float distance ) {
						V3 p = risePerUnit == 0.f ? V3{ 37.5f + distance, across, 187.5f }
												  : V3{ across, 0.f, 37.5f + risePerUnit * across + distance };
						return Read( view, p ).red;
					};
					near = std::max( near, read( side * d ) );
					far = std::max( far, read( -side * d ) );
				}
			std::fprintf( stderr, "Receiver with rise %.3f side %d, red %.7g across wall %.7g\n", risePerUnit,
						  side, near, far );
			assert( near > 0. && far < 1.e-6 * near );
		}
}

// The same receiver straddles two candidate district origins.
// Exercise the shader's entire donor plan, including any compact
// descriptor reconstruction, instead of comparing nearest texels.
void districtSeam() {
	City city;
	Cache cache;
	auto stream = [&]( V3 origin ) {
		city.stream( origin, [&]( const City::Parcel& p, const Mesh& mesh ) { cache.capture( p, mesh ); } );
		for ( size_t i = 0; i < City::capacity; i++ )
			if ( !city.resident( i ) )
				cache.release( i );
		return cache.prepareLight( city, origin );
	};
	const V3 shift{ 2500, 0, 0 };
	const auto first = stream( {} ), second = stream( shift );
	double worst = 0., peak = 0.;
	unsigned samples = 0, visible = 0, filtered = 0;
	for ( float x : { 1125.f, 1187.5f, 1240.f, 1249.f, 1250.f, 1251.f, 1260.f, 1312.5f, 1375.f } ) {
		for ( int y = -50; y <= 50; y++ )
			for ( int z = -8; z <= 8; z++ ) {
				const V3 p{ x, y * 5.f, z * float( PitchCm ) + 37.5f };
				const Read left( first, p ), right( second, p - shift );
				++samples;
				visible += left.red > 0;
				filtered += left.taps > 1;
				peak = std::max( peak, std::max( left.red, right.red ) );
				worst = std::max( worst, std::abs( left.red - right.red ) );
			}
	}
	std::fprintf( stderr,
				  "District seam %u receiver pairs, %u lit %u multi-tap, peak red %.7f largest change %.9g\n",
				  samples, visible, filtered, peak, worst );
	assert( visible && filtered && peak > 0 && worst < .0001 );
	const auto back = stream( {} );
	assert( equalFields( first.field, back.field ) && first.visibility == back.visibility );
}
void directory() {
	Mesh m;
	for ( int n : { -31, -1, 0, 1, 31 } )
		wall( m, float( n * PitchCm ) );
	const auto g = grid( m );
	auto dark = transfer::Visibility( g ).build( Volume( transfer::count ) );
	assert( dark.size() == 1 && dark[0] == 0 );
	Volume flat( transfer::count, Texel{ 1, .5f, .25f, 0 } );
	transfer::Visibility view( g );
	auto words = view.build( flat );
	assert( words == view.build( flat ) );
	assert( words.size() * sizeof( uint32_t ) <= transfer::Visibility::maxBytes );
	assert( !lookup::code( words.data(), -1, 31, 0 ) && !lookup::code( words.data(), 63, 31, 18 ) );
	assert( !lookup::code( words.data(), 31, -1, 0 ) && !lookup::code( words.data(), 31, 63, 17 ) );
	assert( !lookup::code( words.data(), 31, 31, -1 ) && !lookup::code( words.data(), 31, 31, 19 ) );
	for ( int z = 0; z < Height - 1; z++ )
		for ( int y = 0; y < Width - 1; y++ )
			for ( int x = 0; x < Width - 1; x++ ) {
				const unsigned word = lookup::code( words.data(), x, y, z );
				const bool present = x == 0 || x == 30 || x == 31 || x == 32 || x == 62;
				assert( bool( word ) == present );
				auto taps = lookup::evaluate(
					words.data(), word, transfer::probe( transfer::address( x, y, z ) ), V3{ .2f, .3f, .6f } );
				assert( taps.n > 0 && taps.n <= 4 );
				float sum = 0.f;
				for ( unsigned j = 0; j < taps.n; j++ )
					sum += taps.tap[j].w;
				assert( std::abs( sum - 1.f ) < 1.e-5f );
			}
}

void receivers() {
	for ( auto a : { Opening{ 37.5f, 25, 225, 107, 344 }, Opening{ -37.5f, -68, 52, 132.25f, 256.75f },
					 Opening{ 12.25f, -13, 21, 83, 219 }, Opening{ 37.5f, 25, 27, 107, 344 } } ) {
		Mesh m;
		floorAt( m, 0.f );
		a.install( m );
		V3 bulb{ 300, 0, 296 };
		panel( m, bulb, V3{ 0, -380, 0 }, V3{ 0, 0, 200 }, V3{ 1, .5f, .2f }, true );
		auto f = prepare( m, bulb, 1 );
		unsigned hist[5]{};
		double tv = 0., peak = 0., seam = 0.;
		for ( float d : { -1.f, -10.f, -35.f, -60.f, 10.f } ) {
			for ( float z : { 187.5f, a.z + 1.25f, a.Z - 1.25f } ) {
				for ( int i = 0; i <= 1800; i++ ) {
					V3 p{ a.x + d, i * .25f - 225.f, z };
					const Read sample( f, p );
					auto truth = expected( p, a );
					++hist[sample.taps];
					peak = std::max( peak, sample.red );
					double err = 0.;
					for ( int j = 0; j < 8; j++ )
						err += std::abs( sample.donor[j] - truth[j] );
					tv = std::max( tv, .5 * err );
				}
			}
			for ( int axis = 0; axis < 3; axis++ )
				for ( float y : { a.y, a.y + 4.f, a.Y, a.Y - 4.f } )
					for ( int j = -2; j < 3; j++ ) {
						V3 p{ a.x + d, y, 187.5f };
						p[axis] = ( j + .5f ) * PitchCm;
						if ( axis == 2 && p.z < 62.5f )
							continue;
						p[axis] -= .001f;
						const auto left = Read( f, p );
						p[axis] += .002f;
						const auto right = Read( f, p );
						seam = std::max( seam, std::abs( left.red - right.red ) );
					}
		}
		std::fprintf( stderr, "Opening %.2f cm, donor error %.7f, seam %.7f, taps %u/%u/%u/%u/%u\n", a.Y - a.y,
					  tv, seam / peak, hist[0], hist[1], hist[2], hist[3], hist[4] );
		assert( peak > 0 && tv < .025 && seam / peak < .001 && hist[0] == 0 );
	}
	Mesh m;
	floorAt( m, 0.f );
	const V3 lamp{ 300, 0, 296 };
	auto open = prepare( m, lamp );
	for ( int i = 0; i < 720; i++ ) {
		float a = ( i - 360 ) * .25f * std::numbers::pi_v<float> / 180.f;
		V3 p{ 38.5f + .51f * PitchCm * cosf( a ), 25.f + .51f * PitchCm * sinf( a ), 187.5f };
		const auto sample = Read( open, p );
		assert( sample.taps == 1 );
		V3 r = lookup::coordinates( p * ( 1.f / PitchCm ), V3{} ) * V3{ Width, Width, Height } - .5f;
		for ( int j = 0; j < 3; j++ )
			r[j] -= floorf( r[j] );
		for ( int k = 0; k < 8; k++ )
			assert( std::abs( sample.donor[k] - trilinear( k, r ) ) < 1.e-6 );
	}
	wall( m, 37.5f );
	panel( m, V3{ 0, -22.5f, 0 }, V3{ reach, 0, 0 }, V3{ 0, 0, 1800 } );
	const auto corner = prepare( m, V3{ 300, 300, 296 } );
	for ( float x : { 36.5f, 38.5f } )
		for ( float y : { -23.5f, -21.5f } ) {
			const auto trial = Read( corner, V3{ x, y, 187.5f } );
			assert( trial.taps == 1 );
			assert( ( trial.red > 0 ) == ( x > 37.5f && y > -22.5f ) );
		}
}

// Exercise the actual scatter and metadata path, without a renderer or a clock.
struct Fixtures {
	using Transfer = fixture::Transfer;
	using Source = fixture::Source;
	std::array<V4, 2> lights{ { { 25, 0, 296, 1 }, { 25, 0, 296, 1 } } };
	std::array<const Source*, 2> refs{ { &resources::Fixture::WallSconce, &resources::Fixture::StagePendant } };
	std::array<fixture::Placement, 2> placement{};
	std::array<Sources::Range, 1> ranges{ { { 0, 2 } } };
	Fixtures() {
		placement[0].axis = V3{ 0, 0, -1 };
		placement[1].axis = V3{ 0, 0, -1 };
		placement[0].transfer = Transfer::Static;
		placement[1].transfer = Transfer::Dynamic;
	}
	Prepared solve( const Mesh& mesh ) const {
		Cache cache;
		const std::array<City::Parcel, 1> parcels{};
		cache.capture( parcels[0], mesh );
		const fixture::Palette palette( lights, refs );
		const Sources sources{ palette, placement, ranges };
		return cache.prepareLight( parcels, lights, {}, nullptr, nullptr, &sources );
	}
	static V3 total( const Prepared& light ) {
		simd_double3 sum{};
		for ( auto texel : light.field ) {
			const V4 p = __builtin_convertvector( texel, V4 );
			assert( simd_all( p.xyz >= 0.f ) );
			sum += __builtin_convertvector( p.xyz, simd_double3 );
		}
		return __builtin_convertvector( sum, V3 );
	}
	static V3 ratio( V3 v ) { return v / simd_reduce_add( v ); }
	static float error( V3 actual, V3 expected ) {
		assert( simd_reduce_add( expected ) > 0.f && simd_reduce_add( actual ) > 0.f );
		return simd_reduce_max( simd_abs( ratio( actual ) - ratio( expected ) ) );
	}
	static Mesh reflector( V3 paint, float slope = 0.f, float rough = 0.f ) {
		Mesh mesh;
		panel( mesh, V3{}, V3{ reach, 0, reach * slope }, V3{ 0, reach, 0 }, paint );
		for ( auto& v : mesh.vertices )
			v.n.w = rough;
		return mesh;
	}
	static void glass( Mesh& mesh, float tag, V3 tint, float y = 0.f, float gain = .9f ) {
		const size_t base = mesh.vertices.size();
		panel( mesh, V3{ 25.f, y, 296.f }, V3{ 0, -110, 0 }, V3{ 0, 0, 110 }, tint, true );
		for ( size_t i = base; i < mesh.vertices.size(); ++i ) {
			mesh.vertices[i].uv.w = tag;
			mesh.vertices[i].c.w = gain;
		}
	}
};

void opticalSources() {
	using F = Fixtures;
	using Transfer = fixture::Transfer;
	F source;
	// A service-event power update affects only one gain in the
	// float4 prefix. The optical tail is immutable across the event.
	const fixture::Palette palette( source.lights, source.refs );
	auto serviced = source.lights;
	serviced[1].w = .03125f;
	const auto bytes = palette.attach( source.lights ), updated = palette.attach( serviced );
	assert( bytes.size() == 48 && updated.size() == 48 );
	assert( !std::memcmp( bytes.data(), updated.data(), 28 ) );
	assert( std::memcmp( bytes.data() + 28, updated.data() + 28, 4 ) );
	assert( !std::memcmp( bytes.data() + 32, updated.data() + 32, 16 ) );
	const V3 warm = fixture::optics( *source.refs[0] ).xyz;
	const V3 cool = fixture::optics( *source.refs[1] ).xyz;
	const auto white = F::reflector( V3{ 1, 1, 1 } );
	float worst = 0;
	for ( float slope : { 0.f, .125f, -.125f } ) {
		auto surface = F::reflector( V3{ 1, 1, 1 }, slope );
		const auto amber = source.solve( surface );
		F blue = source;
		std::swap( blue.placement[0], blue.placement[1] );
		const auto daylight = blue.solve( surface );
		assert( !equalFields( amber.field, daylight.field ) );
		assert( amber.visibility == daylight.visibility );
		worst =
			std::max( { worst, F::error( F::total( amber ), warm ), F::error( F::total( daylight ), cool ) } );
		assert( worst < .0005f );
		for ( float gain : { 0.f, .125f, 9.f } ) {
			// Changing the serviceable lamp at the same position must
			// leave the static field byte-identical.
			F changed = source;
			changed.lights[1].w = gain;
			changed.refs[1] = &resources::Fixture::Footlight;
			changed.placement[1].role = fixture::Role::Work;
			changed.placement[1].axis = -changed.placement[1].axis;
			const auto dark = changed.solve( surface );
			assert( equalFields( amber.field, dark.field ) && amber.visibility == dark.visibility );
		}
	}
	const auto baseline = source.solve( white );
	F none = source;
	none.placement[0].transfer = Transfer::Dynamic;
	const auto dark = none.solve( white );
	assert( simd_all( F::total( dark ) == 0.f ) );
	F dim = source;
	dim.lights[0].w = .5f;
	auto half = F::total( dim.solve( white ) );
	assert( simd_reduce_max( simd_abs( 2.f * half / F::total( baseline ) - 1.f ) ) < .0005f );
	const V3 amberPanel = fixture::response( warm, V3{ .45f, .62f, .75f } );
	const V3 bluePanel = fixture::response( cool, V3{ .45f, .62f, .75f } );
	auto tagged = white;
	F::glass( tagged, -1.f, amberPanel );
	const auto registered = source.solve( tagged );
	const float filterError = F::error( F::total( registered ), amberPanel );
	assert( filterError < .0005f );
	assert( F::error( F::total( registered ), fixture::response( warm, amberPanel ) ) > .01f );
	auto service = white;
	F::glass( service, -2.f, bluePanel );
	// Explicit links distinguish two lamps sharing exactly one position.
	assert( equalFields( source.solve( service ).field, baseline.field ) );
	assert( equalFields( none.solve( service ).field, dark.field ) );
	for ( float gain : { 0.f, .01f, 3.f } ) {
		F updated = source;
		updated.lights[1].w = gain;
		assert( equalFields( updated.solve( service ).field, baseline.field ) );
	}
	auto displaced = source;
	displaced.ranges[0] = { 1, 1 };
	assert( equalFields( displaced.solve( tagged ).field, baseline.field ) );

	// An independent pane keeps its own light even at a registered lamp.
	auto free = white;
	F::glass( free, 0.f, bluePanel );
	const auto independent = none.solve( free );
	const auto mixed = source.solve( free );
	assert( simd_reduce_add( F::total( independent ) ) > 0.f );
	assert( simd_reduce_max( simd_abs( ( F::total( independent ) + F::total( baseline ) ) / F::total( mixed ) -
									   1.f ) ) < .001f );
	auto shared = free;
	F::glass( shared, -2.f, amberPanel );
	assert( equalFields( none.solve( shared ).field, independent.field ) );
	assert( equalFields( source.solve( shared ).field, mixed.field ) );
	auto unlit = white;
	F::glass( unlit, 0.f, amberPanel, 0, 0.f );
	assert( equalFields( source.solve( unlit ).field, baseline.field ) );

	// Multiple apertures attached to the same lamp split one budget.
	auto one = white, two = white, both = white;
	F::glass( one, -1.f, amberPanel, -320.f );
	F::glass( two, -1.f, amberPanel, 320.f );
	F::glass( both, -1.f, amberPanel, -320.f );
	F::glass( both, -1.f, amberPanel, 320.f );
	const auto first = F::total( source.solve( one ) ), second = F::total( source.solve( two ) );
	const auto pair = F::total( source.solve( both ) );
	const float over = simd_reduce_max( simd_abs( ( first + second ) * .5f / pair - 1.f ) );
	assert( over < .001f );
	std::fprintf( stderr, "Source hue error %.8g, registered filter %.8g, paired power %.8g\n", worst,
				  filterError, over );
}

void sourceErrors() {
	using F = Fixtures;
	auto rejected = []( auto f ) {
		bool threw = false;
		try {
			f();
		} catch ( const std::invalid_argument& ) {
			threw = true;
		}
		assert( threw );
	};
	const auto white = F::reflector( V3{ 1, 1, 1 } );
	for ( float t : { -.5f, -3.f, -1.e10f, float( NAN ) } ) {
		auto m = white;
		F::glass( m, t, V3{ 1, 1, 1 } );
		rejected( [&] { F{}.solve( m ); } );
	}
	for ( float strength : { 0.f, .9f, 4.f } ) {
		auto m = white;
		F::glass( m, -2.f, V3{ 1, 1, 1 }, 0, strength );
		F shortRange;
		shortRange.ranges[0].count = 1;
		rejected( [&] { shortRange.solve( m ); } );
		shortRange.ranges[0].first = ~0u;
		rejected( [&] { shortRange.solve( m ); } );
		m.vertices.back().uv.w = -1.f;
		rejected( [&] { F{}.solve( m ); } );
	}
	auto m = white;
	F::glass( m, -1.f, V3{ 1, 1, 1 } );
	Cache c;
	std::array<City::Parcel, 1> p{};
	c.capture( p[0], m );
	F f;
	rejected( [&] { c.prepareLight( p, f.lights, {} ); } );
	const fixture::Palette palette( f.lights, f.refs );
	const Sources shortBinding{ palette, {}, f.ranges };
	rejected( [&] { c.prepareLight( p, f.lights, {}, nullptr, nullptr, &shortBinding ); } );
	f.placement[0].role = fixture::Role( 42 );
	rejected( [&] { f.solve( white ); } );
	f.placement[0].role = fixture::Role::Street;
	f.placement[0].transfer = fixture::Transfer( 42 );
	rejected( [&] { f.solve( white ); } );
}

// Independent hemisphere and sphere quadrature. Uniform samples of
// squared polar cosine integrate a Lambertian hemisphere directly.
void angularPower() {
	constexpr int zenith = 512, azimuth = 256;
	std::array<double, azimuth> cosines{};
	for ( int j = 0; j < azimuth; ++j )
		cosines[j] = std::cos( ( j + .5 ) * ( 2. * std::numbers::pi / azimuth ) );
	double worst = 0, lobe = 0, packed = 0;
	for ( float mu : { -1.f, -.985f, -.8f, -.23f, 0.f, .4f, .71f, .95f, 1.f } ) {
		double sum[4]{};
		for ( int i = 0; i < zenith; ++i ) {
			double z = std::sqrt( ( i + .5 ) / zenith );
			double tangent = std::sqrt( ( 1. - z * z ) * ( 1. - double( mu ) * mu ) );
			for ( double cosine : cosines ) {
				double t = std::max( 0., mu * z + tangent * cosine );
				for ( double& value : sum ) {
					value += t;
					t *= t;
				}
			}
		}
		for ( int j = 0; j < 4; ++j ) {
			const double numerical = sum[j] / ( zenith * azimuth );
			const double closed = transfer::halfSpaceMoment( 1u << j, mu );
			worst = std::max( worst, std::abs( closed - numerical ) );
		}
	}
	using Role = fixture::Role;
	for ( auto role : { Role::Street, Role::Threshold, Role::Beacon, Role::Passage, Role::Work, Role::Warning,
						Role::Lure } ) {
		fixture::Placement p{};
		p.axis = { 0, 0, -1 };
		p.role = role;
		const auto a = transfer::Angular::forLamp( p );
		const auto declared = fixture::beam( role );
		const auto payload = fixture::direction( p );
		const auto decoded = fixture::decode( payload.w );
		assert( simd_all( a.axis == payload.xyz ) && a.beam.power == declared.power &&
				decoded.power == declared.power && decoded.fraction == a.beam.fraction );
		assert( std::abs( decoded.fraction - declared.fraction ) <= 0x1p-20f );
		double sphere = 0;
		constexpr int n = 8192;
		for ( int i = 0; i <= n; i++ ) {
			// Compare against the uncompressed Resource and a double
			// precision exponent. Include exact on-axis intensity.
			const float mu = 2.f * i / n - 1.f;
			const double target =
				1. + declared.fraction * ( 2. * ( 1. + declared.power ) *
											   std::pow( std::max( 0., double( mu ) ), declared.power ) -
										   1. );
			const auto integrated = fixture::distribution( a.beam, mu );
			packed = std::max( packed, std::abs( target - integrated ) );
			if ( i < n )
				sphere += fixture::distribution( a.beam, ( 2.f * i + 1 ) / n - 1.f );
		}
		lobe = std::max( lobe, std::abs( sphere / n - 1. ) );
		const V2 split = a.facing( 2 );
		assert( split.x < 1.f && split.y > 1.f );
		const auto reference = 2. / ( a.beam.power + 2 );
		assert( std::abs( split.y - ( 1. + a.beam.fraction * ( 2 * ( a.beam.power + 1 ) * reference - 1. ) ) ) <
				1.e-6 );
		assert( std::abs( split.x - ( 1.f - a.beam.fraction ) ) < 1.e-6 );
	}
	assert( worst < .00008 && lobe < .00001 && packed < .000020 );
	bool bad = false;
	try {
		(void)transfer::halfSpaceMoment( 3, .5f );
	} catch ( const std::invalid_argument& ) {
		bad = true;
	}
	assert( bad );
	// Same lamp and receiver. Only orientation changes.
	using F = Fixtures;
	F source;
	source.placement[0].role = Role::Lure;
	const auto white = F::reflector( V3{ 1, 1, 1 } );
	auto y = []( const Prepared& p ) { return fixture::luminance( F::total( p ) ); };
	const double down = y( source.solve( white ) );
	source.placement[0].axis = { 0, 0, 1 };
	const double up = y( source.solve( white ) );
	assert( up > 0 && down > up );
	// Two separate skins facing in opposite directions. The analytic
	// angular moment gives their split of one common lamp's budget.
	source.placement[0].axis = { 1, 0, 0 };
	const auto shape = transfer::Angular::forLamp( source.placement[0] );
	const auto energy = shape.facing( 0 );
	auto left = white, right = white, pair = white;
	const V3 paint{ .7f, .4f, .19f };
	auto reverse = [&]( Mesh& m ) {
		F::glass( m, -1.f, paint, 320 );
		for ( auto i = m.vertices.size() - 4; i < m.vertices.size(); ++i )
			m.vertices[i].n.x = 1.f;
	};
	F::glass( left, -1.f, paint, -320 );
	reverse( right );
	F::glass( pair, -1.f, paint, -320 );
	reverse( pair );
	const auto q = F::total( source.solve( pair ) );
	const auto a = F::total( source.solve( left ) ), b = F::total( source.solve( right ) );
	const auto prediction = ( a * energy.y + b * energy.x ) / ( energy.x + energy.y );
	float relative = simd_reduce_max( simd_abs( q / prediction - 1.f ) );
	assert( relative < .001f );
	for ( V3 axis : { V3{}, V3{ .5f, .5f, .5f }, V3{ float( NAN ), 0, 0 } } ) {
		source.placement[0].axis = axis;
		bool failed = false;
		try {
			source.solve( white );
		} catch ( const std::invalid_argument& ) {
			failed = true;
		}
		assert( failed );
	}
	std::fprintf( stderr,
				  "Angular normalization, maximum sphere %.8g hemisphere %.8g, packed %.8g, two skins %.8g, "
				  "floor down/up %.5f/%.5f\n",
				  lobe, worst, packed, relative, down, up );
}

} // namespace
int main() {
	angularPower();
	opticalSources();
	sourceErrors();
	rays();
	directory();
	quadrants();
	boundedLog();
	conservation();
	proxies();
	sources();
	contact();
	motion();
	receivers();
	districtSeam();
	normals();
}
