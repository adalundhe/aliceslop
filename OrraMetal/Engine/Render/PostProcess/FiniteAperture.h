#pragma once
#ifndef ORRA_RENDER_FINITE_APERTURE_H_INCLUDED
#define ORRA_RENDER_FINITE_APERTURE_H_INCLUDED

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;

namespace engine {
namespace render {
namespace post {

struct FiniteRange {
    float scale, span, nearCm;
};
inline FiniteRange finiteRange( float nearCm, float farCm ) {
    return FiniteRange{ nearCm * farCm, farCm - nearCm, nearCm };
}
// For a rigid world-to-eye transform followed by finite reversed-Z projection,
// row Z = -q * row W + (0,0,0,b), q=n/(f-n), b=n*f/(f-n).
// Normalize by q to keep the far-plane denominator at one. Reprojection
// shifts X and Y only. This also works for asymmetric and jittered frusta.
inline FiniteRange finitePerspectiveRange( float4x4 clip ) {
    const float3 viewZ{ clip[0].z, clip[1].z, clip[2].z };
    const float3 viewW{ clip[0].w, clip[1].w, clip[2].w };
    const float inverseQ = -dot( viewW, viewW ) / dot( viewZ, viewW );
    return FiniteRange{ fma( clip[3].z, inverseQ, clip[3].w ), inverseQ, 1.f };
}
inline float depthCentimetres( FiniteRange clip, float reverseZ ) {
    return clip.scale / max( fma( reverseZ, clip.span, clip.nearCm ), 1.e-4f );
}
// Sensor radius in pixels, positive behind the focal surface. The product
// passed in by the camera is in pixel-centimetres. Reject through focus
// before converting to an absolute sampling radius.
inline float signedRadiusPx( float depthCm, float focusCm, float aperturePxCm ) {
    return aperturePxCm * ( 1.f / focusCm - 1.f / depthCm );
}
} // namespace post
} // namespace render
} // namespace engine
#endif // __METAL_VERSION__

#endif // ORRA_RENDER_FINITE_APERTURE_H_INCLUDED
