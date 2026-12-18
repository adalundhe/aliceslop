#pragma once
#include "Game/Enemies/RookTips.hpp"
#include <bit>
#include <bitset>
#include <cstring>
#include <fstream>
#include <span>
#include <zlib.h>

namespace orra::rook {
inline constexpr auto source = "Art/Anatomy/StormRook/Flight.orra";
constexpr size_t maxVertices = 180000, maxIndices = 900000;
inline int group( int bone ) {
	if ( ( bone >= 6 && bone <= 8 ) || bone == 24 || bone == 30 || ( bone >= 40 && bone < 60 ) )
		return 2;
	if ( ( bone >= 9 && bone <= 11 ) || bone == 25 || bone == 31 || bone >= 60 )
		return 3;
	if ( bone == 2 || bone == 3 || bone == 5 || bone == 29 )
		return 4;
	return 1;
}
inline void validate( std::span<const Vertex> vs, std::span<const uint32_t> indices ) {
	auto require = []( bool good, const char* reason ) {
		if ( !good )
			throw std::runtime_error( std::string( "Storm Rook: " ) + reason );
	};
	require( !vs.empty() && vs.size() <= maxVertices && !indices.empty() && indices.size() <= maxIndices &&
				 indices.size() % 3 == 0,
			 "invalid topology" );
	for ( const auto& w : rim ) {
		require( w.index < vs.size(), "absent shell or wing witness" );
		const Vertex& v = vs[w.index];
		require( v.uv.z == float( w.link ) && v.p.w == float( w.material ) &&
					 simd_distance( v.p.xyz, w.local ) < .00001f &&
					 simd_distance( v.n.xyz, w.normal ) < .00001f,
				 "changed shell or wing witness" );
	}
	std::bitset<80> used;
	std::bitset<8> material, tips, curves;
	std::vector<uint8_t> indexed( vs.size() );
	for ( size_t k = 0; k < indices.size(); ++k ) {
		const auto i = indices[k];
		require( i < vs.size(), "out-of-range triangle" );
		const auto& v = vs[i];
		const auto& corner = vs[indices[k - k % 3]];
		require( v.uv.z == corner.uv.z && v.uv.w == corner.uv.w && v.p.w == corner.p.w, "mixed chart" );
		indexed[i] = 1;
	}
	const auto bind = joints( {}, 0 );
	V3 lower{ 1.e5f, 1.e5f, 1.e5f }, upper = -lower;
	bool shoe = false, seats = false, rightShoulder = false;
	for ( size_t i = 0; i < vs.size(); ++i ) {
		require( indexed[i], "detached site" );
		const auto& a = vs[i];
		const auto p = a.p, n = a.n, c = a.c, uv = a.uv;
		require( std::isfinite( simd_dot( p, p ) + simd_dot( n, n ) + simd_dot( uv, uv ) + simd_dot( c, c ) ) &&
					 p.w >= 55 && p.w <= 62 && p.w == floorf( p.w ) &&
					 simd_length_squared( p.xyz ) < 250.f * 250.f &&
					 std::abs( simd_length_squared( n.xyz ) - 1.f ) < 4.e-5f && n.w >= .04f && n.w <= 1.f &&
					 !simd_any( c.xyz < 0.f ) && !simd_any( c.xyz > 1.f ) && c.w == 0 && uv.x >= 0 &&
					 uv.x <= 1 && uv.y >= -1 && uv.y <= 1 && uv.z >= 0 && uv.z <= 79 &&
					 uv.z == floorf( uv.z ) && ( uv.z < 36 || uv.z >= 40 ),
				 "invalid bind position, optics or chart" );
		const int b = int( uv.z ), slot = int( p.w ) - 55;
		material.set( slot );
		if ( uv.w == 0 ) {
			require( ( slot == 6 || slot == 7 ) && b == 0 && p.z >= 0 && p.z < 122 && simd_length( p.xy ) < 63,
					 "unsupported weather vane" );
			shoe |= p.z < .01f;
			seats |= std::abs( p.z - ( barHeight + barRadius ) ) < .05f && std::abs( p.y ) < 20.f;
		} else {
			require( uv.w == float( group( b ) ) && slot < 6, "invalid anatomical binding" );
			used.set( b );
			if ( b >= 40 )
				require( slot <= 2, "unbound feather material" );
			if ( slot == 5 )
				require( b == 2 || b == 5 || b == 29, "unbound eye" );
			rightShoulder |= b == 31 && slot == 3;
			if ( slot == 2 && b >= 20 && b < 36 ) {
				for ( size_t j = 0; j < claws.size(); ++j ) {
					if ( claws[j].link != b )
						continue;
					tips[j] = tips[j] || simd_distance( p.xyz, claws[j].end ) < .105f;
					curves[j] = curves[j] || simd_distance( p.xyz, claws[j].curve ) < .9f;
				}
			}
		}
		const auto mounted = rookPoint( p.xyz, n.xyz, uv, bind, false );
		lower = simd_min( lower, mounted );
		upper = simd_max( upper, mounted );
	}
	require( used.count() == 76 && material.all() && rightShoulder && tips.all() && curves.all() && shoe &&
				 seats,
			 "missing quill, wound, eye, claw or support" );
	require( simd_distance( lower, V3{ -144.75002f, -99.04831f, 0 } ) < .06f &&
				 simd_distance( upper, V3{ 89.84659f, 130.17330f, 239.67014f } ) < .06f,
			 "perch pose differs from the evaluated rest mount" );
}
inline void append( Mesh& mesh, const char* path = source ) {
	static_assert( std::endian::native == std::endian::little && sizeof( Vertex ) == 64 );
	auto require = [&]( bool good, const char* reason ) {
		if ( !good )
			throw std::runtime_error( std::string( path ) + ": " + reason );
	};
	std::ifstream in( path, std::ios::binary | std::ios::ate );
	require( in.good(), "missing Storm Rook" );
	const auto saved = in.tellg();
	in.seekg( 0 );
	uint32_t h[5]{};
	require( bool( in.read( reinterpret_cast<char*>( h ), sizeof( h ) ) ) && h[0] == 0x314b524fu,
			 "invalid ORK1" );
	const size_t nv = h[1], ni = h[2], size = h[4];
	require( nv > 0 && nv <= maxVertices && ni > 0 && ni <= maxIndices && ni % 3 == 0 &&
				 nv + mesh.vertices.size() <= UINT32_MAX && ni + mesh.indices.size() <= UINT32_MAX &&
				 size > 0 && size <= 16u * 1024u * 1024u && saved == std::streamoff( sizeof( h ) + size ),
			 "invalid ORK1 extent" );
	std::vector<uint8_t> compressed( size );
	require( bool( in.read( reinterpret_cast<char*>( compressed.data() ), size ) ), "short ORK1 body" );
	const size_t vbytes = nv * sizeof( Vertex ), ibytes = ni * sizeof( uint32_t );
	std::vector<uint8_t> raw( vbytes + ibytes );
	uLongf bytes = raw.size();
	uLong consumed = size;
	require( uncompress2( raw.data(), &bytes, compressed.data(), &consumed ) == Z_OK && bytes == raw.size() &&
				 consumed == size && crc32( 0, raw.data(), uInt( raw.size() ) ) == h[3],
			 "damaged ORK1 stream" );
	const auto first = mesh.vertices.size(), offset = mesh.indices.size();
	try {
		mesh.vertices.resize( first + nv );
		mesh.indices.resize( offset + ni );
		auto* v = mesh.vertices.data() + first;
		auto* idx = mesh.indices.data() + offset;
		std::memcpy( v, raw.data(), vbytes );
		std::memcpy( idx, raw.data() + vbytes, ibytes );
		validate( { v, nv }, { idx, ni } );
		for ( size_t i = 0; i < ni; ++i )
			idx[i] += uint32_t( first );
	} catch ( ... ) {
		mesh.vertices.resize( first );
		mesh.indices.resize( offset );
		throw;
	}
}
} // namespace orra::rook
