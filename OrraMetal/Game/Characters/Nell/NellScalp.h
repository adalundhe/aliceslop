#pragma once
#ifndef __METAL_VERSION__
#include "Game/Characters/Nell/RadialSurface.h"
namespace orra {
#include "Game/Characters/Nell/Generated/NellScalpData.h"
#endif

// NP01 skin, brow, orbital and lip surfaces. Untouched inside the
// cervical transition below the jaw and beyond the top attachment.
inline ShellSample nellScalp( ShellVector p, ShellVector tangent ) {
	const RadialChart table = { NellScalpColumns, NellScalpRows, 1.f, 145.5f, 4.f, 1.f / 4096.f };
	return radialSurface( table, NellScalpData, p, tangent );
}
#ifndef __METAL_VERSION__
inline float pressScalp( ShellVector& p, ShellVector& tangent, float share, float shareRate, float gapCm,
						 float featherCm = .035f )
#else
inline float pressScalp( thread ShellVector& p, thread ShellVector& tangent, float share, float shareRate,
						 float gapCm, float featherCm = .035f )
#endif
{
	if ( ( share == 0.f && shareRate == 0.f ) || !( p.z > 145.75f && p.z < 164.5f ) )
		return 0.f;
	const auto s = nellScalp( p, tangent );
	const bool high = p.z >= 163.25f;
	const float ramp = high ? ( 164.5f - p.z ) * .8f : ( p.z - 145.75f ) * 1.6f;
	const float u = ramp < 1.f ? ramp : 1.f, weight = u * u * ( 3.f - 2.f * u );
	const float slope = 6.f * u * ( 1.f - u ) * ( high ? -.8f : 1.6f ) * tangent.z;
	return pressRadial( s, p, tangent, share * weight, shareRate * weight + share * slope, gapCm, featherCm );
}
#ifndef __METAL_VERSION__
} // namespace orra
#endif
