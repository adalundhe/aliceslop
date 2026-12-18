#pragma once
#ifndef __METAL_VERSION__
#include "Game/Runtime/Shared.h"
#include <algorithm>
namespace orra {
#endif

// One rigid transform per original ORR2 island or connected mount.
// Rotation is bind to facing. Offset is in facing cm. Hardware is never
// interpolated across the tissue or textile on either side of a joint.
struct Setting {
	V4 q, offset;
};
struct SettingBand {
	Setting now[56], prior[56];
};
struct SettingEnd {
	Setting now[28], prior[28];
};
static_assert( sizeof( SettingBand ) == 3584 && sizeof( SettingEnd ) == 1792 );

#ifndef __METAL_VERSION__
struct SettingPose {
	Setting item[140]{};
};
struct SettingHistory {
	SettingPose now{}, previous{};
	void update( const SettingPose& pose, bool cut ) {
		previous = cut ? pose : now;
		now = pose;
	}
};
inline V3 settingTurn( V4 q, V3 p ) {
	return p + 2.f * simd_cross( q.xyz, simd_cross( q.xyz, p ) + q.w * p );
}
inline V3 settingPoint( const Setting& x, V3 p ) {
	return settingTurn( x.q, p ) + x.offset.xyz;
}
} // namespace orra
#endif
