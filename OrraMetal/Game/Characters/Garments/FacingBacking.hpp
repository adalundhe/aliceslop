#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <span>
#include <stdexcept>

namespace orra::tailoring {
// Import-only acceleration over a second cut. Bounding boxes are made
// from that cut's real points, never an assumed cylinder or plane.
struct FacingBacking {
	const Mesh& mesh;
	std::span<const uint32_t> corners;
	struct Block {
		V3 lo, hi;
	};
	static constexpr size_t blockSize = 12 * 3;
	std::vector<Block> blocks;
	FacingBacking( const Mesh& source, std::span<const uint32_t> indices )
		: mesh( source ), corners( indices ) {
		if ( corners.empty() || corners.size() % 3 )
			throw std::invalid_argument( "Missing facing backing" );
		blocks.reserve( ( corners.size() + blockSize - 1 ) / blockSize );
		for ( size_t i = 0; i < corners.size(); ++i ) {
			if ( corners[i] >= mesh.vertices.size() )
				throw std::invalid_argument( "Invalid backing site" );
			V3 p = mesh.vertices[corners[i]].p.xyz;
			if ( i % blockSize == 0 )
				blocks.push_back( { p, p } );
			auto& b = blocks.back();
			b.lo = simd_min( b.lo, p );
			b.hi = simd_max( b.hi, p );
		}
	}
	// Signed clearance to a nearby underlayer, in cm along the measured
	// seam allowance. Negative samples indicate a pierced foundation.
	float clearance( V3 a, V3 b, V3 u, V3 v ) const {
		const float reach = std::max( simd_length( u ), simd_length( v ) );
		const V3 lo = simd_min( a, b ) - reach, hi = simd_max( a, b ) + reach;
		float near = std::numeric_limits<float>::max();
		for ( size_t j = 0; j < blocks.size(); ++j ) {
			if ( simd_any( hi < blocks[j].lo ) || simd_any( lo > blocks[j].hi ) )
				continue;
			auto point = [&]( size_t k ) -> V3 { return mesh.vertices[corners[k]].p.xyz; };
			size_t end = std::min( corners.size(), ( j + 1 ) * blockSize );
			for ( size_t k = j * blockSize; k < end; k += 3 ) {
				V3 p = point( k ), x = point( k + 1 ) - p, y = point( k + 2 ) - p;
				for ( unsigned t = 0; t <= 4; ++t ) {
					float f = .25f * float( t );
					V3 d = u + f * ( v - u ), s = a + f * ( b - a ) - p;
					V3 c = simd_cross( d, y ), q = simd_cross( s, x );
					float scale = simd_dot( c, x );
					if ( std::abs( scale ) < 1.e-9f )
						continue;
					float r = simd_dot( c, s ) / scale, l = simd_dot( q, d ) / scale;
					if ( r < -.00001f || l < -.00001f || r + l > 1.00001f )
						continue;
					float along = simd_dot( q, y ) / scale;
					if ( std::abs( along ) <= 1.f )
						near = std::min( near, along * simd_length( d ) );
				}
			}
		}
		return near;
	}
};
} // namespace orra::tailoring
