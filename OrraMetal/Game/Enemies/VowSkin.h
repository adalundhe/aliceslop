#pragma once
#ifndef __METAL_VERSION__
#include "Game/Enemies/ApplauseSkin.h"
namespace orra {
#define VOW_READ const
#else
#define VOW_READ constant
#endif

// The knight has articulated plates, each with its own coordinate frame.
// A curled finger has two more hinges. Both live in the proximal frame,
// so the knuckle can roll with the palm without changing the hinge axes.
inline PalmVector vowPoint( PalmVector p, V4 uv, VOW_READ Fingers& joints, bool direction ) {
	const int i = int( uv.w );
	const auto frame = joints.link[i];
	if ( i >= 20 && i <= 24 && uv.z > 0.f ) {
		const auto turn = frame.pivot;
		if ( uv.z > 1.f ) {
			const float u = p.x, w = p.z - ( direction ? 0.f : turn.w );
			p.x = turn.z * u - turn.y * w;
			p.z = turn.y * u + turn.z * w + ( direction ? 0.f : turn.w );
		}
		const auto medial = joints.sheet[i - 20];
		const float u = p.x, w = p.z - ( direction ? 0.f : turn.x );
		p.x = medial.x * u - medial.y * w;
		p.z = medial.y * u + medial.x * w + ( direction ? 0.f : turn.x );
	}
	if ( !direction )
		p *= 1.f - frame.shift.w;
	return moveLink( p, frame, direction );
}
#undef VOW_READ
#ifndef __METAL_VERSION__
}
#endif
