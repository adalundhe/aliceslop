#pragma once
#ifndef __METAL_VERSION__
#include "Game/Enemies/ApplauseSkin.h"
#endif
#ifdef __METAL_VERSION__
#define COURT_SPACE constant
#else
namespace orra {
#define COURT_SPACE const
#endif

// Shared by the material and contact readers. Keep the steel under the
// cheek separate from the porcelain shell which rides on it.
enum CourtSite {
	CourtMask,
	CourtTemple,
	CourtRunner,
	CourtEyeLeft,
	CourtEyeRight,
	CourtOrbit,
	CourtThroat,
	CourtChest,
	CourtSpring,
	CourtPlunger,
	CourtCatch,
	CourtKey,
	CourtHemLeft,
	CourtHemRight,
	CourtSleeveLeft,
	CourtSleeveRight,
	CourtCoat,
	CourtLeather,
	CourtKnee,
	CourtAxle,
	CourtRoller,
	CourtRamLeft,
	CourtRamRight,
	CourtCount
};

inline int courtSite( int material, int pair, int tag ) {
	if ( material == 43 )
		return pair == 24 ? CourtTemple : CourtMask;
	if ( material == 44 )
		return pair == 6 ? CourtEyeLeft : CourtEyeRight;
	if ( material == 35 )
		return CourtLeather;
	if ( material == 37 ) {
		if ( pair == 559 || pair == 16 )
			return CourtHemLeft;
		if ( pair == 625 || pair == 18 )
			return CourtHemRight;
		if ( pair == 11 || pair == 388 || pair == 452 )
			return CourtSleeveLeft;
		if ( pair == 12 || pair == 420 || pair == 484 )
			return CourtSleeveRight;
		return CourtCoat;
	}
	if ( material != 33 )
		return CourtCount;
	switch ( tag ) {
		case 102:
			return CourtRunner;
		case 107:
		case 125:
		case 126:
		case 127:
			return CourtOrbit;
		case 108:
		case 118:
		case 119:
			return CourtChest;
		case 110:
			return CourtSpring;
		case 111:
		case 112:
			return CourtPlunger;
		case 113:
			return CourtCatch;
		case 114:
		case 116:
			return CourtKnee;
		case 115:
			return pair == 1 ? CourtAxle : CourtRoller;
		case 120:
		case 121:
			return CourtThroat;
		case 122:
			return pair == 4 ? CourtChest : pair <= 20 ? CourtRamLeft : CourtRamRight;
		case 123:
			return CourtKey;
		default:
			return CourtCount;
	}
}

// The cloth chart occupies uv.xy. The pair lives in uv.w, with its
// second index biased by one and its weight in uv.z. Rigid castings
// never go through a skin blend, including the separated temple plate.
inline PalmVector courtPoint( PalmVector p, V4 uv, COURT_SPACE Fingers& bones, bool direction ) {
	const int pair = int( uv.w );
	const int first = pair & 31;
	const int last = ( pair >> 5 ) - 1;
	const auto a = bones.link[first];
	if ( last < 0 )
		return moveLink( p, a, direction );
	const auto b = bones.link[last];
	const float t = uv.z;
	if ( first == 4 && last == 9 ) {
		// The two end faces of the spring are seated on the fixed
		// bridge and travelling plunger, respectively. The shaft is
		// parallel to rest Z. Transform the normal by inverse transpose.
		if ( direction ) {
			if ( t > 0.f && t < 1.f )
				p.z /= 1.f - b.shift.w / 82.f;
#ifdef __METAL_VERSION__
			return normalize( moveLink( p, a, true ) );
#else
			return simd_normalize( moveLink( p, a, true ) );
#endif
		}
		return moveLink( p, a, false ) + ( b.shift.xyz - a.shift.xyz ) * t;
	}
	if ( t <= 0.f )
		return moveLink( p, a, direction );
	if ( t >= 1.f )
		return moveLink( p, b, direction );
	const V4 qa = a.rotation;
#ifdef __METAL_VERSION__
	const V4 qb = dot( qa, b.rotation ) < 0.f ? -b.rotation : b.rotation;
	const auto q = normalize( qa + t * ( qb - qa ) );
#else
	const V4 qb = simd_dot( qa, b.rotation ) < 0.f ? -b.rotation : b.rotation;
	const auto q = simd_normalize( qa + t * ( qb - qa ) );
#endif
	const FingerLink orientation{ q, V4{}, V4{} };
	if ( direction )
		return moveLink( p, orientation, true );
	const auto hinge = b.pivot.xyz;
	const auto start = moveLink( hinge, a, false );
	return start + t * ( moveLink( hinge, b, false ) - start ) + moveLink( p - hinge, orientation, true );
}
#undef COURT_SPACE
#ifndef __METAL_VERSION__
} // namespace orra
#endif
