#pragma once
#ifndef ORRA_RENDER_VISUALS_FILM_SURFACE_H
#define ORRA_RENDER_VISUALS_FILM_SURFACE_H

// Thickness is measured perpendicular to the local surface in millimetres.
// The same coat is sampled for direct illumination and reflected radiance.
namespace engine {
namespace render {
namespace visuals {
#ifndef __METAL_VERSION__
inline constexpr float kAaaLiquidFilmRoughness = 0.045f;
#endif

// The supplied surface buffer shares its xyz channels between an ordinary
// opaque hit normal and the integrated normal of a wet interface. A mixed
// MSAA pixel must retain both direction and wet area. 128^2 leaves headroom
// for the half-precision squared norm, and makes a dry sample's maximum
// contribution to the reconstructed wet area 2^-14. The w channel is
// positive only for a paid reflection. A dry pixel only supplies direction.
inline float filmDirectionScale( float fraction ) {
	return fraction > 0.f ? 128.f * fraction : ( 1.f / 128.f );
}
inline float filmAreaFromDirection( float magnitude ) {
	const float area = magnitude * ( 1.f / 128.f );
	return area > 1.f ? 1.f : area;
}
inline bool traceFilmReturn( float roughness, float coverage, float cutoff, float floorAmount ) {
	return roughness <= cutoff || coverage >= floorAmount;
}

// Pack only the two dimensionless coefficients in RGBA16Float. The
// premultiplied incident RGB stays in scene units. A common power of two
// keeps even four full-weight samples below 65504 when accumulated, and
// keeps low-weight widths distinct through MSAA. Zero tags dry normals.
inline float filmTransferCode( float weight ) {
	return weight * 8192.f;
}
inline float filmTransferWeight( float code ) {
	return code * ( 1.f / 8192.f );
}
inline float filmWidthCode( float width, float transferCode ) {
	return ( width + 1.f / 128.f ) * transferCode;
}
inline float filmWidthFromCode( float widthCode, float transferCode ) {
	if ( transferCode <= 0.f )
		return 0.f;
	const float w = widthCode / transferCode - 1.f / 128.f;
	return w <= 0.f ? 0.f : ( w >= 1.f ? 1.f : w );
}

inline float filmContactCoverage( float filmMm, bool iridescent ) {
	const float fraction = filmMm / ( iridescent ? 0.00008f : 0.12f );
	return fraction <= 0.f ? 0.f : ( fraction >= 1.f ? 1.f : fraction );
}
inline float filmSurfaceRoughness( float aged, float liquid, float filmMm, bool iridescent, float meniscus ) {
	const float fill = iridescent ? filmContactCoverage( filmMm, true ) : filmMm * 1.5f;
	// Endpoints have to round-trip even when the substrate is very rough.
	if ( fill >= 1.f )
		return liquid;
	const float top = aged + ( liquid - aged ) * ( fill > 0.f ? fill : 0.f );
	return top + ( liquid - top ) * ( 0.70f * meniscus );
}
} // namespace visuals
} // namespace render
} // namespace engine
#endif
