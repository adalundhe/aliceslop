#pragma once
// The incident field owns the radiant gain. A receiver sees the local
// profile and a wet reflection sees the same source past that volume.
// Lengths and offsets are centimetres in the current district frame.
#ifdef __METAL_VERSION__
namespace fixture {
namespace image {
constant float
#else
#include "Lighting/Bake/Bounce.h"
namespace orra::fixture {
namespace image {
inline constexpr float
#endif
	extentCm = 3150.f,
	fadeStartCm = 2750.f;

// A wet footprint accepts a 0.075 chord in direction space. Look up the
// light grid halfway through each radial interval. For distance r, midpoint m
// and unit directions d, u, the squared gap is (r-m)^2 + r*m*|d-u|^2.
// Three queries fit both cell supports for every angle. Two suffice when
// |u.z| <= .49, since the height error is then <= .49*stride/2 + r*chord.
// Dome pixels use the original four intervals and their own angular support.
#ifdef __METAL_VERSION__
constant float
#else
inline constexpr float
#endif
	chord = .075f,
	shallow = .49f;

struct Search {
	unsigned count;
	float strideCm;
};

inline Search water( float absoluteSlope ) {
	if ( absoluteSlope <= shallow )
		return { 2u, extentCm * .5f };
	return { 3u, extentCm / 3.f };
}

inline Search dome() {
	return { 4u, extentCm * .25f };
}

#ifndef __METAL_VERSION__
static_assert( LightReachCm >= bake::GasHeightEndCm );
static_assert( extentCm * extentCm * ( 1.f / 36.f + chord * chord ) <
			   bake::GasHeightEndCm * bake::GasHeightEndCm );
static_assert( extentCm * extentCm * ( 1.f / 16.f + chord * chord ) < LightReachCm * LightReachCm );
static_assert( extentCm * ( .25f * shallow + chord ) < bake::GasHeightEndCm );
#endif

inline float midpoint( Search search, unsigned part ) {
	return ( float( part ) + .5f ) * search.strideCm;
}

inline bool contains( Search search, unsigned part, float distanceSquared ) {
	float lo = part * search.strideCm, hi = lo + search.strideCm;
	return part < search.count && distanceSquared >= .0001f && distanceSquared >= lo * lo &&
		   distanceSquared < hi * hi;
}

// The entire clear cone is covered by the bins. Fade the outer fifth
// once, before visibility. The taper is in squared chord distance.
inline float footprint( float rayChordSquared ) {
	const float limit = chord * chord;
	return lightFalloff( ( rayChordSquared - .64f * limit ) / ( .36f * limit ) );
}

inline float apertureGain( float distanceCm ) {
	return bake::GasFarGain * lightFalloff( ( distanceCm - fadeStartCm ) / ( extentCm - fadeStartCm ) );
}

// A ray through this source's own luminous glazing reaches the source.
// A wall, sash, support or a different lantern can screen it.
inline bool visible( bool blocked, unsigned material, bool pane, bool emitting, unsigned owner,
					 unsigned slot ) {
	return !blocked || ( material == 45u && !pane && emitting && owner != 0u && owner - 1u == slot );
}

// This is a residual in the same units as gasProfile. In particular
// it vanishes where the local term suffices and past the far fade.
inline float residual( float distanceSquared, float heightCm, float distanceCm ) {
	const float missed = apertureGain( distanceCm ) - bake::gasProfile( distanceSquared, heightCm );
	return missed > 0.f ? missed : 0.f;
}
} // namespace image
} // namespace fixture
