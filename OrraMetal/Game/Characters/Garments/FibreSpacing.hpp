#pragma once
#include "Game/Characters/Nell/Groom.hpp"
#include <algorithm>
#include <cmath>
#include <span>
#include <stdexcept>
#include <vector>

namespace orra {
// Distribute an irregular opening between two fixed *material* sites.
// The target is a local style direction. A single constraint multiplier
// projects every segment back to its original length and closes the path.
class FibreSpacing {
	using D3 = simd_double3;
	struct Edge {
		D3 goal, ray;
		double length, gain;
	};
	std::vector<Edge> edges;
	static D3 precise( V3 p ) { return D3{ p.x, p.y, p.z }; }
	static V3 stored( D3 p ) { return V3{ float( p.x ), float( p.y ), float( p.z ) }; }
	static double bell( double distance, double extent, double peak ) {
		double t = distance / peak;
		double tail = std::clamp( 2. * distance / extent - 1., 0., 1. );
		return t * std::exp( 1. - t ) * ( 1. - tail * tail * ( 3. - 2. * tail ) );
	}
	D3 evaluate( D3 bias, D3 span, simd_double3x3* jacobian ) {
		if ( jacobian )
			*jacobian = {};
		D3 error = -span;
		for ( auto& edge : edges ) {
			const D3 free = edge.goal + bias * edge.gain;
			const double size = std::max( 1.e-10, simd_length( free ) );
			const D3 u = free / size;
			edge.ray = u * edge.length;
			error += edge.ray;
			if ( jacobian ) {
				const double k = edge.gain * edge.length / size;
				for ( int j = 0; j < 3; ++j )
					jacobian->columns[j] += k * ( matrix_identity_double3x3.columns[j] - u * u[j] );
			}
		}
		return error;
	}

public:
	void open( std::span<Knot> path, V3 target, float peakCm ) {
		if ( path.size() < 4 || peakCm <= 0.f || !std::isfinite( simd_length( target ) ) )
			throw std::runtime_error( "Invalid emergence profile" );
		if ( !simd_length_squared( target ) )
			return;
		const D3 root = precise( path.front().p.xyz );
		const D3 end = precise( path.back().p.xyz );
		const D3 span = end - root;
		edges.clear();
		double extent = 0.;
		D3 prior = root;
		for ( unsigned i = 1; i < path.size(); ++i ) {
			const D3 p = precise( path[i].p.xyz );
			const double d = simd_distance( p, prior );
			if ( !( d > 1.e-6 ) )
				throw std::runtime_error( "Coincident emergence sites" );
			edges.push_back( { p - prior, {}, d, 1. } );
			extent += d;
			prior = p;
		}
		// A straight taut fibre has no available transverse travel.
		if ( extent - simd_length( span ) < 1.e-6 )
			return;
		double arc = 0., previous = 0.;
		for ( auto& edge : edges ) {
			arc += edge.length;
			const double r = arc / extent;
			const double amplitude = &edge >= &edges.back() - 1 ? 0. : bell( arc, extent, peakCm );
			edge.goal = simd_normalize( edge.goal + precise( target ) * ( amplitude - previous ) );
			edge.gain = &edge == &edges.back() ? 0. : std::max( .02, std::sin( 3.141592653589793 * r ) );
			previous = amplitude;
		}
		// Newton projection of sum(length * unit(goal + gain*bias)).
		// A monotonic line search also handles tightly packed root turns.
		D3 bias{};
		for ( int pass = 0; pass < 18; ++pass ) {
			simd_double3x3 jacobian;
			const auto error = evaluate( bias, span, &jacobian );
			const double residual = simd_length_squared( error );
			if ( residual <= 1.e-16 )
				break;
			const D3 delta = simd_mul( simd_inverse( jacobian ), error );
			double step = 1.;
			while ( step > .0001 &&
					simd_length_squared( evaluate( bias - step * delta, span, nullptr ) ) >= residual )
				step *= .5;
			bias -= step * delta;
		}
		if ( !( simd_length_squared( evaluate( bias, span, nullptr ) ) < 1.e-12 ) )
			throw std::runtime_error( "Emergence cannot close" );
		D3 point = root;
		for ( unsigned i = 1; i + 1 < path.size(); ++i ) {
			point += edges[i - 1].ray;
			path[i].p.xyz = stored( point );
		}
		for ( unsigned i = 0; i + 1 < path.size(); ++i ) {
			const auto a = simd_normalize( edges[i ? i - 1 : 0].ray );
			const auto b = simd_normalize( edges[std::min( size_t( i ), edges.size() - 1 )].ray );
			path[i].t.xyz = stored( simd_normalize( a + b ) );
		}
	}
};
} // namespace orra
