#pragma once
#include "Game/Characters/Nell/Rig.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace orra {
// Compare the same bind sites at consecutive 120 Hz ticks, including the
// root translation and heading. The heel and toe are ORR2 tread samples.
struct Markers {
	V3 root{}, hip{}, wrist[2]{}, ankle[2]{}, heel[2]{}, toe[2]{};
	void sample( const Rig& rig ) {
		root = rig.position;
		const float c = cosf( rig.yaw ), s = sinf( rig.yaw );
		const auto at = [&]( int slot, V4 bind ) {
			const V3 p = simd_mul( rig.bones[slot], bind ).xyz;
			return root + V3{ c * p.x - s * p.y, s * p.x + c * p.y, p.z };
		};
		hip = {};
		for ( int i = 0; i < 2; ++i ) {
			const float sign = i ? 1.f : -1.f, y = sign * 8.8f;
			const int boot = 11 + 3 * i;
			hip += .5f * at( boot - 2, V4{ 0, y, 86, 1 } );
			wrist[i] = at( 5 + 3 * i, V4{ 8.015f, sign * 26.673f, 88.668f, 1 } );
			ankle[i] = at( boot, V4{ -.8f, y, 10, 1 } );
			heel[i] = at( boot, V4{ -7.5f, y, .1f, 1 } );
			toe[i] = at( boot, V4{ 20.1f, sign * 8.25f, 1.05029f, 1 } );
		}
	}
	// The existing JumpTest limits are coarse discontinuity guards in
	// cm/tick. Retain the actual motion on both sides for tighter review.
	bool continuousFrom( const Markers& old ) const {
		if ( !( simd_distance( hip, old.hip ) < 12.f ) )
			return false;
		for ( int i : { 0, 1 } )
			if ( !( simd_distance( ankle[i], old.ankle[i] ) < 20.f &&
					simd_distance( wrist[i], old.wrist[i] ) < 20.f &&
					std::isfinite( simd_distance( heel[i], old.heel[i] ) ) &&
					std::isfinite( simd_distance( toe[i], old.toe[i] ) ) ) )
				return false;
		return true;
	}
	bool report( int tick, const Markers& old ) const {
		const float pelvis = simd_distance( hip, old.hip );
		const bool ok = continuousFrom( old );
		const float stride = simd_distance( root, old.root );
		std::printf( "  %d->%d world cm / cm/s. Root %.2f / %.1f hip %.2f / %.1f (Z %+.1f cm/s)", tick - 1,
					 tick, stride, stride * 120, pelvis, pelvis * 120, ( hip.z - old.hip.z ) * 120 );
		for ( int i = 0; i < 2; ++i ) {
			const float a = simd_distance( ankle[i], old.ankle[i] );
			const float h = simd_distance( heel[i], old.heel[i] ), t = simd_distance( toe[i], old.toe[i] );
			const float b = std::max( h, t );
			const float w = simd_distance( wrist[i], old.wrist[i] );
			std::printf( " %c ankle %.2f / %.1f max tread %.2f / %.1f wrist %.2f / %.1f", i ? 'R' : 'L', a,
						 a * 120, b, b * 120, w, w * 120 );
		}
		std::puts( ok ? "" : " DISCONTINUITY" );
		return ok;
	}
};
} // namespace orra
