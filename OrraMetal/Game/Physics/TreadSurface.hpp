#pragma once
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Core/Scene.hpp"
#include "Resources/Generated/TreadResponse.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <vector>

namespace orra::physics::tread {
using Response = resources::TreadResponse::Data;
using Profile = Resource<Response>;
struct Panel {
	std::vector<V4> points; // Foot space cm, .w = horizontal quadrature area in m².
	V3 low{}, high{};
	uint32_t faces{};
	double areaM2() const {
		double sum = 0;
		for ( auto p : points )
			sum += p.w;
		return sum;
	}
};
struct Pair {
	std::array<Panel, 2> sole;
};
// Compute the single-valued lower envelope, even if interior linings,
// stitched bands and the outer leather overlap in XY. Never use vertex order
// as identity. Calls are confined to publishing the actual evaluated mesh.
inline std::shared_ptr<const Pair> fit( const Mesh& mesh, std::array<unsigned, 2> part, const Response& d ) {
	if ( !part[0] || !part[1] || part[0] == part[1] || mesh.indices.size() % 3 ||
		 !( d.stepCm >= .02f && d.stepCm <= 1 && d.cutCm > 0 && d.cutCm < 8 ) )
		throw std::invalid_argument( "Invalid contact sampling domain" );
	using Key = std::pair<int, int>;
	std::array<std::map<Key, float>, 2> samples;
	auto out = std::make_shared<Pair>();
	const double step = d.stepCm;
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const auto& a = mesh.vertices.at( mesh.indices[i] );
		const auto& b = mesh.vertices.at( mesh.indices[i + 1] );
		const auto& c = mesh.vertices.at( mesh.indices[i + 2] );
		const int side = a.uv.w == float( part[0] ) ? 0 : a.uv.w == float( part[1] ) ? 1 : -1;
		if ( side < 0 )
			continue;
		const V3 p = a.p.xyz, q = b.p.xyz, r = c.p.xyz;
		if ( !std::isfinite( simd_reduce_add( p + q + r ) ) || b.uv.w != a.uv.w || c.uv.w != a.uv.w )
			throw std::domain_error( "Invalid sole face" );
		const auto lo = simd_min( p, simd_min( q, r ) ), hi = simd_max( p, simd_max( q, r ) );
		if ( lo.z >= d.cutCm )
			continue;
		// Rigid chart interval. A future flexing tread needs deformed
		// barycentric witnesses instead of this single link.
		if ( a.uv.z >= 0 || b.uv.z >= 0 || c.uv.z >= 0 || hi.z > 8.f || lo.z < -10.f ||
			 simd_reduce_max( simd_max( simd_abs( lo ), simd_abs( hi ) ) ) > 500.f ||
			 simd_reduce_max( hi.xy - lo.xy ) > 100.f )
			throw std::domain_error( "Unsupported moving or unbounded sole" );
		const double ux = double( q.x ) - p.x, uy = double( q.y ) - p.y, uz = double( q.z ) - p.z;
		const double vx = double( r.x ) - p.x, vy = double( r.y ) - p.y, vz = double( r.z ) - p.z;
		const double det = ux * vy - vx * uy;
		if ( std::abs( det ) < 1.e-10 )
			continue;
		++out->sole[side].faces;
		auto& map = samples[side];
		const int maxX = int( std::ceil( hi.x / step ) ), maxY = int( std::ceil( hi.y / step ) );
		for ( int x = int( std::floor( lo.x / step ) ); x < maxX; ++x )
			for ( int y = int( std::floor( lo.y / step ) ); y < maxY; ++y ) {
				const double i = step * ( x + .5 ) - p.x, j = step * ( y + .5 ) - p.y;
				const double u = ( i * vy - j * vx ) / det, v = ( j * ux - i * uy ) / det;
				if ( u < 0 || v < 0 || u + v > 1. )
					continue;
				const float h = float( p.z + u * uz + v * vz );
				if ( h >= d.cutCm )
					continue;
				auto [where, added] = map.try_emplace( { x, y }, h );
				if ( !added )
					where->second = std::min( h, where->second );
				if ( map.size() > 131072 )
					throw std::length_error( "Tread quadrature" );
			}
	}
	for ( int k : { 0, 1 } ) {
		auto& f = out->sole[k];
		if ( samples[k].empty() )
			throw std::runtime_error( "Missing lower support geometry" );
		f.points.reserve( samples[k].size() );
		for ( const auto& [xy, z] : samples[k] ) {
			const V3 p{ float( ( xy.first + .5 ) * step ), float( ( xy.second + .5 ) * step ), z };
			if ( f.points.empty() ) {
				f.low = f.high = p;
			} else {
				f.low = simd_min( f.low, p );
				f.high = simd_max( f.high, p );
			}
			f.points.push_back( simd_make_float4( p, float( step * step * 1.e-4 ) ) );
		}
	}
	return out;
}
} // namespace orra::physics::tread
