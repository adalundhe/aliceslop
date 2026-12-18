#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace orra::court {
inline constexpr auto source = "Art/Anatomy/Apology/Courtier.orra";

inline bool courtBinding( const Vertex& v ) {
	if ( !std::isfinite( simd_dot( v.p, v.p ) + simd_dot( v.n, v.n ) + simd_dot( v.c, v.c ) +
						 simd_dot( v.uv, v.uv ) ) ||
		 std::abs( simd_length_squared( v.n.xyz ) - 1.f ) > .00003f || v.n.w < .08f || v.n.w > 1.f ||
		 v.c.w != 0.f || simd_reduce_min( v.c.xyz ) < 0.f || simd_reduce_max( v.c.xyz ) > 1.f || v.uv.w < 0.f ||
		 v.uv.w > 625.f || v.uv.w != std::floor( v.uv.w ) || v.uv.z < 0.f || v.uv.z > 1.f ||
		 ( v.uv.w < 32.f && v.uv.z != 0.f ) )
		return false;
	const int pair = int( v.uv.w );
	if ( v.p.w == 37.f ) {
		if ( std::abs( v.uv.x ) > 460.f || std::abs( v.uv.y ) > 460.f )
			return false;
		switch ( pair ) {
			case 3:
			case 4:
			case 8:
			case 11:
			case 12:
			case 16:
			case 18:
			case 388:
			case 420:
			case 452:
			case 484:
			case 559:
			case 625:
				return true;
			default:
				return false;
		}
	}
	if ( v.uv.y < 101.f || v.uv.y > 127.f || v.uv.y != std::floor( v.uv.y ) || v.uv.x < 0.f || v.uv.x > 1.f )
		return false;
	const int tag = int( v.uv.y );
	if ( v.p.w == 44.f )
		return ( pair == 6 && tag == 103 ) || ( pair == 7 && tag == 104 );
	if ( v.p.w == 43.f )
		return ( pair == 5 && tag == 101 ) || ( pair == 24 && tag == 105 ) ||
			   ( ( pair == 5 || pair == 24 ) && ( tag == 106 || tag == 107 ) );
	if ( v.p.w == 35.f )
		return ( pair == 0 && tag == 116 ) || ( pair == 4 && tag >= 117 && tag <= 119 );
	if ( v.p.w != 33.f )
		return false;
	switch ( tag ) {
		case 102:
		case 126:
			return pair == 5 || pair == 24;
		case 107:
		case 125:
			return pair == 5;
		case 108:
		case 118:
		case 119:
			return pair == 4;
		case 110:
			return pair == 324 &&
				   std::abs( v.uv.z - std::clamp( ( v.p.z - 207.f ) / 82.f, 0.f, 1.f ) ) < .00001f;
		case 111:
		case 112:
			return pair == 9;
		case 113:
			return pair == 10;
		case 114:
			return pair == 0 || pair == 3 || pair == 4;
		case 115:
			return pair == 1 || pair == 2;
		case 116:
			return pair == 0;
		case 120:
			return pair == 4 || pair == 8;
		case 121:
			return pair == 4 || pair == 5;
		case 122:
			return pair == 4 || ( pair >= 19 && pair <= 22 );
		case 123:
			return pair == 23;
		case 127:
			return pair == 25;
		default:
			return false;
	}
}

// Validate the indexed work, including the two ends of the working
// spring, both enamel eyes and the independent temple. An unreferenced
// vertex cannot stand in for a missing moving surface.
inline void validateCourt( const Vertex* vertices, size_t count, const uint32_t* indices, size_t n ) {
	if ( !vertices || !count || !indices || !n || n % 3 )
		throw std::runtime_error( "Courtier incomplete geometry" );
	std::vector<uint8_t> seen( count );
	uint32_t links = 0, tags = 0, ends = 0;
	size_t used = 0;
	for ( size_t k = 0; k < n; ++k ) {
		const uint32_t i = indices[k];
		if ( i >= count )
			throw std::runtime_error( "Courtier bad index" );
		const Vertex& v = vertices[i];
		if ( k % 3 ) {
			const auto& first = vertices[indices[k - k % 3]];
			if ( v.uv.w != first.uv.w || v.p.w != first.p.w || i == indices[k - 1] || i == indices[k - k % 3] )
				throw std::runtime_error( "Courtier triangle crosses a bearing or material" );
		}
		if ( seen[i] )
			continue;
		if ( !courtBinding( v ) )
			throw std::runtime_error( "Courtier invalid surface or binding" );
		seen[i] = 1;
		++used;
		const unsigned pair = unsigned( v.uv.w );
		if ( v.uv.z < .999f )
			links |= 1u << ( pair & 31u );
		if ( v.uv.z > .001f )
			links |= 1u << ( ( pair >> 5 ) - 1u );
		if ( v.p.w != 37.f )
			tags |= 1u << unsigned( v.uv.y - 101.f );
		if ( pair == 324 ) {
			if ( v.uv.z == 0.f )
				ends |= 1;
			if ( v.uv.z == 1.f )
				ends |= 2;
			if ( v.uv.z > .42f && v.uv.z < .58f )
				ends |= 4;
		}
	}
	constexpr uint32_t required = ( ( 1u << 27 ) - 1u ) & ~( ( 1u << 8 ) | ( 1u << 23 ) );
	if ( used != count || links != ( 1u << 26 ) - 1u || ( tags & required ) != required || ends != 7 )
		throw std::runtime_error( "Courtier missing indexed mechanism or unbound material" );
}

inline void appendCourt( Mesh& into, const char* path = source ) {
	static_assert( std::endian::native == std::endian::little && sizeof( Vertex ) == 64 );
	if ( !path || !path[0] )
		throw std::invalid_argument( "Courtier source path" );
	std::ifstream file( path, std::ios::binary | std::ios::ate );
	if ( !file )
		throw std::runtime_error( std::string( "Missing courtier " ) + path );
	const std::streamoff length = file.tellg();
	file.seekg( 0 );
	uint32_t header[3]{};
	if ( !file.read( reinterpret_cast<char*>( header ), sizeof( header ) ) || header[0] != 0x3153534fu )
		throw std::runtime_error( "Courtier OSS1 header" );
	const size_t nv = header[1], ni = header[2];
	const size_t base = into.vertices.size(), start = into.indices.size();
	if ( !nv || nv > 500000 || !ni || ni % 3 || ni > 3000000 ||
		 length != std::streamoff( 12 + nv * sizeof( Vertex ) + ni * 4 ) || base + nv > UINT32_MAX ||
		 start + ni > UINT32_MAX )
		throw std::runtime_error( "Courtier invalid length" );
	try {
		into.vertices.resize( base + nv );
		into.indices.resize( start + ni );
		auto* vertices = into.vertices.data() + base;
		auto* indices = into.indices.data() + start;
		if ( !file.read( reinterpret_cast<char*>( vertices ), std::streamsize( nv * sizeof( Vertex ) ) ) ||
			 !file.read( reinterpret_cast<char*>( indices ), std::streamsize( ni * sizeof( uint32_t ) ) ) )
			throw std::runtime_error( "Courtier truncated geometry" );
		validateCourt( vertices, nv, indices, ni );
		for ( size_t k = 0; k < ni; ++k )
			indices[k] += uint32_t( base );
	} catch ( ... ) {
		into.vertices.resize( base );
		into.indices.resize( start );
		throw;
	}
}
} // namespace orra::court
