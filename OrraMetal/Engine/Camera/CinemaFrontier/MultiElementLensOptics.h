#pragma once
#ifndef ORRA_CINEMA_FRONTIER_MULTI_ELEMENT_LENS_OPTICS_H_INCLUDED
#define ORRA_CINEMA_FRONTIER_MULTI_ELEMENT_LENS_OPTICS_H_INCLUDED

// ============================================================================
// Shared C++20 / Metal Shading Language (MSL) ABI for Multi-Element Optical
// Lens Tracing, 4D Polynomial Optical Transfer Fit, LoCA, True Bokeh Character,
// Mechanical Cat's-Eye Vignetting & Pairwise (i,j) Thin-Film Spectral Ghosts
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_CF_FLOAT2 float2
#define ORRA_CF_FLOAT3 float3
#define ORRA_CF_FLOAT4 float4
#define ORRA_CF_CONST constant
#else
#include <cstdint>
#include <simd/simd.h>
#define ORRA_CF_FLOAT2 simd_float2
#define ORRA_CF_FLOAT3 simd_float3
#define ORRA_CF_FLOAT4 simd_float4
#define ORRA_CF_CONST inline constexpr
#endif

namespace engine {
namespace camera {
namespace cinema_frontier {

#ifndef __METAL_VERSION__
ORRA_CF_CONST float kLensFrontierPi = 3.14159265358979323846f;
ORRA_CF_CONST float kLensFrontierTwoPi = 6.28318530717958647692f;
#endif

enum LensOpticsFeatureFlags : uint32_t {
	kLensFlagDistortion4D = 1u << 0u,
	kLensFlagLateralCa = 1u << 1u,
	kLensFlagLongitudinalCa = 1u << 2u,
	kLensFlagBokehPsf = 1u << 3u,
	kLensFlagCatsEyeVignette = 1u << 4u,
	kLensFlagPairwiseGhosts = 1u << 5u,
	kLensFlagVeilingGlare = 1u << 6u,
	kLensFlagAnamorphicStreaks = 1u << 7u,
	kLensFlagScheimpflugTilt = 1u << 8u,
	kLensFlagNaturalVignette = 1u << 9u,
	kLensFlagSignedDepthAlpha = 1u << 10u,
};

enum BokehCharacterMode : uint32_t {
	kBokehNeutralModern = 0u,
	kBokehSoapBubble = 1u,
	kBokehApodizedGaussian = 2u,
	kBokehSwirlyPetzval = 3u,
	kBokehOnionRing = 4u,
};

// Physically traced 2-bounce internal reflection pair (i,j) between lens surfaces (48 B)
struct GhostPairGpu {
	// x = chief-ray magnification m_k (negative => opposite optical center),
	// y = defocused aperture ghost radius in UV,
	// z = anamorphic horizontal aspect squeeze,
	// w = off-axis vignetting cutoff radius (normalized field)
	ORRA_CF_FLOAT4 geom0;
	// xyz = spectral RGB reflectance R_i(lambda) * R_j(lambda) * energyScale from thin-film AR coatings,
	// w = iris polygon edge sharpness
	ORRA_CF_FLOAT4 spectralTint;
	// x = surface i index, y = surface j index, z = bright ring rim boost, w = spectral dispersion shift
	ORRA_CF_FLOAT4 meta;
};
static_assert( sizeof( GhostPairGpu ) == 48u, "GhostPairGpu ABI must be 48 bytes" );

// Compact L1-resident GPU projection of the < 32 KiB 4D Polynomial Optical Transfer Fit (128 B)
struct OpticalTransferFit4DGpu {
	// Per-wavelength odd radial distortion + anamorphic squeeze polynomials: (c1, c3, c5, anamScaleX)
	ORRA_CF_FLOAT4 radialDistPolyR;
	ORRA_CF_FLOAT4 radialDistPolyG;
	ORRA_CF_FLOAT4 radialDistPolyB;
	// x = Petzval swirl rotation strength, y = tangential astigmatism, z = sagittal astigmatism, w = coma
	ORRA_CF_FLOAT4 comaAstigPoly;
	// Radial bokeh PSF profile energy weights sampled at r = {0.00, 0.28, 0.54, 0.76}
	ORRA_CF_FLOAT4 bokehRadialWeights0;
	// Radial bokeh PSF profile energy weights sampled at r = {0.88, 0.96, 1.00, onionRingAmp}
	ORRA_CF_FLOAT4 bokehRadialWeights1;
	// Off-axis mechanical cat's-eye exit-pupil baffle: x = shiftLinear, y = shiftQuad, z = baffleRadius, w =
	// cos4Str
	ORRA_CF_FLOAT4 catsEyeCurve0;
	// Ray-traced longitudinal chromatic focus shift (mm): x = dfRedMm, y = dfGreenMm, z = dfBlueMm, w =
	// cocPxPerMm
	ORRA_CF_FLOAT4 locaFocusShift;
};
static_assert( sizeof( OpticalTransferFit4DGpu ) == 128u, "OpticalTransferFit4DGpu ABI must be 128 bytes" );

// Dispatch dimensions & active flags for prefilter / quarter bokeh / eighth ghost passes (32 B)
struct MultiElementLensPrefilterUniforms {
	uint32_t srcWidth;
	uint32_t srcHeight;
	uint32_t dstWidth;
	uint32_t dstHeight;

	uint32_t activeFlags;
	uint32_t ghostPairCount;
	uint32_t irisBladeCount;
	uint32_t bokehMode;
};
static_assert( sizeof( MultiElementLensPrefilterUniforms ) == 32u,
			   "MultiElementLensPrefilterUniforms ABI must be 32 bytes" );

// Main GPU uniform block for MultiElementLensOptics passes (320 B)
struct MultiElementLensUniforms {
	uint32_t width;
	uint32_t height;
	uint32_t frameIndex;
	uint32_t activeFlags;

	uint32_t ghostPairCount;
	uint32_t irisBladeCount;
	uint32_t bokehMode;
	float tanHalfVerticalFovSquared;

	// x = invDepthA, y = invDepthB (invDepthCm = fma(revZ, A, B)),
	// z = invFocusCenterCm (1 / focusDistCm), w = dofCoeffPx (cocPx = dofCoeffPx * (1 - invDepthCm /
	// invFocusCm))
	ORRA_CF_FLOAT4 depthDof0;
	// x = Scheimpflug d(invFocusCm)/dU, y = Scheimpflug d(invFocusCm)/dV,
	// z = maxCocPx, w = anamorphicBokehAspect (1.0 spherical, 2.0 Scope)
	ORRA_CF_FLOAT4 scheimpflug0;
	// x = irisBladeCurvature, y = irisRotationRad, z = viewportAspect, w = locaStrength
	ORRA_CF_FLOAT4 irisParams;
	// x = ghostIntensity, y = ghostThreshold, z = veilingGlareStrength, w = veilingGlareThreshold
	ORRA_CF_FLOAT4 glareAndGhost0;
	// xyz = anamorphicStreakTintRgb, w = anamorphicStreakStrength
	ORRA_CF_FLOAT4 streakParams;
	// x = cosStreakAngle, y = sinStreakAngle, z = streakLengthUv, w = exposureGain
	ORRA_CF_FLOAT4 streakGeom;

	OpticalTransferFit4DGpu fit4d;

	// One support radius for each direction on the eight-point aperture ring.
	ORRA_CF_FLOAT4 irisRingWeights0;
	ORRA_CF_FLOAT4 irisRingWeights1;
	// CA threshold (px), scatter sigma / short side, grid stride (quarter pixels), reserved.
	ORRA_CF_FLOAT4 sampling;

	// x = nearPlaneCm, y = farPlaneCm, z = focusDistCm, w = effectiveFocalLengthMm
	ORRA_CF_FLOAT4 lensMeta;
};
static_assert( sizeof( MultiElementLensUniforms ) == 320u, "MultiElementLensUniforms ABI must be 320 bytes" );

#ifdef __METAL_VERSION__
// The standalone objective and the sensor/print pass must sample identical
// rays, aperture and depth. Temporal alpha is linear light-path metadata.
namespace objective {
// Positive RG11B10 targets can truncate the half input on store. Quantize
// once from the linear accumulator before either conversion. The three
// channels have a five-bit exponent and 6/6/5 stored significand bits.
// Subnormals share the smallest normal spacing. A representable result
// survives both conversions even on devices that use different tie rules.
inline half3 packedRadiance( float3 radiance ) {
	const float3 value = clamp( radiance, float3( 0.f ), float3( 60000.f ) );
	// The steps and their reciprocals are exact powers of two. Form
	// both directly so the device need not divide three channels.
	const uint3 bin = max( as_type<uint3>( value ) & uint3( 0x7f800000u ), uint3( 113u << 23u ) );
	const uint3 quantum = bin - ( uint3( 6u, 6u, 5u ) << 23u );
	const float3 inverse = as_type<float3>( uint3( 254u << 23u ) - quantum );
	return half3( rint( value * inverse ) * as_type<float3>( quantum ) );
}

inline half3 sanitizeHdrH( half3 c ) {
	// Test sign and exponent together, including in the fast math build.
	return select( half3( 0.h ), c, as_type<ushort3>( c ) < ushort3( 0x7c00u ) );
}

inline float reconstructInvDepthCm( float4 tap, constant MultiElementLensUniforms& u, uint flags ) {
	if ( ( flags & kLensFlagSignedDepthAlpha ) != 0u ) {
		const float distance = abs( tap.a );
		return distance > 0.f ? u.depthDof0.x / distance : u.depthDof0.y;
	}
	return fma( saturate( tap.r ), u.depthDof0.x, u.depthDof0.y );
}

inline float reconstructInvDepthCm( float4 tap, constant MultiElementLensUniforms& u ) {
	return reconstructInvDepthCm( tap, u, u.activeFlags );
}

// Exact Scheimpflug 3D tilted focal plane in inverse-depth space (zero extra texture reads!)
inline float computeScheimpflugSignedCocPx( float invDepthCm, float2 uv, constant MultiElementLensUniforms& u,
											uint flags ) {
	float invFocusCm = u.depthDof0.z;
	if ( ( flags & kLensFlagScheimpflugTilt ) != 0u ) {
		const float2 rel = uv - float2( 0.5f, 0.5f );
		invFocusCm = max( fma( rel.x, u.scheimpflug0.x, fma( rel.y, u.scheimpflug0.y, invFocusCm ) ), 1e-6f );
	}
	const float cocPx = u.depthDof0.w * ( 1.0f - ( invDepthCm / invFocusCm ) );
	return clamp( cocPx, -u.scheimpflug0.z, u.scheimpflug0.z );
}

// Piecewise-linear evaluation of the ray-traced 4D fit's radial Bokeh PSF energy profile
inline half evalRadialBokehPsfH( float rNorm, float4 w0, float4 w1 ) {
	const float r = saturate( rNorm );
	if ( r < 0.28f ) {
		return half( mix( w0.x, w0.y, r * ( 1.0f / 0.28f ) ) );
	}
	if ( r < 0.54f ) {
		return half( mix( w0.y, w0.z, ( r - 0.28f ) * ( 1.0f / 0.26f ) ) );
	}
	if ( r < 0.76f ) {
		return half( mix( w0.z, w0.w, ( r - 0.54f ) * ( 1.0f / 0.22f ) ) );
	}
	if ( r < 0.88f ) {
		return half( mix( w0.w, w1.x, ( r - 0.76f ) * ( 1.0f / 0.12f ) ) );
	}
	if ( r < 0.96f ) {
		return half( mix( w1.x, w1.y, ( r - 0.88f ) * ( 1.0f / 0.08f ) ) );
	}
	return half( mix( w1.y, w1.z, ( r - 0.96f ) * ( 1.0f / 0.04f ) ) );
}

// Physically accurate signed-CoC overlap occlusion weight (zero sharp-fg bleed into blurred bg!)
inline half evalBokehOcclusionH( float centerSignedCoc, float tapSignedCoc, float tapDistPx, float invBaseRad ) {
	if ( centerSignedCoc < 0.0f ) {
		return 1.0h;
	}
	if ( tapSignedCoc >= 0.0f ) {
		return half( saturate( tapSignedCoc * invBaseRad ) );
	}
	const float fgR = abs( tapSignedCoc );
	return half( smoothstep( 0.0f, 0.5f, fgR ) * saturate( ( fgR - tapDistPx + 0.5f ) * 0.5f ) );
}

// Keep the focus and all three wavelengths on the same projected point.
inline half3 sampleBand( texture2d<half, access::sample> image, float2 red, float2 green, float2 blue,
						 bool split ) {
	constexpr sampler sampleAt( coord::normalized, address::clamp_to_edge, filter::linear );
	half3 c = image.sample( sampleAt, green ).rgb;
	if ( split ) {
		c.r = image.sample( sampleAt, red ).r;
		c.b = image.sample( sampleAt, blue ).b;
	}
	return c;
}

inline half3 sampleBandNear( texture2d<half, access::sample> image, float2 red, float2 green, float2 blue,
							 bool split ) {
	constexpr sampler nearAt( coord::normalized, address::clamp_to_edge, filter::nearest );
	half3 c = image.sample( nearAt, green ).rgb;
	if ( split ) {
		c.r = image.sample( nearAt, red ).r;
		c.b = image.sample( nearAt, blue ).b;
	}
	return c;
}

constant float2 kObjectiveRing8[8] = {
	float2( +1.00000000f, +0.00000000f ), float2( +0.70710678f, +0.70710678f ),
	float2( +0.00000000f, +1.00000000f ), float2( -0.70710678f, +0.70710678f ),
	float2( -1.00000000f, +0.00000000f ), float2( -0.70710678f, -0.70710678f ),
	float2( +0.00000000f, -1.00000000f ), float2( +0.70710678f, -0.70710678f ),
};

// The quarter image and its signed aperture are a pair. Reconstruct
// with that aperture, never a single full-resolution depth at the centre
// of a 4x4 cell. That point can cross a wire while every cell stays fixed.
inline half3 sampleQuarterBokehDepthBilateral( float2 uvR, float2 uvG, float2 uvB, bool doCaHere,
											   float centerCocPx, texture2d<half, access::sample> texHdr,
											   texture2d<half, access::sample> texQuarterColor,
											   texture2d<half, access::sample> texQuarterBokeh ) {
	const float2 size = float2( texQuarterBokeh.get_width(), texQuarterBokeh.get_height() );
	const float2 invSize = 1.0f / max( size, float2( 1.0f ) );
	const float2 position = uvG * size - 0.5f;
	const float2 origin = floor( position );
	const float2 f = saturate( position - origin );
	// Metal gather order is bottom left, bottom right, top right, top left.
	// Query at (origin + 1) * invSize so the gathered 2x2 quad matches origin + {0,1} exactly.
	constexpr sampler nearSampler( coord::normalized, address::clamp_to_edge, filter::nearest );
	const float4 coc =
		float4( texQuarterColor.gather( nearSampler, saturate( ( origin + 1.0f ) * invSize ), int2( 0 ),
										component::w ) )
			.wzxy;
	// Same-side projected disks share the area of the smaller disk. A
	// mixed cell can have a much smaller radius than the surface it covers.
	const float radius = abs( centerCocPx );
	const float4 ratio = min( abs( coc ), radius ) / max( abs( coc ), max( radius, 1e-4f ) );
	const float4 support = select( float4( 0.f ), ratio * ratio, coc * centerCocPx > 0.f );
	if ( all( support == support.x ) && support.x > 0.f ) {
		return sampleBand( texQuarterBokeh, uvR, uvG, uvB, doCaHere );
	}
	const float4 weights =
		support * float4( 1.f - f.x, f.x, 1.f - f.x, f.x ) * float4( 1.f - f.y, 1.f - f.y, f.y, f.y );
	const float sum = dot( weights, float4( 1.f ) );
	if ( sum <= 0.f ) {
		// No same-side aperture covers this sample. Keep its own radiance.
		return sanitizeHdrH( sampleBand( texHdr, uvR, uvG, uvB, doCaHere ) );
	}
	// On a depth silhouette (< 2% of pixels): gate lateral CA once so R/B taps never cross the edge.
	float2 offR = float2( 0.f );
	float2 offB = float2( 0.f );
	bool splitTap = false;
	if ( doCaHere ) {
		const float caTol = max( 0.45f * radius, 2.0f );
		const float cR = float( texQuarterColor.sample( nearSampler, saturate( uvR ) ).a );
		const float cB = float( texQuarterColor.sample( nearSampler, saturate( uvB ) ).a );
		if ( cR * centerCocPx > 0.f && abs( cR - centerCocPx ) <= caTol ) {
			offR = uvR - uvG;
			splitTap = true;
		}
		if ( cB * centerCocPx > 0.f && abs( cB - centerCocPx ) <= caTol ) {
			offB = uvB - uvG;
			splitTap = true;
		}
	}
	float3 color = 0.f;
	for ( uint i = 0u; i < 4u; ++i ) {
		if ( weights[i] > 0.f ) {
			const float2 q = saturate( ( origin + float2( i & 1u, i >> 1u ) + 0.5f ) * invSize );
			const half3 tap = sanitizeHdrH(
				sampleBandNear( texQuarterBokeh, saturate( q + offR ), q, saturate( q + offB ), splitTap ) );
			color += float3( tap ) * weights[i];
		}
	}
	return half3( min( color / sum, 60000.f ) );
}

// Compact single-loop full-resolution Nyquist-exact small/medium bokeh gather (0.25 < radius < 2.50 px):
//   Zero stack arrays -> preserves peak Apple Silicon 4K occupancy while delivering 0.000 shift swing!
inline half3 sampleFullResSmallMediumBokeh( float2 uvR, float2 uvG, float2 uvB, bool doCaHere,
											float centerCocPx, constant MultiElementLensUniforms& u, uint flags,
											texture2d<half, access::sample> texHdr,
											texture2d<float, access::sample> texDepth ) {
	constexpr sampler nearSampler( coord::normalized, address::clamp_to_edge, filter::nearest );
	const float2 invFull = 1.0f / float2( float( u.width ), float( u.height ) );
	const float baseRadius = abs( centerCocPx );
	const float invBaseRad = 1.0f / max( baseRadius, 1e-3f );
	const float tapDistPx = 0.65f * baseRadius;
	const float2 scalePx = float2( tapDistPx / max( u.scheimpflug0.w, 1.0f ), tapDistPx ) * invFull;

	const half3 centerCol = sanitizeHdrH( sampleBand( texHdr, uvR, uvG, uvB, doCaHere ) );
	// Exact piecewise PSF values at r = 0.00 (w0.x) and r = 0.65 (midpoint of [0.54, 0.76]: 0.5*(w0.z + w0.w)).
	const half wCenter = max( half( u.fit4d.bokehRadialWeights0.x ), 0.04h );
	const half wRing =
		max( half( 0.5f * ( u.fit4d.bokehRadialWeights0.z + u.fit4d.bokehRadialWeights0.w ) ), 0.02h ) *
		half( smoothstep( 0.25f, 0.75f, baseRadius ) );

	float3 accum = float3( centerCol ) * float( wCenter );
	float wAccum = float( wCenter );
	for ( uint i = 0u; i < 8u; ++i ) {
		const float2 off = kObjectiveRing8[i] * scalePx;
		const float2 tapUv = saturate( uvG + off );
		const float tapCoc = computeScheimpflugSignedCocPx(
			reconstructInvDepthCm( texDepth.sample( nearSampler, tapUv ), u, flags ), tapUv, u, flags );
		const float w = float( wRing * evalBokehOcclusionH( centerCocPx, tapCoc, tapDistPx, invBaseRad ) );
		if ( w > 1e-4f ) {
			const half3 sCol = sanitizeHdrH( sampleBand( texHdr, uvR + off, tapUv, uvB + off, doCaHere ) );
			accum += float3( sCol ) * w;
			wAccum += w;
		}
	}
	return half3( min( accum / max( wAccum, 1e-4f ), float3( 60000.0f ) ) );
}

struct ImageSample {
	float3 light;
	float2 field;
	float signedCocPx;
	half naturalVignette;
};

inline ImageSample project( float2 uv, constant MultiElementLensUniforms& u, uint flags,
							texture2d<half, access::sample> texHdr, texture2d<float, access::sample> texDepth,
							texture2d<half, access::sample> texQuarterBokeh,
							texture2d<half, access::sample> texEighthGhosts,
							texture2d<half, access::sample> texDepthEdgeMask,
							texture2d<half, access::sample> texQuarterColor ) {
	constexpr sampler linSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	constexpr sampler nearSampler( coord::normalized, address::clamp_to_edge, filter::nearest );

	float2 uvG = uv;
	float2 uvR = uv;
	float2 uvB = uv;
	const bool doDist = ( flags & kLensFlagDistortion4D ) != 0u;
	const bool doCa = ( flags & kLensFlagLateralCa ) != 0u;
	bool doCaHere = false;
	if ( doDist || doCa ) {
		const float aspect = max( u.irisParams.z, 0.25f );
		const float2 rel = uv - float2( 0.5f, 0.5f );
		const float2 p = float2( rel.x * 2.0f * aspect, rel.y * 2.0f );
		const float r2 = dot( p, p ) / ( aspect * aspect + 1.0f );
		const float r4 = r2 * r2;
		const float sG = fma( r4, u.fit4d.radialDistPolyG.z,
							  fma( r2, u.fit4d.radialDistPolyG.y, u.fit4d.radialDistPolyG.x ) );
		uvG = fma( rel, float2( sG ), float2( 0.5f ) );
		if ( doCa ) {
			const float sR = fma( r4, u.fit4d.radialDistPolyR.z,
								  fma( r2, u.fit4d.radialDistPolyR.y, u.fit4d.radialDistPolyR.x ) );
			const float sB = fma( r4, u.fit4d.radialDistPolyB.z,
								  fma( r2, u.fit4d.radialDistPolyB.y, u.fit4d.radialDistPolyB.x ) );
			uvR = fma( rel, float2( sR ), float2( 0.5f ) );
			uvB = fma( rel, float2( sB ), float2( 0.5f ) );
			const float2 deltaPx =
				max( abs( uvR - uvG ), abs( uvB - uvG ) ) * float2( float( u.width ), float( u.height ) );
			doCaHere = max( deltaPx.x, deltaPx.y ) >= u.sampling.x;
		}
	}
	float cocPx = 0.f;
	if ( ( flags & kLensFlagBokehPsf ) != 0u ) {
		// Use nearest here. Interpolating signed travel across a silhouette
		// would make a depth that belongs to neither surface.
		const auto tap = texDepth.sample( nearSampler, uvG );
		cocPx = computeScheimpflugSignedCocPx( reconstructInvDepthCm( tap, u, flags ), uvG, u, flags );
	}
	const float radius = abs( cocPx );
	half3 color = half3( 0.0h );
	if ( radius <= 0.25f ) {
		color = sanitizeHdrH( sampleBand( texHdr, uvR, uvG, uvB, doCaHere ) );
		// Optical finite-aperture foreground parallax: when a defocused foreground occluder (coc < -1 px)
		// passes in front of an in-focus subject, rays around the lens pupil cast a translucent foreground
		// bokeh halo over the sharp background. Gated by the 1/8-res fg-edge mask (val > 0.75h) -> 0 cost
		// everywhere except genuine foreground silhouettes, using 1 L2-cached quarter-CoC gather!
		if ( ( flags & kLensFlagBokehPsf ) != 0u && texDepthEdgeMask.sample( nearSampler, uvG ).r > 0.75h ) {
			const float4 fgQ = float4( texQuarterColor.gather( nearSampler, uvG, int2( 0 ), component::w ) );
			const float minFgCoc = min( min( fgQ.x, fgQ.y ), min( fgQ.z, fgQ.w ) );
			if ( minFgCoc < -1.0f ) {
				const half fgAlpha = half( saturate( ( -minFgCoc - 1.0f ) / max( -minFgCoc, 1.0f ) ) * 0.45f );
				color = mix( color, sampleBand( texQuarterBokeh, uvR, uvG, uvB, doCaHere ), fgAlpha );
			}
		}
	} else {
		if ( radius < 2.50f ) {
			color = sampleFullResSmallMediumBokeh( uvR, uvG, uvB, doCaHere, cocPx, u, flags, texHdr, texDepth );
		}
		if ( radius > 1.75f ) {
			// Single 1-byte L1-hot 1/8-res depth-edge mask read (126 KiB at 4K -> zero DRAM traffic!):
			// Uniform deep bokeh (98%+ of screen) takes 1 texQuarterBokeh fetch; depth silhouettes
			// (moving window mullions / foreground edges) use exact depth-bilateral 2x2 upsample!
			const half3 qBlur =
				( texDepthEdgeMask.sample( nearSampler, uvG ).r > 0.0h )
					? sampleQuarterBokehDepthBilateral( uvR, uvG, uvB, doCaHere, cocPx, texHdr, texQuarterColor,
														texQuarterBokeh )
					: sampleBand( texQuarterBokeh, uvR, uvG, uvB, doCaHere );
			color = ( radius < 2.50f ) ? mix( color, qBlur, half( smoothstep( 1.75f, 2.50f, radius ) ) ) : qBlur;
		}
	}
	half naturalVig = 1.0h;
	if ( ( flags & kLensFlagNaturalVignette ) != 0u ) {
		const float2 p = ( uv - float2( 0.5f, 0.5f ) ) * 2.0f;
		const float2 tangent = p * float2( u.irisParams.z, 1.f );
		const float tan2Theta = dot( tangent, tangent ) * u.tanHalfVerticalFovSquared;
		const float cos2 = 1.0f / ( 1.0f + tan2Theta );
		const float cos4 = cos2 * cos2;
		naturalVig = half( saturate( mix( 1.0f, cos4, u.fit4d.catsEyeCurve0.w ) ) );
		color *= naturalVig;
	}

	if ( ( flags & ( kLensFlagPairwiseGhosts | kLensFlagVeilingGlare | kLensFlagAnamorphicStreaks ) ) != 0u ) {
		const auto flare = texEighthGhosts.sample( linSampler, uv ).rgb;
		return ImageSample{ float3( color ) + float3( flare ), uvG, cocPx, naturalVig };
	}
	return ImageSample{ float3( color ), uvG, cocPx, naturalVig };
}
} // namespace objective
#endif

} // namespace cinema_frontier
} // namespace camera
} // namespace engine

#undef ORRA_CF_FLOAT2
#undef ORRA_CF_FLOAT3
#undef ORRA_CF_FLOAT4
#undef ORRA_CF_CONST

#endif // ORRA_CINEMA_FRONTIER_MULTI_ELEMENT_LENS_OPTICS_H_INCLUDED
