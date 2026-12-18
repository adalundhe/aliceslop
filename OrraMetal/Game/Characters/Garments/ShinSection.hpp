#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <stdexcept>

namespace orra::weave {
// An interior envelope derived from the fitted cut. A section contains only
// triangles within one angular sector. Its two neighboring height samples
// overlap so the interpolation never claims more room than the local shell.
class ShinSection {
	static constexpr float stepCm = .5f;
	static constexpr float firstCm = 0.f;
	static constexpr float lastCm = 120.f;
	static constexpr int n = int( ( lastCm - firstCm ) / stepCm ) + 1;
	static constexpr float infinity = std::numeric_limits<float>::infinity();
	static constexpr float sectorRad = 3.141592653589793f / 8.f;
	struct Wedge {
		std::array<float, n> r;
		float low = infinity, high = -infinity;
		Wedge() { r.fill( infinity ); }
	};
	std::array<Wedge, 16> wedges;
	struct Polygon {
		V3 p[10];
		unsigned count = 0;
		Polygon clipped( const auto& distance ) const {
			Polygon out{};
			if ( !count )
				return out;
			auto a = p[count - 1];
			float da = distance( a );
			for ( unsigned i = 0; i < count; ++i ) {
				auto b = p[i];
				float db = distance( b );
				if ( ( da < 0 ) != ( db < 0 ) )
					out.p[out.count++] = a + ( da / ( da - db ) ) * ( b - a );
				if ( db >= 0 )
					out.p[out.count++] = b;
				a = b;
				da = db;
			}
			return out;
		}
		float radius() const {
			if ( !count )
				return infinity;
			float best = infinity;
			V2 a = p[count - 1].xy;
			for ( unsigned k = 0; k < count; ++k ) {
				V2 b = p[k].xy, d = b - a;
				float dd = simd_length_squared( d );
				float t = dd > 0 ? std::clamp( -simd_dot( a, d ) / dd, 0.f, 1.f ) : 0.f;
				best = std::min( best, simd_length_squared( a + t * d ) );
				a = b;
			}
			return std::sqrt( best );
		}
	};
	void fit( unsigned i, Polygon triangle ) {
		float a = float( i ) * sectorRad;
		V2 axis{ std::cos( a ), std::sin( a ) };
		V2 left{ -axis.y, axis.x };
		for ( float sign : { 1.f, -1.f } ) {
			const V2 plane = std::tan( .5f * sectorRad ) * axis + sign * left;
			triangle = triangle.clipped( [&]( V3 p ) { return simd_dot( p.xy, plane ); } );
		}
		if ( !triangle.count )
			return;
		auto& out = wedges[i];
		float lo = infinity, hi = -infinity;
		for ( unsigned k = 0; k < triangle.count; ++k ) {
			lo = std::min( lo, float( triangle.p[k].z ) );
			hi = std::max( hi, float( triangle.p[k].z ) );
		}
		if ( !( lo >= firstCm && hi <= lastCm ) )
			throw std::invalid_argument( "Shin study outside vertical chart" );
		out.low = std::min( out.low, lo );
		out.high = std::max( out.high, hi );
		const int from = std::max( 0, int( ( lo - firstCm ) / stepCm ) - 1 );
		const int to = std::min( n - 1, int( ( hi - firstCm ) / stepCm ) + 1 );
		for ( int k = from; k <= to; ++k ) {
			float h = firstCm + k * stepCm;
			auto cut = triangle.clipped( [&]( V3 p ) { return p.z - ( h - stepCm ); } );
			cut = cut.clipped( [&]( V3 p ) { return h + stepCm - p.z; } );
			out.r[k] = std::min( out.r[k], cut.radius() );
		}
	}

public:
	static unsigned station( V3 p ) {
		return unsigned( int( std::floor( std::atan2( p.y, p.x ) / sectorRad + 16.5f ) ) ) & 15u;
	}
	void add( V3 a, V3 b, V3 c ) {
		// Reject long chords crossing the central axis. The source is
		// a continuous bell, segmented more finely than angular support.
		unsigned i = station( a ), j = station( b ), k = station( c );
		unsigned next = i == j ? k : j;
		if ( ( k != i && k != next ) ||
			 ( i != next && ( ( i + 1 ) & 15u ) != next && ( ( next + 1 ) & 15u ) != i ) )
			throw std::invalid_argument( "Cloth crosses an entire support sector" );
		Polygon source{ { a, b, c }, 3 };
		fit( i, source );
		if ( i != next )
			fit( next, source );
	}
	std::optional<float> lining( unsigned column, float heightCm ) const {
		const auto& w = wedges.at( column );
		if ( !std::isfinite( heightCm ) )
			throw std::invalid_argument( "Nonfinite shin height" );
		if ( heightCm < w.low || heightCm > w.high )
			return {};
		float t = ( heightCm - firstCm ) / stepCm;
		int i = std::min( n - 2, int( t ) );
		float a = w.r[i], b = w.r[i + 1];
		if ( !std::isfinite( a + b ) )
			return {};
		return std::lerp( a, b, t - i );
	}
};
} // namespace orra::weave
