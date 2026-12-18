#pragma once
// One table of visible recipients for both importer tests and Metal. Local
// links can share coordinates even when they are metres apart in motion.
#ifndef __METAL_VERSION__
#include "Game/Runtime/Shared.h"
namespace orra {
using MarkCodes = simd_uint4;
#else
using MarkCodes = uint4;
#endif
struct SurfaceMark {
	V4 site;		// bind cm, part
	V4 axis;		// outward in bind chart, tangent angle
	V4 shape;		// radius and long radius in cm, severity, age in seconds
	MarkCodes info; // change, material, debris, reserved
};
struct SurfaceMarks {
	MarkCodes bounds; // resident rows, aggregate anatomical mask
	SurfaceMark rows[12];
};

inline unsigned markBit( int part ) {
	return part >= 0 && part < 24 ? 1u << unsigned( part ) : 0;
}

inline int vowSite( int part ) {
	if ( part >= 20 && part <= 24 )
		return 5;
	if ( part == 25 || part == 26 )
		return part == 25 ? 12 : 15;
	return part >= 27 && part < 30 ? part - 7 : part;
}

inline int applauseSite( V4 uv, float up ) {
	if ( uv.w == 3.f )
		return uv.y == 370.f ? 16 : uv.y >= 320.f && uv.y <= 331.f ? 15 : 14;
	const int n = int( uv.w ) - 1;
	if ( uv.x >= .5f || uv.x <= -.5f )
		return 7 * n + 1 + int( uv.y - float( 200 + 5 * n ) + .5f );
	return 7 * n + ( ( uv.z >= 336.f && uv.z < 352.f ) || up < -46.2f ? 6 : 0 );
}

// A garment and the flesh beneath it occupy the same anatomical region.
// Only neighbouring joints blend across a seam. The guard, pendants,
// eyes and eyelashes must never inherit a blade or sleeve mark.
inline unsigned nellSites( V4 p, V4 uv ) {
	int chart = uv.w < 0.f ? 4 : int( uv.w );
	int mat = int( p.w );
	if ( chart == 8 )
		return markBit( 20 );
	if ( chart == 1 || chart == 2 ) {
		int side = chart - 1;
		// A material can appear on both the mount and the glove.
		if ( mountChart( uv ) && ( mat == 6 || mat == 7 ) )
			return markBit( 18 + side );
		int arm = 3 + 3 * side;
		if ( gloveChart( uv ) && ( mat == 5 || mat == 6 || mat == 9 ) )
			return markBit( arm + 2 );
		if ( p.z < 93.f )
			return markBit( arm + 1 ) | markBit( arm + 2 );
		if ( p.z > 116.f )
			return markBit( arm ) | ( p.z > 129.f ? markBit( 1 ) : 0u );
		return markBit( arm ) | markBit( arm + 1 );
	}
	if ( chart == 4 ) {
		if ( mat == 12 || mat == 14 || mat == 15 || mat == 7 || mat == 8 )
			return 0;
		if ( uv.w < 0.f || p.z < 148.f )
			return markBit( 15 ) | markBit( 2 ) | markBit( 1 );
		return markBit( 2 );
	}
	if ( chart == 3 || chart == 7 ) {
		if ( p.z > 135.f )
			return markBit( 1 ) | markBit( 15 ) | markBit( p.y < 0.f ? 3 : 6 );
		if ( p.z > 114.f )
			return markBit( 1 ) | markBit( 17 ) | markBit( 16 );
		if ( p.z > 87.f )
			return markBit( 0 ) | markBit( 16 ) | markBit( 17 );
		return markBit( 0 ) | markBit( p.y < 0.f ? 9 : 12 );
	}
	if ( chart == 5 || chart == 6 ) {
		int thigh = chart == 5 ? 9 : 12;
		if ( p.z > 72.f )
			return markBit( thigh ) | markBit( 0 );
		if ( p.z < 22.f )
			return markBit( thigh + 2 ) | markBit( thigh + 1 );
		return markBit( thigh ) | markBit( thigh + 1 );
	}
	return 0;
}
#ifndef __METAL_VERSION__
static_assert( sizeof( SurfaceMark ) == 64 && sizeof( SurfaceMarks ) == 784 );
}
#endif
