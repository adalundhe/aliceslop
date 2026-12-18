#pragma once
#include "Game/Lighting/Rays/Media.h"
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace orra::lighting {
// Exclude the ray code entirely only when every possible receiver in a
// range has zero query weight. Do not reorder even equal-depth triangles.
class RayPrograms {
	struct Interval {
		uint32_t first = 0, end = 0;
		float area = 0;
		bool paving = false;
	};
	// At most 25 draws even if wet glass alternates with dry brick on
	// every other triangle. Unselected intervals use the complete shader.
	static constexpr unsigned limit = 12;
	std::array<Interval, limit> dry{};
	unsigned count = 0;
	V3 low{}, high{};
	uint32_t size = 0;
	bool water = false;
	static bool matte( float m ) {
		return m == 40.f || m == 41.f || m == 42.f || m == 43.f || m == 46.f || m == 47.f || m == 49.f;
	}
	void insert( Interval run ) {
		if ( run.first == run.end || run.area <= 0.f )
			return;
		if ( count < limit ) {
			dry[count++] = run;
			return;
		}
		auto smallest =
			std::min_element( dry.begin(), dry.end(), []( auto a, auto b ) { return a.area < b.area; } );
		if ( smallest->area < run.area )
			*smallest = run;
	}

public:
	enum class Deposit { Dry, Paving, Weather };
	static Deposit deposit( V4 climate, bool paving ) {
		if ( climate.z > 0.f || climate.w > 0.f )
			return Deposit::Weather;
		return paving ? Deposit::Paving : Deposit::Dry;
	}
	static RayPrograms compile( const Mesh& src ) {
		V3 lo = V3{ INFINITY, INFINITY, INFINITY }, hi = -lo;
		for ( auto& v : src.vertices ) {
			lo = simd_min( lo, v.p.xyz );
			hi = simd_max( hi, v.p.xyz );
		}
		return compile( src, lo, hi );
	}
	static RayPrograms compile( const Mesh& src, V3 boundsMin, V3 boundsMax ) {
		RayPrograms out{};
		if ( src.indices.empty() )
			return out;
		if ( src.indices.size() % 3 || src.indices.size() > UINT32_MAX ||
			 !std::isfinite( simd_reduce_add( boundsMin + boundsMax ) ) || simd_any( boundsMin > boundsMax ) )
			throw std::invalid_argument( "Invalid ray batch" );
		out.size = uint32_t( src.indices.size() );
		out.low = boundsMin - 1.f;
		out.high = boundsMax + 1.f;
		const Vertex* verts = src.vertices.data();
		const size_t vCount = src.vertices.size();
		const uint32_t* idx = src.indices.data();
		uint32_t maxIdx = 0u;
		for ( uint32_t i = 0; i < out.size; ++i )
			maxIdx = std::max( maxIdx, idx[i] );
		if ( maxIdx >= vCount )
			throw std::out_of_range( "Ray batch index outside vertex buffer" );

		Interval run;
		for ( uint32_t i = 0; i < out.size; i += 3 ) {
			const Vertex& va = verts[idx[i]];
			const Vertex& vb = verts[idx[i + 1]];
			const Vertex& vc = verts[idx[i + 2]];
			const V4 a = va.p, b = vb.p, c = vc.p;
			if ( simd_any( simd_min( a.xyz, simd_min( b.xyz, c.xyz ) ) < out.low ) ||
				 simd_any( simd_max( a.xyz, simd_max( b.xyz, c.xyz ) ) > out.high ) )
				throw std::invalid_argument( "Unbounded ray batch" );
			out.water |= a.w == 48.f;
			if ( matte( a.w ) && b.w == a.w && c.w == a.w ) {
				run.end = i + 3;
				// A range touching a hydraulic receiver must keep its
				// query even after weather dries. Preserve source order.
				if ( a.w == 41.f && !run.paving ) {
					const float x = va.uv.w;
					const float y = vb.uv.w;
					const float z = vc.uv.w;
					run.paving = std::min( { x, y, z } ) <= -3.f && std::max( { x, y, z } ) >= -3.f;
				}
				run.area += simd_length( simd_cross( b.xyz - a.xyz, c.xyz - a.xyz ) );
			} else {
				out.insert( run );
				run = { i + 3, i + 3, 0 };
			}
		}
		out.insert( run );
		std::sort( out.dry.begin(), out.dry.begin() + out.count,
				   []( auto a, auto b ) { return a.first < b.first; } );
		return out;
	}
	template <class Draw>
	void visit( V3 eye, Deposit moisture, uint32_t begin, uint32_t length, Draw&& draw,
				float waterCm = 0.f ) const {
		if ( !( waterCm >= 0.f && std::isfinite( waterCm ) ) )
			throw std::invalid_argument( "Invalid ray receiver water bound" );
		if ( begin > size || length > size - begin || begin % 3 || length % 3 )
			throw std::out_of_range( "Invalid ray index range" );
		if ( !length )
			return;
		const V3 pad = { 0, 0, water ? waterCm : 0.f };
		const auto offset = eye - simd_clamp( eye, low - pad, high + pad );
		if ( simd_length_squared( offset ) > RayReceiverCm * RayReceiverCm ) {
			draw( begin, length, false );
			return;
		}
		if ( moisture == Deposit::Weather ) {
			draw( begin, length, true );
			return;
		}
		const uint32_t end = begin + length;
		for ( unsigned i = 0; i < count; ++i ) {
			const auto& run = dry[i];
			if ( run.end <= begin || ( run.paving && moisture == Deposit::Paving ) )
				continue;
			if ( run.first >= end )
				break;
			if ( run.first > begin )
				draw( begin, run.first - begin, true );
			const auto first = std::max( run.first, begin ), stop = std::min( run.end, end );
			draw( first, stop - first, false );
			begin = stop;
		}
		if ( begin < end )
			draw( begin, end - begin, true );
	}
};
} // namespace orra::lighting
