#pragma once
// Six 14×14 face interiors in city.lights order. One guard texel on all
// sides keeps a 2×2 comparison footprint inside the face at cube seams.
#ifdef __METAL_VERSION__
namespace gas {
using Pair = float2;
using Ray = float3;
#else
#include "Game/Runtime/Shared.h"
#include <cmath>
namespace orra::gas {
using Pair = V2;
using Ray = V3;
#endif
enum : unsigned { Side = 16, Faces = 6, Columns = 16, Width = Columns * Faces * Side, Capacity = 256 };
struct Footprint {
	Pair pixel, weight;
};
inline Footprint locate( unsigned slot, Ray ray ) {
#ifdef __METAL_VERSION__
	const Ray extent = abs( ray );
#else
	const Ray extent = simd_abs( ray );
#endif
	const unsigned axis = extent.x >= extent.y && extent.x >= extent.z ? 0 : extent.y >= extent.z ? 1 : 2;
	const Ray q = axis == 0 ? ray.xyz : axis == 1 ? ray.yzx : ray.zxy;
	const float distance = axis == 0 ? extent.x : axis == 1 ? extent.y : extent.z;
	if ( slot >= Capacity || distance < 2.f )
		return { Pair{ -1.f, -1.f }, Pair{ 0.f, 0.f } };
	const unsigned face = axis * 2 + unsigned( q.x < 0.f );
	const Pair tile = { float( slot % Columns * Faces + face ), float( slot / Columns ) };
	// Compute fractional weights before adding a large atlas offset.
	// A shared lamp can move to another tile after the district changes.
	const Pair local = float( Side / 2 ) - .5f + q.yz * ( float( Side / 2 - 1 ) / distance );
#ifdef __METAL_VERSION__
	const Pair base = floor( local );
#else
	const Pair base{ std::floor( local.x ), std::floor( local.y ) };
#endif
	return { tile * float( Side ) + base + 1.f, local - base };
}
#ifdef __METAL_VERSION__
inline float access( texture2d<ushort> atlas, uint slot, float3 ray ) {
	const Footprint sample = locate( slot, ray );
	const float2 p = sample.pixel;
	if ( p.x < 0.f || p.y >= float( atlas.get_height() / Side * Side ) )
		return 1.f;
	constexpr sampler point( filter::nearest, address::clamp_to_edge );
	ushort4 plane = atlas.gather( point, p / float2( Width, atlas.get_height() ) );
	// Compare against each first-hit plane at this exact direction. Filtering
	// depth first would open false gaps at walls and shadow clear paving.
	ushort4 axis = plane >> 14;
	float4 cm = select( float4( ray.x ), float4( ray.y ), axis == 1 );
	cm = select( cm, float4( ray.z ), axis == 2 );
	cm = select( cm, -cm, ( plane & 8192 ) != 0 );
	float4 visibility = step( cm - 2.f, float4( plane & 8191 ) * .25f );
	visibility = select( visibility, float4( 1 ), axis == 3 );
	// Only non-axis-aligned first hits carry an extra plane. Equal
	// neighbours share one gather. Unallocated tags stay transparent.
	if ( any( ( axis == 3 ) & ( plane != 65535u ) ) ) {
		const uint height = atlas.get_height();
		const uint body = height / Side * Side;
		const uint count = ( height - body ) * ( Width / 4 );
		ushort4 remaining = plane;
		for ( uint i = 0; i < 4; ++i ) {
			uint key = uint( remaining[i] ) - 0xc000u;
			if ( key >= count )
				continue;
			uint2 at = uint2( key % ( Width / 2 ) * 2 + 1, body + key / ( Width / 2 ) * 2 + 1 );
			float4 coeff =
				float4( as_type<half4>( atlas.gather( point, float2( at ) / float2( Width, height ) ) ) );
			const float seen = step( dot( coeff.xyz, ray ) - 2.f, coeff.w );
			bool4 same = plane == remaining[i];
			visibility = select( visibility, float4( seen ), same );
			remaining = select( remaining, ushort4( 65535 ), same );
		}
	}
	// MSL gather order is (-,+), (+,+), (+,-), (-,-).
	float2 t = sample.weight;
	return mix( mix( visibility.w, visibility.z, t.x ), mix( visibility.x, visibility.y, t.x ), t.y );
}
#endif
}
