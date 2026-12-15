#pragma once
#ifndef __METAL_VERSION__
#include "Shared.h"
#endif

// Seven words precede the cell offsets. The signed lower corner is in
// cells, followed by the inverse pitch as float bits and the 3 extents.
// Subtracting the corner in unsigned arithmetic also rejects the negative
// side with the same upper bound comparison.
#ifdef __METAL_VERSION__
namespace fine {
inline uint2 range( const device uint* grid, float3 p ) {
	const uint3 cell =
		as_type<uint3>( int3( floor( p * as_type<float>( grid[3] ) ) ) ) - uint3( grid[0], grid[1], grid[2] );
	const uint3 size = uint3( grid[4], grid[5], grid[6] );
	if ( any( cell >= size ) )
		return uint2( 0 );
	const uint i = 7 + cell.x + size.x * ( cell.y + size.y * cell.z );
	return uint2( grid[i], grid[i + 1] );
}
} // namespace fine
#else
#include "Lighting/Bake/Bounce.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>
#include <limits>

namespace orra {
// Immutable per source list and local origin. Each cell owns a contiguous
// interval of ascending city ordinals. Keep the float4 once per source,
// including coincident lamps with independent powers and atlas tiles.
struct FineLights {
	static constexpr size_t maxFixtures = 8192;
	static constexpr size_t maxCells = 2 * LightGridSide * LightGridSide;
	std::vector<uint32_t> offsets;
	std::vector<V4> lamps;
	std::vector<uint16_t> ids;

	simd_uint2 range( V3 p ) const {
		if ( offsets.empty() )
			return {};
		const auto* grid = offsets.data();
		const V3 f = p * std::bit_cast<float>( grid[3] );
		if ( !simd_all( simd_abs( f ) < 2147483648.f ) )
			return {};
		const auto cell = [&]( size_t k ) { return uint32_t( int( std::floor( f[k] ) ) ) - grid[k]; };
		const auto x = cell( 0 ), y = cell( 1 ), z = cell( 2 );
		if ( x >= grid[4] || y >= grid[5] || z >= grid[6] )
			return {};
		const auto i = header + x + grid[4] * ( y + grid[5] * z );
		return { grid[i], grid[i + 1] };
	}

	void build( const std::vector<V4>& lights, V3 origin ) {
		if ( lights.size() > maxFixtures )
			throw std::length_error( "Too many resident gas fixtures" );
		if ( !simd_all( simd_abs( origin ) <= std::numeric_limits<float>::max() ) )
			throw std::invalid_argument( "Invalid light-grid origin" );
		lamps.resize( std::max<size_t>( 1, lights.size() ) );
		V3 low{}, high{};
		bool active = false;
		for ( size_t i = 0; i < lights.size(); ++i ) {
			auto l = lights[i];
			l.xyz -= origin;
			if ( !simd_all( simd_abs( l ) <= std::numeric_limits<float>::max() ) || l.w < 0 )
				throw std::invalid_argument( "Invalid gas fixture" );
			lamps[i] = l;
			if ( !l.w )
				continue;
			low = active ? simd_min( low, l.xyz ) : l.xyz;
			high = active ? simd_max( high, l.xyz ) : l.xyz;
			active = true;
		}
		if ( !active ) {
			offsets.assign( header + 1, 0 );
			ids.assign( 1, 0 );
			if ( lights.empty() )
				lamps[0] = {};
			return;
		}
		// A sixteenth of a centimetre is one binary32 step at the city
		// limit. The shader still applies its exact distance and height tests.
		constexpr V3 support{ LightReachCm + .0625f, LightReachCm + .0625f, bake::GasHeightEndCm + .0625f };
		static_assert( std::has_single_bit( unsigned( LightPitchCm ) ) );
		auto down = []( V3 v ) { return V3{ std::floor( v.x ), std::floor( v.y ), std::floor( v.z ) }; };
		// Coarsen exceptional spans instead of dropping a source or
		// allocating a dense grid across a distant empty region. Keeping
		// cell centres representable also bounds signed index conversion.
		float inv = 1.f / LightPitchCm;
		V3 base, size;
		for ( ;; ) {
			base = down( ( low - support ) * inv );
			const V3 end = down( ( high + support ) * inv );
			size = end - base + 1.f;
			if ( simd_all( simd_max( simd_abs( base ), simd_abs( end ) ) < 4194304.f ) &&
				 size.x * size.y * size.z <= maxCells )
				break;
			inv *= .5f;
		}
		const uint32_t nx = uint32_t( size.x ), ny = uint32_t( size.y ), nz = uint32_t( size.z );
		const uint32_t cells = nx * ny * nz;
		offsets.assign( header + cells + 1, 0 );
		for ( unsigned i = 0; i < 3; i++ ) {
			offsets[i] = uint32_t( int( base[i] ) );
			offsets[4 + i] = uint32_t( size[i] );
		}
		offsets[3] = std::bit_cast<uint32_t>( inv );
		auto* end = offsets.data() + header;
		const float radius = support.x * inv;
		auto visit = [&]( auto emit ) {
			for ( size_t i = lights.size(); i > 0; --i ) {
				const V4 l = lamps[i - 1];
				if ( !l.w )
					continue;
				const V3 a = down( ( l.xyz - support ) * inv ), b = down( ( l.xyz + support ) * inv );
				const V3 centre = l.xyz * inv;
				// Nearest point on the closed cell box. The visited Z
				// interval already enforces the separate height bound.
				for ( int z = int( a.z ); z <= int( b.z ); ++z )
					for ( int y = int( a.y ); y <= int( b.y ); ++y ) {
						const uint32_t row =
							nx * ( uint32_t( y - int( base.y ) ) + ny * uint32_t( z - int( base.z ) ) );
						for ( int x = int( a.x ); x <= int( b.x ); ++x ) {
							const V3 gap = simd_max(
								simd_abs( V3{ float( x ), float( y ), float( z ) } + .5f - centre ) - .5f,
								V3{} );
							if ( simd_length_squared( gap ) <= radius * radius )
								emit( row + uint32_t( x - int( base.x ) ), uint16_t( i - 1 ) );
						}
					}
			}
		};
		// Counts become exclusive ends. Fill backwards in reverse source
		// order, leaving starts in place without a second cursor array.
		visit( [&]( uint32_t cell, uint16_t ) { ++end[cell]; } );
		for ( uint32_t i = 1; i <= cells; ++i )
			end[i] += end[i - 1];
		ids.resize( end[cells] );
		visit( [&]( uint32_t cell, uint16_t id ) { ids[--end[cell]] = id; } );
	}

private:
	static constexpr uint32_t header = 7;
};
} // namespace orra
#endif
