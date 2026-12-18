#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace orra::physics::water {
// Depth mean of a Newtonian column with no slip at the bed and prescribed
// tangential traction at the interface. Pressure/body acceleration and a
// surface stress have different projections on the transverse profiles.
// The two fast contributions are retained in m/s. The slow contribution
// is implicit in the existing signed face velocity.
struct ViscousColumn {
	V2 fast{};
	struct Propagator {
		V3 retain, gain;
	};

	static constexpr double q = std::numbers::pi * .5;
	static constexpr double first = q * q;
	static constexpr V3 rates{ float( first ), float( 9 * first ), float( 25 * first ) };
	static constexpr V3 weights( double leading, double steady ) {
		// Exact first residue, unit response to a step at t=0 and
		// exact zero-bulk-loss steady mean in h^2/nu time units.
		double second = ( steady - leading / first - ( 1 - leading ) / ( 25 * first ) ) /
						( 1 / ( 9 * first ) - 1 / ( 25 * first ) );
		return V3{ float( leading ), float( second ), float( 1 - leading - second ) };
	}

	static Propagator propagator( V3 z ) {
		// At zero stiffness exp(-z) and (1-exp(-z))/z are both 1.
		// [3/3] Padé avoids losing the latter to subtractive cancellation.
		// Outside this range the fastest profile has appreciable loss.
		if ( z.z <= .6f ) {
			const V3 r = z * z, a = 120.f + 12.f * r, b = z * ( 60.f + r ), inv = 1.f / ( a + b );
			return { ( a - b ) * inv, ( 120.f + 2.f * r ) * inv };
		}
		if ( z.x > 80.f )
			return { V3{}, 1.f / z };
		const V3 lost{ -std::expm1( -z.x ), -std::expm1( -z.y ), -std::expm1( -z.z ) };
		return { 1.f - lost, lost / z };
	}

	void update( float& mean, float kick, float retained, float pressure, float shear, float diffusion,
				 float loss, float dt, float limit ) {
		constexpr V3 body = weights( 2 / first, 1. / 3. );
		constexpr V3 stress = weights( 2 / q, .5 );
		const auto [decay, gain] = propagator( dt * ( loss + diffusion * rates ) );
		const V3 previous{ mean - ( fast.x + fast.y ), fast.x, fast.y };
		V3 u = decay * ( retained * previous + body * kick ) +
			   ( dt * gain ) * ( body * pressure + stress * shear );
		float total = u.x + ( u.y + u.z );
		// Scale the stored modes with their mean. Bounding only the sum
		// leaves an unbounded hidden counterflow after opposed impacts.
		const float peak = std::max( std::abs( total ), .5f * simd_reduce_max( simd_abs( u ) ) );
		if ( peak > limit ) {
			float ratio = limit / peak;
			u *= ratio;
			total *= ratio;
		}
		mean = total;
		fast = u.yz;
	}
};
} // namespace orra::physics::water
