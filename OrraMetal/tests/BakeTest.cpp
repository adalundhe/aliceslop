// From the repository root, build with OrraMetal/City.cpp and -IOrraMetal.
#include "Game/Lighting/Bake/Publish.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string_view>

using namespace orra;
namespace {
using namespace bake;
using Clock = std::chrono::steady_clock;

void panel( Mesh& m, V3 centre, V3 u, V3 v, V3 paint ) {
	const uint32_t base = uint32_t( m.vertices.size() );
	for ( auto p : { centre - u - v, centre + u - v, centre + u + v, centre - u + v } )
		m.vertices.push_back( { simd_make_float4( p, 43 ), {}, simd_make_float4( paint, 0 ), {} } );
	m.indices.insert( m.indices.end(), { base, base + 1, base + 2, base, base + 2, base + 3 } );
}

V4 at( const Volume& volume, int x, int y, int z ) {
	const size_t i = x + Width / 2 + Width * ( y + Width / 2 + Width * ( z + Height / 2 ) );
	return __builtin_convertvector( volume.at( i ), V4 );
}

bool equal( const Volume& a, const Volume& b ) {
	return a.size() == b.size() && !memcmp( a.data(), b.data(), a.size() * sizeof( Texel ) );
}

template <class Exception> void mustReject( auto action ) {
	try {
		action();
		assert( false );
	} catch ( const Exception& ) {
	}
}

// Integrate power over the cone subtended by a uniformly coloured
// infinite floor. All secondary paths in the open fixture travel 10 m
// before their cutoff. Include the source softening and range profile.
double redSum( double lampHeight ) {
	constexpr size_t steps = 8192;
	double integral = 0;
	for ( size_t i = 0; i < steps; ++i ) {
		const double cosine = ( i + .5 ) / steps;
		const double d = lampHeight / cosine, d2 = d * d;
		const double reach2 = LightReachCm * LightReachCm;
		const double fade = lightFalloff( ( d2 - .39 * reach2 ) / ( .61 * reach2 ) );
		const double gain = .38 + 1.08 * lightFalloff( ( d2 - 170000. ) / 690000. );
		integral += fade * gain * d2 / ( d2 + 32000. );
	}
	return ( integral / ( 2. * steps ) ) * std::numbers::pi * 230000. * 1.43 * .4 * 1000. /
		   ( PitchCm * PitchCm * PitchCm );
}

void isolated() {
	assert( gasRadiance( 100.f, GasHeightEndCm, 1.f ) == 0.f );
	assert( gasRadiance( LightReachCm * LightReachCm, 0.f, 1.f ) == 0.f );
	assert( std::abs( gasRadiance( 0.f, 0.f, 2.f ) - 1.46f * 460000.f / 32000.f ) < .0001f );
	const std::array<City::Parcel, 1> parcels{};
	std::array<V4, 1> lamp{ { { -209, 47, 296, 1 } } };
	Cache cache;
	auto build = [&]() { return cache.build( parcels, lamp, {} ); };
	mustReject<std::logic_error>( build );
	Mesh m;
	cache.capture( parcels[0], m );
	const auto dark = build();
	assert( dark.size() == size_t( Width * Width * Height ) );
	assert( equal( dark, Volume( dark.size() ) ) ); // A lamp alone has no indirect path.
	const V3 u{ 3900, 0, 0 }, v{ 0, 3900, 0 };
	panel( m, {}, u, v, V3{ .4f, .1f, 0.f } );
	cache.capture( parcels[0], m );
	auto plain = build();
	assert( !equal( dark, plain ) && equal( plain, build() ) );
	assert( equal( dark, cache.build( parcels, {}, {} ) ) );
	lamp[0].w = 2;
	auto doubled = build();
	lamp[0].w = 1;
	V4 sum{};
	float farSide = 0;
	for ( int z = -Height / 2; z < Height / 2; ++z )
		for ( int y = -Width / 2; y < Width / 2; ++y )
			for ( int x = -Width / 2; x < Width / 2; ++x ) {
				auto value = at( plain, x, y, z );
				assert( value.x >= 0.f && value.y >= 0.f && value.z == 0 && value.w <= 0 );
				assert( simd_reduce_max( simd_abs( 2.f * value - at( doubled, x, y, z ) ) ) < .00001f );
				if ( z < 0 )
					assert( value.x == 0 ); // Nothing escapes through the floor.
				if ( x >= 0 )
					farSide += value.x;
				sum += value;
			}
	assert( sum.x > 1 && sum.y > 0 && farSide > 0 && sum.w < 0 );
	assert( std::abs( sum.x / sum.y - 102.f * 1.43f / ( 26.f * .803f ) ) < .02f );
	const double power = redSum( lamp[0].z );
	const double vertical = -sum.w / simd_dot( sum.xyz, V3{ .2126f, .7152f, .0722f } );
	fprintf( stderr, "Plane red sum %.5f, reference %.5f, mean outgoing cosine %.5f\n", sum.x, power,
			 vertical );
	assert( std::abs( sum.x / power - 1. ) < .01 );
	assert( std::abs( vertical - 2. / 3. ) < .04 );
	// A point source outside the vertical profile cannot illuminate
	// even an otherwise visible reflector. The near side still contributes.
	const auto savedLamp = lamp[0];
	lamp[0].z = GasHeightEndCm + 2.f;
	assert( equal( dark, build() ) );
	lamp[0].z = GasHeightEndCm - 30.f;
	assert( !equal( dark, build() ) );
	lamp[0] = savedLamp;
	assert( equal( plain, build() ) );
	// Place a black separator across both segments. Light on the near side
	// survives. Crossing the wall and bouncing off the wall both fail.
	Cache other = cache;
	panel( m, {}, v, V3{ 0, 0, 1300 }, {} );
	other.capture( parcels[0], m );
	const auto blocked = other.build( parcels, lamp, {} );
	assert( !equal( dark, blocked ) && equal( plain, build() ) );
	for ( int z = -Height / 2; z < Height / 2; ++z )
		for ( int y = -Width / 2; y < Width / 2; ++y )
			for ( int x = 0; x < Width / 2; ++x )
				assert( simd_all( at( blocked, x, y, z ) == V4{} ) );
	// Stretch only the absorber beyond both vertical limits. Coincident
	// copies and out-of-support fragments cannot change the transfer.
	Mesh tall = m;
	for ( size_t i = tall.vertices.size() - 4; i < tall.vertices.size(); ++i )
		tall.vertices[i].p.z *= 10.f;
	tall.indices.insert( tall.indices.end(), m.indices.begin(), m.indices.end() );
	other.capture( parcels[0], tall );
	assert( equal( blocked, other.build( parcels, lamp, {} ) ) );
	// Same parcel, same source count and same primitive count. A change
	// of occluder position or lamp position must still change the solve.
	Mesh moved = m;
	for ( size_t i = moved.vertices.size() - 4; i < moved.vertices.size(); ++i )
		moved.vertices[i].p.x += 2.f * PitchCm;
	other.capture( parcels[0], moved );
	assert( !equal( blocked, other.build( parcels, lamp, {} ) ) );
	other.capture( parcels[0], m );
	assert( equal( blocked, other.build( parcels, lamp, {} ) ) );
	lamp[0].x += PitchCm;
	assert( !equal( blocked, other.build( parcels, lamp, {} ) ) );
	lamp[0].x -= PitchCm;
	assert( equal( blocked, other.build( parcels, lamp, {} ) ) );
	other.release( parcels[0].slot );
	assert( other.faceBytes() == 0 && cache.faceBytes() > 0 );
	mustReject<std::logic_error>( [&]() { other.build( parcels, lamp, {} ); } );
	auto stale = parcels[0];
	stale.origin.x = 42.f;
	mustReject<std::invalid_argument>( [&]() { cache.capture( stale, m ); } );
	stale.origin = {};
	stale.high.z = 125.f;
	mustReject<std::invalid_argument>( [&]() { cache.capture( stale, {} ); } );
	// Never publish a bad replacement over a valid cached mesh.
	m.indices.back() = 20000;
	mustReject<std::out_of_range>( [&]() { cache.capture( parcels[0], m ); } );
	m.indices.pop_back();
	mustReject<std::invalid_argument>( [&]() { cache.capture( parcels[0], m ); } );
	assert( equal( plain, build() ) );
	mustReject<std::invalid_argument>( [&]() { cache.build( parcels, lamp, V3{ 1, 0, 0 } ); } );
	lamp[0].w = -1;
	mustReject<std::invalid_argument>( build );
	lamp[0].w = 1.e15f;
	mustReject<std::overflow_error>( build );
	lamp[0].w = 1.f;
	lamp[0].x = std::numeric_limits<float>::quiet_NaN();
	mustReject<std::invalid_argument>( build );
}

void streets() {
	City city;
	Cache cache;
	std::vector<double> costs;
	size_t peakFaces = 0;
	auto elapsed = []( Clock::time_point start ) {
		return std::chrono::duration<double, std::milli>( Clock::now() - start ).count();
	};
	auto stream = [&]( V3 origin ) {
		double capture = 0;
		size_t triangles = 0;
		bool changed = city.stream( origin, [&]( const City::Parcel& p, const Mesh& m ) {
			const auto begin = Clock::now();
			cache.capture( p, m );
			capture += elapsed( begin );
			if ( p.lod < 2 )
				triangles += m.indices.size() / 3;
		} );
		assert( changed );
		const auto begin = Clock::now();
		for ( size_t i = 0; i < City::capacity; ++i )
			if ( !city.resident( i ) )
				cache.release( i );
		auto prepared = cache.prepareLight( city, origin );
		auto field = std::move( prepared.field );
		size_t metadata = prepared.visibility.size() * sizeof( uint32_t );
		assert( metadata <= transfer::Visibility::maxBytes );
		const double bakeMs = elapsed( begin );
		peakFaces = std::max( peakFaces, cache.faceBytes() );
		unsigned hist[4]{};
		const auto* data = prepared.visibility.data();
		for ( int z = 0; z < Height - 1; z++ )
			for ( int y = 0; y < Width - 1; y++ )
				for ( int x = 0; x < Width - 1; x++ ) {
					auto descriptor = lookup::code( data, x, y, z );
					if ( !descriptor )
						continue;
					hist[descriptor >> 30]++;
					auto plan = lookup::evaluate( data, descriptor,
												  V3{ float( x ) + .5f, float( y ) + .5f, float( z ) + .5f },
												  V3{ .25f, .75f, .5f } );
					assert( plan.n <= 4 );
					float sum = 0.f;
					for ( unsigned k = 0; k < plan.n; k++ ) {
						auto tap = plan.tap[k];
						assert( simd_all( tap >= 0.f ) && simd_all( tap <= 1.000001f ) );
						sum += tap.w;
					}
					assert( plan.n == 0 || fabsf( sum - 1.f ) < .0001f );
				}
		fprintf( stderr, "Lookup %zu bytes aux%zu 1/2/3/4 modes %u/%u/%u/%u\n", metadata,
				 prepared.visibility.size() - data[0], hist[0], hist[1], hist[2], hist[3] );
		V4 sum{};
		for ( auto value : field ) {
			const V4 f = __builtin_convertvector( value, V4 );
			assert( simd_all( f.xyz >= 0.f ) && std::isfinite( simd_reduce_add( f ) ) );
			sum += f;
		}
		assert( sum.x > 0 && sum.y > 0 && sum.z > 0 );
		fprintf(
			stderr,
			"Static light (%.0f %.0f) %zu new triangles, capture %.3f ms + solve %.3f ms, RGB sum %.2f %.2f "
			"%.2f\n",
			origin.x, origin.y, triangles, capture, bakeMs, sum.x, sum.y, sum.z );
		costs.push_back( capture + bakeMs );
		return field;
	};
	auto first = stream( {} );
	const auto eye = at( first, 0, 0, 1 );
	fprintf( stderr, "Street (+62.5, +62.5, +187.5) RGB %.5f %.5f %.5f moment %.5f\n", eye.x, eye.y, eye.z,
			 eye.w );
	// Compare the same world probes before and after the first half-block
	// shift. The range spans both sides of the boundary and all levels.
	const auto second = stream( V3{ 2500.f, 0, 0 } );
	float worst = 0.f;
	for ( int z = -Height / 2; z < Height / 2; ++z )
		for ( int y = -2; y <= 2; ++y )
			for ( int x = 8; x <= 11; ++x )
				worst = std::max(
					worst, simd_reduce_max( simd_abs( at( first, x, y, z ) - at( second, x - 20, y, z ) ) ) );
	fprintf( stderr, "400 paired seam probes, worst component %.7f\n", worst );
	assert( worst < .0001f );
	// Exercise repeated reversals with City reusing both windows. Neither
	// direction should call the parcel callback after the first crossing.
	for ( int i = 0; i < 20; ++i ) {
		const bool back = i % 2 == 0;
		bool changed = city.stream( V3{ back ? 1249.f : 1251.f, 0, 0 },
									[]( const auto&, const auto& ) { assert( false ); } );
		assert( changed );
		if ( i < 2 )
			assert( equal( cache.build( city, V3{ back ? 0.f : 2500.f, 0, 0 } ), back ? first : second ) );
	}
	for ( int i = 2; i <= 12; ++i )
		stream( V3{ 2500.f * i, 0, 0 } );
	std::sort( costs.begin() + 1, costs.end() );
	fprintf( stderr, "12 half-block changes, CPU bake median %.3f ms, max %.3f ms, %zu bytes/field\n",
			 ( costs[6] + costs[7] ) * .5, costs.back(), first.size() * sizeof( Texel ) );
	stream( V3{ -750000, 550000, 0 } );
	assert( equal( stream( {} ), first ) );
	assert( eye.x > 0 && eye.z > 0 );
	fprintf( stderr, "Peak reserved face bytes %zu\n", peakFaces );
}
void emitters() {
	const std::array<City::Parcel, 1> parcels{};
	const V3 right{ 0, 250, 0 }, up{ 0, 0, 250 };
	const std::array<V4, 1> lamp{ { { 41, 0, 0, 1 } } };
	Cache cache;
	auto capture = [&]( float emission, bool front, bool walls ) {
		Mesh m;
		panel( m, {}, front ? right : up, front ? up : right, V3{ 0, .4f, .8f } );
		for ( auto& vertex : m.vertices ) {
			vertex.c.w = emission;
			vertex.p.w = 45;
		}
		if ( walls ) {
			// Black backing and an independent blocker six cells away.
			const V3 width{ 0, 3900, 0 }, height{ 0, 0, 1300 };
			for ( float x : { -750.f, 0.f, 750.f } )
				panel( m, V3{ x, 0, 0 }, width, height, {} );
			panel( m, V3{ 0, 0, -250 }, V3{ 3900, 0, 0 }, width, V3{ .4f, .4f, .4f } );
		}
		cache.capture( parcels[0], m );
		return cache.build( parcels, {}, {} );
	};
	const auto off = capture( 0.f, true, true );
	assert( equal( off, Volume( off.size() ) ) );
	assert( equal( off, capture( 3.f, true, true ) ) ); // Gas bulb, no independent source.
	const auto forward = capture( .5f, true, true );
	const auto backward = capture( .5f, false, true );
	assert( !equal( off, forward ) && !equal( off, backward ) );
	const auto doubled = capture( 1.f, true, true );
	for ( int z = -Height / 2; z < Height / 2; ++z )
		for ( int y = -Width / 2; y < Width / 2; ++y )
			for ( int x = -Width / 2; x < Width / 2; ++x ) {
				const V4 f = at( forward, x, y, z ), b = at( backward, x, y, z );
				assert( f.x == 0 && b.x == 0 );
				if ( x < 0 || x >= 6 || z < -2 )
					assert( simd_all( f == 0.f ) );
				if ( x >= 0 || x < -6 || z < -2 )
					assert( simd_all( b == 0.f ) );
				assert( simd_reduce_max( simd_abs( 2.f * f - at( doubled, x, y, z ) ) ) < .00001f );
			}
	// A registered lamp reuses its original indirect energy. Doubling
	// the window's own emission cannot double the fixture as well.
	const auto proxy = cache.build( parcels, lamp, {} );
	assert( !equal( proxy, off ) && !equal( proxy, doubled ) );
	capture( .5f, true, true );
	assert( equal( proxy, cache.build( parcels, lamp, {} ) ) );
	const auto bare = capture( .5f, true, false );
	assert( !equal( bare, off ) && equal( off, cache.build( parcels, lamp, {} ) ) );
	const City::Clerestory projector{ { 0, 12, -100 }, 50, 150, { 1, 1, 1 }, {}, 1 };
	assert( equal( off, cache.build( parcels, {}, {}, nullptr, &projector ) ) );
}

// Direct photons stay in the outermost row of this empty field.
// A single neighbour step must feed the adjacent interior row on
// all six sides without crossing a row, slice or field boundary.
void edges() {
	const std::array<City::Parcel, 1> parcels{};
	Cache cache;
	for ( int axis = 0; axis < 3; ++axis )
		for ( int side : { -1, 1 } ) {
			const int length = axis == 2 ? Height : Width;
			V3 p{}, u{}, v{};
			p[axis] = float( side * ( length / 2 - 1 ) * PitchCm );
			u[( axis + 1 ) % 3] = v[( axis + 2 ) % 3] = 2.f * PitchCm;
			Mesh m;
			panel( m, p, u, v, V3{ 1.f, .7f, .4f } );
			for ( auto& vertex : m.vertices ) {
				vertex.p.w = 45;
				vertex.n[axis] = float( side );
				vertex.c.w = 1.f;
			}
			cache.capture( parcels[0], m );
			const auto field = cache.build( parcels, {}, {} );
			int lit = 0;
			for ( int z = 0; z < Height; ++z )
				for ( int y = 0; y < Width; ++y )
					for ( int x = 0; x < Width; ++x ) {
						const auto& texel = field[x + Width * ( y + Width * z )];
						if ( float( texel.x ) == 0.f )
							continue;
						const int cell[]{ x, y, z };
						assert( cell[axis] == ( side < 0 ? 1 : length - 2 ) );
						++lit;
					}
			assert( lit > 0 );
		}
}
void streetPanes( const Atlas& atlas, V3 origin ) {
	City city;
	Cache lit, blank, open;
	Mesh changedSurface;
	City::Parcel changedParcel{};
	bool moved = false;
	city.stream( origin, [&]( const City::Parcel& p, const Mesh& mesh ) {
		lit.capture( p, mesh );
		if ( p.lod >= 2 )
			return;
		Mesh removed = mesh;
		for ( auto& vertex : removed.vertices )
			if ( vertex.p.w == 45.f && vertex.c.w < BulbThreshold )
				vertex.c.w = 0.f;
		blank.capture( p, removed );
		if ( atlas.contains( origin ) ) {
			// The same parcel slots and emitting triangles remain. Remove the
			// opaque faces from transfer using the existing water material.
			Mesh clear = mesh;
			for ( auto& vertex : clear.vertices )
				if ( vertex.p.w != 45.f && vertex.c.w <= 0.f )
					vertex.p.w = 48.f;
			open.capture( p, clear );
			// A centimetre change along a rectangle's normal leaves the
			// coarse grid address unchanged. The subcell solve must expire.
			if ( !moved ) {
				std::vector<transfer::Panel> found;
				for ( size_t i = 0; i + 6 <= mesh.indices.size(); i += 3 ) {
					const auto* t = mesh.indices.data() + i;
					if ( t[0] != t[3] || t[2] != t[4] || t[1] != t[0] + 1 || t[2] != t[0] + 2 ||
						 t[5] != t[0] + 3 )
						continue;
					found.clear();
					if ( !transfer::Panel::capture( found, mesh.vertices[t[0]], mesh.vertices[t[1]],
													mesh.vertices[t[2]], mesh.vertices[t[5]] ) ||
						 found.empty() )
						continue;
					auto q = found[0];
					if ( !q.aligned() || !q.translate( ( p.origin - origin ) / PitchCm +
													   V3{ Width / 2, Width / 2, Height / 2 } ) )
						continue;
					if ( q.d < 1.f || q.d >= transfer::limit[q.axis] - 1.f || q.U - q.u < 2.f ||
						 q.V - q.v < 2.f )
						continue;
					const float delta = q.d > roundf( q.d ) ? -1.f : 1.f;
					assert( roundf( q.d ) == roundf( q.d + delta / PitchCm ) );
					removed = mesh;
					for ( int j = 0; j < 4; ++j )
						removed.vertices[t[0] + j].p[q.axis] += delta;
					changedSurface = std::move( removed );
					changedParcel = p;
					moved = true;
					break;
				}
			}
		}
	} );
	const auto on = lit.build( city, origin ), off = blank.build( city, origin );
	if ( atlas.contains( origin ) ) {
		mustReject<std::runtime_error>( [&] { blank.build( city, origin, &atlas ); } );
		assert( !equal( on, open.build( city, origin ) ) );
		mustReject<std::runtime_error>( [&] { open.build( city, origin, &atlas ); } );
		assert( moved );
		Cache shifted = lit;
		shifted.capture( changedParcel, changedSurface );
		mustReject<std::runtime_error>( [&] { shifted.prepareLight( city, origin, &atlas ); } );
	}
	float delta = 0.f;
	int changed = 0;
	for ( int y = -12; y < 12; ++y )
		for ( int x = -12; x < 12; ++x ) {
			const auto difference = simd_abs( at( on, x, y, 0 ) - at( off, x, y, 0 ) );
			const float value = simd_reduce_max( difference.xyz );
			changed += value > .0001f;
			delta = std::max( delta, value );
		}
	fprintf( stderr, "Broad glass (%.0f %.0f), %d of 576 street probes differ above 1e-4, maximum %.6f\n",
			 origin.x, origin.y, changed, delta );
	assert( changed > 0 && delta > .0001f );
}

// An event changes direct lamp power or colour. A dynamic fixture
// never changes an installed field, including an inactive service lamp.
// A change to a static input must invalidate a signed record even when
// every vertex and the number and position of lamps are unchanged.
void serviceEvents( Cache& cache, City& city, V3 at, const Atlas& atlas, const Volume& installed ) {
	using fixture::Transfer;
	const auto originalLights = city.lights;
	const auto originalProfiles = city.fixtures;
	const auto originalPlacements = city.placement;
	const auto count = city.lights.size();
	assert( count && count == city.fixtures.size() && count == city.placement.size() );
	const auto live = cache.prepareLight( city, at );
	size_t fixed = 0, moving = 0, inside = 0;
	for ( size_t i = 0; i < count; ++i ) {
		const auto v = city.lights[i];
		const bool resident = v.w > 0.f && simd_all( simd_abs( v.xyz - at ) <
													 V3{ Width * .5f, Width * .5f, Height * .5f } * PitchCm );
		if ( !resident )
			continue;
		++inside;
		if ( city.placement[i].transfer == Transfer::Static )
			++fixed;
		else
			++moving;
	}
	assert( inside );
	std::fprintf( stderr, "Service controls (%.0f %.0f), %zu static, %zu dynamic, %zu district sources\n", at.x,
				  at.y, fixed, moving, count );
	auto replaceProfile = [&]( size_t i ) {
		using namespace resources::Fixture;
		city.fixtures[i] = city.fixtures[i] == &WallSconce ? &StagePendant : &WallSconce;
	};
	auto checkDynamic = [&] {
		for ( size_t i = 0; i < count; i++ ) {
			if ( city.placement[i].transfer == Transfer::Dynamic ) {
				city.lights[i].w = ( i & 1 ) ? 0.f : 8.f;
				city.placement[i].axis = -city.placement[i].axis;
				city.placement[i].role = fixture::Role::Lure;
				replaceProfile( i );
			}
		}
	};
	checkDynamic();
	assert( equal( installed, cache.build( city, at, &atlas ) ) );
	auto changed = cache.prepareLight( city, at );
	assert( equal( live.field, changed.field ) && live.visibility == changed.visibility );
	city.lights = originalLights;
	city.fixtures = originalProfiles;
	city.placement = originalPlacements;
	auto stale = [&] {
		bool visited = false;
		mustReject<std::runtime_error>( [&] {
			cache.prepareLight( city, at, &atlas, [&]( const transfer::Geometry& ) { visited = true; } );
		} );
		assert( !visited );
	};
	if ( fixed ) {
		for ( size_t i = 0; i < count; i++ )
			if ( city.placement[i].transfer == Transfer::Static )
				replaceProfile( i );
		stale();
		city.fixtures = originalProfiles;
		for ( auto& light : city.placement )
			light.axis = -light.axis;
		stale();
		city.placement = originalPlacements;
		for ( auto& light : city.placement )
			light.role = light.role == fixture::Role::Street ? fixture::Role::Work : fixture::Role::Street;
		stale();
		city.placement = originalPlacements;
		for ( auto& source : city.lights )
			source.w *= .5f;
		stale();
		assert( !equal( live.field, cache.build( city, at ) ) );
		city.lights = originalLights;
	}
	// Verify both service states even if one class is absent locally.
	for ( auto& p : city.placement )
		p.transfer = fixed ? Transfer::Dynamic : Transfer::Static;
	stale();
	auto flipped = cache.build( city, at );
	assert( !equal( flipped, live.field ) );
	if ( fixed ) {
		checkDynamic();
		assert( equal( flipped, cache.build( city, at ) ) );
	}
	city.placement = originalPlacements;
	city.lights = originalLights;
	city.fixtures = originalProfiles;
	city.fixtures.pop_back();
	mustReject<std::invalid_argument>( [&] { cache.build( city, at, &atlas ); } );
	city.fixtures = originalProfiles;
	city.placement.pop_back();
	mustReject<std::invalid_argument>( [&] { cache.build( city, at, &atlas ); } );
	city.placement = originalPlacements;
	assert( equal( installed, cache.build( city, at, &atlas ) ) );
}

void offline() {
	namespace fs = std::filesystem;
	std::string name = ( fs::temp_directory_path() / "orra-bake.XXXXXX" ).string();
	if ( !::mkdtemp( name.data() ) )
		throw std::runtime_error( "Cannot create bake test directory" );
	const fs::path root( name ), file = root / "paired.orb", copy = root / "reversed.orb",
								 invalid = root / "damaged.orb";
	const std::array<V3, 2> sites{ { {}, { 2500.f, 0, 0 } } };
	mustReject<std::invalid_argument>( [&] { publish( file, {} ); } );
	mustReject<std::invalid_argument>( [&] { publish( file, std::array<V3, 2>{} ); } );
	mustReject<std::invalid_argument>( [&] { publish( file, std::array<V3, Atlas::limit + 1>{} ); } );
	assert( !fs::exists( file ) );
	publish( file, sites );
	const Atlas atlas( file );
	mustReject<std::runtime_error>( [&] { publish( file, sites ); } );
	assert( atlas.bytes() == fs::file_size( file ) );
	assert( atlas.contains( sites[0] ) && atlas.contains( sites[1] ) );
	const V3 guard{ -2500.f, 0, 0 }, far{ -750000, 550000, 0 };
	assert( !atlas.contains( guard ) && !atlas.contains( far ) );
	streetPanes( atlas, sites[0] );
	streetPanes( atlas, far );
	publish( copy, std::array<V3, 2>{ sites[1], sites[0] } );
	assert( atlas.digest().size() == 64 && Atlas( copy ).digest() == atlas.digest() );

	Cache cache;
	City city;
	auto read = [&]( V3 origin ) {
		city.stream( origin, [&]( const City::Parcel& p, const Mesh& m ) { cache.capture( p, m ); } );
		for ( size_t i = 0; i < City::capacity; ++i )
			if ( !city.resident( i ) )
				cache.release( i );
		const auto start = Clock::now();
		auto packed = cache.prepareLight( city, origin, &atlas );
		auto field = std::move( packed.field );
		const auto ms = std::chrono::duration<double, std::milli>( Clock::now() - start ).count();
		fprintf( stderr, "Atlas (%.0f %.0f) validated field and visibility %.3f ms\n", origin.x, origin.y, ms );
		return field;
	};
	const auto first = read( sites[0] );
	const auto live = cache.build( city, sites[0] );
	assert( !equal( first, live ) );
	serviceEvents( cache, city, sites[0], atlas, first );
	mustReject<std::runtime_error>( [&] { cache.build( {}, city.lights, {}, &atlas ); } );
	assert( equal( first, cache.build( city, {}, &atlas ) ) );
	const auto second = read( sites[1] );
	const auto unlisted = read( guard );
	serviceEvents( cache, city, guard, atlas, unlisted );
	assert( !equal( unlisted, cache.build( city, guard ) ) );
	// All 8,000 probes of the first core must survive both a named
	// transition and a move into an unlisted guard, in every channel.
	for ( int z = -Height / 2; z < Height / 2; ++z )
		for ( int y = -10; y < 10; ++y )
			for ( int x = -10; x < 10; ++x ) {
				const auto probe = at( first, x, y, z );
				assert( simd_all( probe == at( second, x - 20, y, z ) ) );
				assert( simd_all( probe == at( unlisted, x + 20, y, z ) ) );
			}
	const auto ordinary = read( far );
	assert( equal( ordinary, cache.build( city, far ) ) );
	assert( equal( first, read( {} ) ) );

	std::vector<unsigned char> data( atlas.bytes() );
	std::ifstream input( file, std::ios::binary );
	if ( !input.read( reinterpret_cast<char*>( data.data() ), data.size() ) )
		throw std::runtime_error( "Atlas read failure" );
	auto reject = [&]( const std::vector<unsigned char>& bytes, std::string_view reason = {} ) {
		const auto staged = root / "incoming.bin";
		std::ofstream output( staged, std::ios::binary );
		output.write( reinterpret_cast<const char*>( bytes.data() ), bytes.size() );
		output.close();
		assert( output );
		fs::rename( staged, invalid );
		try {
			Atlas bad( invalid );
			assert( false );
		} catch ( const std::runtime_error& error ) {
			assert( std::string_view( error.what() ).find( reason ) != std::string_view::npos );
		}
	};
	auto damage = data;
	damage.back() ^= 1;
	reject( damage );
	damage.pop_back();
	reject( damage );
	auto resign = []( std::vector<unsigned char>& bytes ) {
		const auto n = bytes.size() - CC_SHA256_DIGEST_LENGTH;
		CC_SHA256( bytes.data(), CC_LONG( n ), bytes.data() + n );
	};
	// The persisted identity uses canonical UUID octets and signed world
	// metres, including guards. Never use transient parcel slots as keys.
	constexpr size_t words = 7 * sizeof( uint32_t ), uuid = 16, header = words + uuid,
					 site = 2 * sizeof( int32_t ), payload = header + site + CC_SHA256_DIGEST_LENGTH;
	const size_t namedBytes = site + CC_SHA256_DIGEST_LENGTH + first.size() * sizeof( Texel );
	auto integer = [&]( size_t at ) {
		int32_t value;
		std::memcpy( &value, data.data() + at, sizeof( value ) );
		return value;
	};
	assert( !std::memcmp( data.data(), "ORB4", 4 ) );
	assert( !std::memcmp( data.data() + words, City::source.uuid.bytes.data(), uuid ) );
	assert( integer( header ) == 0 && integer( header + sizeof( int32_t ) ) == 0 );
	assert( integer( header + namedBytes ) == 25 && integer( header + namedBytes + sizeof( int32_t ) ) == 0 );
	assert( integer( header + 2 * namedBytes ) == -25 &&
			integer( header + 2 * namedBytes + sizeof( int32_t ) ) == -25 );
	// Old layout, recomputed checksum and a fresh filename cannot bypass
	// version checks. Removing its UUID must not become an implicit upgrade.
	damage = data;
	damage[3] = '3';
	resign( damage );
	reject( damage, "revision mismatch" );
	damage = data;
	damage[3] = '2';
	damage.erase( damage.begin() + words, damage.begin() + header );
	resign( damage );
	reject( damage, "revision mismatch" );
	// Same geometry, positions, source digests and radiance. A different
	// compiled world must fail at load, before any field allocation.
	damage = data;
	damage[words] ^= 1;
	resign( damage );
	reject( damage, "city resource mismatch" );
	// Reject an old half-block ordinal masquerading as a signed metre,
	// an out-of-bounds coordinate and a record with another site's binding.
	damage = data;
	damage[header + namedBytes] = 1;
	resign( damage );
	reject( damage, "atlas district" );
	damage = data;
	const int32_t outside = StaticTile::halfWidth + 25;
	std::memcpy( damage.data() + header, &outside, sizeof( outside ) );
	resign( damage );
	reject( damage, "atlas district" );
	damage = data;
	std::copy_n( data.data() + header + namedBytes + site, CC_SHA256_DIGEST_LENGTH,
				 damage.data() + header + site );
	resign( damage );
	{
		std::ofstream output( invalid, std::ios::binary );
		output.write( reinterpret_cast<const char*>( damage.data() ), damage.size() );
		output.close();
		assert( output );
		const Atlas altered( invalid );
		mustReject<std::runtime_error>( [&] { cache.build( city, {}, &altered ); } );
	}
	// Reject nonfinite samples, duplicate sites and excessive allocations.
	damage = data;
	damage[payload + 1] = 0x7e;
	resign( damage );
	reject( damage );
	damage = data;
	std::copy_n( damage.data() + header, site, damage.data() + payload + first.size() * sizeof( Texel ) );
	resign( damage );
	reject( damage );
	damage = data;
	damage[5 * sizeof( uint32_t )] = Atlas::limit + 1;
	resign( damage );
	reject( damage );
	fprintf( stderr, "Offline %zu bytes, 2 listed sites, SHA-256 %s\n", atlas.bytes(), atlas.digest().c_str() );
	// A boundary origin is legal even though there is no positive-side
	// tile there. Guard enumeration must stay clipped to the map.
	const auto limits = root / "limits.orb";
	const V3 corner{ City::width * .5f, City::depth * .5f, 0 };
	const std::array<V3, 2> extrema{ { -corner, corner } };
	publish( limits, extrema );
	const Atlas ends( limits );
	assert( ends.bytes() ==
			header + 2 * namedBytes + 6 * ( site + CC_SHA256_DIGEST_LENGTH ) + CC_SHA256_DIGEST_LENGTH );
	for ( auto point : extrema ) {
		assert( ends.contains( point ) );
		city.stream( point, [&]( const City::Parcel& p, const Mesh& m ) { cache.capture( p, m ); } );
		assert( cache.build( city, point, &ends ).size() == first.size() );
	}
	fs::remove( limits );
	fs::remove( file );
	fs::remove( copy );
	fs::remove( invalid );
	fs::remove( root );
}

// Geometry consumers see the same RGB and side ordering in the
// lighting-free path and in a full hybrid solve.
void skyGeometry() {
	using namespace transfer;
	Geometry direct;
	const int j = address( 3, 5, 9 );
	assert( direct.wall( j, 1 ) == 0u );
	direct.raster( j, 1, 0x04556677u );
	assert( direct.wall( j, 1 ) == 0x04556677u );
	Panel q{};
	q.axis = 0;
	q.paint = 0x02998877u;
	q.d = 3.25f;
	q.u = 5.f;
	q.U = 6.f;
	q.v = 9.f;
	q.V = 10.f;
	direct.append( q, V3{} );
	assert( exact( direct.cells[j].wall[0] ) && direct.wall( j, 0 ) == q.paint );
	assert( direct.wall( j + pitch[0], 0 ) == 0u );
	Cache c;
	City city;
	struct References {
		unsigned hottest = 0, broad = 0, independent = 0, last = 0;
	};
	std::array<References, City::capacity> records{};

	for ( float dx : { 0.f, -2500.f } ) {
		const V3 origin{ dx, 0, 0 };
		city.stream( origin, [&]( const City::Parcel& p, const Mesh& mesh ) {
			c.capture( p, mesh );
			auto& refs = records.at( p.slot );
			refs = {};
			for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
				auto vertex = [&]( unsigned j ) -> const Vertex& {
					return mesh.vertices.at( mesh.indices.at( i + j ) );
				};
				const auto& a = vertex( 0 );
				if ( a.p.w != 45.f )
					continue;
				unsigned link = Pane::ordinal( a, vertex( 1 ), vertex( 2 ) );
				refs.last = std::max( refs.last, link );
				if ( a.c.w <= 0.f )
					continue;
				if ( !link )
					++refs.independent;
				else if ( a.c.w >= BulbThreshold )
					++refs.hottest;
				else
					++refs.broad;
			}
		} );
		std::vector<unsigned> seen( city.lights.size() );
		unsigned hot = 0, linked = 0, untagged = 0;
		assert( city.lights.size() == city.fixtures.size() && city.fixtures.size() == city.placement.size() );
		for ( const auto& p : city.parcels() ) {
			const auto offset = city.lightBegin( p ), count = city.lightCount( p );
			const auto& refs = records.at( p.slot );
			assert( refs.last <= count );
			hot += refs.hottest;
			linked += refs.broad;
			untagged += refs.independent;
			for ( unsigned j = 0; j < count; ++j )
				assert( ++seen.at( offset + j ) == 1 );
		}
		assert( std::all_of( seen.begin(), seen.end(), []( unsigned v ) { return v == 1; } ) );
		assert( hot && untagged );
		std::fprintf( stderr,
					  "City optical links %.0f cm, %zu lamps, %u hot triangles, %u linked broad, %u unpaired "
					  "luminous triangles\n",
					  dx, seen.size(), hot, linked, untagged );
		std::vector<uint32_t> out( 3 * count );
		unsigned calls = 0;
		const auto t = Clock::now();
		double elapsed = 0;
		c.withGeometry( city, origin, [&]( const Geometry& g ) {
			elapsed = std::chrono::duration<double, std::milli>( Clock::now() - t ).count();
			++calls;
			for ( int k = 0; k < count; k++ )
				for ( int a = 0; a < 3; a++ )
					out[3 * k + a] = g.wall( k, a );
		} );
		const auto hybrid = c.prepareLight( city, origin, nullptr, [&]( const Geometry& g ) {
			++calls;
			unsigned occupied[3]{}, refs = 0;
			for ( int k = 0; k < count; k++ )
				for ( int a = 0; a < 3; a++ ) {
					const auto w = out[3 * k + a];
					assert( w == g.wall( k, a ) );
					occupied[a] += w != 0;
					refs += exact( g.cells[k].wall[a] );
				}
			assert( occupied[0] && occupied[1] && occupied[2] && refs > 0 );
			fprintf( stderr, "Sky geometry %.0f cm, %.3f ms, wall counts %u/%u/%u, resolved %u\n", dx, elapsed,
					 occupied[0], occupied[1], occupied[2], refs );
		} );
		assert( calls == 2 );
		const auto baseline = c.prepareLight( city, origin );
		assert( equal( hybrid.field, baseline.field ) && hybrid.visibility == baseline.visibility );
		mustReject<std::invalid_argument>(
			[&] { c.withGeometry( city, V3{ .5f, 0, 0 }, [&]( const Geometry& ) { ++calls; } ); } );
		Cache missing;
		mustReject<std::logic_error>(
			[&] { missing.withGeometry( city, origin, [&]( const Geometry& ) { ++calls; } ); } );
		assert( calls == 2 );
	}
}
} // namespace

int main() {
	isolated();
	emitters();
	edges();
	streets();
	skyGeometry();
	offline();
}
