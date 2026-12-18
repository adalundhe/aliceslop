#pragma once
#include "Game/Physics/SurfaceAtlas.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <compare>
#include <stdexcept>

namespace orra::chart_grid {
// The ledger visits visible receivers in ascending stable UUID-instance
// key order. Instance slots are assigned later, after opaque and glass
// exchange places. Preserve this order in the final additive reduction.
enum class Append : uint8_t { Accepted, Invalid, Unsorted, Capacity };
struct Rank {
	float cost, distance;
	unsigned order;
	auto operator<=>( const Rank& ) const = default;
};
class Packing {
	Atlas& dest;
	std::array<uint64_t, capacity> owners;
	std::array<uint8_t, capacity> materials;
	std::array<float, capacity> wet;
	std::array<Rank, capacity> rank;
	std::array<uint16_t, capacity> heap;
	uint64_t last = 0;
	unsigned n = 0, town = 0, excess = 0;
	bool sealed = false;
	static bool valid( uint64_t id, const SurfaceStamp& stamp ) {
		const auto c = stamp.centreRadiusCm;
		const float n2 = simd_length_squared( stamp.normalDepthCm.xyz );
		return id && simd_all( simd_abs( c.xyz ) <= 1.e7f ) && c.w > 0 && c.w <= 2 && stamp.response.w > 0 &&
			   stamp.response.w <= 2 && n2 >= .5f && n2 <= 2.f;
	}

	// Accumulate exactly the inclusive cells already used by the index.
	// Count only rows which survived clipping, ranking and owner binding.
	struct Extent {
		int lo[3] = { 32767, 32767, 32767 }, hi[3] = { -32768, -32768, -32768 };
		void add( int axis, int first, int last ) {
			lo[axis] = std::min( lo[axis], first );
			hi[axis] = std::max( hi[axis], last );
		}
		Coverage finish() const {
			for ( int i = 0; i < 3; ++i )
				if ( lo[i] > hi[i] || lo[i] < -32768 || hi[i] > 32767 )
					return { 1, 0, 0, 0, 0, 0 };
			return { short( lo[0] ), short( hi[0] ), short( lo[1] ),
					 short( hi[1] ), short( lo[2] ), short( hi[2] ) };
		}
	};
	static void insert( const SurfaceStamp& stamp, unsigned slot, auto&& apply, Extent* extent = nullptr ) {
		const auto c = stamp.centreRadiusCm;
		const float t = stamp.response.w;
		// For h = dot(delta,n), the remaining tangent has length at most r.
		// The orthogonal projection is no longer than that remainder.
		const float reach =
			std::sqrt( c.w * c.w + t * t / simd_length_squared( stamp.normalDepthCm.xyz ) ) + .01f;
		const V3 a = c.xyz - reach, b = c.xyz + reach;
		const int x0 = cell( a.x ), x1 = cell( b.x );
		const int y0 = cell( a.y ), y1 = cell( b.y );
		const int z0 = cell( a.z ), z1 = cell( b.z );
		if ( x1 - x0 > 1 || y1 - y0 > 1 || z1 - z0 > 1 )
			throw std::logic_error( "Oversize surface support" );
		if ( extent ) {
			extent->add( 0, x0, x1 );
			extent->add( 1, y0, y1 );
			extent->add( 2, z0, z1 );
		}
		for ( int z = z0; z <= z1; ++z )
			for ( int y = y0; y <= y1; ++y )
				for ( int x = x0; x <= x1; ++x )
					apply( code( x, y, z, slot ) );
	}

public:
	explicit Packing( Atlas& atlas ) : dest( atlas ) { dest.count = dest.town = dest.used = dest.unbound = 0; }
	[[nodiscard]] Append append( uint64_t id, const SurfaceStamp& stamp ) {
		if ( !valid( id, stamp ) )
			return Append::Invalid;
		if ( n && id < owners[n - 1] )
			return Append::Unsorted;
		if ( n == capacity )
			return Append::Capacity;
		const bool fixed = ( id >> 60 ) == 1;
		owners[n] = id;
		dest.frameSlot[n] = fixed ? 0u : unassigned;
		dest.rows[n] = stamp;
		town += fixed;
		++n;
		return Append::Accepted;
	}
	// Keep the receiver order when the observer fits. Only the first
	// true excess row invokes the lens and initializes a worst-first heap.
	// Every comparison ends with the ordinal in physical chart order.
	template <class Evaluate>
	[[nodiscard]] Append offer( uint64_t id, const SurfaceStamp& stamp, uint8_t material, float wetness,
								const Evaluate& evaluate ) {
		if ( sealed )
			return Append::Invalid;
		if ( id < last )
			return Append::Unsorted;
		last = id;
		if ( n < capacity ) {
			materials[n] = material;
			wet[n] = wetness;
			return append( id, stamp );
		}
		if ( !valid( id, stamp ) )
			return Append::Invalid;
		const auto better = [&]( uint16_t a, uint16_t b ) { return rank[a] < rank[b]; };
		if ( !excess ) {
			for ( unsigned i = 0; i < capacity; ++i ) {
				rank[i] = evaluate( dest.rows[i], materials[i], wet[i], i );
				heap[i] = uint16_t( i );
			}
			std::make_heap( heap.begin(), heap.end(), better );
		}
		const Rank incoming = evaluate( stamp, material, wetness, capacity + excess );
		++excess;
		if ( incoming < rank[heap.front()] ) {
			std::pop_heap( heap.begin(), heap.end(), better );
			const auto i = heap.back();
			rank[i] = incoming;
			owners[i] = id;
			dest.rows[i] = stamp;
			std::push_heap( heap.begin(), heap.end(), better );
		}
		return Append::Accepted;
	}
	unsigned seal() {
		if ( sealed || !excess )
			return excess;
		sealed = true;
		// Restore physical order before slot assignment. Cycle the
		// permutation in place with only one stamp of temporary storage.
		std::sort( heap.begin(), heap.end(),
				   [&]( uint16_t i, uint16_t j ) { return rank[i].order < rank[j].order; } );
		town = 0;
		for ( unsigned i = 0; i < capacity; ++i ) {
			if ( heap[i] != i ) {
				const auto stamp = dest.rows[i];
				const auto owner = owners[i];
				unsigned current = i;
				while ( heap[current] != i ) {
					const auto from = heap[current];
					dest.rows[current] = dest.rows[from];
					owners[current] = owners[from];
					heap[current] = uint16_t( current );
					current = from;
				}
				dest.rows[current] = stamp;
				owners[current] = owner;
				heap[current] = uint16_t( current );
			}
			const bool fixed = ( owners[i] >> 60 ) == 1;
			dest.frameSlot[i] = fixed ? 0u : unassigned;
			town += fixed;
		}
		return excess;
	}
	uint64_t owner( unsigned i ) const { return owners[i]; }
	const SurfaceStamp& stamp( unsigned i ) const { return dest.rows[i]; }
	void place( uint64_t id, unsigned drawIndex ) {
		if ( n <= 32 || ( id >> 60 ) == 1 )
			return;
		if ( drawIndex >= unassigned - 1u )
			throw std::out_of_range( "Invalid surface frame slot" );
		const auto end = owners.begin() + n;
		for ( auto it = std::lower_bound( owners.begin(), end, id ); it != end && *it == id; ++it )
			dest.frameSlot[it - owners.begin()] = drawIndex + 1u;
	}
	void finish() {
		// Keep the direct bitmask path for small pages. Declare the
		// overflow rows usable only after compact owner slot assignment.
		if ( n <= 32 )
			return;
		std::fill_n( dest.start, buckets + 1u, 0u );
		unsigned lost = 0;
		Extent extent;
		for ( unsigned i = 0; i < n; ++i ) {
			if ( dest.frameSlot[i] == unassigned ) {
				++lost;
				continue;
			}
			insert(
				dest.rows[i], dest.frameSlot[i], [&]( unsigned k ) { ++dest.start[bucket( k )]; }, &extent );
		}
		unsigned end = 0;
		for ( unsigned i = 0; i < buckets; ++i ) {
			end += dest.start[i];
			dest.start[i] = static_cast<unsigned short>( end );
		}
		dest.start[buckets] = static_cast<unsigned short>( end );
		for ( unsigned i = n; i-- > 0; ) {
			if ( dest.frameSlot[i] == unassigned )
				continue;
			insert( dest.rows[i], dest.frameSlot[i],
					[&]( unsigned k ) { dest.codes[--dest.start[bucket( k )]] = tag( k ) | i; } );
		}
		for ( unsigned i = 0; i < buckets; ++i )
			if ( dest.start[i] + 1u < dest.start[i + 1] )
				std::sort( dest.codes + dest.start[i], dest.codes + dest.start[i + 1] );
		dest.bounds = extent.finish();
		dest.used = end;
		dest.unbound = lost;
		dest.town = town;
		dest.count = n;
	}
};
} // namespace orra::chart_grid
