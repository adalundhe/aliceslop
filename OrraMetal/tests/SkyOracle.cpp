#include "Game/Lighting/Sky/Access.h"
#include "Game/Lighting/Sky/Visibility.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <stdexcept>
#include <vector>
using namespace orra;
namespace sk = orra::daylight;
namespace {
using namespace bake::transfer;

struct Surface {
	int a;
	double d, u, U, v, V, du, dv;
	bool hits( simd_double3 p, simd_double3 w, double distance ) const {
		const int b = ( a + 1 ) % 3, c = ( a + 2 ) % 3;
		const double denominator = w[a] - du * w[b] - dv * w[c];
		if ( !denominator )
			return false;
		const double t = ( d + du * p[b] + dv * p[c] - p[a] ) / denominator;
		if ( t < 0 || t > distance )
			return false;
		const double x = p[b] + t * w[b], y = p[c] + t * w[c];
		return x >= u && x <= U && y >= v && y <= V;
	}
};
struct Test {
	Geometry g;
	std::vector<Surface> surfaces;
	std::vector<int> queries;
	void wall( int a, float d, float u, float U, float v, float V, float du = 0, float dv = 0 ) {
		Panel p{};
		p.axis = a;
		p.paint = 0x02000000;
		p.u = u;
		p.U = U;
		p.v = v;
		p.V = V;
		p.d = d;
		p.du = du;
		p.dv = dv;
		g.append( p, V3{} );
		surfaces.push_back( { a, d, u, U, v, V, du, dv } );
	}
	void room() {
		wall( 0, 24, 24, 40, 4, 14 );
		wall( 1, 24, 4, 14, 24, 40 );
		wall( 1, 40, 4, 14, 24, 40 );
		wall( 2, 4, 24, 40, 24, 40 );
	}
	void skylight( float width ) {
		room();
		wall( 0, 40, 24, 40, 4, 14 );
		float lo = 32 - width * .5f, hi = 32 + width * .5f;
		wall( 2, 14, 24, lo, 24, 40 );
		wall( 2, 14, hi, 40, 24, 40 );
		wall( 2, 14, lo, hi, 24, lo );
		wall( 2, 14, lo, hi, hi, 40 );
		for ( int x = 28; x < 36; ++x )
			for ( int z = 4; z < 14; ++z )
				queries.push_back( address( x, 31, z ) );
	}
	void gate( int cluster ) {
		room();
		wall( 2, 14, 24, 40, 24, 40 );
		wall( 0, 40, 24, 40, 4, 6 );
		wall( 0, 40, 24, 40, 12, 14 );
		if ( cluster ) {
			for ( int i = 24; i < 40; i += 4 )
				wall( 0, 40, i, i + 2, 6, 12 );
		} else {
			wall( 0, 40, 24, 29, 6, 12 );
			wall( 0, 40, 35, 40, 6, 12 );
		}
		for ( int x = 24; x < 40; ++x )
			for ( int y = 25; y < 40; y += 3 )
				queries.push_back( address( x, y, 7 ) );
	}
	void slope() {
		room();
		wall( 0, 40, 24, 40, 4, 14 );
		wall( 2, 10.1f, 24, 40, 24, 40, .125f, 0.f );
		for ( int x = 24; x < 40; ++x )
			for ( int z = 10; z < 17; ++z )
				queries.push_back( address( x, 31, z ) );
	}
	void corner() {
		room();
		wall( 2, 14, 24, 40, 24, 40 );
		wall( 0, 40, 24, 36, 4, 14 );
		wall( 0, 32, 28, 40, 4, 14 );
		wall( 1, 28, 4, 14, 26, 32 );
		for ( int x = 25; x < 40; x += 2 )
			for ( int y = 25; y < 40; y += 2 )
				queries.push_back( address( x, y, 6 ) );
	}
};
static const V3 normals[] = { { 0, 0, 1 },
							  { 1, 0, 0 },
							  { -1, 0, 0 },
							  { 0, 1, 0 },
							  { 0, -1, 0 },
							  { .70710678f, 0, .70710678f },
							  { 0, .70710678f, .70710678f },
							  { -.70710678f, 0, .70710678f },
							  { 0, -.70710678f, .70710678f },
							  {} };
struct Values {
	double access[std::size( normals )]{}, cloud[std::size( normals )]{};
};
Values oracle( const Test& scene, int key ) {
	auto point = __builtin_convertvector( probe( key ), simd_double3 );
	Values result, total;
	// Independent solid-angle sequence and continuous finite planes.
	constexpr int n = 4096;
	for ( int i = 0; i < n; ++i ) {
		const double z = ( i + .5 ) / n, r = std::sqrt( 1. - z * z ), a = i * 2.39996322972865332;
		const simd_double3 w{ r * std::cos( a ), r * std::sin( a ), z };
		bool visible = true;
		for ( auto& panel : scene.surfaces )
			if ( panel.hits( point, w, 10000. ) ) {
				visible = false;
				break;
			}
		for ( size_t d = 0; d < std::size( normals ); ++d ) {
			const double q =
				d + 1 == std::size( normals )
					? 1.
					: std::max( 0., simd_dot( w, __builtin_convertvector( normals[d], simd_double3 ) ) );
			total.access[d] += q;
			total.cloud[d] += q * ( 1. + 2. * z );
			if ( visible ) {
				result.access[d] += q;
				result.cloud[d] += q * ( 1. + 2. * z );
			}
		}
	}
	for ( size_t d = 0; d < std::size( normals ); ++d ) {
		result.access[d] /= total.access[d];
		result.cloud[d] /= total.cloud[d];
	}
	return result;
}

V4 unorm( sk::Texel q ) {
	return V4{ float( q[0] ), float( q[1] ), float( q[2] ), float( q[3] ) } / 255.f;
}
double overcast( V4 q, V3 n ) {
	if ( simd_all( n == 0.f ) )
		return .5 * ( q.w + q.z );
	const double z = std::clamp( double( n.z ), 0., 1. );
	const double x = ( ( q.x * 255. - 128. ) * n.x + ( q.y * 255. - 128. ) * n.y ) / 254.;
	const double t = 4. / ( 3. * std::numbers::pi * ( 1. + z ) );
	const double h = t * std::acos( -z );
	const double u = t * std::sqrt( 1. - z * z ) + h * z;
	return std::clamp( q.w + ( 3. * z * ( q.z - q.w ) + 1.5 * ( h + .5 ) * x ) / ( 1. + 2. * u ), 0., 1. );
}
struct Error {
	size_t count{};
	double total{}, worst{}, unlit{};
	void include( double truth, double value ) {
		const auto e = std::abs( truth - value );
		total += e;
		worst = std::max( worst, e );
		++count;
		if ( truth == 0. )
			unlit = std::max( unlit, value );
	}
	double average() const { return total / count; }
};
bool run( const Test& scene, const char* name ) {
	auto field = sk::solve( scene.g );
	Error measured, isotropic, up, side, mean, cloud, flat;
	for ( int key : scene.queries ) {
		const auto reference = oracle( scene, key );
		const auto q = unorm( field[key] );
		for ( size_t i = 0; i < std::size( normals ); ++i ) {
			const auto n = normals[i];
			const auto truth = reference.access[i];
			const float value = sk::access( q, n );
			assert( value >= 0.f && value <= 1.f );
			measured.include( truth, value );
			isotropic.include( truth, q.w );
			cloud.include( reference.cloud[i], overcast( q, n ) );
			flat.include( reference.cloud[i], value );
			if ( !i )
				up.include( truth, value );
			else if ( i < 5 )
				side.include( truth, value );
			else if ( i + 1 == std::size( normals ) )
				mean.include( truth, value );
		}
	}
	std::fprintf( stderr,
				  "%s %zu queries MAE %.6f peak %.6f leak %.6f, mean only %.6f, up %.6f side %.6f air %.6f, "
				  "overcast %.6f vs flat %.6f\n",
				  name, measured.count, measured.average(), measured.worst, measured.unlit, isotropic.average(),
				  up.average(), side.average(), mean.average(), cloud.average(), flat.average() );
	return measured.average() < .02 && measured.unlit < .06 && measured.worst < .16 && up.average() < .02 &&
		   mean.average() < .02 && cloud.average() < .035;
}
// All rectangle edges lie on the 1/4-cell lattice. An interior phase
// sample must therefore agree with direct intersection, even at overlaps.
// The footprint is inside the finite range of every chosen origin.
void partialFaces() {
	Test s;
	uint32_t seed = 0x6037;
	auto draw = [&]() {
		seed = seed * 1664525u + 1013904223u;
		return seed >> 8;
	};
	for ( int i = 0; i < 384; ++i ) {
		const int a = i % 3, b = ( a + 1 ) % 3, c = ( a + 2 ) % 3;
		const V3 low{ 22.f + .25f * ( draw() % 64 ), 22.f + .25f * ( draw() % 64 ),
					  2.f + .25f * ( draw() % 52 ) };
		const float length = .25f * ( 1 + draw() % 12 ), width = .25f * ( 1 + draw() % 12 );
		s.wall( a, 1 + std::floor( low[a] ), low[b], low[b] + length, low[c], low[c] + width );
	}
	sk::detail::Gates gates;
	sk::detail::raster( s.g, gates );
	gates.prepare( s.g );
	unsigned missed = 0, blocked = 0, n = 0;
	for ( auto& ray : sk::detail::bundle().rays ) {
		sk::detail::Masks bits;
		ray.trace( gates, bits );
		const auto w = __builtin_convertvector( ray.direction, simd_double3 );
		for ( int i = 0; i < 96; ++i ) {
			const int x = 30 + draw() % 5, y = 30 + draw() % 5, z = draw() % 18;
			const auto key = address( x, y, z );
			const auto p = __builtin_convertvector( probe( key ), simd_double3 );
			const bool expected = std::any_of( s.surfaces.begin(), s.surfaces.end(),
											   [&]( const Surface& q ) { return q.hits( p, w, ray.span ); } );
			const bool actual = ( bits[key / 64] >> ( key % 64 ) ) & 1u;
			blocked += expected;
			missed += actual != expected;
			++n;
		}
	}
	std::fprintf( stderr, "Clipped faces %u rays, %u blocked, %u disagreements\n", n, blocked, missed );
	assert( !missed && blocked && blocked < n );
}

// Equal depth in a neighbouring cell is insufficient. A short side
// wall can leave a real gap below the same projected roof edge.
void partialJoint() {
	auto occupied = []( float x, float top ) {
		Test s;
		s.wall( 2, 13.75f, 24.25f, 39.75f, 24.25f, 39.75f );
		s.wall( 0, x, 24.25f, 39.75f, 5, top );
		sk::detail::Gates gates;
		sk::detail::raster( s.g, gates );
		gates.prepare( s.g );
		const int key = address( 24, 31, 14 );
		// Leftmost horizontal sample. It is covered only by a joint.
		return ( gates.source( 2, 4 )[key / 64] >> ( key % 64 ) ) & 1u;
	};
	assert( occupied( 24.25f, 13.75f ) );
	assert( !occupied( 24.25f, 13.625f ) );
	assert( !occupied( 24.125f, 13.75f ) );
}

void boundaryShift() {
	// The vertical edge is inside the grid in both cases. In the second
	// grid its nearest digital x crossing is just outside the last column.
	Test original, shifted;
	auto add = []( Test& s, float x ) {
		s.wall( 2, 17, x - .5f, x, 30, 33 );
		s.wall( 0, x, 30, 33, 1, 17 );
		sk::detail::Gates gates;
		sk::detail::raster( s.g, gates );
		gates.prepare( s.g );
		const auto index = address( int( x ), 31, 17 );
		assert( ( gates.source( 2, 7 )[index / 64] >> ( index % 64 ) ) & 1u );
	};
	add( original, 43.75f );
	add( shifted, 63.75f );
	const auto left = sk::solve( original.g ), right = sk::solve( shifted.g );
	for ( int i = 20; i < 24; ++i )
		for ( int j = 20; j < 44; ++j )
			for ( int k = 0; k < 20; ++k )
				assert( left[address( i, j, k )] == right[address( i + 20, j, k )] );
}

void sealedOffGrid() {
	int leak = 0, count = 0, where = 0, closed = 0, exposed = 0;
	double maximum = 0., mean = 0.;
	for ( float ru : { .0625f, .171875f, .25f, .375f, .484375f, -.375f } ) {
		for ( bool slide : { false, true } ) {
			Test g;
			const float l = 24 + ru, r = 40 + ( slide ? ru : -ru ), b = 5 + ( slide ? ru : -ru ), t = 14 + ru;
			for ( int wall = 0; wall < 2; ++wall ) {
				g.wall( 0, wall ? r : l, l, r, b, t );
				g.wall( 1, wall ? r : l, b, t, l, r );
				g.wall( 2, wall ? t : b, l, r, l, r );
			}
			auto f = sk::solve( g.g );
			if ( f[address( 31, 31, 14 )] == sk::open )
				++exposed;
			bool whole = true;
			for ( int x = 24; x < 40; ++x )
				for ( int y = 24; y < 40; ++y )
					for ( int z = 5; z < 14; ++z ) {
						++count;
						const auto key = address( x, y, z );
						if ( f[key] == sk::closed )
							continue;
						whole = false;
						++leak;
						double u = f[key][2] / 255.;
						if ( u > maximum ) {
							maximum = u;
							where = key;
						}
						mean += u;
					}
			closed += whole;
		}
	}
	std::fprintf( stderr, "Closed %d rooms exposed %d leak %d/%d up %.8f max %.7f index %d\n", closed, exposed,
				  leak, count, mean / count, maximum, where );
	assert( exposed == 12 && closed == 12 && !leak );
}

// Independent line-plane enumeration. Check all grid faces in each
// principal family, without following the packet's step list.
bool gridded( const Geometry& scene, int key, V3 dir ) {
	const auto p = __builtin_convertvector( probe( key ), simd_double3 );
	const auto w = __builtin_convertvector( dir, simd_double3 );
	const double limit = sk::spanEdge / std::max( std::abs( w.x ), std::abs( w.y ) );
	int dims[3]{ 64, 64, 20 };
	for ( int a = 0; a < 3; ++a ) {
		int b = ( a + 1 ) % 3, c = ( a + 2 ) % 3;
		if ( !w[a] )
			continue;
		for ( int p0 = 0; p0 < dims[a]; ++p0 ) {
			const double t = ( p0 - p[a] ) / w[a];
			if ( t < 0. || t > limit )
				continue;
			const double x = p[b] + w[b] * t, y = p[c] + w[c] * t;
			if ( x < 0. || x >= dims[b] || y < 0. || y >= dims[c] )
				continue;
			if ( scene.wall( p0 * pitch[a] + int( x ) * pitch[b] + int( y ) * pitch[c], a ) )
				return false;
		}
	}
	auto q = p + w * limit;
	if ( q.x < 0. || q.x >= 64. || q.y < 0. || q.y >= 64. || q.z >= 20. )
		return true;
	for ( int z = int( q.z ) + 1; z < 20; ++z )
		if ( scene.wall( address( int( q.x ), int( q.y ), z ), 2 ) )
			return false;
	return true;
}
void footprints() {
	uint32_t seed = 77;
	auto random = [&]() {
		seed = seed * 1664525u + 1013904223u;
		return seed >> 4;
	};
	Geometry g;
	for ( unsigned i = 0; i < 17200; ++i ) {
		int key = random() % count;
		g.raster( key, random() % 3, 0x02000000u );
	}
	sk::detail::Gates gates;
	sk::detail::raster( g, gates );
	const sk::detail::Bundle bundle;
	unsigned missed = 0, blocked = 0;
	for ( const auto& ray : bundle.rays ) {
		sk::detail::Masks occluded;
		ray.trace( gates, occluded );
		for ( int j = 0; j < 128; ++j ) {
			int i = random() % count;
			bool dark = bool( ( occluded[i / 64] >> ( i % 64 ) ) & 1 );
			bool open = gridded( g, i, ray.direction );
			missed += ( dark == open );
			blocked += dark;
		}
	}
	std::fprintf( stderr, "Bit rows 12,288 rays, %u blocked, %u disagreements\n", blocked, missed );
	assert( missed == 0 && blocked && blocked < 12288 );
}
// Memory filtering oracle. Sample only the upper cosine channel B.
// Hardware trilinear taps are expanded into eight integer neighbours.
float sampled( const sk::Volume& sky, V3 q ) {
	const int x = int( q.x ), y = int( q.y ), z = int( q.z );
	const V3 f = q - V3{ float( x ), float( y ), float( z ) };
	float result = 0;
	for ( unsigned i = 0; i < 8; i++ ) {
		auto e = bake::lookup::donor( i );
		int key = address( x + int( e.x ), y + int( e.y ), z + int( e.z ) );
		result += bake::lookup::weight( f, e ) * ( sky.at( key )[2] / 255.f );
	}
	return result;
}
float reconstruct( const sk::Volume& sky, const std::vector<uint32_t>& table, V3 p ) {
	auto q = p - .5f;
	const int x = int( q.x ), y = int( q.y ), z = int( q.z );
	const V3 lo{ float( x ), float( y ), float( z ) };
	const auto entry = bake::lookup::code( table.data(), x, y, z );
	if ( !entry )
		return sampled( sky, q );
	const auto access = bake::lookup::evaluate( table.data(), entry, lo + .5f, q - lo );
	assert( access.n <= 4 );
	float result = 0.f;
	for ( unsigned j = 0; j < access.n; j++ )
		result += access.tap[j].w * sampled( sky, lo + access.tap[j].xyz );
	return result;
}
void barrier() {
	for ( float slope : { 0.f, .125f, -.125f } ) {
		Test s;
		const float intercept = 11.25f - 32.5f * slope;
		s.wall( 2, intercept, 0, 64, 0, 64, slope );
		const auto field = sk::solve( s.g );
		const auto table = Visibility( s.g ).buildAll();
		float leak = 0., blocked = 0., above = 1.f;
		for ( int i = -512; i <= 512; ++i ) {
			float x = 32.5f + i / 100.f;
			V3 p{ x, 32.5f, intercept + x * slope - .001f };
			leak = std::max( leak, sampled( field, p - .5f ) );
			blocked = std::max( blocked, reconstruct( field, table, p ) );
			p.z += .002f;
			above = std::min( above, reconstruct( field, table, p ) );
		}
		std::fprintf( stderr, "Barrier %.3f naive %.6f shielded %.6f above %.6f\n", slope, leak, blocked,
					  above );
		assert( leak > .25f && blocked < .001f && above > .94f );
		if ( slope == 0.f ) {
			const float pair = ( field[address( 32, 32, 10 )][2] + field[address( 32, 32, 11 )][2] ) / 510.f;
			assert( pair == .5f );
		}
		for ( auto& p : s.g.panels )
			p.paint = 0x02ffffffu;
		assert( field == sk::solve( s.g ) );
	}
}
void levels() {
	Test s;
	s.room();
	s.wall( 2, 14, 24, 40, 24, 40 );
	s.wall( 2, 9, 24, 40, 24, 40 );
	s.wall( 0, 40, 24, 40, 4, 10 );
	s.wall( 0, 40, 24, 40, 13, 14 );
	s.wall( 0, 40, 24, 27, 10, 13 );
	s.wall( 0, 40, 37, 40, 10, 13 );
	const auto field = sk::solve( s.g );
	double low = 0, high = 0;
	for ( int z = 4; z < 14; ++z )
		for ( int y = 24; y < 40; ++y )
			for ( int x = 24; x < 40; ++x ) {
				const auto t = field[address( x, y, z )];
				if ( z < 9 ) {
					assert( t == sk::closed );
					low += t[3] / 255.;
				} else
					high += t[3] / 255.;
			}
	std::fprintf( stderr, "Two storeys. Upper sum %.5f, lower %.5f\n", high, low );
	assert( high > 0. && low == 0. );
}

void shift() {
	constexpr int count = 20;
	Test base;
	base.slope();
	base.wall( 0, 25.75f, 26.25f, 37.375f, 5.25f, 12.625f );
	base.wall( 1, 34, 1, 19, 1, 63 );
	base.wall( 0, 42, 20, 45, 0, 20 );
	auto field = sk::solve( base.g );
	for ( int y : { -count, 0, count } )
		for ( int x : { -count, 0, count } ) {
			if ( !( x || y ) )
				continue;
			Geometry translated;
			for ( const auto& q : base.g.panels )
				translated.append( q, V3{ float( x ), float( y ), 0 } );
			auto other = sk::solve( translated );
			int disagree = 0, tried = 0;
			for ( int i = 20; i < 44; ++i )
				for ( int j = 20; j < 44; ++j )
					for ( int k = 0; k < 20; ++k ) {
						if ( i + x < 20 || i + x >= 44 || j + y < 20 || j + y >= 44 )
							continue;
						auto a = field[address( i, j, k )], b = other[address( i + x, j + y, k )];
						++tried;
						disagree += a != b;
					}
			std::fprintf( stderr, "Shift %d %d, %d of %d differ\n", x, y, disagree, tried );
			assert( tried > 0 && !disagree );
		}
}

void encoding() {
	Geometry invalid;
	invalid.cells.pop_back();
	bool threw = false;
	try {
		sk::solve( invalid );
	} catch ( const std::invalid_argument& ) {
		threw = true;
	}
	assert( threw );
	for ( V3 n : normals ) {
		assert( sk::access( unorm( sk::closed ), n ) == 0.f );
		assert( sk::access( unorm( sk::open ), n ) > .99999f );
		assert( sk::access( V4{}, n ) == 0.f );
	}
	const V3 east{ 1, 0, 0 };
	Test floor;
	floor.wall( 0, 32, 0, 64, 0, 20 );
	const auto field = sk::solve( floor.g );
	const auto west = unorm( field[address( 31, 31, 7 )] );
	const auto other = unorm( field[address( 32, 31, 7 )] );
	assert( sk::access( west, east ) < .04f && sk::access( other, east ) > .96f );
	assert( sk::access( west, -east ) > .96f && sk::access( other, -east ) < .04f );
	assert( sk::access( west, V3{} ) == west.w );
	assert( sk::access( west, V3{ 0, 0, 1 } ) == west.z );
	assert( sk::access( west, V3{ 0, 0, -1 } ) == west.w );
	// Alter actual paint without changing which links are opaque.
	for ( auto& panel : floor.g.panels )
		panel.paint = 0x02ffffffu;
	assert( field == sk::solve( floor.g ) );
	// Removing the only wall restores neutral sky on both sides.
	for ( auto t : sk::solve( Geometry{} ) )
		assert( t == sk::open );
}

void rotate() {
	Test original, turned;
	original.gate( 1 );
	original.wall( 1, 44.25f, 3.875f, 10.375f, 19.375f, 41.875f );
	// Quarter-turn around the district centre. Rotate each panel's
	// tangent intervals independently of the row operations.
	for ( const auto& p : original.surfaces ) {
		assert( p.du == 0. && p.dv == 0. );
		switch ( p.a ) {
			case 0:
				turned.wall( 1, p.d, p.v, p.V, 64 - p.U, 64 - p.u );
				break;
			case 1:
				turned.wall( 0, 64 - p.d, p.v, p.V, p.u, p.U );
				break;
			default:
				turned.wall( 2, p.d, 64 - p.V, 64 - p.v, p.u, p.U );
				break;
		}
	}
	auto left = sk::solve( original.g );
	auto right = sk::solve( turned.g );
	unsigned wrong = 0;
	for ( int z = 0; z < 20; ++z )
		for ( int y = 0; y < 64; ++y )
			for ( int x = 0; x < 64; ++x ) {
				const auto a = left[address( x, y, z )], b = right[address( 63 - y, x, z )];
				// Negating a half-integer before rounding can change one code.
				wrong += b[1] != a[0] || std::abs( int( b[0] ) + int( a[1] ) - 256 ) > 1 || b[2] != a[2] ||
						 b[3] != a[3];
			}
	std::fprintf( stderr, "Quarter turn %u of %zu differ\n", wrong, left.size() );
	assert( !wrong );
}

void controls() {
	Test s;
	auto empty = sk::solve( s.g );
	for ( auto value : empty )
		assert( value == sk::open );
	s.wall( 2, 12, 0, 64, 0, 64 );
	auto roof = sk::solve( s.g );
	for ( int z = 0; z < 20; z++ )
		for ( int y = 20; y < 44; y++ )
			for ( int x = 20; x < 44; x++ ) {
				auto value = roof[address( x, y, z )];
				assert( value == ( z < 12 ? sk::closed : sk::open ) );
			}
	std::fprintf( stderr, "Complete roof and no geometry passed\n" );
}
} // namespace
int main() {
	encoding();
	controls();

	bool valid = true;
	Test a;
	a.skylight( 2 );
	valid &= run( a, "shaft" );
	Test b;
	b.skylight( 8 );
	valid &= run( b, "courtyard" );
	Test c;
	c.gate( 0 );
	valid &= run( c, "aperture" );
	Test d;
	d.gate( 1 );
	valid &= run( d, "cluster" );
	Test e;
	e.corner();
	valid &= run( e, "corner" );
	Test f;
	f.slope();
	valid &= run( f, "slope" );
	for ( float width : { .5f, .9f, 1.2f, 2.83f, 4.6f } ) {
		Test opening;
		opening.skylight( width );
		valid &= run( opening, "partial roof light" );
	}
	partialFaces();
	partialJoint();
	boundaryShift();
	sealedOffGrid();
	footprints();
	shift();
	rotate();
	levels();
	barrier();
	assert( valid );
}
