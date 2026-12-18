#pragma once
#ifdef __METAL_VERSION__
namespace air_motion {
using Vec = float3;
using Coeff = float4;
#else
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <cmath>
namespace orra::physics::air_motion {
using Vec = V3;
using Coeff = V4;
using std::cos;
using std::sin;
using std::sqrt;
#endif

// Three successive transverse shears in centimetres. Every shear has
// determinant one and leaves vertical flux invariant even at full gust.
// Displacements share one moving spatial phase across observer origins,
// spectral bins, simulation intervals and the aperture sample.
struct Domain {
	Coeff phase;	 // x, y, x fine phases in radians. w = radius scale in mm
	Coeff amplitude; // three displacement amplitudes in cm
	Coeff change;	 // their derivatives, cm/s
	Coeff drift;	 // phase velocity, rad/s
	Coeff lateral;	 // slopes across the perpendicular horizontal, rad/cm
	Coeff vertical;	 // slopes across height, rad/cm
};
struct History {
	Domain now, prior;
};
inline float response( Domain f, float radiusCm ) {
	const float size = 10.f * radiusCm / f.phase.w;
	return 1.f / sqrt( 1.f + size * size );
}
inline Vec angles( Domain f, Vec p ) {
	return f.phase.xyz + f.lateral.xyz * p.yxy + f.vertical.xyz * p.z;
}
inline Vec advected( Domain f, Vec p, float radiusCm ) {
	const Vec a = f.amplitude.xyz * response( f, radiusCm );
	const Vec t = angles( f, p );
	const float x = a.x * sin( t.x );
	const float y = a.y * sin( t.y + f.lateral.y * x );
	p.x += x + a.z * sin( t.z + f.lateral.z * y );
	p.y += y;
	return p;
}
inline Vec displaced( Domain f, Vec p, Vec velocityCmps, float seconds, float radiusCm ) {
	// Frozen amplitude along the short characteristic. Translation
	// advances in the same moving field as the observed endpoint.
	f.phase += f.drift * seconds;
	return advected( f, p + velocityCmps * seconds, radiusCm );
}
inline Vec reference( Domain f, Vec p, float radiusCm ) {
	const Vec a = f.amplitude.xyz * response( f, radiusCm );
	const Vec t = angles( f, p );
	const float x = a.z * sin( t.z );
	const float y = a.y * sin( t.y - f.lateral.y * x );
	p.x -= x + a.x * sin( t.x - f.lateral.x * y );
	p.y -= y;
	return p;
}
// Tangent of advected() along the straight reference trajectory, including
// changes to both phase and amplitude. Velocity in cm/s.
inline Vec tangent( Domain f, Vec p, Vec vel, float radiusCm ) {
	const float factor = response( f, radiusCm );
	const Vec a = f.amplitude.xyz * factor, change = f.change.xyz * factor;
	const Vec t = angles( f, p );
	const Vec rate = f.drift.xyz + f.lateral.xyz * vel.yxy + f.vertical.xyz * vel.z;
	const float sx = sin( t.x );
	const float u = t.y + f.lateral.y * ( a.x * sx );
	const float sy = sin( u );
	const float v = t.z + f.lateral.z * ( a.y * sy );
	const float dx = change.x * sx + a.x * cos( t.x ) * rate.x;
	const float dy = change.y * sy + a.y * cos( u ) * ( rate.y + f.lateral.y * dx );
	vel.x += dx + change.z * sin( v ) + a.z * cos( v ) * ( rate.z + f.lateral.z * dy );
	vel.y += dy;
	return vel;
}
inline Vec incidentMps( Domain f, Vec world, Vec uniformMps, float radiusCm ) {
	// Receivers are already at their physical location.
	if ( f.amplitude.x == 0.f && f.change.x == 0.f )
		return uniformMps;
	const Vec u = .01f * tangent( f, reference( f, world, radiusCm ), 100.f * uniformMps, radiusCm );
	return Vec{ u.x, u.y, uniformMps.z };
}
} // namespace air_motion
