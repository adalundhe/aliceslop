#pragma once
#ifdef __METAL_VERSION__
using FaceVec = float3;
#define FACE_POSE constant FacePose&
#define FACE_FIELDS const device FaceDelta*
#define FACE_NORMAL thread FaceVec&
#define FACE_CROSS cross
#else
#include "Game/Runtime/Shared.h"
namespace orra {
using FaceVec = V3;
#define FACE_POSE const FacePose&
#define FACE_FIELDS const FaceDelta*
#define FACE_NORMAL FaceVec&
#define FACE_CROSS simd_cross
#endif

inline unsigned faceCount( unsigned h ) {
	return h & 31u;
}
inline unsigned faceStart( unsigned h ) {
	return ( h >> 5 ) & 0x3fffffu;
}

inline float facialWeight( FACE_POSE pose, unsigned id ) {
	return pose.channel[id >> 2][id & 3u];
}

// Independent NP01 action continues across a protective closure. Blend
// out *only* the remaining aperture over the closing lid, retaining the
// corners, cheek, arch and mouth. The final five bits encode that mask.
inline FaceVec flexSite( FACE_POSE pose, unsigned range, FACE_FIELDS fields, FaceVec p, FaceVec quiet,
						 bool shading, FACE_NORMAL normal ) {
	float gate = p.y < 0.f ? pose.gate.z : pose.gate.y;
	FaceVec local = p + quiet * ( 1.f - float( range >> 27 ) * ( gate * ( 1.f / 31.f ) ) );
	FaceVec dn = {};
	for ( unsigned k = faceStart( range ), end = k + faceCount( range ); k < end; ++k ) {
		auto d = fields[k];
		float weight = facialWeight( pose, unsigned( d.layer ) );
		local += FaceVec{ float( d.x ), float( d.y ), float( d.z ) } * ( weight * .0001f );
		if ( shading )
			dn += FaceVec{ float( d.nx ), float( d.ny ), float( d.nz ) } * ( weight * ( 1.f / 8192.f ) );
	}
	if ( shading )
		normal += dn;
	return local;
}

// The shader also transports the authored normal in its optical basis.
// Only move the actual globe here to avoid turning the iris twice.
inline FaceVec turnGlobe( FACE_POSE pose, FaceVec local ) {
	int side = local.y < 0.f ? 1 : 0;
	float sign = side ? 1.f : -1.f;
	FaceVec origin = { 6.15764f, -sign * 3.04519f, 154.921f + sign * .015f };
	auto q = pose.globe[side];
	FaceVec v = local - origin;
	float retreat = -.045f * ( side ? pose.gate.z : pose.gate.y );
	return local + 2.f * FACE_CROSS( q.xyz, FACE_CROSS( q.xyz, v ) + q.w * v ) + FaceVec{ retreat, 0.f, 0.f };
}

#undef FACE_POSE
#undef FACE_FIELDS
#undef FACE_NORMAL
#undef FACE_CROSS
#ifndef __METAL_VERSION__
} // namespace orra
#endif
