#pragma once
#ifndef __METAL_VERSION__
#include "Game/Enemies/ApplauseSkin.h"
#include <cmath>
namespace orra {
#define QUAY_IN const
#else
#define QUAY_IN constant
#endif

// X is the direction of the keel on the workpiece. Only the wave,
// the pole rings and the payment leave its coordinate system.
inline PalmVector ferryUnit( PalmVector p ) {
#ifdef __METAL_VERSION__
	return normalize( p );
#else
	return simd_normalize( p );
#endif
}
inline PalmVector ferryWaterline( PalmVector v ) {
	return PalmVector{ .4358899f * v.x - .9f * v.y, .9f * v.x + .4358899f * v.y, v.z };
}
inline float ferryArc( float x ) {
	const float v = x < 0.f ? 0.f : x > 1.f ? 1.f : x;
	return v * v * ( 3.f - 2.f * v );
}
// Seven branching currents support the face of the breaker. The first
// four loss weights are in sheet 5. The other three are in sheet 6.
// The last weight of sheet 6 is reserved for the boatman's response.
// X is the local loss and Y its derivative in the cross-stream direction.
inline int ferryChannel( float y ) {
	float value = ( y + 105.f ) / 30.f;
	return value <= 0.f ? 0 : value >= 6.f ? 6 : int( value );
}
inline V4 ferryFall( float y, V4 lower, V4 upper ) {
	if ( y <= -90.f )
		return V4{ lower.x, 0, 0, 0 };
	if ( y >= 90.f )
		return V4{ upper.z, 0, 0, 0 };
	float c = ( y + 90.f ) / 30.f;
	int i = int( c );
	i = i > 5 ? 5 : i;
	const float a = i < 4 ? lower[i] : upper[i - 4];
	const float b = i < 3 ? lower[i + 1] : upper[i - 3];
	const float t = c - float( i );
	return V4{ a + ( b - a ) * ferryArc( t ), ( b - a ) * .2f * t * ( 1.f - t ), 0, 0 };
}
// A rolling sheet. The crest curls toward the far bank after the
// lower face reaches the stonework. UV carries the two material
// coordinates required for the inverse transpose on both passes.
inline PalmVector ferryBreaker( PalmVector p, V4 uv, V4 front, V4 spill, V4 lower, V4 upper, bool direction ) {
	const float y = uv.x, z = uv.y;
	const float f = y / 129.f;
	const auto loss = ferryFall( y, lower, upper );
	const float crossScale = spill.x, shear = spill.y - .263f * front.z * loss.x;
	const float jet = uv.w == 2.f ? 1.f : 0.f;
	const float curl = front.z * ( 1.f + jet * .23f * spill.w );
	const float gain = 1.f - .947f * loss.x;
	const float height = curl * ( 1.f - .36f * f * f ) * gain;
	const float run = .23f + .77f * front.z;
	const float bend = 33.f * front.z;
	if ( direction ) {
		const float dz = z * curl * ( -.72f * f * gain / 129.f - .947f * loss.y * ( 1.f - .36f * f * f ) );
		const float dx = -2.f * bend * f / 129.f - .263f * front.z * loss.y * z;
		const float nx = p.x / run;
		const float nz = ( p.z - shear * nx ) / height;
		const float ny = ( p.y - dx * nx - dz * nz ) / crossScale;
		return ferryUnit( PalmVector{ nx, ny, nz } );
	}
	return PalmVector{ front.x + run * p.x - bend * f * f + shear * z, front.y + crossScale * y,
					   front.w + z * height };
}

inline PalmVector ferryPoint( PalmVector p, V4 uv, QUAY_IN Fingers& bones, bool direction ) {
	if ( uv.w == 1.f || uv.w == 2.f )
		return ferryBreaker( p, uv, bones.sheet[0], bones.sheet[1], bones.sheet[5], bones.sheet[6], direction );
	if ( uv.w == 3.f || uv.w == 4.f ) {
		// Hull wash and the rings at the ferrule stay in the water
		// frame, even when the boat pitches or the pole comes free.
		const bool ferrule = uv.w == 4.f;
		const auto field = bones.sheet[ferrule ? 3 : 2];
		const PalmVector scale =
			ferrule ? PalmVector{ field.z, field.z, field.w } : PalmVector{ 1.f, field.z, field.w };
		if ( direction ) {
			const PalmVector n = ferryUnit( p / scale );
			return ferrule ? n : ferryWaterline( n );
		}
		const PalmVector place = p * scale + PalmVector{ field.x, field.y, 0.f };
		const float level = bones.sheet[4].w + ( ferrule ? bones.sheet[4].x : 0.f );
		return ( ferrule ? place : ferryWaterline( place ) ) - PalmVector{ 0, 0, level };
	}
	const auto a = bones.link[int( uv.x )];
	if ( uv.w == 5.f ) {
		// Four separate fingers. The arclength from the knuckle is
		// conserved as the relaxed palm curls around the pole or coin.
		const float k = a.shift.w;
		const float t = uv.z * k;
#ifdef __METAL_VERSION__
		const float c = cos( t ), s = sin( t );
#else
		const float c = cosf( t ), s = sinf( t );
#endif
		// Outer skin lengthens around each turn. A covector along
		// that arc shortens by the reciprocal of the same factor.
		const PalmVector v = direction ? ferryUnit( PalmVector{ p.x / ( 1.f + k * uv.y ), p.y, p.z } )
									   : p - a.pivot.xyz - PalmVector{ uv.z, 0, 0 };
		PalmVector d{ c * v.x + s * v.z, v.y, c * v.z - s * v.x };
		if ( !direction ) {
			const float along = k > .00002f ? s / k : uv.z;
			const float above = k > .00002f ? ( c - 1.f ) / k : 0.f;
			d += a.pivot.xyz + PalmVector{ along, 0, above };
		}
		return moveLink( d, a, direction );
	}
	if ( uv.z <= 0.f || uv.x == uv.y )
		return moveLink( p, a, direction );
	const auto b = bones.link[int( uv.y )];
	if ( uv.z >= 1.f )
		return moveLink( p, b, direction );
	const float w = uv.z;
#ifdef __METAL_VERSION__
	const float signQ = dot( a.rotation, b.rotation ) < 0.f ? -1.f : 1.f;
	const V4 q = normalize( ( 1.f - w ) * a.rotation + ( signQ * w ) * b.rotation );
#else
	const float signQ = simd_dot( a.rotation, b.rotation ) < 0.f ? -1.f : 1.f;
	const V4 q = simd_normalize( ( 1.f - w ) * a.rotation + ( signQ * w ) * b.rotation );
#endif
	const FingerLink rotation{ q, V4{}, V4{} };
	if ( direction )
		return moveLink( p, rotation, true );
	const PalmVector centre = b.pivot.xyz;
	const PalmVector first = moveLink( centre, a, false ), second = moveLink( centre, b, false );
	return first + w * ( second - first ) + moveLink( p - centre, rotation, true );
}
#undef QUAY_IN
#ifndef __METAL_VERSION__
} // namespace orra
#endif
