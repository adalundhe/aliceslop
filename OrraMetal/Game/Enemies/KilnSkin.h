#pragma once
#ifndef __METAL_VERSION__
#include "Game/Enemies/ApplauseSkin.h"
namespace orra {
#define KILN_IN const
#else
#define KILN_IN constant
#endif

// OKH1 mounts twelve individual porcelain crowns. Each has a root,
// a distal shell and a sealed fracture face. Ordinary stock retains
// its region number in uv.w. Only armed charts accept reciprocal marks.
inline int kilnSite( V4 uv ) {
	if ( uv.x == 9 && uv.w >= 5.f )
		return ( int( uv.w ) - 5 ) / 3;
	const int k = int( uv.z );
	return k == 4 ? 12 : k == 5 ? 13 : k == 11 ? 14 : k == 15 ? 15 : -1;
}
inline int kilnSlice( V4 uv ) {
	return uv.x == 9 && uv.w >= 5.f ? ( int( uv.w ) - 5 ) % 3 : 0;
}
inline float kilnRetainedCm( V4 uv, KILN_IN Fingers& frames ) {
	const int slice = kilnSlice( uv );
	if ( !slice )
		return 1.f;
	const bool broken = ( frames.detached & ( 1u << unsigned( kilnSite( uv ) ) ) ) != 0;
	return ( slice == 2 ) == broken ? 1.f : -1.f;
}

// The castings are rigid. A cylinder and its ram share a line of
// action but keep opposite attachment points. No length change in
// either turned part or its machining marks. Local +X is the shaft.
inline PalmVector kilnPoint( PalmVector p, V4 uv, KILN_IN Fingers& frames, bool direction ) {
	const int chart = int( uv.z );
	if ( chart == 46 )
		return moveLink( p, FingerLink{ frames.pad[0].centre, frames.pad[0].front, V4{} }, direction );
	if ( chart < 30 )
		return moveLink( p, frames.link[chart], direction );
	const int pair = ( chart - 30 ) & ~1;
	const auto span = frames.link[pair + 1].pivot;
	if ( ( chart & 1 ) && !direction )
		p.x += span.w;
	return moveLink( p, FingerLink{ frames.link[pair].pivot, span, V4{} }, direction );
}
#undef KILN_IN
#ifndef __METAL_VERSION__
}
#endif
