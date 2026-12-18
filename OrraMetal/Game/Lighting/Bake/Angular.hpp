#pragma once
#include "Game/Lighting/LightRoles.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace orra::bake::transfer {
// Average of max(0,axis·outgoing)^power over a cosine-weighted
// hemisphere about n, where mu=axis·n. The k=1 term is Lambert's
// phase law. The even powers follow by projecting onto a unit disk
// and splitting off the odd moment. See IndirectAndCover.md.
inline float halfSpaceMoment( unsigned power, float cosine ) {
	const double mu = std::clamp( double( cosine ), -1., 1. );
	const double t = 1. + mu, square = t * t;
	switch ( power ) {
		case 1: {
			const double result = std::sqrt( 1. - mu * mu ) + mu * std::acos( -mu );
			return float( std::max( 0., result ) * ( 2. / ( 3. * std::numbers::pi ) ) );
		}
		case 2:
			return float( square / 8. );
		case 4:
			return float( t * square * ( 3. - mu ) / 48. );
		case 8:
			return float( t * square * square * ( 35. - mu * ( 47. - mu * ( 25. - 5. * mu ) ) ) / 1280. );
		default:
			throw std::invalid_argument( "Unsupported luminous power exponent" );
	}
}

struct Angular {
	V3 axis{ 0, 0, -1 };
	fixture::Beam beam{ 0, 1 };
	fixture::Role role = fixture::Role::Street;
	static Angular forLamp( const fixture::Placement& placement ) {
		// Share the unit-axis check and the encoded coefficients with
		// the direct path. A source near 8 has a coarser binary step.
		const V4 record = fixture::direction( placement );
		return { record.xyz, fixture::decode( record.w ), placement.role };
	}
	float mean( float cosine ) const {
		const float moment = halfSpaceMoment( beam.power, cosine );
		return 1.f + beam.fraction * ( float( 2 * ( beam.power + 1 ) ) * moment - 1.f );
	}
	V2 facing( int a ) const { return { mean( axis[a] ), mean( -axis[a] ) }; }
	// Evaluate the exact same directional gain as direct lighting.
	// A short sequence on a narrow pane may otherwise drift far from
	// its analytic integral. Renormalize the actual trial weights once.
	template <class Cosine> float weights( float* output, int trials, Cosine&& cosine ) const {
		double sum = 0.;
		for ( int j = 0; j < trials; ++j ) {
			const float w = fixture::distribution( beam, cosine( j ) );
			output[j] = w;
			sum += w;
		}
		return float( sum );
	}
};
} // namespace orra::bake::transfer
