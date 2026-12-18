#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cmath>

namespace orra::physics::cloth {
// The support is a plane in the motion of the garment, rather than the
// velocity of the character controller. Measure world height at all its
// stations using three coefficients. The two slope terms carry the
// asymmetry of a tipped attachment, including a plant on either side.
struct SupportTravel {
	V3 up;
	V3 rate, change;
	struct Local {
		V3 velocity, impulse;
	};
	Local at( V2 pointCm ) const {
		const V3 p{ pointCm.x, pointCm.y, 1 };
		return { up * simd_dot( rate, p ), up * simd_dot( change, p ) };
	}
};

class HangingCarrier {
	V3 slopeHeight{}, rate{};
	bool attached = false;

public:
	SupportTravel sample( M4 frame, float originZCm, float bindingZCm, float frequency, float dt, bool reset ) {
		const auto& m = frame.columns;
		const V3 up{ m[0].z, m[1].z, m[2].z };
		const V3 next{ up.x, up.y, originZCm + m[3].z + up.z * bindingZCm };
		if ( reset || !attached ) {
			attached = true;
			slopeHeight = next;
			rate = {};
			return { up, rate, V3{} };
		}
		// Exact transfer for a damped, massless seam driven by the
		// attachment velocity over this step. Only the transmitted
		// increment exchanges momentum with the independent folds.
		const V3 request = ( next - slopeHeight ) / dt;
		slopeHeight = next;
		const V3 change = -std::expm1( -frequency * dt ) * ( request - rate );
		rate += change;
		return { up, rate, change };
	}
	void visit( const auto& add ) const {
		add( attached );
		for ( int k = 0; k < 3; ++k ) {
			add( slopeHeight[k] );
			add( rate[k] );
		}
	}
};

// Resolve the integrated height against the local moving interval.
// Only discard momentum that actually points through the obstacle.
// Do not reconstruct velocity from the projection or the floor lift.
inline void confine( float lowerCm, float upperCm, float& heightCm, float& relativeSpeed ) {
	if ( heightCm < lowerCm ) {
		heightCm = lowerCm;
		relativeSpeed = std::max( relativeSpeed, 0.f );
	} else if ( heightCm > upperCm ) {
		heightCm = upperCm;
		relativeSpeed = std::min( relativeSpeed, 0.f );
	}
}
} // namespace orra::physics::cloth
