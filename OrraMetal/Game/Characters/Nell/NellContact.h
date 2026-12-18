#pragma once
#ifndef __METAL_VERSION__
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
namespace orra {
using ContactVec = V3;
#else
using ContactVec = float3;
#endif
// Per-groom support and clearance data, in head bind centimetres.
// Use this identical shape on the guide solver, optical grid and GPU.
// These lookup values never enter per-frame buffers.
struct ContactShape {
	V4 bounds; // min X, max X, min Z, max Z of the supported patch
	float lower, pitch, seam, feather, threshold;
	float spacing, earDivide, archSpread;
	float padWidth, jointWidth, padding;
	ContactVec ear, pin;
	ContactVec earRadii;
	float pinDepth, pinZ, stoneDepth, stoneZ;
	bool orbital;
	float looseShare = .28f, archShare = .12f, looseSlipCm = 1.45f, archSlipCm = .5f;
};
#ifdef __METAL_VERSION__
constant float
#else
inline constexpr float
#endif
	NellGuideSpacing = 2.1f;
inline ContactShape nellContactShape() {
	// The two-ended sections have material chords approaching 2 cm
	// around the ear. Widen the contact to support the entire chord.
	return ContactShape{ { -9.f, 7.5f, 149.f, 162.f },
						 148.5f,
						 1.5f,
						 3.5f,
						 2.f,
						 4.3f,
						 NellGuideSpacing,
						 1.f,
						 .41f,
						 1.09f,
						 1.17f,
						 .014f,
						 { -1.7f, 7.4f, 151.2f },
						 { .6f, 7.1f, 149.1f },
						 { 3.f, 1.63f, 3.8f },
						 .76f,
						 .42f,
						 1.f,
						 .66f,
						 true };
}
#ifndef __METAL_VERSION__
}
#endif
