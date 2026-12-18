#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"

namespace orra {
// Reject a parcel only when its entire axis-aligned hull lies outside
// a common clip plane. Metal uses 0 <= z <= w even under reversed Z.
class Visibility {
public:
	explicit Visibility( M4 projection ) {
		auto rows = simd_transpose( projection );
		for ( int i = 0; i < 2; ++i ) {
			planes[i * 2] = rows.columns[3] + rows.columns[i];
			planes[i * 2 + 1] = rows.columns[3] - rows.columns[i];
		}
		planes[4] = rows.columns[2];
		planes[5] = rows.columns[3] - rows.columns[2];
	}
	bool intersects( V3 low, V3 high ) const {
		const V3 center = ( low + high ) * .5f;
		const V3 half = ( high - low ) * .5f;
		for ( V4 p : planes ) {
			V3 dir = p.xyz;
			float reach = simd_dot( half, simd_max( dir, -dir ) );
			if ( simd_dot( center, dir ) + p.w + reach < -.001f )
				return false;
		}
		return true;
	}

private:
	V4 planes[6];
};
} // namespace orra
