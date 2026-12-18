#pragma once
#ifndef __METAL_VERSION__
#include "Game/Characters/Nell/Tissue.hpp"
namespace orra {
#endif
// Angles are radians in the skull frame. The remaining eye turns toward
// the moving target. On the other side a single loop of cartilage flares
// and retracts around the excised orbit. The deep canal stays still.
inline FleshVec listenerLoad( FleshVec p, FleshVec point, V4 uv, BodyLoad load, float aperture, bool normal ) {
	const FleshVec X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 };
	// The crown rests 42 cm above the old reference plane. The loose
	// cortex moves by millimetres inside a stationary bony return.
	if ( uv.y >= 360.f ) {
		if ( uv.y != 370.f )
			return FleshVec{};
		const float weight = uv.z * ( .51f * load.pressure.w + .31f * load.pressure.z + .18f * aperture );
		if ( normal )
			return hingeDelta( p, X, Z, .031f * weight );
		return FleshVec{ .23f * weight, -.11f * weight, .672f * weight };
	}
	point.z -= 42.f;
	if ( uv.y == 350.f ) {
		const float excursion = uv.z * aperture;
		const float lip = excursion < 0 ? -excursion : excursion;
		if ( normal ) {
			const float curl = excursion * ( .315f - .246f * uv.x );
			return hingeDelta( p, X, Y, curl );
		}
		return FleshVec{ 1.10f * lip * ( 1.f - uv.x ), -4.55f * excursion,
						 .535f * lip * ( point.z - 151.f ) / 16.f };
	}
	const float side = point.y < 0 ? -1.f : 1.f;
	const FleshVec orbit{ 3.34124f, side * 13.34364f, 156.01116f };
	const FleshVec at = point - orbit;
	if ( uv.y >= 320.f && uv.y <= 321.f ) {
		const FleshVec from = normal ? p : at;
		const FleshVec tilt = hingeDelta( from, X, Z, load.strain.w );
		return tilt + hingeDelta( from + tilt, X, Y, -load.strain.z + side * .021f * load.pressure.z );
	}
	if ( point.x < -14.f || point.z < 134.f || point.z > 191.f )
		return FleshVec{};
	const float gather = load.pressure.z;
	const float tension = load.pressure.w;
	const float r = side * point.y;
	const float front = lightFalloff( -point.x / 14.f );
	const float inner = lightFalloff( ( r > 5 ? r - 5 : 5 - r ) / 10.f ) *
						lightFalloff( ( point.z > 165 ? point.z - 165 : 165 - point.z ) / 8.4f );
	const float cheek = lightFalloff( ( r > 18 ? r - 18 : 18 - r ) / 10.f ) *
						lightFalloff( ( point.z > 146 ? point.z - 146 : 146 - point.z ) / 9.2f );
	const float upper = 1.f - lightFalloff( ( at.z + .68f ) / 1.86f );
	const float ring = lightFalloff( ( at.y * at.y + .48f * at.z * at.z ) / 53.f );
	const float lift = front * ring * ( .094f * upper - .046f * ( 1.f - upper ) ) * ( gather + .16f * tension );
	const FleshVec angle =
		hingeDelta( normal ? p : at, X, Z, lift + front * ring * .49f * load.strain.w * upper );
	if ( normal )
		return angle;
	const float pull = front * inner * ( .85f * gather + .56f * tension );
	const float centre = 1.f - lightFalloff( r / 3.f );
	return angle + FleshVec{ .36f * pull, -.52f * side * centre * pull, -1.03f * pull } +
		   ( front * cheek * tension ) * FleshVec{ .5f, -.28f * side, 1.39f };
}

#ifndef __METAL_VERSION__
} // namespace orra
#endif
