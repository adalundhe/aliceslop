#pragma once
#ifndef __METAL_VERSION__
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
namespace orra {
#endif
// Camera and shadow passes share one immutable stream. Both centres
// are in their own submitted origin. Prior.w is 0 on a cut or birth.
struct ParticleInstance {
	V4 centre;			   // centre cm, material
	V4 prior;			   // centre cm, history valid
	V4 extent;			   // half size cm, optical multiplier
	V4 former;			   // prior half size cm, 0 ellipsoid or 1 box
	V4 rotation, previous; // unit quaternions in xyzw order
	V4 exposure; // shutter s, rendered fraction, optical sample weight, min radius in pixels or solid mesh slot
	V4 motion;	 // m/s, wetting
};
#ifndef __METAL_VERSION__
static_assert( sizeof( ParticleInstance ) == 128 );
} // namespace orra
#endif
