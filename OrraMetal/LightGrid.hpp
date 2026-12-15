#pragma once
#include "Shared.h"
#include "Lighting/LightRoles.hpp"
#include <algorithm>
#include <array>
#include <span>
#include <cmath>
#include <stdexcept>

namespace orra {
// Rank emitters once in the receiver's coordinate system. No camera or
// previous-frame state is used. Fade both depths at a three-way tie so a
// newly admitted third lamp cannot inherit the outgoing lamp's occlusion.
struct LampPair {
	std::array<V4, 6> lights{};
	std::array<unsigned, 6> ids{};
	V2 weight{};
	V4 hair{};
	LampPair( std::span<const V4> fixtures, V3 origin, V3 receiver,
			  std::span<const fixture::Placement> placements = {} ) {
		if ( !placements.empty() && fixtures.size() != placements.size() )
			throw std::invalid_argument( "Incomplete light directions" );
		std::array<float, 7> best;
		best.fill( 1.e30f );
		unsigned ordinal = 0;
		for ( V4 l : fixtures ) {
			unsigned slot = ordinal++;
			l.xyz -= origin;
			const V3 d = l.xyz - receiver;
			l.w *= gasHeightGain( d.z );
			if ( l.w <= 0.f )
				continue;
			const float d2 = simd_length_squared( d );
			// Rank by received intensity. Apply the angular gain at each
			// final shading point, never at the receiver a second time.
			const float angular = !placements.empty() && d2 > 0.f
									  ? fixture::outgoing( placements[slot], -d / std::sqrt( d2 ) )
									  : 1.f;
			if ( angular <= 0.f )
				continue;
			float score = ( d2 + 32000.f ) / ( l.w * angular );
			for ( size_t i = 0; i < lights.size(); ++i )
				if ( score < best[i] ) {
					std::swap( l, lights[i] );
					std::swap( slot, ids[i] );
					std::swap( score, best[i] );
				}
			best.back() = std::min( best.back(), score );
		}
		if ( !lights[0].w )
			return;
		// The portrait shader can carry six lamps. At the seventh
		// crossover attenuate every tied lamp, regardless of input order.
		for ( size_t i = 0; i < lights.size(); ++i ) {
			const float gain = 1.f - lightFalloff( ( 1.f - best[i] / best.back() ) / .15f );
			hair.w += ( 1.f - gain ) * 230000.f / best[i];
			lights[i].w *= gain;
		}
		if ( lights[0].w <= 0.f ) {
			hair.z = 480000.f / best[0];
			return;
		}
		float share = 0.f;
		if ( best[1] < 1.e30f ) {
			const float t =
				std::min( 1.f, ( best[1] - best[0] ) / ( .12f * std::max( 1.f, best[1] + best[0] ) ) );
			share = .5f - .25f * t * ( 3.f - t * t );
		}
		for ( int i = 0; i < 2; ++i ) {
			if ( best[i] >= 1.e30f )
				continue;
			const V3 delta = lights[i].xyz - receiver;
			const float dist = simd_length( delta );
			const float fadeThird = 1.f - lightFalloff( ( 1.f - best[i] / best[2] ) / .20f );
			// The fibre pass samples two angular lobes. Return lost energy
			// as a common diffuse response at the receiver. Equal scores
			// mean equal irradiance here even for unequal bulb strengths.
			hair[i] = fadeThird;
			hair.z += ( 1.f - fadeThird ) * 240000.f / best[i];
			const float edge =
				lightFalloff( ( dist - 2100.f ) / 600.f ) * lightFalloff( ( 62.f - dist ) / 10.f );
			weight[i] = ( i ? share : 1.f - share ) * fadeThird * edge;
		}
	}
};
} // namespace orra
