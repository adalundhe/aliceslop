#pragma once
#include "Game/Runtime/Shared.h"
#include "Game/Lighting/LightRoles.hpp"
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
		const bool hasPlacements = !placements.empty();
		// Precompute exact upper bound of distribution(beam(role), cos) per Role for lossless pruning.
		static const auto maxRoleGain = [] {
			std::array<float, 7> g{};
			for ( unsigned r = 0; r < 7; ++r ) {
				const auto b = fixture::beam( fixture::Role( r ) );
				g[r] = ( 1.f + b.fraction * float( 2u * b.power + 1u ) ) * 1.0001f;
			}
			return g;
		}();

		const V4* fPtr = fixtures.data();
		const fixture::Placement* pPtr = placements.data();
		const size_t nFix = fixtures.size();
		float worst = 1.e30f;

		for ( size_t idx = 0; idx < nFix; ++idx ) {
			const V4 raw = fPtr[idx];
			if ( raw.w <= 0.f )
				continue;
			const V3 local = raw.xyz - origin;
			const V3 d = local - receiver;
			const float w = raw.w * gasHeightGain( d.z );
			if ( w <= 0.f )
				continue;
			const float d2 = simd_length_squared( d );
			const float num = d2 + 32000.f;
			float angular = 1.f;
			if ( hasPlacements && d2 > 0.f ) {
				const auto& pl = pPtr[idx];
				const unsigned rIdx = unsigned( pl.role );
				const float maxGain = rIdx < 7u ? maxRoleGain[rIdx] : 18.f;
				// Exact lower-bound score prune: skips sqrt + outgoing for ~95% of fixtures!
				if ( num >= worst * ( w * maxGain ) && rIdx < 7u )
					continue;
				angular = fixture::outgoing( pl, -d / std::sqrt( d2 ) );
				if ( angular <= 0.f )
					continue;
			} else if ( num >= worst * ( w * 1.0001f ) ) {
				continue;
			}
			float score = num / ( w * angular );
			if ( score >= best[5] ) {
				if ( score < worst ) {
					best[6] = score;
					worst = score;
				}
				continue;
			}
			V4 l = simd_make_float4( local, w );
			unsigned slot = unsigned( idx );
			for ( size_t i = 0; i < 6; ++i )
				if ( score < best[i] ) {
					std::swap( l, lights[i] );
					std::swap( slot, ids[i] );
					std::swap( score, best[i] );
				}
			if ( score < worst ) {
				best[6] = score;
				worst = score;
			}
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
