#pragma once
#ifdef __METAL_VERSION__
namespace transport {
#else
#include "Game/Lighting/Transport.h"
namespace orra::transport {
#endif

// A sight line D passes at impact vector B (in sphere radii) from centre.
// Each direction below is axial*D + lateral*B. Refraction through a
// sphere turns the ray twice by i-t. Return the interior direction too,
// so the second interface is at its real position even in the near field.
struct SphereLens {
	float cosI, cosT;
	float insideAxis, insideSide;
	float exitAxis, exitSide;
	float reflectedAxis, reflectedSide;
	float fresnel;
};
inline SphereLens waterSphere( float impactSquared, float eta ) {
	const float r2 = impactSquared < 0.f ? 0.f : ( impactSquared > 1.f ? 1.f : impactSquared );
	const float ci = sqrt( 1.f - r2 );
	const Interface entry = dielectric( ci, eta );
	const float ct = entry.cosT;
	const float k = ct - eta * ci;
	const float c = eta + ci * k;
	return {
		ci, ct, c, -k, 1.f - 2.f * r2 * k * k, -2.f * c * k, 1.f - 2.f * ci * ci, 2.f * ci, entry.reflection };
}

// Direct and internally reflected energy remain distinct from the
// projected disc area. Internal paths are grouped by parity. This fits
// both energy and the transparent, equal-index limit without a branch
// on the number of reflections.
inline Slab spherePower( float face, float absorptionCm, float distanceCm ) {
	return plate( face, exp( -absorptionCm * distanceCm ) );
}
}
