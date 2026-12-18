#pragma once
#include "Game/Enemies/PillarRig.hpp"
#include <bit>
#include <fstream>
#include <span>
#include <zlib.h>
namespace orra::pillar {
inline constexpr auto source = "Art/Anatomy/Pillar/Effigy.orra";

// Check the actual indexed attachment graph. A valid CRC is insufficient
// if an export has dropped a seam, a hinge or one side of the hollow helm.
inline void verify( std::span<const Vertex> vertices, std::span<const uint32_t> indices ) {
	const auto require = []( bool ok, const char* reason ) {
		if ( !ok )
			throw std::runtime_error( reason );
	};
	uint32_t links = 0, metal = 0, soles = 0;
	bool arch = false, inside = false, outside = false, palm = false, pad = false, shoe = false;
	unsigned stitches = 0, hide = 0, silk = 0;
	std::vector<bool> used( vertices.size() );
	require( !indices.empty() && indices.size() % 3 == 0, "Invalid Broken Pillar triangles" );
	for ( size_t corner = 0; corner < indices.size(); corner++ ) {
		const auto k = indices[corner];
		require( k < vertices.size(), "Broken Pillar index out of range" );
		const auto& v = vertices[k];
		const auto& root = vertices[indices[corner - corner % 3]];
		require( v.uv.w == root.uv.w && v.p.w == root.p.w && v.uv.x == root.uv.x,
				 "Split casting on one triangle" );
		if ( used[k] )
			continue;
		used[k] = true;
		const V4 uv = v.uv;
		require( std::isfinite( simd_dot( v.p, v.p ) + simd_dot( v.n, v.n ) + simd_dot( v.c, v.c ) +
								simd_dot( uv, uv ) ) &&
					 std::abs( simd_length_squared( v.n.xyz ) - 1.f ) < .0001f && v.n.w >= .08f &&
					 v.n.w <= 1.f && v.p.w >= 63 && v.p.w <= 66 && v.p.w == floorf( v.p.w ) &&
					 simd_reduce_min( v.c ) >= 0 && v.c.w == 0,
				 "Invalid Broken Pillar finish" );
		require( uv.w >= 0.f && uv.w <= 30.f && uv.w == floorf( uv.w ) && uv.x >= 1.f && uv.x <= 11.f &&
					 uv.x == floorf( uv.x ),
				 "Invalid Broken Pillar attachment" );
		const int id = int( uv.w );
		const int kind = int( uv.x );
		links |= 1u << id;
		metal |= 1u << ( int( v.p.w ) - 63 );
		if ( id == 30 ) {
			require( kind >= 6 && kind <= 8 && v.p.w == 66 && uv.y >= 0.f && uv.y <= 1.f && uv.z >= 0.f &&
						 uv.z <= 1.f && std::abs( uv.y * 64 - v.p.z ) < .001f,
					 "Broken Pillar suspension is off its cut" );
			stitches += kind == 8 && uv.z > 0 && uv.z < 1;
			hide += kind == 6 && uv.z == 0;
			silk += kind == 7 && uv.z == 1;
		} else {
			require( uv.y == 0.f && uv.z == 0.f && v.p.w < 66 && ( kind < 6 || kind > 8 ),
					 "Mixed casting and cloth" );
		}
		if ( id == 3 ) {
			inside |= kind == 2;
			outside |= kind == 1;
		}
		if ( kind == 5 )
			soles |= 1u << id;
		if ( kind == 10 ) {
			pad |= id == 5 && v.p.x > 24;
			palm |= id == 9 && v.p.x <= -7.99f;
			shoe |= id == 26 && v.p.z < -10;
		}
		arch |= id == 29 && v.p.z > 49;
	}
	require( links == 0x7fffffffu && metal == 15 && arch && inside && outside && pad && palm && shoe &&
				 soles == ( ( 1u << 21 ) | ( 1u << 24 ) | ( 1u << 27 ) | ( 1u << 28 ) ) && stitches > 100 &&
				 hide > 100 && silk > 100,
			 "Missing Broken Pillar plate, ground contact, material or stitched web" );
	require( std::find( used.begin(), used.end(), false ) == used.end(), "Unbound Broken Pillar vertex" );
}
inline void append( Mesh& mesh, const char* path = source ) {
	static_assert( sizeof( Vertex ) == 64 && std::endian::native == std::endian::little );
	std::ifstream stream( path, std::ios::binary | std::ios::ate );
	if ( !stream )
		throw std::runtime_error( std::string( "Missing Broken Pillar source " ) + path );
	const auto length = stream.tellg();
	stream.seekg( 0 );
	uint32_t header[4]{};
	if ( !stream.read( reinterpret_cast<char*>( header ), sizeof( header ) ) || header[0] != 0x31464645u )
		throw std::runtime_error( "Invalid Broken Pillar EFF1 header" );
	const size_t nv = header[1], ni = header[2], first = mesh.vertices.size(), start = mesh.indices.size();
	if ( nv == 0 || nv > 240000 || !ni || ni % 3 || ni > 1200000 || nv + first > UINT32_MAX ||
		 ni + start > UINT32_MAX ||
		 length != std::streamoff( sizeof( header ) + nv * sizeof( Vertex ) + ni * sizeof( uint32_t ) ) )
		throw std::runtime_error( "Invalid Broken Pillar EFF1 size" );
	try {
		mesh.vertices.resize( first + nv );
		mesh.indices.resize( start + ni );
		auto v = mesh.vertices.data() + first;
		auto ix = mesh.indices.data() + start;
		if ( !stream.read( reinterpret_cast<char*>( v ), sizeof( Vertex ) * nv ) ||
			 !stream.read( reinterpret_cast<char*>( ix ), sizeof( uint32_t ) * ni ) )
			throw std::runtime_error( "Truncated Broken Pillar EFF1 payload" );
		auto crc = crc32( 0, reinterpret_cast<const Bytef*>( v ), uInt( sizeof( Vertex ) * nv ) );
		crc = crc32( crc, reinterpret_cast<const Bytef*>( ix ), uInt( sizeof( uint32_t ) * ni ) );
		if ( header[3] != crc )
			throw std::runtime_error( "Damaged Broken Pillar EFF1 payload" );
		verify( { v, nv }, { ix, ni } );
		for ( size_t i = 0; i < ni; i++ )
			ix[i] += uint32_t( first );
	} catch ( ... ) {
		mesh.vertices.resize( first );
		mesh.indices.resize( start );
		throw;
	}
}
} // namespace orra::pillar
