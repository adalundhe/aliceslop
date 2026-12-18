#include "Game/City/City.hpp"
#include <cassert>
#include <cstdio>
#include <limits>

using namespace orra;
namespace {
using Matter = City::Matter;
struct Hit {
	int x, y, lod;
	uint32_t index;
	Matter matter;
	bool operator==( const Hit& ) const = default;
};

// A separate closed-rectangle test in each source parcel. Rendering may
// choose another origin, and remote world floats must not round the shape.
struct Oracle {
	std::vector<Hit> expected;
	size_t probes = 0, visits = 0;
	size_t check( const City& city, StaticTile tile ) {
		++probes;
		expected.clear();
		if ( tile.inside() )
			for ( const auto& p : city.parcels() ) {
				if ( p.lod > 1 )
					continue;
				const V2 origin{ p.x * City::block, p.y * City::block };
				const V2 low = tile.lowCm() - origin, high = tile.highCm() - origin;
				uint32_t index = 0;
				for ( const auto& b : city.boundaries( p ) ) {
					if ( simd_all( b.centre.xy - b.half.xy <= high ) &&
						 simd_all( b.centre.xy + b.half.xy >= low ) )
						expected.push_back( { p.x, p.y, p.lod, index, b.matter } );
					++index;
				}
			}
		size_t n = 0;
		city.forEachBoundary( tile, [&]( const City::Parcel& p, uint32_t index, const City::Boundary& b ) {
			const Hit hit{ p.x, p.y, p.lod, index, b.matter };
			if ( n >= expected.size() || hit != expected[n] )
				std::fprintf( stderr, "Tile %d %d hit %zu, parcel %d %d LOD %d source %u\n", tile.x, tile.y, n,
							  p.x, p.y, p.lod, index );
			assert( n < expected.size() && hit == expected[n] );
			assert( city.resident( p.slot ) && index < city.boundaries( p ).size() );
			assert( &b == &city.boundaries( p )[index] );
			++n;
		} );
		if ( n != expected.size() )
			std::fprintf( stderr, "Tile %d %d, expected %zu hits and got %zu\n", tile.x, tile.y,
						  expected.size(), n );
		assert( n == expected.size() );
		visits += n;
		return n;
	}
};

void coordinates() {
	Vertex sample{};
	for ( int mat = 39; mat <= 50; ++mat ) {
		sample.p.w = mat;
		assert( City::opaqueForCamera( sample ) == ( mat >= 40 && mat <= 49 && mat != 45 && mat != 48 ) );
		sample.p.w = mat + .25f;
		assert( !City::opaqueForCamera( sample ) );
	}
	sample.p.w = std::numeric_limits<float>::quiet_NaN();
	assert( !City::opaqueForCamera( sample ) );
	sample.p.w = std::numeric_limits<float>::infinity();
	assert( !City::opaqueForCamera( sample ) );
	static_assert( &City::source == resources::Atlas::find( StaticTile::source.uuid ) );
	static_assert( City::width == 2000000 && City::depth == 1500000 && City::block == 5000 );
	static_assert( resources::Atlas::find( {} ) == nullptr );
	const StaticTile first{ -10000, -7500 }, last{ 9999, 7499 };
	assert( StaticTile::at( { -1000000, -750000 } ) == first && first.index() == 0 );
	assert( StaticTile::at( { 999999.9375f, 749999.9375f } ) == last && last.index() == 299999999 );
	const auto negative = StaticTile::at( { -.001f, -100 } );
	assert( negative.x == -1 && negative.y == -1 );
	assert( StaticTile::at( { -100.01f, 0 } ).x == -2 );
	for ( auto tile : { first, negative, StaticTile{}, last } ) {
		assert( tile.inside() && StaticTile::at( tile.lowCm() ) == tile );
		assert( StaticTile::fromIndex( tile.index() ) == tile );
		assert( simd_equal( tile.highCm() - tile.lowCm(), V2{ 100, 100 } ) );
	}
	for ( auto tile :
		  { StaticTile{ -10001, 0 }, StaticTile{ 10000, 0 }, StaticTile{ 0, -7501 }, StaticTile{ 0, 7500 } } ) {
		assert( !tile.inside() );
		try {
			(void)tile.index();
			assert( false );
		} catch ( const std::out_of_range& ) {
		}
	}
	try {
		(void)StaticTile::fromIndex( 300000000 );
		assert( false );
	} catch ( const std::out_of_range& ) {
	}
	for ( float f : { std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN(),
					  std::numeric_limits<float>::lowest() } ) {
		try {
			(void)StaticTile::at( { 0, f } );
			assert( false );
		} catch ( const std::invalid_argument& ) {
		}
	}
}

void crossings( const City& city ) {
	// In both incident tiles the neighbouring paving slabs just touch
	// the origin. A half-open maximum or flooring the minimum loses hits.
	for ( auto tile : { StaticTile{ -1, -1 }, StaticTile{} } ) {
		unsigned corners = 0;
		city.forEachBoundary( tile, [&]( const City::Parcel& p, uint32_t, const City::Boundary& b ) {
			if ( b.matter == Matter::Stone && b.centre.z == -12 && b.half.z == 12 && p.x >= -1 && p.x <= 0 &&
				 p.y >= -1 && p.y <= 0 )
				corners |= 1u << ( p.x + 1 + 2 * ( p.y + 1 ) );
		} );
		assert( corners == 15 );
	}
}

void quay( City& city, Oracle& oracle ) {
	city.stream( V3{ 12500, 2500, 0 } );
	const StaticTile edge{ 122, 25 };
	oracle.check( city, edge );
	bool railing = false, deck = false, basin = false, conduit = false;
	city.forEachBoundary( edge, [&]( const City::Parcel&, uint32_t, const City::Boundary& b ) {
		railing |= b.matter == Matter::Iron && b.centre.z > 0;
		deck |= b.matter == Matter::Wood && b.centre.z == -15;
		basin |= b.matter == Matter::Water && b.centre.z > -512;
		conduit |= b.matter == Matter::Water && b.centre.z < -512;
	} );
	assert( railing && deck && basin && conduit );
	for ( int y : { 17, 25, 33 } )
		for ( int x : { 99, 100, 122, 127, 149, 150 } )
			oracle.check( city, { x, y } );
}

void overhang( const City& city ) {
	// The Bell lamp belongs to (0,0), more than 40 m west of that parcel.
	int lamps = 0;
	city.forEachBoundary( { -41, -5 }, [&]( const City::Parcel& p, uint32_t, const City::Boundary& b ) {
		if ( p.x == 0 && p.y == 0 && b.lampZ == 291 && b.centre.x == -4020 && b.centre.y == -447 )
			++lamps;
	} );
	assert( lamps == 1 );
}
} // namespace

int main() {
	coordinates();
	City city;
	Oracle oracle;
	assert( !oracle.check( city, {} ) );
	city.stream( {} );
	crossings( city );
	overhang( city );
	for ( int y = -40; y < 40; ++y )
		for ( int x = -40; x < 40; ++x )
			oracle.check( city, { x, y } );
	const StaticTile court{ 12, 76 };
	assert( oracle.check( city, court ) );
	const auto first = oracle.expected;
	const City copy = city;
	assert( !city.stream( {} ) );
	for ( float x : { 1251.f, 1249.f, -1251.f, -1249.f } ) {
		city.stream( V3{ x, 0, 0 } );
		for ( int tx : { -100, -82, -41, -1, 0, 12, 76, 99 } )
			oracle.check( city, { tx, -5 } );
	}
	city.stream( V3{ 10000, 10000, 0 } );
	overhang( city );
	oracle.check( city, { -41, -5 } );
	assert( !oracle.check( city, { -45, -45 } ) );
	quay( city, oracle );

	for ( int sx : { -1, 1 } )
		for ( int sy : { -1, 1 } ) {
			const V3 centre{ sx * City::width * .5f, sy * City::depth * .5f, 0 };
			city.stream( centre );
			assert( !oracle.check( city, court ) );
			for ( int i : { -1, 0, 1, 24, 49, 50, 99, 100 } )
				for ( int j : { -1, 0, 1, 24, 49, 50, 99, 100 } ) {
					const StaticTile tile{ sx < 0 ? -10000 + i : 9999 - i, sy < 0 ? -7500 + j : 7499 - j };
					oracle.check( city, tile );
				}
		}
	assert( !oracle.check( city, { std::numeric_limits<int>::min(), std::numeric_limits<int>::max() } ) );
	assert( oracle.check( copy, court ) && oracle.expected == first );
	overhang( copy );
	city.stream( {} );
	assert( oracle.check( city, court ) && oracle.expected == first );
	overhang( city );
	std::printf( "Static tiles, %zu brute-force comparisons, %zu boundary visits\n", oracle.probes,
				 oracle.visits );
}
