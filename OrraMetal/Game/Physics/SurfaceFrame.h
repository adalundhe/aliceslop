#pragma once
#ifdef __METAL_VERSION__
using SurfacePoint = float3;
#else
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
namespace orra {
using SurfacePoint = V3;
#endif
// Positions are relative to the rendering origin, in centimetres. Marks
// can share a storage cell across surfaces. The receiver's normal and
// projection tolerance are still required for the final test.
// Half precision suffices for cold linear pigment and roughness.
// Emission is area-weighted linear color. The fourth lane stores
// the projected hot fraction for limiting overlapping coverage.
struct SurfacePigment {
#ifdef __METAL_VERSION__
	half4 colorRough, glow;
#else
	simd_half4 colorRough, glow;
#endif
};
struct SurfaceStamp {
	V4 centreRadiusCm;
	V4 normalDepthCm;
	V4 response; // wear, compression and held powder fractions, normal tolerance in cm
#ifdef __METAL_VERSION__
	SurfacePigment pigment;
#else
	SurfacePigment pigment{};
#endif
};
struct SurfacePage {
	unsigned count, dropped, spare[2];
	unsigned cells[256]; // one conservative candidate bit per stamp
	SurfaceStamp rows[32];
};
inline int surfaceMetre( float cm ) {
	const float scaled = cm * .01f;
	const int whole = int( scaled );
	return whole - int( float( whole ) > scaled );
}
inline unsigned surfaceCellKey( int x, int y, int z ) {
	return ( unsigned( x ) * 73856093u ^ unsigned( y ) * 19349663u ^ unsigned( z ) * 83492791u ) & 255u;
}
inline unsigned surfaceCell( SurfacePoint p ) {
	return surfaceCellKey( surfaceMetre( p.x ), surfaceMetre( p.y ), surfaceMetre( p.z ) );
}
#ifdef __METAL_VERSION__
inline unsigned surfaceCandidates( const device SurfacePage& page, SurfacePoint p ) {
#else
inline unsigned surfaceCandidates( const SurfacePage& page, SurfacePoint p ) {
#endif
	return page.count ? page.cells[surfaceCell( p )] : 0u;
}
#ifndef __METAL_VERSION__
static_assert( sizeof( SurfacePigment ) == 16 && sizeof( SurfaceStamp ) == 64 &&
			   sizeof( SurfacePage ) == 3088 );
} // namespace orra
#endif
