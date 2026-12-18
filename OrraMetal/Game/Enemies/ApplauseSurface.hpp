#pragma once
#include "Game/Enemies/Applause.hpp"
#include <bit>
#include <fstream>
#include <stdexcept>

namespace orra::applause {
inline constexpr auto headSource = "Art/Anatomy/Applause/Listener.orra";
inline constexpr auto handSource = "Art/Anatomy/Applause/Hands.orra";

// OSS1 is the evaluated indexed sculpture. The hand positions and
// phalange axes share the same pre-reflection, pre-suspension space.
inline void readSurface( Mesh& into, std::istream& file, const char* path, bool hands ) {
	static_assert( std::endian::native == std::endian::little && sizeof( Vertex ) == 64 );
	file.seekg( 0, std::ios::end );
	auto require = [&]( bool ok, const char* what ) {
		if ( !ok )
			throw std::runtime_error( std::string( path ) + ": " + what );
	};
	require( file.good(), "missing sculpture" );
	const auto length = file.tellg();
	file.seekg( 0 );
	uint32_t header[3]{};
	require( bool( file.read( reinterpret_cast<char*>( header ), sizeof( header ) ) ) &&
				 header[0] == 0x3153534fu,
			 "invalid OSS1 header" );
	const size_t nv = header[1], ni = header[2];
	require( nv > 0 && nv <= 600000 && ni > 0 && ni % 3 == 0 && ni <= 3600000 &&
				 length == std::streamoff( 12 + nv * sizeof( Vertex ) + ni * 4 ),
			 "incorrect surface length" );
	const size_t vertex = into.vertices.size(), start = into.indices.size();
	require( vertex + nv <= UINT32_MAX, "mesh too large" );
	into.vertices.resize( vertex + nv );
	into.indices.resize( start + ni );
	try {
		require( bool( file.read( reinterpret_cast<char*>( into.vertices.data() + vertex ),
								  std::streamsize( nv * sizeof( Vertex ) ) ) ) &&
					 bool( file.read( reinterpret_cast<char*>( into.indices.data() + start ),
									  std::streamsize( ni * 4 ) ) ),
				 "truncated sculpture" );
		const simd_quatf q[] = { orient( suspension( 0 ) ), orient( suspension( 1 ) ) };
		for ( size_t i = vertex; i < vertex + nv; i++ ) {
			auto& v = into.vertices[i];
			require( std::isfinite( simd_dot( v.p, v.p ) + simd_dot( v.n, v.n ) + simd_dot( v.c, v.c ) +
									simd_dot( v.uv, v.uv ) ) &&
						 std::abs( simd_length_squared( v.n.xyz ) - 1 ) < .00003f && v.n.w > .03f &&
						 v.n.w <= 1 && ( v.p.w == 35 || v.p.w == 38 || v.p.w == 39 || v.p.w == 40 ),
					 "invalid material or normal" );
			if ( hands ) {
				require( v.uv.w == 1 || v.uv.w == 2, "missing palm joint" );
				const int n = int( v.uv.w ) - 1;
				require( v.uv.x >= 0 && v.uv.x <= 3 && v.uv.y >= 200 + 5 * n && v.uv.y <= 204 + 5 * n,
						 "invalid finger binding" );
				const bool cord = v.uv.z >= 344.f && v.uv.z <= 345.f;
				if ( v.uv.z == 352.f || v.uv.z == 353.f ) {
					require( v.p.w == 39 && v.uv.x >= 1 && v.c.w == 0 && v.n.w > .58f, "Invalid nail margin" );
				} else if ( v.uv.z == 336.f || cord || carpalBundle( v.uv.z ) ||
							( v.uv.z >= -1.f && v.uv.z <= 0.f ) ) {
					// Static skin uses the sign for the wet basin and exposed
					// cortex. Every active fold retains its packed normal.
					const bool bed = v.uv.z <= 0.f && v.p.w == 39 && v.uv.x == 0.f;
					require( v.uv.z >= 0.f || bed, "Marrow on articulated skin" );
					if ( carpalBundle( v.uv.z ) )
						require( v.p.w == 40 && v.uv.x == 0 && v.uv.y == std::floor( v.uv.y ) && v.c.w >= 0 &&
									 v.c.w <= 1,
								 "invalid carpal structure" );
					else
						require( bed ? std::abs( v.c.w ) <= 1.f : v.c.w == 0.f, "invalid hand layer mask" );
					if ( v.uv.z == 336.f )
						require( n == 1 && v.p.w == 40, "displaced tendon" );
					if ( cord )
						require( n == 0 && v.p.w == 38 && v.uv.x == 0 && v.uv.y == std::floor( v.uv.y ),
								 "invalid linen bridge" );
				} else {
					require( v.uv.z > 4.f && v.uv.z < 324.f, "bad crease index" );
					const int k = int( v.uv.z * .125f + .5f ) - 1;
					require( ( ( k >= 30 && k % 2 == n ) || ( k < 30 && k / 15 == n ) ) &&
								 std::abs( v.uv.z - 8.f * ( k + 1 ) ) < 3.9f && v.p.w == 39 && v.c.w >= 0 &&
								 v.c.w <= 4194303.f && v.c.w == std::floor( v.c.w ),
							 "bad skin fold" );
				}
				v.p.xyz = placed( n, v.p.xyz );
				v.n.xyz = simd_act( q[n], v.n.xyz * V3{ 1, side( n ), 1 } );
			} else
				require(
					v.uv.w == 3 &&
						( v.uv.y == 300 || ( v.uv.y >= 360 && v.uv.y <= 365 && v.uv.z == 0 ) ||
						  ( v.uv.y == 370 && v.p.w == 40 && v.uv.x >= 0 && v.uv.x <= 1 && v.uv.z >= 0 &&
							v.uv.z <= 1.2f ) ||
						  ( v.uv.y == 350 && v.uv.x >= 0 && v.uv.x <= 1 && std::abs( v.uv.z ) <= 1.001f ) ||
						  ( v.uv.y >= 320 && v.uv.y <= 321 ) || ( v.uv.y >= 330 && v.uv.y <= 331 ) ||
						  ( v.uv.y >= 340 && v.uv.y <= 341 ) ),
					"invalid facial binding" );
		}
		uint64_t folds = 0;
		unsigned repairs = 0, margins = 0, seats = 0, spans = 0;
		unsigned cuticles = 0, flaps = 0, roots = 0, tips = 0, tendonRays = 0;
		unsigned digits = 0, nails = 0, orbits = 0, valve = 0, skull = 0, marrow = 0;
		for ( size_t i = start; i < start + ni; i += 3 ) {
			auto* idx = into.indices.data() + i;
			float group = 0;
			for ( int j = 0; j < 3; j++ ) {
				require( idx[j] < nv, "index outside sculpture" );
				idx[j] += uint32_t( vertex );
				const auto& v = into.vertices[idx[j]];
				require( !j || group == v.uv.w, "triangle crosses joint islands" );
				group = v.uv.w;
				if ( hands ) {
					if ( v.uv.z < -.32f )
						marrow |= 1u << unsigned( group - 1 );
					if ( v.uv.z <= 0.f && v.p.w == 39 && std::abs( v.c.w ) > .73f )
						margins |= 1u << ( unsigned( group - 1 ) * 2 + unsigned( v.c.w > 0.f ) );
					if ( v.uv.z == 352.f || v.uv.z == 353.f ) {
						const unsigned finger = unsigned( v.uv.y - 200 );
						( v.uv.z == 352.f ? cuticles : flaps ) |= 1u << finger;
					} else if ( v.uv.z == 336.f )
						repairs |= 1;
					else if ( carpalBundle( v.uv.z ) ) {
						const unsigned layer = v.uv.z == 348.f ? 0u : unsigned( v.uv.z - 355 );
						const auto bit = 1u << ( 5u * unsigned( group - 1 ) + layer );
						if ( v.c.w == 0.f )
							roots |= bit;
						if ( v.c.w == 1.f )
							tips |= bit;
						if ( v.uv.z == 356.f && v.c.w == 1.f )
							tendonRays |= 1u << unsigned( v.uv.y - 200 );
					} else if ( v.uv.z >= 344.f && v.uv.z <= 345.f ) {
						repairs |= 2u;
						const unsigned bit = 1u << unsigned( v.uv.y - 200.f );
						if ( v.uv.z == 344.f )
							seats |= bit;
						if ( v.uv.z == 345.f )
							spans |= bit;
					} else if ( v.uv.z > 0 &&
								std::abs( v.uv.z - 8.f * float( int( v.uv.z * .125f + .5f ) ) ) > .001f )
						folds |= uint64_t( 1 ) << unsigned( int( v.uv.z * .125f + .5f ) - 1 );
					if ( v.p.w == 35 && v.uv.x == 0.f )
						repairs |= 16u << unsigned( group - 1 );
				}
				if ( hands && v.uv.x == 3 ) {
					const auto bit = 1u << unsigned( v.uv.y - 200 );
					if ( v.p.w == 39 )
						digits |= bit;
					if ( v.p.w == 35 )
						nails |= bit;
				}
				if ( !hands && v.p.w == 40 && v.uv.y >= 320 && v.uv.y <= 321 )
					orbits |= v.p.y < 0 ? 1u : 2u;
				if ( !hands && v.uv.y >= 360.f && v.uv.y <= 365.f )
					skull |= 1u << unsigned( v.uv.y - 360.f );
				if ( !hands && v.uv.y == 370 && v.uv.z > .6f )
					skull |= 64;
				if ( !hands && v.uv.y == 350 ) {
					if ( v.uv.x > .87f )
						valve |= 1;
					if ( v.uv.z < -.22f )
						valve |= 2;
					if ( v.uv.z > .6f )
						valve |= 4;
				}
			}
			if ( hands && group == 1 )
				std::swap( idx[1], idx[2] );
		}
		require( hands ? ( digits == 1023 && nails == 1023 && cuticles == 1023 && std::popcount( flaps ) >= 5 &&
						   folds == ( uint64_t( 1 ) << 40 ) - 1 && margins == 15 && marrow == 3 &&
						   roots == 1023 && tips == 1023 && tendonRays == 1023 && seats == 31 && spans == 31 &&
						   ( repairs & 3 ) == 3 )
					   : orbits == 2 && valve == 7 && skull == 127,
				 "unbound terminal surfaces" );
	} catch ( ... ) {
		into.vertices.resize( vertex );
		into.indices.resize( start );
		throw;
	}
}
inline void appendSurface( Mesh& into, const char* path, bool hands ) {
	std::ifstream file( path, std::ios::binary );
	readSurface( into, file, path, hands );
}
} // namespace orra::applause
