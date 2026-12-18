#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <stdexcept>
#include <vector>

// A rigid part can be split at every chart, crease and material break.
// Weld only exactly coincident positions while testing closure. All units
// returned are SI, regardless of the distance to the district origin.
namespace orra::environment::parts {
using D3 = simd_double3;
struct Integrals {
	double volumeM3, areaM2;
	D3 centreM;
	// Diagonal and xy, yz, zx of the mass-normalised inertia at the centroid.
	D3 squareM2, productM2;
	double massKg( double dryDensityKgM3 ) const {
		if ( !( dryDensityKgM3 > 0 && std::isfinite( dryDensityKgM3 ) ) )
			throw std::invalid_argument( "No dry stock density" );
		return volumeM3 * dryDensityKgM3;
	}
	double inertiaKgM2( double density, D3 about, D3 direction ) const {
		double size = simd_length( direction );
		if ( !( size > 0. && std::isfinite( size ) && std::isfinite( simd_length( about ) ) ) )
			throw std::invalid_argument( "Invalid bearing axis" );
		const D3 u = direction / size, r = simd_cross( centreM - about, u );
		return massKg( density ) *
			   ( simd_dot( squareM2, u * u ) + 2. * simd_dot( productM2, u * u.yzx ) + simd_dot( r, r ) );
	}
};
inline Integrals measure( const Mesh& mesh, std::span<const uint32_t> triangles ) {
	if ( triangles.size() < 12 || triangles.size() % 3 != 0 )
		throw std::invalid_argument( "Expected indexed solid triangles" );
	auto point = [&]( uint32_t i ) {
		if ( i >= mesh.vertices.size() )
			throw std::invalid_argument( "Unowned part corner" );
		V3 p = mesh.vertices[i].p.xyz;
		if ( !std::isfinite( p.x ) || !std::isfinite( p.y ) || !std::isfinite( p.z ) )
			throw std::invalid_argument( "Nonfinite part geometry" );
		return std::array<float, 3>{ p.x, p.y, p.z };
	};
	using Point = std::array<float, 3>;
	struct Edge {
		Point a, b;
		bool forward;
	};
	std::vector<Edge> edges;
	edges.reserve( triangles.size() );
	const auto p = point( triangles.front() );
	const D3 local{ p[0], p[1], p[2] };
	double volume6 = 0, area2 = 0;
	D3 first{}, sq{}, prod{};
	for ( size_t i = 0; i < triangles.size(); i += 3 ) {
		Point v[] = { point( triangles[i] ), point( triangles[i + 1] ), point( triangles[i + 2] ) };
		D3 d[3];
		for ( int j = 0; j < 3; ++j ) {
			auto a = v[j], b = v[( j + 1 ) % 3];
			if ( a == b )
				throw std::invalid_argument( "Collapsed edge" );
			edges.push_back( { std::min( a, b ), std::max( a, b ), a < b } );
			d[j] = ( D3{ a[0], a[1], a[2] } - local ) * .01;
		}
		auto a = d[0], b = d[1], c = d[2], sum = a + b + c;
		const double area = simd_length( simd_cross( b - a, c - a ) );
		if ( !( area > 0. ) )
			throw std::invalid_argument( "Empty triangular return" );
		area2 += area;
		const double six = simd_dot( a, simd_cross( b, c ) );
		// Integrate barycentric first and second moments on each signed
		// tetrahedron. A hollow loop subtracts its actual enclosed volume.
		volume6 += six;
		first += six * sum;
		sq += six * ( sum * sum + a * a + b * b + c * c );
		prod += six * ( sum * sum.yzx + a * a.yzx + b * b.yzx + c * c.yzx );
	}
	if ( edges.size() % 2 )
		throw std::invalid_argument( "Open solid" );
	std::sort( edges.begin(), edges.end(),
			   []( const Edge& a, const Edge& b ) { return a.a == b.a ? a.b < b.b : a.a < b.a; } );
	auto same = []( const Edge& a, const Edge& b ) { return a.a == b.a && a.b == b.b; };
	for ( size_t i = 0; i < edges.size(); i += 2 )
		if ( !same( edges[i], edges[i + 1] ) || edges[i].forward == edges[i + 1].forward ||
			 ( i + 2 < edges.size() && same( edges[i + 1], edges[i + 2] ) ) )
			throw std::invalid_argument( "Open or doubled edge" );
	if ( !( volume6 > 0. && std::isfinite( volume6 ) ) )
		throw std::invalid_argument( "Empty or inverted solid" );
	const D3 shift = first / ( 4. * volume6 );
	const D3 variance = sq / ( 20. * volume6 ) - shift * shift;
	const D3 covariance = prod / ( 20. * volume6 ) - shift * shift.yzx;
	const D3 moments = variance.yzx + variance.zxy;
	if ( !simd_all( moments > 0. ) || !std::isfinite( simd_length( moments ) + simd_length( covariance ) ) )
		throw std::invalid_argument( "Invalid moments" );
	return { volume6 / 6., area2 / 2., local * .01 + shift, moments, -covariance };
}
} // namespace orra::environment::parts
