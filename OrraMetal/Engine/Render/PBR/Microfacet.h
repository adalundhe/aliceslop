#pragma once
#ifndef ORRA_RENDER_MICROFACET_H_INCLUDED
#define ORRA_RENDER_MICROFACET_H_INCLUDED
// Shared FP32 GGX arithmetic. Keep material roughness, light extent, and
// footprint integration separate. A delta distribution is not a float.
// Limit only the singular slope to the resolution of a unit float.
#ifdef __METAL_VERSION__
#include <metal_stdlib>
#endif
namespace engine {
namespace render {
namespace microfacet {
inline float positive( float width ) {
	return width < 0x1p-23f ? 0x1p-23f : width;
}
inline float slope( float perceptual ) {
	const float radius = perceptual < 0.f ? 0.f : ( perceptual > 1.f ? 1.f : perceptual );
	return positive( radius * radius );
}
#ifdef __METAL_VERSION__
// Heitz visible-normal sampling. Pass the stratified pair after the
// sampler's chosen tail trim. Only a delta reflects exactly along N.
// A prefiltered field is supplied at the mirror direction by its producer.
inline metal::float3 reflectionDirection( metal::float3 V, metal::float3 N, float roughness, metal::float2 xi,
										  bool prefiltered = false ) {
	using namespace metal;
	if ( prefiltered || roughness <= 0.f )
		return reflect( -V, N );
	const float alpha = slope( roughness );
	// Duff's signed orthonormal basis stays stable at both poles.
	const float signZ = N.z >= 0.f ? 1.f : -1.f;
	const float a = -1.f / ( signZ + N.z );
	const float b = N.x * N.y * a;
	const float3 T = float3( 1.f + signZ * N.x * N.x * a, signZ * b, -signZ * N.x );
	const float3 B = float3( b, signZ + N.y * N.y * a, -N.y );
	const float3 stretched =
		normalize( float3( alpha * dot( V, T ), alpha * dot( V, B ), max( dot( V, N ), 0.001f ) ) );
	const float len2 = dot( stretched.xy, stretched.xy );
	const float3 t1 =
		len2 > 0.f ? float3( -stretched.y, stretched.x, 0.f ) * rsqrt( len2 ) : float3( 1.f, 0.f, 0.f );
	const float3 t2 = cross( stretched, t1 );
	const float radius = sqrt( saturate( xi.x ) ), phi = 6.283185307179586f * xi.y;
	const float x = radius * cos( phi );
	const float y = mix( sqrt( max( 0.f, 1.f - x * x ) ), radius * sin( phi ), .5f * ( 1.f + stretched.z ) );
	const float3 projected = x * t1 + y * t2 + sqrt( max( 0.f, 1.f - x * x - y * y ) ) * stretched;
	const float3 raw = alpha * ( T * projected.x + B * projected.y ) + N * max( 0.f, projected.z );
	const float3 ray = reflect( -V, normalize( raw ) );
	return dot( ray, N ) > 0.f ? ray : reflect( -V, N );
}
#endif
// Do not derive sin^2 from 1 - dot(N,H)^2. At a narrow highlight
// normalizing (V+L) can round dot(N,H) to one on one backend, and
// to the adjacent float on another. Their transverse difference still
// resolves angular separation on both the CPU and GPU.
struct Angle {
	float sinSq, cosSq;
};
template <class Vector> inline Angle angle( Vector n, Vector h, float cosH ) {
	if ( cosH <= 0.f )
		return { 1.f, 0.f };
	const float x = n.y * h.z - n.z * h.y;
	const float y = n.z * h.x - n.x * h.z;
	const float z = n.x * h.y - n.y * h.x;
	const float c = cosH > 1.f ? 1.f : cosH;
	return { x * x + y * y + z * z, c * c };
}
// For a sphere light, power can be the unbroadened slope squared.
inline float distribution( Angle halfAngle, float slopeSq, float power ) {
	const float den = halfAngle.sinSq + halfAngle.cosSq * slopeSq;
	return power / ( 3.14159265358979323846f * den * den );
}
inline float distribution( Angle halfAngle, float slopeSq ) {
	return distribution( halfAngle, slopeSq, slopeSq );
}
inline float anisotropic( float cosH, float tx, float by, float ax, float ay ) {
	const float d = tx * tx + by * by + cosH * cosH;
	return 1.f / ( 3.14159265358979323846f * ax * ay * d * d );
}
} // namespace microfacet
} // namespace render
} // namespace engine
#endif
