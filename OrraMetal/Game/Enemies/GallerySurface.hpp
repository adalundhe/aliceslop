#pragma once
#include "Game/Enemies/GalleryRig.hpp"
#include <array>
#include <bit>
#include <fstream>
#include <limits>

namespace orra {
namespace fall {
// The radial and ulnar sides of the reaching hand must remain separate
// even when the fingertips and their normals turn through the palm.
inline GallerySite site( const Vertex& v ) {
	const int key = int( v.uv.y );
	const int link = v.uv.z > .5f ? key % 100 : int( v.uv.x );
	if ( key >= 1000 )
		return GalleryHair;
	if ( v.p.w == 33 )
		return link == 12 ? GalleryBracelet : GalleryPearls;
	if ( v.p.w == 35 )
		return link == 6 ? GalleryHair : link <= 10 ? GalleryGlove : GalleryBoot;
	if ( v.p.w == 36 || v.p.w == 37 ) {
		if ( link >= 21 )
			return GalleryTrain;
		if ( link >= 15 )
			return GalleryStocking;
		if ( link >= 11 )
			return GallerySleeveRight;
		if ( link >= 7 )
			return GallerySleeveLeft;
		return GalleryBodice;
	}
	if ( link == 6 )
		return GalleryFace;
	if ( link <= 5 )
		return GalleryChest;
	if ( link <= 10 )
		return GallerySupport;
	if ( link == 11 )
		return GalleryUpper;
	if ( key >= 200 && key < 700 )
		return GallerySite( key / 100 - 2 );
	if ( link == 12 )
		return v.p.z < 238 ? GalleryWrist : GalleryForearm;
	if ( link <= 14 )
		return GalleryPalm;
	if ( link == 19 )
		return GalleryShin;
	if ( link == 20 )
		return GallerySole;
	throw std::runtime_error( "Unbound Balcony region" );
}

// The old Studio web trace crosses isolated finger islands in Fall.orra.
// Below 205 cm the four distal components are disjoint. These oblique
// cuts run in the empty space between them, on both hands. Replace
// only the transferred edge vertices and restore their chain weights.
inline void bindDigit( Vertex& v ) {
	const int tag = int( v.uv.y ) / 100;
	const float h = v.p.z;
	if ( h >= 205.f || ( tag != 4 && tag != 5 ) )
		return;
	const bool ring = tag == 4;
	const float boundary = ( ring ? .85f : 6.f ) + ( ring ? .15f : .26f ) * ( 205.f - h );
	if ( v.p.x >= boundary )
		return;
	const float w = std::clamp( ( 207.4f - h ) / ( ring ? 14.9f : 14.7f ), 0.f, 1.f );
	v.uv.y = float( int( v.uv.y ) - 100 ) + .25f * w;
}
// Duplicate only the two opposite rails shared across the clasp. While
// intact, coincident seam vertices have the same normal and transform.
// Link 12 has no parent blend here, leaving uv.z for the arc identity.
inline void splitBracelet( Mesh& mesh, size_t first ) {
	struct Pair {
		uint32_t from, to;
	};
	std::array<Pair, 14> other{};
	unsigned seams = 0;
	for ( size_t j = first; j < mesh.indices.size(); j += 3 ) {
		if ( mesh.vertices[mesh.indices[j]].uv.w != float( GalleryBracelet ) )
			continue;
		float side = 0;
		for ( int i = 0; i < 3; ++i ) {
			const auto& v = mesh.vertices[mesh.indices[j + i]];
			if ( v.uv.w != float( GalleryBracelet ) || v.uv.x != 12 || v.uv.y != 12 )
				throw std::runtime_error( "Broken Balcony clasp" );
			side += v.p.y + 39.f;
		}
		if ( side <= 0.f )
			continue;
		for ( int i = 0; i < 3; ++i ) {
			auto& index = mesh.indices[j + i];
			if ( std::abs( mesh.vertices[index].p.y + 39.f ) < .001f ) {
				unsigned k = 0;
				while ( k < seams && other[k].from != index )
					++k;
				if ( k == seams ) {
					if ( seams >= other.size() || mesh.vertices.size() >= UINT32_MAX )
						throw std::runtime_error( "Unexpected Balcony clasp topology" );
					other[seams++] = { index, uint32_t( mesh.vertices.size() ) };
					const auto copy = mesh.vertices[index];
					mesh.vertices.push_back( copy );
				}
				index = other[k].to;
			}
			mesh.vertices[index].uv.z = 1.f;
		}
	}
	if ( seams != other.size() )
		throw std::runtime_error( "Incomplete Balcony clasp" );
}
} // namespace fall
inline constexpr auto gallerySource = "Art/Anatomy/Balcony/Fall.orra";
inline void appendGallery( Mesh& mesh, const char* path = gallerySource ) {
	static_assert( sizeof( Vertex ) == 64 && std::endian::native == std::endian::little );
	const auto require = [&]( bool ok, const char* reason ) {
		if ( !ok )
			throw std::runtime_error( std::string( path ) + ": " + reason );
	};
	std::ifstream f( path, std::ios::binary | std::ios::ate );
	require( f.good(), "missing fallen spectator" );
	const auto bytes = f.tellg();
	f.seekg( 0 );
	uint32_t h[3]{};
	require( bool( f.read( reinterpret_cast<char*>( h ), sizeof( h ) ) ) && h[0] == 0x3153534fu,
			 "invalid OSS1" );
	const size_t nv = h[1], ni = h[2], start = mesh.vertices.size(), first = mesh.indices.size();
	require( nv > 0 && nv < 350000 && ni > 0 && ni % 3 == 0 && ni < 1800000 && start + nv <= UINT32_MAX &&
				 bytes == std::streamoff( sizeof( h ) + nv * sizeof( Vertex ) + ni * sizeof( uint32_t ) ),
			 "invalid length" );
	try {
		mesh.vertices.resize( start + nv );
		mesh.indices.resize( first + ni );
		require(
			bool( f.read( reinterpret_cast<char*>( mesh.vertices.data() + start ), nv * sizeof( Vertex ) ) ) &&
				bool(
					f.read( reinterpret_cast<char*>( mesh.indices.data() + first ), ni * sizeof( uint32_t ) ) ),
			"truncated surface" );
		std::vector<unsigned char> referenced( nv );
		uint32_t bound = 0;
		unsigned eyes = 0;
		bool rag = false, toes = false;
		unsigned guides = 0, digits = 0;
		unsigned rims = 0;
		for ( size_t j = 0; j < ni; ++j ) {
			auto& k = mesh.indices[first + j];
			require( k < nv, "invalid draw index" );
			referenced[k] = 1;
			k += uint32_t( start );
			const auto& v = mesh.vertices[k];
			require(
				std::isfinite( simd_dot( v.p, v.p ) + simd_dot( v.n, v.n ) + simd_dot( v.c, v.c ) +
							   simd_dot( v.uv, v.uv ) ) &&
					std::abs( simd_length_squared( v.n.xyz ) - 1.f ) < .00004f && v.n.w > .03f &&
					v.n.w <= 1.f &&
					( v.p.w == 33.f || ( v.p.w >= 35.f && v.p.w <= 40.f && std::floor( v.p.w ) == v.p.w ) ),
				"invalid surface" );
			const auto u = v.uv;
			const float a = std::floor( u.x );
			require( u.y >= 0.f && u.y <= 1012.f, "invalid surface tag" );
			const int key = int( u.y );
			const bool lock = key >= 1000;
			const int part = key % 100;
			const float mask = u.y - float( key );
			const float b = lock ? 6.f : float( part );
			const bool digit = key >= 200 && key < 700;
			const bool eye = key == 106;
			const bool face = key == 706 || key == 806 || key == 906;
			const bool toe = key == 920;
			require( ( key < 30 || digit || eye || face || toe || lock ) && mask <= .25002f,
					 "invalid gallery region" );
			if ( lock ) {
				require( a == 6 && mask == 0.f && v.p.w == 35.f, "invalid hanging lock" );
				guides |= 1u << unsigned( key - 1000 );
			} else if ( digit ) {
				bool left = a == 8 || a == 9 || a == 10;
				bool right = a == 12 || a == 13 || a == 14;
				require( ( left && ( part == 9 || part == 10 ) ) || ( right && ( part == 13 || part == 14 ) ),
						 "digit detached" );
				if ( mask > .12f )
					digits |= 1u << unsigned( key / 100 - 2 + ( left ? 0 : 5 ) );
			} else if ( toe ) {
				require( a == 20, "toe detached" );
				toes |= mask > .12f;
			} else if ( face ) {
				require( a == 6, "lid or lip detached" );
				if ( mask > .052f )
					rims |= 1u << unsigned( key / 100 - 7 );
			} else
				require( mask == 0.f, "invalid weight" );
			require( a >= 0 && a <= 29 && u.x - a <= .25001f && b >= 0 && b <= 29 && b == std::floor( b ) &&
						 u.z >= 0 && u.z <= 1 && u.w == 0,
					 "unbound fall joint" );
			if ( u.z < 1 )
				bound |= 1u << int( a );
			if ( u.z > 0 )
				bound |= 1u << int( b );
			if ( u.y == 106.f ) {
				require( a == 6 && v.p.w == 40.f, "incorrect ocular binding" );
				eyes |= v.p.y < 0 ? 1u : 2u;
			}
			rag |= u.x - a > .12f && ( v.p.w == 36 || v.p.w == 37 );
		}
		require( bound == 0x3fffffffu && eyes == 3 && rag && guides == 8191u && digits == 1023u && rims == 7u &&
					 toes,
				 "incomplete body, eye or fabric binding" );
		uint32_t regions = 0;
		for ( size_t j = 0; j < nv; ++j ) {
			require( referenced[j], "unreferenced Balcony vertex" );
			auto& v = mesh.vertices[start + j];
			fall::bindDigit( v );
			const auto part = fall::site( v );
			v.uv.w = float( part );
			regions |= 1u << part;
		}
		require( regions == ( 1u << GalleryCount ) - 1, "incomplete Balcony anatomy" );
		fall::splitBracelet( mesh, first );
	} catch ( ... ) {
		mesh.indices.resize( first );
		mesh.vertices.resize( start );
		throw;
	}
}
} // namespace orra
