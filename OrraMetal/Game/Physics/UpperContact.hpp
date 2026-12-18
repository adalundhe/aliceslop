#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace orra::physics::cloth {
// Convex upper support of a rigid, moving patch. The actor selects its
// samples and local +X run at bind. The hanging cloth approaches from
// above. A surface below a passing foot must remain below it.
class UpperContact {
	static constexpr unsigned rays = 8, count = 3 * rays + 1;
	static constexpr float rim = .30f, underside = 1.30f;
	std::array<V4, count> face{};
	V3 lo{ 1.e6f, 1.e6f, 1.e6f }, hi{ -1.e6f, -1.e6f, -1.e6f };
	bool ready = false;
	static float ease( float v ) {
		v = std::clamp( v, 0.f, 1.f );
		return v * v * ( 3.f - 2.f * v );
	}

public:
	void fit( const auto& visit ) {
		if ( ready )
			throw std::invalid_argument( "Duplicate rigid support" );
		std::array<float, 3> slope{ .5f, 1.5f, 3.f };
		face[0] = V4{ 0.f, 0.f, 1.f, -1.e6f };
		for ( unsigned i = 0; i < rays; ++i ) {
			const float angle = i * ( 2.f * float( M_PI ) / rays );
			for ( unsigned j = 0; j < slope.size(); ++j )
				face[1 + j * rays + i] =
					V4{ slope[j] * std::cos( angle ), slope[j] * std::sin( angle ), 1.f, -1.e6f };
		}
		visit( [&]( V3 p ) {
			if ( !std::isfinite( simd_length_squared( p ) ) )
				throw std::invalid_argument( "Nonfinite rigid support" );
			lo = simd_min( lo, p );
			hi = simd_max( hi, p );
			for ( auto& f : face )
				f.w = std::max( float( f.w ), simd_dot( f.xyz, p ) );
		} );
		if ( simd_any( ( hi - lo ) < .05f ) )
			throw std::invalid_argument( "Missing rigid support volume" );
		for ( auto& f : face )
			f.w += rim * simd_length( f.xyz );
		ready = true;
	}
	struct Posed {
		V3 low{}, high{};
		M4 local{};
		// x,y,z are plane coefficients divided by world-up speed
		// in that plane. w holds the signed support in the same units.
		std::array<V4, count> ceiling{};
		float weight = 0.f, sole = 0.f, edge = 0.f;
		float lift( V3 point ) const {
			if ( !weight || simd_any( point < low ) || simd_any( point > high ) )
				return 0.f;
			const V3 p = simd_mul( local, simd_make_float4( point, 1.f ) ).xyz;
			const float cover = weight * ease( ( p.z - sole + underside ) / ( 2.f * underside ) ) *
								ease( ( p.x - edge ) / 2.5f );
			if ( !cover )
				return 0.f;
			float z = 1.e6f;
			for ( const auto f : ceiling ) {
				z = std::min( z, float( f.w ) - simd_dot( f.xyz, p ) );
				if ( z <= 0.f )
					return 0.f;
			}
			return z * cover;
		}
	};
	Posed place( M4 pose ) const {
		if ( !ready )
			throw std::invalid_argument( "Unfitted rigid support" );
		Posed p{};
		const V3 vertical{ pose.columns[0].z, pose.columns[1].z, pose.columns[2].z };
		if ( !( std::abs( simd_length_squared( vertical ) - 1.f ) < .001f ) )
			throw std::invalid_argument( "Unscaled rigid support frame required" );
		p.weight = ease( ( vertical.z - .25f ) / .45f );
		if ( !p.weight )
			return p;
		p.local = simd_inverse( pose );
		p.sole = lo.z;
		p.edge = lo.x;
		// The steepest planes slope three units per cm along each
		// cardinal axis. Bound their extent down to the underside fade.
		const float pad = ( hi.z - lo.z + underside + std::sqrt( 10.f ) * rim ) / 3.f + .001f;
		const V3 a = lo - V3{ 0, pad, underside }, b = hi + V3{ pad, pad, rim };
		const V3 radii = .5f * ( b - a );
		const auto extent = simd_abs( pose.columns[0].xyz ) * radii.x +
							simd_abs( pose.columns[1].xyz ) * radii.y +
							simd_abs( pose.columns[2].xyz ) * radii.z;
		const V3 centre = simd_mul( pose, simd_make_float4( .5f * ( a + b ), 1.f ) ).xyz;
		p.low = centre - extent;
		p.high = centre + extent;
		for ( unsigned j = 0; j < count; ++j ) {
			const auto f = face[j];
			// Near a vertical side keep a finite slope. Re-evaluate
			// after the shared projection instead of kicking the hem.
			p.ceiling[j] = f / std::max( .30f, simd_dot( f.xyz, vertical ) );
		}
		return p;
	}
};
} // namespace orra::physics::cloth
