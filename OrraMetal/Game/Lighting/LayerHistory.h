#pragma once
// Accumulate optical depth, weighted motion and centred depth in a shared
// RGBA16Float target. A valid motion component is within one screen. The
// clear, sky and stationary samples all have valid zero motion.
#ifdef __METAL_VERSION__
namespace layer_history {
using Flow = float2;
using Sum = float4;
#else
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <cmath>
namespace orra::layer_history {
using Flow = V2;
using Sum = V4;
using std::abs;
#endif

inline bool missing( Flow motion, float weight = 1.f ) {
	// A paired sample is in [-weight,weight] on each axis, including
	// averaged velocities across an MSAA boundary. Require agreement on
	// both axes so a single overflow is never interpreted as an event.
	const float limit = 1.5f * weight;
	return motion.x > limit && motion.y > limit;
}
inline Sum merge( Sum before, float priorWeight, Sum added, float weight, bool paired ) {
	Sum out = before + added;
	// Fibre coverage is accumulated first, with positive extinction. A
	// later particle marks its presence without touching depth or motion.
	// Add magnitudes even if several transparent fragments share the pixel.
	if ( added.x > 0.f )
		out.x = -( abs( before.x ) + added.x );
	// A cut or a newly uncovered contributor has no correspondence.
	// Preserve the invalid state even if a later contributor has history.
	// Only this case sacrifices an undefined velocity. Never change the
	// visible extinction, depth or mixture of colours.
	if ( missing( before.yz, priorWeight ) || ( !paired && added.x > 0.f ) ) {
		float marker = 2.f * ( priorWeight + weight );
		out.yz = Flow{ marker, marker };
	}
	return out;
}
// Gather order is lower left, lower right, upper right, upper left.
inline float filtered( Sum value, Flow t ) {
	const float a = abs( value.w ), b = abs( value.z ), c = abs( value.x ), d = abs( value.y );
	const float top = a + t.x * ( b - a );
	const float bottom = c + t.x * ( d - c );
	return top + t.y * ( bottom - top );
}
// A fractional layer can move many pixels while its coverage-weighted
// velocity looks stationary. React to measurable *colour* too. A very
// bright, nearly transparent return can still dominate the picture.
inline float reactive( float speed, float alpha, float contrast ) {
	const auto curve = []( float value ) {
		const float t = value < 0.f ? 0.f : ( value > 1.f ? 1.f : value );
		return t * t * ( 3.f - 2.f * t );
	};
	const float edge = curve( ( speed - .25f ) * .8f );
	const float area = curve( ( alpha - .004f ) / .066f );
	const float light = curve( ( contrast - .017f ) / .111f );
	return edge * ( area > light ? area : light );
}
inline Flow unpairedSurface() {
	// At 8x MSAA even one missing sample mixed with seven -1 motions
	// decodes to (24-7)/8 > 1.5. All arithmetic stays exactly in range.
	return Flow{ 24.f, 24.f };
}
}
