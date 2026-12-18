#pragma once
#include "Game/Enemies/AshRig.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <fstream>
#include <limits>
#include <zlib.h>

namespace orra {
inline constexpr auto ashSource = "Art/Anatomy/Ashmouth/Flight.orra";
namespace carrion {
struct Anatomy {
	unsigned parts = 0, pigment = 0, legs = 0, wings = 0, weights = 0, eyes = 0;
	unsigned segments = 0, facets = 0;
};
inline void checkSurface( const Mesh& mesh, size_t start, size_t first ) {
	const auto count = mesh.vertices.size() - start;
	std::array<Anatomy, companies * seats> all{};
	std::vector<uint8_t> read( count );
	if ( !count || mesh.indices.size() <= first || ( mesh.indices.size() - first ) % 3 )
		throw std::runtime_error( "Ashmouth incomplete flight" );
	for ( size_t k = first; k < mesh.indices.size(); ++k ) {
		const size_t index = mesh.indices[k];
		if ( index < start || index >= mesh.vertices.size() )
			throw std::runtime_error( "Ashmouth index" );
		const auto& v = mesh.vertices[index];
		const auto& a = mesh.vertices[mesh.indices[k - ( k - first ) % 3]];
		if ( v.uv.z != a.uv.z || v.uv.w != a.uv.w || v.c.w != a.c.w || v.p.w != a.p.w )
			throw std::runtime_error( "Ashmouth crossed two segments" );
		if ( read[index - start] )
			continue;
		read[index - start] = 1;
		const float id = v.uv.z, feature = v.uv.w, code = v.c.w;
		if ( !std::isfinite( simd_dot( v.p, v.p ) + simd_dot( v.n, v.n ) + simd_dot( v.c, v.c ) +
							 simd_dot( v.uv, v.uv ) ) ||
			 id < 0 || id >= all.size() || id != floorf( id ) || feature < 0 || feature > 4 ||
			 feature != floorf( feature ) || v.p.w < 50 || v.p.w > 54 || v.p.w != floorf( v.p.w ) ||
			 code != floorf( code ) || std::abs( code ) > 9.f || v.n.w < .05f || v.n.w > .98f ||
			 std::abs( simd_length_squared( v.n.xyz ) - 1.f ) > .0001f ||
			 simd_length_squared( v.p.xyz ) > 192.f || v.uv.x < 0 || v.uv.x > 1 || v.uv.y < 0 || v.uv.y > 1 )
			throw std::runtime_error( "Ashmouth invalid local site" );
		auto& fly = all[size_t( id )];
		fly.parts |= 1u << int( feature );
		fly.pigment |= 1u << ( int( v.p.w ) - 50 );
		const unsigned sign = code < 0 ? 1u : 2u;
		const auto tag = unsigned( std::abs( code ) );
		if ( feature == 3 ) {
			if ( tag == 0 )
				throw std::runtime_error( "Unbound Ashmouth leg" );
			fly.legs |= 1u << ( tag - 1 + ( sign == 1 ? 0u : 9u ) );
		} else if ( feature == 2 ) {
			if ( tag != 1 || v.p.y * code <= 0 )
				throw std::runtime_error( "Ashmouth wing crossed hinge" );
			if ( v.p.w == 52 )
				fly.wings |= sign;
			if ( v.p.w == 53 )
				fly.weights |= sign;
		} else if ( feature == 0 && tag ) {
			if ( tag != 1 || v.p.y * code <= 0 )
				throw std::runtime_error( "Ashmouth displaced haltere" );
			fly.segments |= sign;
		} else if ( tag )
			throw std::runtime_error( "Ashmouth unknown link" );
		if ( v.p.w == 51 ) {
			if ( feature != 1 )
				throw std::runtime_error( "Ashmouth detached lens" );
			if ( std::abs( v.p.y ) > .825f )
				fly.eyes |= v.p.y < 0 ? 1u : 2u;
			++fly.facets;
		}
	}
	if ( std::find( read.begin(), read.end(), 0 ) != read.end() )
		throw std::runtime_error( "Ashmouth unused vertex" );
	for ( size_t j = 0; j < all.size(); ++j ) {
		const auto& v = all[j];
		if ( v.parts != 31 || v.pigment != 31 || v.legs != 0x3ffff || v.wings != 3 || v.weights != 3 ||
			 v.segments != 3 || v.eyes != 3 || ( j % seats == 0 && j / seats < 3 && v.facets < 2700 ) )
			throw std::runtime_error( "Ashmouth incomplete anatomy at insect " + std::to_string( j ) );
	}
}
} // namespace carrion
inline void appendAshmouth( Mesh& mesh, const char* path = ashSource ) {
	static_assert( sizeof( Vertex ) == 64 && std::endian::native == std::endian::little );
	std::ifstream in( path, std::ios::binary | std::ios::ate );
	if ( !in )
		throw std::runtime_error( std::string( "Missing Ashmouth flight " ) + path );
	const auto bytes = in.tellg();
	in.seekg( 0 );
	uint32_t h[5]{};
	if ( !in.read( reinterpret_cast<char*>( h ), sizeof( h ) ) || h[0] != 0x31485341u ||
		 h[1] != carrion::companies * carrion::seats )
		throw std::runtime_error( std::string( "Invalid ASH1 source " ) + path );
	const size_t nv = h[2], ni = h[3], start = mesh.vertices.size(), first = mesh.indices.size();
	const auto vertices = nv * sizeof( Vertex ), indices = ni * sizeof( uint32_t );
	if ( !nv || nv > 350000 || !ni || ni % 3 || ni > 1800000 || start + nv > UINT32_MAX ||
		 first + ni > UINT32_MAX || bytes != std::streamoff( sizeof( h ) + vertices + indices ) )
		throw std::runtime_error( std::string( "Ashmouth length mismatch " ) + path );
	try {
		mesh.vertices.resize( start + nv );
		mesh.indices.resize( first + ni );
		auto v = reinterpret_cast<char*>( mesh.vertices.data() + start );
		auto i = reinterpret_cast<char*>( mesh.indices.data() + first );
		if ( !in.read( v, vertices ) || !in.read( i, indices ) )
			throw std::runtime_error( "Truncated Ashmouth mesh" );
		const auto checksum = ::crc32( 0, reinterpret_cast<const Bytef*>( v ), uInt( vertices ) );
		if ( ::crc32( checksum, reinterpret_cast<const Bytef*>( i ), uInt( indices ) ) != h[4] )
			throw std::runtime_error( "Corrupt Ashmouth anatomy" );
		for ( size_t k = first; k < first + ni; ++k ) {
			if ( mesh.indices[k] >= nv )
				throw std::runtime_error( "Ashmouth source index outside mesh" );
			mesh.indices[k] += uint32_t( start );
		}
		carrion::checkSurface( mesh, start, first );
	} catch ( ... ) {
		mesh.indices.resize( first );
		mesh.vertices.resize( start );
		throw;
	}
}
} // namespace orra
