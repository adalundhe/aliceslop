#pragma once
#include "Game/Lighting/Bake/Geometry.hpp"
#include <bit>
#include <limits>
#include <stdexcept>
namespace orra::bake::transfer {
// A worker records complete paths in encounter order. Do not sum
// partial fields per thread. That changes the grouping of float
// additions at every parcel boundary. Keep direction and gain once
// per ray and retain only the cell index and length per deposit.
struct Immediate {
	V4* mass;
	bool begin( V4 ) const { return true; }
	void add( int i, V4 e, float length ) const { mass[i] += e * length; }
};
struct alignas( 64 ) Traces {
	struct Beam {
		float r, g, b, m;
		unsigned first;
	};
	// A district address needs 17 bits. Every recorded segment has
	// finite, strictly positive length, so bit 31 of its binary32 is
	// free. Keep address bit 16 there. Decode before any float use.
	static constexpr uint32_t sign = 1u << 31, high = 1u << 16;
	static_assert( sizeof( Beam ) == 20 && unsigned( count ) <= 2 * high );
	static_assert( std::numeric_limits<float>::is_iec559 && std::bit_cast<uint32_t>( -0.f ) == sign );
	static constexpr unsigned rays = 1024, segments = 8192;
	Beam beam[rays];
	uint32_t encoded[segments];
	uint16_t low[segments];
	unsigned used = 0, size = 0;
	bool full = false;
	struct Writer {
		Traces* output;
		bool begin( V4 e ) const {
			auto& t = *output;
			if ( t.full || t.used >= rays ) {
				t.full = true;
				return false;
			}
			t.beam[t.used++] = { e.x, e.y, e.z, e.w, t.size };
			return true;
		}
		void add( int key, V4, float length ) const {
			auto& t = *output;
			if ( t.size >= segments ) {
				t.full = true;
				return;
			}
			if ( !( length > 0.f ) || !std::isfinite( length ) || unsigned( key ) >= unsigned( count ) )
				throw std::invalid_argument( "Invalid static light segment" );
			t.low[t.size] = uint16_t( key );
			t.encoded[t.size] = std::bit_cast<uint32_t>( length ) | ( ( unsigned( key ) & high ) ? sign : 0u );
			++t.size;
		}
	};
	void commit( Immediate out ) const {
		if ( full )
			throw std::logic_error( "Incomplete static light path range" );
		for ( unsigned j = 0; j < used; j++ ) {
			const auto& b = beam[j];
			unsigned end = j + 1 < used ? beam[j + 1].first : size;
			for ( unsigned i = b.first; i < end; i++ ) {
				const unsigned key = low[i] | ( ( encoded[i] & sign ) ? high : 0u );
				const auto distance = std::bit_cast<float>( encoded[i] & ~sign );
				out.add( int( key ), V4{ b.r, b.g, b.b, b.m }, distance );
			}
		}
	}
};
static_assert( sizeof( Traces ) <= 70 * 1024 );

} // namespace orra::bake::transfer
