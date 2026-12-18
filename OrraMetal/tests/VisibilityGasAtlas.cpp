// Link with City.o and run from the project root.
#include "Game/Visibility/GasAtlas.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <random>
#include <limits>
using namespace orra;
namespace {
// Reproduce the single primary integer gather and four receiver-plane comparisons.
// Report continuous visibility, including partial weights near a silhouette.
float sample( const GasAtlas& atlas, unsigned slot, V3 ray ) {
	const auto at = gas::locate( slot, ray );
	V2 pixel = at.pixel;
	if ( pixel.x < 0.f || pixel.y >= float( atlas.height() / gas::Side * gas::Side ) )
		return 1.f;
	pixel -= 1.f;
	const int x = int( pixel.x ), y = int( pixel.y );
	auto test = [&]( int i, int j ) {
		const uint16_t code = atlas.depth.at( ( y + j ) * GasAtlas::width + x + i );
		if ( code == UINT16_MAX )
			return 1.f;
		const unsigned axis = code >> 14;
		if ( axis == 3 ) {
			const unsigned start = atlas.height() / gas::Side * gas::Side;
			const unsigned key = code - 0xc000u;
			if ( key >= ( atlas.height() - start ) * ( gas::Width / 4 ) )
				return 1.f;
			const unsigned k =
				( start + key / ( gas::Width / 2 ) * 2 ) * gas::Width + key % ( gas::Width / 2 ) * 2;
			const auto& words = atlas.depth;
			const simd_ushort4 tag = { words.at( k + gas::Width ), words.at( k + gas::Width + 1 ),
									   words.at( k + 1 ), words.at( k ) };
			const auto coeff = __builtin_convertvector( std::bit_cast<simd_half4>( tag ), V4 );
			return float( simd_dot( ray, coeff.xyz ) - 2.f <= coeff.w );
		}
		assert( axis < 3 );
		const float distance = ( code & 8192 ) ? -ray[axis] : ray[axis];
		return float( distance - 2.f <= .25f * ( code & 8191 ) );
	};
	const V2 t = at.weight;
	return std::lerp( std::lerp( test( 0, 0 ), test( 1, 0 ), t.x ),
					  std::lerp( test( 0, 1 ), test( 1, 1 ), t.x ), t.y );
}

void synthetic() {
	GasAtlas atlas;
	using Block = GasAtlas::Block;
	std::vector<Block> boxes;
	std::vector<V4> lights{ V4{ 0, 0, 200, 1 } };
	for ( int k = 0; k < 6; ++k ) {
		V3 normal{};
		normal[k / 2] = k % 2 ? -1.f : 1.f;
		boxes = { { lights[0].xyz + normal * 250.f, V3{} + 450.f - simd_abs( normal ) * 440.f },
				  { lights[0].xyz + normal * 450.f, V3{} + 350.f - simd_abs( normal ) * 325.f } };
		atlas.build( boxes, lights );
		assert( sample( atlas, 0, normal * 240.f ) == 1.f );
		assert( sample( atlas, 0, normal * 245.f ) == 0.f );
		assert( sample( atlas, 0, -normal * 300.f ) == 1.f );
		// Compare at a grazing receiver, including cube edges and corners.
		for ( float t : { -1.f, -.9999f, -.72f, -.2f, .05f, .63f, 1.f } ) {
			V3 p = normal * 240.f;
			p[( k / 2 + 1 ) % 3] = t * 320.f;
			p[( k / 2 + 2 ) % 3] = t * 240.f;
			assert( sample( atlas, 0, p ) == 1.f );
			assert( sample( atlas, 0, p + normal * 6.f ) < .001f );
		}
		auto first = atlas.depth;
		std::reverse( boxes.begin(), boxes.end() );
		atlas.build( boxes, lights );
		assert( first == atlas.depth );
	}
	// Open stair between two slabs. Removing a slab must open that direction.
	boxes = { { { -340, 0, -12 }, { 260, 750, 12 } }, { { 340, 0, -12 }, { 260, 750, 12 } } };
	atlas.build( boxes, lights );
	assert( sample( atlas, 0, V3{ 0, 0, -450 } ) == 1.f );
	assert( sample( atlas, 0, V3{ 425, 0, -450 } ) == 0.f );
	boxes.pop_back();
	atlas.build( boxes, lights );
	assert( sample( atlas, 0, V3{ 425, 0, -450 } ) == 1.f );
	// Only this source may ignore its marked support. The nearby lamp
	// should still cast the post's silhouette. Do not cross tile boundaries.
	boxes = { { { 0, 0, 96 }, { 24, 24, 96 }, 200 } };
	lights.resize( gas::Capacity + 1, V4{ 100, 0, 145, 1 } );
	atlas.build( boxes, lights );
	assert( sample( atlas, 0, V3{ 0, 0, -300 } ) == 1.f );
	for ( unsigned slot : { 1u, 15u, 16u, gas::Capacity - 1u } )
		assert( sample( atlas, slot, V3{ -200, 0, 0 } ) == 0.f );
	assert( sample( atlas, gas::Capacity, V3{ -200, 0, 0 } ) == 1.f );
	assert( sample( atlas, UINT16_MAX, V3{ 1, 0, 0 } ) == 1.f );
	assert( atlas.depth.size() * sizeof( uint16_t ) <= 768 * 1024 );
	std::swap( lights[0], lights[1] );
	atlas.build( boxes, lights );
	assert( sample( atlas, 0, V3{ -200, 0, 0 } ) == 0.f );
	assert( sample( atlas, 1, V3{ 0, 0, -300 } ) == 1.f );
	atlas.build( {}, {} );
	assert( atlas.height() && sample( atlas, 0, V3{ 0, 0, -300 } ) == 1.f );
	assert( sample( atlas, gas::Capacity - 1, V3{ 0, 0, -300 } ) == 1.f );
	boxes[0].half.x = -1;
	try {
		atlas.build( boxes, lights );
		assert( false );
	} catch ( const std::invalid_argument& ) {
	}
	lights[0].x = std::numeric_limits<float>::quiet_NaN();
	try {
		atlas.build( {}, lights );
		assert( false );
	} catch ( const std::invalid_argument& ) {
	}
}

// Recreate the physically navigable boundary for an independent baseline.
// The production path requires a bound mesh for every optical span.
void contactAtlas( GasAtlas& result, const City& city ) {
	std::vector<GasAtlas::Block> boxes;
	for ( const auto& p : city.parcels() ) {
		const V3 base{ p.x * City::block, p.y * City::block, 0 };
		for ( const auto& b : city.boundaries( p ) ) {
			if ( b.matter != City::Matter::Glass && b.matter != City::Matter::Water )
				boxes.push_back( { base + b.centre, b.half, b.lampZ } );
		}
	}
	result.build( boxes, city.lights );
}

// A previous district retains its own slot order. Swapping districts can
// renumber a lamp even when the surrounding pavements are unchanged.
void overlap() {
	City city;
	city.stream( {} );
	GasAtlas west;
	contactAtlas( west, city );
	const auto first = city.lights;
	city.stream( V3{ 1251, 0, 0 } );
	GasAtlas east;
	contactAtlas( east, city );
	unsigned shared = 0, renumbered = 0;
	const auto tile = []( const GasAtlas& atlas, size_t i, unsigned row ) {
		return atlas.depth.data() + ( i / gas::Columns * gas::Side + row ) * GasAtlas::width +
			   i % gas::Columns * gas::Side * gas::Faces;
	};
	for ( size_t i = 0; i < first.size(); ++i ) {
		const auto& l = first[i];
		if ( simd_length( l.xyz ) > 2000.f )
			continue;
		for ( size_t j = 0; j < city.lights.size(); ++j ) {
			if ( !simd_all( city.lights[j] == l ) )
				continue;
			++shared;
			renumbered += unsigned( i != j );
			for ( unsigned y = 0; y < gas::Side; ++y )
				assert( std::equal( tile( west, i, y ), tile( west, i, y ) + gas::Side * gas::Faces,
									tile( east, j, y ) ) );
			break;
		}
	}
	printf( "Shared near fixtures %u, %u changed ordinals\n", shared, renumbered );
	assert( shared && renumbered );
}

struct District {
	City city;
	std::array<Mesh, City::capacity> meshes;
	void move( V3 p ) {
		assert(
			city.stream( p, [&]( const City::Parcel& parcel, const Mesh& m ) { meshes[parcel.slot] = m; } ) );
	}
	GasAtlas::Geometry geometry( const City::Parcel& p ) const {
		const auto& m = meshes[p.slot];
		return { m.vertices, m.indices };
	}
	void publish( GasAtlas& a ) const {
		a.build( city, [&]( const City::Parcel& p ) { return geometry( p ); } );
		assert( a.depth.size() * sizeof( uint16_t ) <= 774 * 1024 );
	}
};
void optical() {
	District district;
	auto& city = district.city;
	const V3 lamp{ 2499, -551, 229 }, post{ 2568, -551, 96 };
	std::vector<float> previous;
	for ( V3 p : { V3{}, V3{ 1251, 0, 0 } } ) {
		district.move( p );
		GasAtlas boxes, atlas;
		contactAtlas( boxes, city );
		district.publish( atlas );
		assert( atlas.height() > boxes.height() );
		size_t slot = 0;
		while ( slot < city.lights.size() && !simd_all( city.lights[slot].xyz == lamp ) )
			++slot;
		assert( slot < city.lights.size() );
		std::vector<float> seen;
		double old = 0, current = 0;
		for ( const auto& parcel : city.parcels() )
			for ( const auto& b : city.boundaries( parcel ) ) {
				const V3 base = { parcel.x * City::block, parcel.y * City::block, 0 };
				if ( !simd_all( base + b.centre == post ) )
					continue;
				assert( b.opticalCount );
				const auto m = district.geometry( parcel );
				for ( size_t k = b.opticalFirst; k < b.opticalFirst + b.opticalCount; k += 3 ) {
					auto v = [&]( int j ) {
						return m.vertices[m.indices[k + j]].p.xyz + ( parcel.origin - lamp );
					};
					const auto normal = m.vertices[m.indices[k]].n.xyz;
					const V3 a = v( 0 ), d = v( 1 ), e = v( 2 );
					// The plinth can legitimately be in the post's shadow.
					if ( std::max( { a.z, d.z, e.z } ) + lamp.z < 191 )
						continue;
					constexpr int steps = 75;
					for ( int i = 0; i < steps; ++i )
						for ( int j = 0; j + i < steps; ++j ) {
							const V3 ray = a + ( d - a ) * ( ( i + .315f ) / steps ) +
										   ( e - a ) * ( ( j + .315f ) / steps );
							if ( simd_dot( normal, ray ) > -.15f * simd_length( ray ) )
								continue;
							old += sample( boxes, unsigned( slot ), ray );
							const float value = sample( atlas, unsigned( slot ), ray );
							seen.push_back( value );
							current += value;
						}
				}
			}
		assert( !seen.empty() );
		printf( "Post %zu front samples, box %.4f, optical %.4f\n", seen.size(), old / seen.size(),
				current / seen.size() );
		assert( old < .4 * seen.size() && current > .9 * seen.size() );
		if ( previous.empty() )
			previous = seen;
		else {
			float worst = 0.f;
			assert( seen.size() == previous.size() );
			for ( size_t k = 0; k < seen.size(); ++k )
				worst = std::max( worst, std::abs( seen[k] - previous[k] ) );
			fprintf( stderr, "Reordered optical samples worst error %.9f\n", worst );
			assert( seen == previous );
		}
	}
	// A separate tapered buttress and test light, with a real shadow
	// receiver behind it. A broad bias or omitting the shape fails this.
	const V3 testLight{ 1145, 920, 316 };
	city.lights = { simd_make_float4( testLight, 1.f ) };
	const float z = 292, r = 44.f - 12.f * z / 407.f;
	const V3 front = V3{ 1145, 1091 - r, z } - testLight;
	GasAtlas atlas, boxes;
	contactAtlas( boxes, city );
	district.publish( atlas );
	const float before = sample( boxes, 0, front ), after = sample( atlas, 0, front ),
				behind = sample( atlas, 0, 2.f * front );
	fprintf( stderr, "Buttress %.4f -> %.4f, behind %.4f\n", before, after, behind );
	assert( before < .3f && after > .8f && behind < .2f );
	// An invalid buffer cannot silently restore the coarse collision box.
	try {
		atlas.build( city, []( const City::Parcel& ) { return GasAtlas::Geometry{}; } );
		assert( false );
	} catch ( const std::out_of_range& ) {
	}
	for ( unsigned n : { 240u, 241u, 256u, 257u } ) {
		city.lights.resize( n, V4{ 50000, 50000, 0, 1 } );
		district.publish( atlas );
		assert( atlas.height() / gas::Side ==
				( std::min( n, unsigned( gas::Capacity ) ) + gas::Columns - 1 ) / gas::Columns );
		assert( sample( atlas, 0, front ) == after && sample( atlas, 0, 2.f * front ) == behind );
		assert( sample( atlas, n, front ) == 1.f );
		assert( sample( atlas, UINT16_MAX, front ) == 1.f );
	}
	// Fill the oblique-plane table deliberately. The shader can still
	// address the last light. Once exhausted, actual facet silhouettes are
	// retained with the conservative far support of the intersected facet.
	city.lights.assign( gas::Capacity, simd_make_float4( testLight, 1.f ) );
	district.publish( atlas );
	constexpr unsigned body = ( gas::Capacity / gas::Columns ) * gas::Side;
	constexpr unsigned count = gas::Width / 2;
	assert( atlas.height() == body + 2 );
	unsigned used = 0;
	for ( unsigned i = 0; i < count; ++i ) {
		auto k = body * gas::Width + 2 * i;
		used += unsigned( atlas.depth[k] || atlas.depth[k + 1] || atlas.depth[k + gas::Width] ||
						  atlas.depth[k + gas::Width + 1] );
	}
	fprintf( stderr, "Plane table %u / %u, final front %.4f, behind %.4f\n", used, count,
			 sample( atlas, gas::Capacity - 1, front ), sample( atlas, gas::Capacity - 1, 2.f * front ) );
	assert( used == count );
	assert( sample( atlas, 0, front ) == after && sample( atlas, 0, 2.f * front ) == behind );
	assert( sample( atlas, gas::Capacity - 1, front ) > .8f );
	assert( sample( atlas, gas::Capacity - 1, 2.f * front ) < .2f );
	// An invalid oblique key must not read a different tile or reach
	// beyond the tail. Mutate only the four texels of a blocked footprint.
	V3 back = 2.f * front;
	const auto at = gas::locate( 0, back ).pixel - 1.f;
	const size_t base = size_t( at.y ) * gas::Width + size_t( at.x );
	for ( unsigned key : { 0xc000u + count, 0xfffeu } ) {
		for ( unsigned delta : { 0u, 1u, unsigned( gas::Width ), gas::Width + 1u } )
			atlas.depth.at( base + delta ) = uint16_t( key );
		assert( sample( atlas, 0, back ) == 1.f );
		assert( sample( atlas, gas::Capacity - 1, back ) < .2f );
	}
}

struct Scores {
	double open = 0, loss = 0, blocked = 0, leak = 0;
	void add( float visibility, bool hit ) {
		if ( hit ) {
			++blocked;
			leak += visibility;
		} else {
			++open;
			loss += 1 - visibility;
		}
	}
	void report( const char* name ) const {
		assert( blocked > 100 && open > 100 );
		printf( "  %s: %.0f blocked, mean transmission %.3f. %.0f clear, mean loss %.3f\n", name, blocked,
				leak / blocked, open, loss / open );
		assert( leak / blocked < .08 && loss / open < .03 );
	}
};
struct Slab {
	V3 low, high;
};
// Independent segment intersection against all the physical surfaces
// near the lamp, at the actual ray direction before angular binning.
bool obstructed( const std::vector<Slab>& local, V3 v ) {
	const V3 inv = 1.f / simd_select( v, V3{} + .00000001f, v == 0.f );
	for ( const auto& b : local ) {
		const V3 x = b.low * inv, y = b.high * inv;
		const float enter = simd_reduce_max( simd_min( x, y ) ), exit = simd_reduce_min( simd_max( x, y ) );
		if ( exit >= enter && enter > 0.f && enter < 1.f - 2.f / simd_reduce_max( simd_abs( v ) ) )
			return true;
	}
	return false;
}
void check( const City& city, const GasAtlas& atlas ) {
	assert( city.lights.size() <= gas::Capacity );
	std::mt19937 rng( 1234 );
	std::uniform_real_distribution<float> random( -1.f, 1.f );
	Scores scores[4]{};
	for ( size_t i = 0; i < city.lights.size(); ++i ) {
		const V3 l = city.lights[i].xyz;
		std::vector<Slab> local;
		for ( const auto& p : city.parcels() ) {
			const V3 base{ p.x * City::block, p.y * City::block, 0 };
			for ( const auto& box : city.boundaries( p ) ) {
				if ( box.matter == City::Matter::Glass || box.matter == City::Matter::Water )
					continue;
				const V3 d = base + box.centre - l;
				if ( box.lampZ != 0.f && box.lampZ == l.z && simd_all( d.xy == 0.f ) )
					continue;
				const V3 gap = simd_max( simd_abs( d ) - box.half, V3{} );
				if ( simd_reduce_max( gap ) > LightReachCm || simd_all( gap == 0.f ) )
					continue;
				local.push_back( { d - box.half, d + box.half } );
			}
		}
		for ( int kind = 0; kind < 4; ++kind )
			for ( int n = 0; n < 80; ++n ) {
				V3 v{ random( rng ) * 1000, random( rng ) * 1000, random( rng ) * 560 };
				if ( kind < 3 )
					v.z = ( kind == 0 ? 0 : kind == 1 ? 155 : -360 ) - l.z;
				if ( simd_length_squared( v ) > LightReachCm * LightReachCm || std::abs( v.z ) > 630.f )
					continue;
				scores[kind].add( sample( atlas, unsigned( i ), v ), obstructed( local, v ) );
			}
	}
	const char* levels[] = { "paving", "eyes", "cellar", "free" };
	for ( int i = 0; i < 4; ++i )
		scores[i].report( levels[i] );
}
} // namespace
int main() {
	synthetic();
	overlap();
	optical();
	City city;
	GasAtlas atlas;
	std::vector<uint16_t> original;
	for ( V3 p : { V3{}, V3{ 1251, 0, 0 }, V3{ -425840, 150000, 0 }, V3{ -495000, 140000, 0 },
				   V3{ 197980, 348370, 384 }, V3{} } ) {
		assert( city.stream( p ) );
		const auto start = std::chrono::steady_clock::now();
		contactAtlas( atlas, city );
		const double ms =
			std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - start ).count();
		printf( "(%.0f, %.0f), %zu lights, %zu bytes, %.3f ms CPU\n", p.x, p.y, city.lights.size(),
				atlas.depth.size() * sizeof( uint16_t ), ms );
		if ( original.empty() )
			original = atlas.depth;
		else if ( simd_all( p == 0.f ) ) {
			assert( original == atlas.depth );
			continue;
		}
		check( city, atlas );
	}
}
