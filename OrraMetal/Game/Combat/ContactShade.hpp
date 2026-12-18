#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace orra {
// A short-range diffuse accessibility bake in centimetres. The jointed
// upper face and mandible can meet, the detached hands must never stain
// the head. Moving shadows still come from the current pose in Metal.
class ContactShade {
public:
	// Construct from actual indexed triangles, with a separate local
	// volume for each island which can leave the body during an attack.
	static void bake( Mesh& m, size_t start, int island = 0 ) {
		auto accepts = [&]( const Vertex& v ) {
			if ( !island )
				return true;
			const int group = int( v.uv.w );
			return island == 3 ? group == 3 || group == 4 : group == island;
		};
		V3 lo{ 1.e6f, 1.e6f, 1.e6f }, hi = -lo;
		for ( size_t k = start; k < m.indices.size(); k += 3 ) {
			const auto& v = m.vertices.at( m.indices[k] );
			if ( !accepts( v ) )
				continue;
			for ( int j = 0; j < 3; ++j ) {
				const V3 p = m.vertices.at( m.indices[k + j] ).p.xyz;
				if ( !std::isfinite( simd_length_squared( p ) ) )
					throw std::runtime_error( "Non-finite surface in local shadow bake" );
				lo = simd_min( lo, p );
				hi = simd_max( hi, p );
			}
		}
		const float size = simd_reduce_max( hi - lo );
		if ( !( size > 0 && size < 2000 ) )
			throw std::runtime_error( "Invalid or empty shadow island" );
		const float scale = std::max( .82f, size / 213.f );
		const V3 origin = lo - 16.f * scale;
		const auto voxel = [&]( V3 p ) { return ( p - origin ) / scale; };
		ContactShade volume( voxel( hi ) + 17.f );
		for ( size_t k = start; k < m.indices.size(); k += 3 ) {
			const auto& v = m.vertices[m.indices[k]];
			if ( !accepts( v ) )
				continue;
			const V3 a = voxel( v.p.xyz ), b = voxel( m.vertices[m.indices[k + 1]].p.xyz ),
					 c = voxel( m.vertices[m.indices[k + 2]].p.xyz );
			const float span = std::max( simd_distance( a, b ), simd_distance( a, c ) );
			const int pieces = std::max( 1, int( ceilf( span * 1.29f ) ) );
			for ( int i = 0; i <= pieces; ++i ) {
				float w = float( i ) / float( pieces );
				const V3 x = a + ( b - a ) * w, y = a + ( c - a ) * w;
				const int steps = int( ceilf( simd_distance( x, y ) * 1.29f ) );
				volume.mark( x );
				for ( int j = 1; j <= steps; ++j )
					volume.mark( x + ( y - x ) * ( float( j ) / steps ) );
			}
		}
		// Use world-fixed directions to avoid discontinuities at tangent
		// poles. Cover the near and middle distances with separate probes.
		constexpr std::array<V3, 12> rays{ { { 0, .526f, .851f },
											 { 0, .526f, -.851f },
											 { 0, -.526f, .851f },
											 { 0, -.526f, -.851f },
											 { .526f, .851f, 0 },
											 { .526f, -.851f, 0 },
											 { -.526f, .851f, 0 },
											 { -.526f, -.851f, 0 },
											 { .851f, 0, .526f },
											 { .851f, 0, -.526f },
											 { -.851f, 0, .526f },
											 { -.851f, 0, -.526f } } };
		std::vector<unsigned char> visited( m.vertices.size() );
		for ( size_t k = start; k < m.indices.size(); ++k ) {
			const auto id = m.indices[k];
			auto& v = m.vertices[id];
			if ( !accepts( v ) || visited[id] )
				continue;
			visited[id] = 1;
			const V3 p = voxel( v.p.xyz );
			const V3 n = v.n.xyz;
			const float norm = simd_length_squared( n );
			if ( !std::isfinite( norm ) || norm < .96f || norm > 1.04f )
				throw std::runtime_error( "Invalid normal in local shadow bake at vertex " +
										  std::to_string( id ) );
			float occupied = 0, mask = 0;
			for ( V3 d : rays ) {
				const float facing = simd_dot( n, d );
				if ( facing <= .03f )
					continue;
				const V3 base = p + n * .91f;
				const float close = volume.probe( base + d * 1.39f );
				const float near = volume.probe( base + d * 2.59f );
				const float far = volume.probe( base + d * 4.16f );
				const float depth = volume.probe( base + d * 6.82f );
				const float wide = volume.probe( base + d * 10.4f );
				const float trans = ( 1.f - .88f * close ) * ( 1.f - .79f * near ) * ( 1.f - .68f * far ) *
									( 1.f - .53f * depth ) * ( 1.f - .39f * wide );
				occupied += facing * ( 1 - trans );
				mask += facing;
			}
			const float occlusion = std::clamp( occupied / std::max( .001f, mask ), 0.f, 1.f );
			const float amount = v.p.w == 34 ? .22f : v.p.w == 40 ? .93f : 1.f;
			// Cooler shadows in recesses. Leave a little warm transport
			// in skin and keep the specular channel independent.
			const V3 density =
				v.p.w == 39 || v.p.w == 40 ? V3{ 1.22f, 1.64f, 1.45f } : V3{ 1.67f, 1.68f, 1.51f };
			const V3 f = -amount * occlusion * density;
			v.c.xyz *= V3{ expf( f.x ), expf( f.y ), expf( f.z ) };
		}
	}

private:
	const int row, plane;
	std::vector<unsigned char> cells;
	explicit ContactShade( V3 size )
		: row( int( ceilf( size.x ) ) ), plane( row * int( ceilf( size.y ) ) ),
		  cells( plane * int( ceilf( size.z ) ), 0 ) {}
	void mark( V3 p ) { cells[int( p.x + .5f ) + row * int( p.y + .5f ) + plane * int( p.z + .5f )] = 1; }
	float probe( V3 p ) const {
		int x = int( p.x ), y = int( p.y ), z = int( p.z );
		const float dx = p.x - x, dy = p.y - y, dz = p.z - z;
		const auto* start = cells.data() + x + y * row + z * plane;
		auto corner = [&]( int j ) { return ( 1 - dx ) * start[j] + dx * start[j + 1]; };
		auto floor = [&]( int j ) { return ( 1 - dy ) * corner( j ) + dy * corner( j + row ); };
		return ( 1 - dz ) * floor( 0 ) + dz * floor( plane );
	}
};
} // namespace orra
