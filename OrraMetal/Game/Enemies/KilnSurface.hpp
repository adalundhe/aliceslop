#pragma once
#include "Game/Enemies/KilnDrive.hpp"
#include <bitset>
#include <cstring>
#include <fstream>
#include <span>
#include <zlib.h>

namespace orra::kiln {
constexpr auto source = "Art/Anatomy/KilnMaw/Hound.orra";
constexpr size_t maxVertices = 110000, maxIndices = 558000;
inline int region( int i ) {
	if ( i == 46 )
		return 1;
	if ( ( i >= 3 && i <= 6 ) || i >= 42 )
		return 4;
	if ( ( i >= 8 && i < 24 ) || ( i >= 30 && i < 38 ) )
		return 2;
	return ( i >= 24 && i < 30 ) ? 3 : 1;
}
// OKH1's tooth lofts have nine rings, fifteen sides and two hard end caps.
// Split along an existing ring. The worn edge on the root stays in place
// when the distal shell separates. Duplicate the ring and seal the stump
// with its own rough, flat-shaded porcelain facets, never an open clip.
namespace porcelain {
constexpr unsigned count = 12, sides = 15, rings = 9;
constexpr unsigned loft = sides * ( rings + 2 ) + 2;
constexpr unsigned added = count * sides * 4, newIndices = count * sides * 3;
inline void split( Mesh& mesh, size_t begin, size_t start ) {
	const auto original = mesh.vertices.size();
	const auto last = mesh.indices.size();
	mesh.vertices.reserve( original + added );
	mesh.indices.reserve( last + newIndices );
	auto check = []( bool ok ) {
		if ( !ok )
			throw std::runtime_error( "Malformed Kiln Maw porcelain loft" );
	};
	unsigned n = 0;
	std::array<uint32_t, count> roots{}, rims{}, duplicates{};
	for ( size_t j = begin; j < original; ++j ) {
		auto& tooth = mesh.vertices[j];
		if ( tooth.uv.x != 9 )
			continue;
		check( n < count && j + loft <= original );
		const auto link = tooth.uv.z;
		check( link == ( n < 7 ? 4 : 5 ) );
		// Individual casting faults. The long canine leaves a shorter,
		// deeper stump than its neighbours.
		constexpr unsigned planes[count] = { 4, 5, 4, 5, 5, 4, 5, 5, 4, 4, 5, 4 };
		const unsigned rim = sides * planes[n];
		const float tag = 5.f + 3.f * float( n );
		for ( unsigned k = 0; k < loft; ++k ) {
			auto& vertex = mesh.vertices[j + k];
			check( vertex.uv.x == 9 && vertex.uv.z == link );
			const bool tip = k == sides * rings - 1;
			check( ( vertex.uv.y == 1.f ) == tip );
			const bool distant = ( k >= rim + sides && k < sides * rings ) || k >= ( rings + 1 ) * sides + 1;
			vertex.uv.w = tag + float( distant );
		}
		roots[n] = uint32_t( j );
		rims[n] = uint32_t( j ) + rim;
		duplicates[n] = uint32_t( mesh.vertices.size() );
		V3 centre{};
		for ( unsigned k = 0; k < sides; ++k ) {
			auto vertex = mesh.vertices[j + rim + k];
			vertex.uv.w = tag + 1;
			mesh.vertices.push_back( vertex );
			centre += vertex.p.xyz;
		}
		centre /= float( sides );
		// A shallow oblique dish exposes a dark mineral core. No tangents
		// cross this hard edge. The fragments use the common chip event.
		centre += .086f * ( mesh.vertices[j + rim + ( 7 * n ) % sides].p.xyz - centre );
		centre.z += link == 4 ? .31f : -.26f;
		for ( unsigned k = 0; k < sides; ++k ) {
			auto a = mesh.vertices[j + rim + k];
			auto b = mesh.vertices[j + rim + ( k + 1 ) % sides];
			auto c = b;
			c.p.xyz = centre;
			const auto normal = simd_normalize( simd_cross( b.p.xyz - a.p.xyz, centre - a.p.xyz ) );
			check( normal.z * ( link == 4 ? -1 : 1 ) > .2f );
			for ( auto v : { a, b, c } ) {
				v.n = simd_make_float4( normal, .798f );
				v.uv.w = tag + 2;
				v.uv.y = .103f;
				v.c.xyz = simd_all( v.p.xyz == centre ) ? V3{ .186f, .112f, .082f } : V3{ .579f, .514f, .399f };
				mesh.indices.push_back( uint32_t( mesh.vertices.size() ) - uint32_t( begin ) );
				mesh.vertices.push_back( v );
			}
		}
		++n;
		j += loft - 1;
	}
	check( n == count );
	// Original indices are still relative to this import. Only triangles
	// on the tip side can use the duplicate edge.
	for ( size_t j = start; j < last; j += 3 ) {
		const auto& a = mesh.vertices[begin + mesh.indices[j]];
		if ( a.uv.x != 9 )
			continue;
		const unsigned slot = unsigned( kilnSite( a.uv ) );
		bool distal = false;
		for ( size_t k = j; k < j + 3; ++k ) {
			const auto q = begin + mesh.indices[k];
			check( q >= roots[slot] && q < roots[slot] + loft );
			distal |= kilnSlice( mesh.vertices[q].uv ) == 1;
		}
		if ( !distal )
			continue;
		for ( size_t k = j; k < j + 3; ++k ) {
			const auto q = begin + mesh.indices[k];
			if ( q >= rims[slot] && q < rims[slot] + sides )
				mesh.indices[k] += duplicates[slot] - rims[slot];
		}
	}
}
} // namespace porcelain

inline void validate( std::span<const Vertex> vertices, std::span<const uint32_t> indices, bool split = true ) {
	auto check = []( bool valid, const char* reason ) {
		if ( !valid )
			throw std::runtime_error( std::string( "Kiln Maw " ) + reason );
	};
	check( !vertices.empty() && vertices.size() <= maxVertices && !indices.empty() &&
			   indices.size() <= maxIndices && indices.size() % 3 == 0,
		   "invalid counts" );
	std::bitset<charts> bodies;
	std::bitset<15> optics;
	std::bitset<4> shoes;
	std::vector<uint8_t> indexed( vertices.size() );
	constexpr int slots[] = { 32, 32, 33, 33, 33, 33, 33, 35, 35, 35, 34, 34, 33, 32, 32 };
	const auto rest = joints( {}, 0 );
	V3 lower{ 1.e5f, 1.e5f, 1.e5f }, upper = -lower;
	int teeth = 0;
	std::bitset<36> slices;
	for ( size_t i = 0; i < indices.size(); i += 3 ) {
		const auto a = indices[i], b = indices[i + 1], c = indices[i + 2];
		check( a < vertices.size() && b < vertices.size() && c < vertices.size(), "index out of range" );
		indexed[a] = indexed[b] = indexed[c] = 1;
		const auto& u = vertices[a];
		const auto& v = vertices[b];
		const auto& w = vertices[c];
		check( u.uv.x == v.uv.x && u.uv.x == w.uv.x && u.uv.z == v.uv.z && u.uv.z == w.uv.z &&
				   u.uv.w == v.uv.w && u.uv.w == w.uv.w,
			   "mixed finish or chart" );
		const auto n = simd_cross( v.p.xyz - u.p.xyz, w.p.xyz - u.p.xyz );
		check( simd_dot( n, u.n.xyz + v.n.xyz + w.n.xyz ) > 0, "degenerate or inverted triangle" );
	}
	for ( size_t i = 0; i < vertices.size(); i++ ) {
		const auto& a = vertices[i];
		auto p = a.p, n = a.n, c = a.c, uv = a.uv;
		check( indexed[i] &&
				   std::isfinite( simd_length_squared( p ) + simd_length_squared( n ) +
								  simd_length_squared( c ) + simd_length_squared( uv ) ) &&
				   std::abs( simd_length_squared( n.xyz ) - 1 ) < .00006f && n.w > .15f && n.w < 1.f &&
				   simd_length_squared( p.xyz ) < 125.f * 125.f && simd_all( c.xyz >= 0.f ) &&
				   simd_all( c.xyz <= 1.f ) && uv.x >= 0 && uv.x <= 14 && uv.x == floorf( uv.x ) && uv.y >= 0 &&
				   uv.y <= 1 && uv.z >= 0 && uv.z < charts && uv.z == floorf( uv.z ),
			   "detached or invalid vertex" );
		const int link = int( uv.z ), category = int( uv.x );
		const bool loft = split && category == 9;
		if ( loft ) {
			check( uv.w >= 5 && uv.w < 41 && uv.w == floorf( uv.w ) && link == ( kilnSite( uv ) < 7 ? 4 : 5 ),
				   "invalid crown" );
			slices.set( int( uv.w ) - 5 );
		}
		check( p.w == slots[category] && ( loft || uv.w == float( region( link ) ) ) &&
				   ( p.w == 34.f ? ( c.w > 0.f && c.w <= 2.f ) : c.w == 0.f ),
			   "unbound material" );
		bodies.set( link );
		optics.set( category );
		if ( uv.y == 0 ) {
			check( link >= 11 && link <= 23 && link % 4 == 3 && category == 1 && std::abs( p.z + shoe ) < .001f,
				   "unsupported sole" );
			shoes.set( ( link - 11 ) / 4 );
		}
		if ( uv.y == 1 ) {
			check( ( link == 4 || link == 5 ) && category == 9, "misplaced tooth" );
			++teeth;
		}
		auto mounted = kilnPoint( p.xyz, uv, rest, false );
		upper = simd_max( upper, mounted );
		lower = simd_min( lower, mounted );
	}
	check( bodies.all() && optics.all() && shoes.all() && teeth == 12 && ( !split || slices.all() ),
		   "missing actuator, coating, paw or tooth" );
	check( simd_distance( lower, V3{ -106.17056f, -114.1422f, 0 } ) < .08f &&
			   simd_distance( upper, V3{ 134.79277f, 83.52495f, 140.43608f } ) < .08f,
		   "changed resting mounts" );
}

inline void append( Mesh& mesh, const char* path = source ) {
	static_assert( std::endian::native == std::endian::little && sizeof( Vertex ) == 64 );
	auto require = [path]( bool ok, const char* why ) {
		if ( !ok )
			throw std::runtime_error( std::string( path ) + " " + why );
	};
	std::ifstream input( path, std::ios::binary | std::ios::ate );
	require( input.good(), "missing Kiln Maw" );
	const auto end = input.tellg();
	input.seekg( 0 );
	uint32_t header[5]{};
	require( bool( input.read( reinterpret_cast<char*>( header ), sizeof( header ) ) ) &&
				 header[0] == 0x31484b4fu,
			 "bad OKH1 signature" );
	const size_t nv = header[1], ni = header[2], packed = header[4];
	require( nv && nv <= maxVertices && ni && ni <= maxIndices && ni % 3 == 0 &&
				 mesh.vertices.size() + nv + porcelain::added <= UINT32_MAX &&
				 mesh.indices.size() + ni + porcelain::newIndices <= UINT32_MAX && packed > 0 &&
				 packed <= 12u * 1024u * 1024u && end == std::streamoff( sizeof( header ) + packed ),
			 "bad OKH1 extent" );
	std::vector<uint8_t> data( packed );
	require( bool( input.read( reinterpret_cast<char*>( data.data() ), packed ) ), "short OKH1 body" );
	const size_t vbytes = nv * sizeof( Vertex ), ibytes = ni * sizeof( uint32_t );
	std::vector<uint8_t> decoded( vbytes + ibytes );
	uLongf raw = decoded.size();
	uLong length = packed;
	require( uncompress2( decoded.data(), &raw, data.data(), &length ) == Z_OK && raw == decoded.size() &&
				 length == packed && crc32( 0, decoded.data(), uInt( raw ) ) == header[3],
			 "corrupt OKH1 data" );
	const auto begin = mesh.vertices.size(), firstIndex = mesh.indices.size();
	try {
		mesh.vertices.resize( begin + nv );
		mesh.indices.resize( firstIndex + ni );
		Vertex* vertices = mesh.vertices.data() + begin;
		auto* indices = mesh.indices.data() + firstIndex;
		std::memcpy( vertices, decoded.data(), vbytes );
		std::memcpy( indices, decoded.data() + vbytes, ibytes );
		validate( { vertices, nv }, { indices, ni }, false );
		porcelain::split( mesh, begin, firstIndex );
		validate( std::span<const Vertex>( mesh.vertices ).subspan( begin ),
				  std::span<const uint32_t>( mesh.indices ).subspan( firstIndex ) );
		for ( size_t i = firstIndex; i < mesh.indices.size(); ++i )
			mesh.indices[i] += uint32_t( begin );
	} catch ( ... ) {
		mesh.vertices.resize( begin );
		mesh.indices.resize( firstIndex );
		throw;
	}
}
} // namespace orra::kiln
