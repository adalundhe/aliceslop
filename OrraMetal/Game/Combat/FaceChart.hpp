#pragma once
#include "Game/Combat/FaceSweep.hpp"
#include <stdexcept>

namespace orra::combat {
// Transport a posed velocity to bind axes at entry. The two material
// edges fix the tangent map. A triangle says nothing about thickness,
// so carry its winding normal at unit gain. Flipping both windings leaves
// the map unchanged. Neither the collision axis nor a shading normal
// necessarily lies perpendicular to these edges.
inline simd_float3x3 faceChart( const V3 ( &bind )[3], const FaceMotion& posed, float fraction,
								const auto& fallback ) {
	if ( !( fraction >= 0.f && fraction <= 1.f ) )
		throw std::invalid_argument( "Invalid face chart time" );
	using D = simd_double3;
	const auto edge = []( const V3* v, int i ) {
		return __builtin_convertvector( v[i], D ) - __builtin_convertvector( v[0], D );
	};
	const double t = fraction;
	const auto at = [&]( int i ) { return ( 1. - t ) * edge( posed.from, i ) + t * edge( posed.to, i ); };
	const D a = edge( bind, 1 ), b = edge( bind, 2 ), u = at( 1 ), v = at( 2 );
	const D rest = face_sweep::cross( a, b ), live = face_sweep::cross( u, v );
	const auto extent2 = []( D x, D y ) {
		return std::max( { simd_length_squared( x ), simd_length_squared( y ), simd_length_squared( x - y ) } );
	};
	const double r2 = extent2( a, b ), p2 = extent2( u, v );
	const double rest2 = simd_length_squared( rest ), live2 = simd_length_squared( live );
	// Smallest altitude must be resolvable relative to the input edges.
	// A contact halfway through a fold can flatten even when both ends
	// have full rank. Use a relative criterion in the input precision.
	const double scale2 = std::max( { p2, extent2( edge( posed.from, 1 ), edge( posed.from, 2 ) ),
									  extent2( edge( posed.to, 1 ), edge( posed.to, 2 ) ) } );
	constexpr double eps = std::numeric_limits<float>::epsilon();
	if ( !( rest2 > eps * eps * r2 * r2 && live2 > eps * eps * p2 * scale2 ) )
		return fallback();
	// Dual vectors extract the two rates of change of the barycentric
	// coordinates. This is [a b N] * inverse([u v n]) with no translation.
	const D du = face_sweep::cross( v, live ) / live2, dv = face_sweep::cross( live, u ) / live2;
	const D input = live / std::sqrt( live2 ), output = rest / std::sqrt( rest2 );
	simd_float3x3 result{};
	for ( int k = 0; k < 3; ++k ) {
		const D column = a * du[k] + b * dv[k] + output * input[k];
		if ( !( face_sweep::magnitude( column ) <= std::numeric_limits<float>::max() ) )
			return fallback();
		result.columns[k] = __builtin_convertvector( column, V3 );
	}
	return result;
}
} // namespace orra::combat
