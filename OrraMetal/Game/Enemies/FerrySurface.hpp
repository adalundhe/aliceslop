#pragma once
#include "Game/Enemies/FerryRig.hpp"
#include <fstream>

namespace orra {
inline constexpr auto ferrySource = "Art/Anatomy/Ferry/Crossing.orra";
inline void appendFerry( Mesh& mesh, const char* path = ferrySource ) {
	static_assert( std::endian::native == std::endian::little && sizeof( Vertex ) == 64 );
	auto require = [&]( bool ok, const char* reason ) {
		if ( !ok )
			throw std::runtime_error( std::string( path ) + ": " + reason );
	};
	std::ifstream src( path, std::ios::binary | std::ios::ate );
	require( src.good(), "missing underworld ferry" );
	const auto bytes = src.tellg();
	src.seekg( 0 );
	uint32_t header[3]{};
	require( bool( src.read( reinterpret_cast<char*>( header ), sizeof( header ) ) ) &&
				 header[0] == 0x3153534fu,
			 "invalid OSS1 source" );
	const size_t nv = header[1], ni = header[2], base = mesh.vertices.size(), start = mesh.indices.size();
	require( nv > 0 && nv <= 350000 && ni > 0 && ni <= 1800000 && ni % 3 == 0 && base + nv <= UINT32_MAX &&
				 bytes == std::streamoff( 12 + nv * sizeof( Vertex ) + ni * 4 ),
			 "invalid ferry length" );
	try {
		mesh.vertices.resize( base + nv );
		mesh.indices.resize( start + ni );
		require(
			bool( src.read( reinterpret_cast<char*>( mesh.vertices.data() + base ), nv * sizeof( Vertex ) ) ) &&
				bool( src.read( reinterpret_cast<char*>( mesh.indices.data() + start ), ni * 4 ) ),
			"truncated skiff" );
		for ( size_t i = base; i < base + nv; ++i ) {
			const auto& v = mesh.vertices[i];
			const auto u = v.uv;
			require( std::isfinite( simd_length_squared( v.p ) + simd_length_squared( v.c ) +
									simd_length_squared( v.n ) + simd_length_squared( u ) ) &&
						 std::abs( simd_length_squared( v.n.xyz ) - 1.f ) < .00005f && v.n.w > .03f &&
						 v.n.w <= 1 && v.p.w == std::floor( v.p.w ) &&
						 ( v.p.w == 33 || ( v.p.w >= 35 && v.p.w <= 46 ) ),
					 "non-finite or unclassified surface" );
			require( u.w == std::floor( u.w ) && u.w >= 0 && u.w <= 5, "unknown ferry workpiece" );
			if ( u.w == 0 || u.w == 5 ) {
				const bool digit = u.w == 5;
				const bool seat = digit ? u.x >= 19 && u.x <= 22 && std::abs( u.y ) < 2.4f &&
											  std::abs( v.p.z - 5.22f - u.y ) < .001f && u.z <= 15
										: u.y == std::floor( u.y ) && u.y >= 0 && u.y < 30 && u.z <= 1;
				require( u.x == std::floor( u.x ) && u.x >= 0 && u.x < 30 && u.z >= 0 && seat,
						 "invalid ferry attachment" );
				require( v.p.w != 42 && v.p.w != 43 && ( v.p.w != 45 || ( u.x == 27 && u.y == 27 ) ),
						 "unattached water or token" );
			} else {
				require( v.p.w == 42 || v.p.w == 43, "unexpected submerged material" );
				if ( u.w <= 2 )
					require( u.x == v.p.y && u.y == v.p.z && std::abs( u.x ) < 150 && std::abs( u.y ) < 340,
							 "invalid wave chart" );
			}
		}
		uint32_t joints = 0, roles = 0;
		bool obol = false;
		std::array<bool, quay::surfaceBands + 1> rim{};
		for ( size_t i = start; i < start + ni; ++i ) {
			auto& k = mesh.indices[i];
			require( k < nv, "invalid ferry index" );
			k += uint32_t( base );
			const auto& v = mesh.vertices[k];
			const auto u = v.uv;
			roles |= 1u << int( u.w );
			if ( u.w == 0 || u.w == 5 ) {
				if ( u.z < 1 || u.w == 5 )
					joints |= 1u << int( u.x );
				if ( u.z > 0 && u.w == 0 )
					joints |= 1u << int( u.y );
				obol |= v.p.w == 45;
			}
			if ( u.w == 1 && v.p.w == 42 && v.p.z == 143 && v.p.x == 0 ) {
				require( u.z == 0.f && v.n.x > .87f, "inward-facing or unclassified breaker" );
				const int site = int( std::round( ( v.p.y / 216.f + .5f ) * quay::surfaceBands ) );
				if ( site >= 0 && site <= quay::surfaceBands &&
					 simd_distance( v.p.xyz, quay::surfaceMark( site ) ) < .001f )
					rim[site] = true;
			}
		}
		require( joints == 0x3fffffffu && roles == 63u && obol &&
					 std::all_of( rim.begin(), rim.end(), []( bool ok ) { return ok; } ),
				 "incomplete ferry binding, token or wave" );
	} catch ( ... ) {
		mesh.vertices.resize( base );
		mesh.indices.resize( start );
		throw;
	}
}
} // namespace orra
