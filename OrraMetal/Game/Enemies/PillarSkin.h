#pragma once
#ifndef __METAL_VERSION__
#include "Game/Enemies/ApplauseSkin.h"
namespace orra {
#define PILLAR_READ const
#else
#define PILLAR_READ constant
#endif
// The sliding knee cups and hinged toes share the drive of their parent.
// Distinguish the line of stitches from both saddle strips.
enum PillarSite {
	PillarBelt,
	PillarRib,
	PillarFlank,
	PillarHelm,
	PillarCollar,
	PillarCup,
	PillarCounterCup,
	PillarArm,
	PillarCuff,
	PillarHand,
	PillarGrip,
	PillarCounterArm,
	PillarCounterCuff,
	PillarCounterHand,
	PillarCounterGrip,
	PillarThigh,
	PillarShin,
	PillarBoot,
	PillarCounterThigh,
	PillarCounterShin,
	PillarCounterBoot,
	PillarArch,
	PillarWeb,
	PillarThread,
	PillarCount
};
inline int pillarSite( int link, int kind ) {
	if ( link <= 9 )
		return link;
	if ( link <= 12 )
		return PillarGrip;
	if ( link <= 15 )
		return link - 2;
	if ( link <= 18 )
		return PillarCounterGrip;
	if ( link <= 24 )
		return link - 4;
	if ( link == 25 || link == 26 )
		return link == 25 ? PillarShin : PillarCounterShin;
	if ( link == 27 || link == 28 )
		return link == 27 ? PillarBoot : PillarCounterBoot;
	if ( link == 29 )
		return PillarArch;
	return kind == 8 ? PillarThread : PillarWeb;
}
// Clubs on one drive have their own bind coordinates. Keep marks on the
// sliding cup off the shank, and impressions on the toes off the heel.
inline PalmVector pillarChart( PalmVector p, int link ) {
	if ( ( link >= 11 && link <= 12 ) || ( link >= 17 && link <= 18 ) || ( link >= 25 && link <= 28 ) )
		p.x += 180.f * float( link );
	return p;
}
// Flatten buckled plates in their own depth axis. The unit normal goes
// through the inverse transpose in the exact same material coordinates.
inline PalmVector pillarCrush( PalmVector p, float depth, bool direction ) {
	if ( depth == 0.f )
		return p;
	const float scale = 1.f - .10f * depth;
	if ( !direction ) {
		p.x *= scale;
		return p;
	}
	p.x /= scale;
#ifdef __METAL_VERSION__
	return normalize( p );
#else
	return simd_normalize( p );
#endif
}
// Each plate owns its local space. The diagonal suspension is cut flat
// at 64 cm. Its binding and saddle stitches share the cloth positions.
// Carry the inverse transpose of both local slopes through the bend.
inline PalmVector pillarPoint( PalmVector p, V4 uv, PILLAR_READ Fingers& joints, bool direction ) {
	const int id = int( uv.w );
	if ( id == 5 || id == 29 )
		p = pillarCrush( p, joints.link[id].pivot.w, direction );
	if ( id < 30 )
		return moveLink( p, joints.link[id], direction );
	const auto anchor = joints.sheet[0];
	const auto out = joints.sheet[1];
	const auto across = joints.sheet[2];
	const auto along = joints.sheet[3];
	const float t = uv.y;
	const float bow = 4.f * t * ( 1.f - t );
	const float difference = across.w - out.w;
	const float draw = out.w + uv.z * difference;
	if ( !direction )
		return anchor.xyz + out.xyz * ( p.x + bow * draw ) + across.xyz * p.y + along.xyz * ( anchor.w * t );
	const float dy = uv.x == 8.f ? bow * difference * .5f : 0.f;
	const float dz = 4.f * ( 1.f - 2.f * t ) * draw;
	const PalmVector normal =
		out.xyz * p.x + across.xyz * ( p.y - p.x * dy ) + along.xyz * ( ( 64.f * p.z - p.x * dz ) / anchor.w );
#ifdef __METAL_VERSION__
	return normalize( normal );
#else
	return simd_normalize( normal );
#endif
}
#undef PILLAR_READ
#ifndef __METAL_VERSION__
}
#endif
