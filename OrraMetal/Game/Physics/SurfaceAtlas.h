#pragma once
#ifndef __METAL_VERSION__
#include "Game/Physics/SurfaceFrame.h"
#include <cstddef>
namespace orra {
#endif

// A render-local overlay for the compact 32-bit page. No world state.
// Only an overflow view populates these ranges. Every contribution stays
// in ascending receiver / physical chart order inside its own query.
namespace chart_grid {
enum : unsigned {
	rowBits = 10,
	capacity = 1u << rowBits,
	rowMask = capacity - 1u,
	bucketBits = 12,
	buckets = 1u << bucketBits,
	tagBits = 32u - bucketBits,
	entries = 8u * capacity,
	unassigned = ~0u
};
// Signed 8 cm cells. A reversed X interval disables rejection for an
// unusually distant mark. The six shorts fit the old row alignment gap.
struct Coverage {
	short minX, maxX, minY, maxY, minZ, maxZ;
};
struct Atlas {
	unsigned count, town, used, unbound;
	unsigned short start[buckets + 1];
	unsigned codes[entries];
	unsigned frameSlot[capacity];
	Coverage bounds;
	SurfaceStamp rows[capacity];
};
struct Range {
	unsigned first, last, tag;
};
inline int cell( float cm ) {
	// An exact power of two on both host and device, including rebases.
	const float scaled = cm * .125f;
	const int k = int( scaled );
	return k - int( float( k ) > scaled );
}
inline unsigned code( int x, int y, int z, unsigned owner ) {
	// Compact signed neighbourhoods are injective for a given slot.
	// Two odd axes mirrored about zero can cancel in a plain XOR
	// hash, which is common at a rebased receiver. Pack those axes
	// before mixing, then salt distant repeats separately.
	const unsigned u = unsigned( x ) + 1024u, v = unsigned( y ) + 1024u, w = unsigned( z ) + 512u;
	const unsigned key = ( u & 2047u ) | ( ( v & 2047u ) << 11u ) | ( w << 22u );
	const unsigned region = ( u >> 11u ) * 73856093u ^ ( v >> 11u ) * 19349663u ^ ( w >> 10u ) * 83492791u;
	// A disk touches at most two cells on each axis. Reserve their
	// parity bits through a region boundary so no row can match
	// itself twice. Addition and odd multiplication are bijections.
	const unsigned parity = 1u | ( 1u << 11u ) | ( 1u << 22u );
	return ( ( key ^ ( region & ~parity ) ) + owner * 2654435761u ) * 2246822519u;
}
inline unsigned bucket( unsigned hash ) {
	return hash >> tagBits;
}
inline unsigned tag( unsigned hash ) {
	return ( hash & ( ( 1u << tagBits ) - 1u ) ) << rowBits;
}
#ifdef __METAL_VERSION__
inline Range lookup( const device Atlas& atlas, SurfacePoint p, unsigned owner ) {
#else
static_assert( entries < 65536 && tagBits + rowBits <= 32 );
static_assert( sizeof( Coverage ) == 12 && offsetof( Atlas, bounds ) == 45076 );
static_assert( offsetof( Atlas, rows ) == 45088 && sizeof( Atlas ) == 110624 );
inline Range lookup( const Atlas& atlas, SurfacePoint p, unsigned owner ) {
#endif
	if ( !atlas.count || !atlas.used || ( owner ? atlas.town == atlas.count : !atlas.town ) )
		return {};
	const int x = cell( p.x ), y = cell( p.y ), z = cell( p.z );
#ifdef __METAL_VERSION__
	const device Coverage& bnd = atlas.bounds;
#else
	const Coverage& bnd = atlas.bounds;
#endif
	if ( bnd.minX <= bnd.maxX &&
		 ( z < bnd.minZ || z > bnd.maxZ || x < bnd.minX || x > bnd.maxX || y < bnd.minY || y > bnd.maxY ) )
		return {};
	const unsigned hash = code( x, y, z, owner );
	const unsigned b = bucket( hash ), wanted = tag( hash );
	unsigned low = atlas.start[b], high = atlas.start[b + 1u];
	const unsigned end = high;
	if ( low != high && atlas.codes[low] < wanted ) {
		++low;
		while ( low < high ) {
			const unsigned m = ( low + high ) >> 1u;
			if ( atlas.codes[m] < wanted )
				low = m + 1u;
			else
				high = m;
		}
	}
	return { low, end, wanted };
}
// Stop at the first different tag. A collision of the complete hash
// only costs a candidate. Identity and geometry still decide the match.
inline bool belongs( Range range, unsigned value ) {
	return ( value & ~rowMask ) == range.tag;
}
} // namespace chart_grid
#ifndef __METAL_VERSION__
} // namespace orra
#endif
