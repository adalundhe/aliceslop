#pragma once
#ifndef __METAL_VERSION__
#include "Game/Lighting/Transport.h"
#endif
#ifdef __METAL_VERSION__
namespace wet_path {
using namespace metal;
using Ray = float3;
using Plan = float2;
#else
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <cmath>
namespace orra::physics::wet_path {
using Ray = V3;
using Plan = V2;
using std::sqrt;
#endif

// Query one physical dielectric boundary. View points out, toward the
// observer. The normal points into the incident medium. The caller
// supplies phase indices in the same reference medium. No scattering,
// attenuation or radiance is assigned to this geometrical observation.
struct Paths {
	bool valid, enters;
	Ray incident, reflected, transmitted;
	float reflectance;
};
inline float inner( Ray a, Ray b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline Paths boundary( Ray view, Ray outward, float fromIndex, float intoIndex ) {
	const auto v2 = inner( view, view ), n2 = inner( outward, outward );
	if ( !( v2 > 0.f && v2 < 1.e34f && n2 > 0.f && n2 < 1.e34f && fromIndex >= 1.f && fromIndex <= 10.f &&
			intoIndex >= 1.f && intoIndex <= 10.f ) )
		return {};
	const auto v = view / sqrt( v2 ), n = outward / sqrt( n2 );
	const auto dotI = inner( n, v );
	if ( !( dotI >= 0.f ) )
		return {};
	const float mu = dotI > 1.f ? 1.f : dotI;
	const auto eta = fromIndex / intoIndex;
	const auto pair = transport::dielectric( mu, eta );
	const auto reflected = 2.f * mu * n - v;
	if ( !( pair.cosT > 0.f ) )
		return { true, false, -v, reflected, {}, pair.reflection };
	const auto into = ( eta * mu - pair.cosT ) * n - eta * v;
	return { true, true, -v, reflected, into, pair.reflection };
}

// Intersect the transmitted direction with the actual bed plane at the
// entry XY. Use a vertical column in cm. A projected intercept beyond
// the current facet still needs to be clipped to the next real face.
// Pore storage is never part of this path. The straight and refracted
// offsets share the upper origin. Subtract them exactly once if a
// consumer starts from an unrefracted lower intersection.
struct Crossing {
	bool valid;
	float pathCm;
	Plan offsetCm;
};
inline Crossing toBed( Ray direction, float verticalCm, Plan bedGrade ) {
	const float square = inner( direction, direction );
	if ( !( square > 0.f && square < 1.e34f ) )
		return {};
	const float closing = direction.x * bedGrade.x + direction.y * bedGrade.y - direction.z;
	if ( !( verticalCm > 0.f && verticalCm < 1.e8f && closing > 0.f && closing < 1.e8f ) )
		return {};
	const auto travel = verticalCm / closing;
	const auto length = travel * sqrt( square );
	if ( !( length > 0.f && length < 1.e8f ) )
		return {};
	return { true, length, direction.xy * travel };
}
}
