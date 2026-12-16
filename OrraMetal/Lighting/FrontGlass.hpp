#pragma once
#include "Lighting/Pupil.h"
#include "Lighting/FilterArrival.hpp"
#include "Physics/LensFlux.hpp"
#include "Physics/Fall.hpp"
#include "Physics/RainPath.h"
#include "Resources/Generated/CoverGlass.hpp"
#include "VariationEffects.hpp"
#include <bit>
#include <numbers>

namespace orra::wet_lens {
using Design = resources::CoverGlass::Data;
using physics::field::Catchment;
constexpr float pi = std::numbers::pi_v<float>;
constexpr float density = physics::grain( physics::FieldKind::Rain ).densityKgM3;
constexpr float sphere = 4.f * pi / 3.f;
// Front view, x to camera right and y downwards. Lengths on this small
// receiver are in mm. The camera mount and weather use world cm and SI.
struct Mount {
	V3 centreCm, right, down, forward;
	V2 tangent( V3 vector ) const { return { simd_dot( vector, right ), simd_dot( vector, down ) }; }
};
struct Coating {
	float foot, cosine, retention;
	static Coating from( const Design& a ) {
		if ( !( a.advancingDeg >= a.recedingDeg && a.advancingDeg < 175.f && a.recedingDeg > 5.f &&
				a.outerMm > 0.f && a.distanceMm > 0.f && a.retention >= 0.f && a.retention <= 1.f &&
				a.tensionNm > 0.f && a.viscosityPaS > 0.f && a.drag > 0.f && a.capSpread >= 1.f &&
				a.retainedVelocity >= 0.f && a.retainedVelocity <= 1.f && a.shakeSeconds > 0.f &&
				a.hoodMm >= 0.f && std::isfinite( a.hoodMm ) && a.hoodHalfWidthMm > 0.f &&
				a.hoodHalfHeightMm > 0.f && std::isfinite( a.hoodHalfWidthMm + a.hoodHalfHeightMm ) &&
				a.coverPupilMm > 0.f && a.coverPupilMm < a.outerMm &&
				std::isfinite( a.outerMm + a.distanceMm ) && a.recoverySeconds >= 0.f &&
				std::isfinite( a.recoverySeconds ) && a.intervalVariation >= 0.f && a.intervalVariation < 1.f &&
				a.clearHalfWidthMm > 0.f && a.clearHalfHeightMm > 0.f &&
				std::hypot( a.clearHalfWidthMm, a.clearHalfHeightMm ) <= a.outerMm &&
				a.seatingImpulseNs > 0.f && std::isfinite( a.seatingImpulseNs ) && a.halfPassMm3 > 0.f &&
				std::isfinite( a.halfPassMm3 ) ) )
			throw std::invalid_argument( "Invalid front-element wetting data" );
		const float adv = a.advancingDeg * pi / 180.f, rec = a.recedingDeg * pi / 180.f;
		const float c = std::cos( rec );
		// V = pi R^3 (1-cos(theta))² (2+cos(theta)) / 3.
		return { std::sqrt( 1.f - c * c ) * std::cbrt( 3.f / ( pi * ( 1.f - c ) * ( 1.f - c ) * ( 2.f + c ) ) ),
				 c, a.retention * a.tensionNm * ( std::cos( rec ) - std::cos( adv ) ) };
	}
};
// Wildeman et al. (2016), equations 6.2-6.3, normal impact on a
// no-slip substrate. Use the closing speed only. Parallel momentum
// enters the slide separately. The low-speed joining curve is a
// material approximation, not an extrapolation of the high-We law.
struct Impact {
	float ratio{}, toPeak{}; // contact radius / resting radius, seconds
	float weber{};			 // dimensionless, normal velocity and diameter
	V2 incidence{};			 // plate tangent divided by incident speed, before arrest
	static Impact water( float rMm, float incoming, const Design& a, const Coating& coat ) {
		if ( !( incoming > 0.f ) )
			return { 1.f, 0.f };
		const float D = .002f * rMm;
		const float we = density * D * incoming * incoming / a.tensionNm;
		const float u = std::max( incoming, std::sqrt( 30.f * a.tensionNm / ( density * D ) ) );
		const float re = density * D * u / a.viscosityPaS;
		const float W = std::max( we, 30.f );
		const float surface = 3.f * ( 1.f - std::cos( a.advancingDeg * pi / 180.f ) );
		const float drag = .7f * W / std::sqrt( re );
		const float energy = 12.f + .5f * W;
		float lo = 1.f, hi = std::min( std::sqrt( energy / surface ), 1.f + std::pow( energy / drag, .4f ) );
		for ( unsigned k = 0; k < 19; ++k ) {
			const float b = .5f * ( lo + hi );
			if ( b * b * ( surface + drag * std::sqrt( b - 1.f ) ) > energy )
				hi = b;
			else
				lo = b;
		}
		const float spread = .5f * ( lo + hi );
		const float rest = coat.foot * std::cbrt( sphere );
		const float amplitude = std::min( 1.f, std::sqrt( we / 30.f ) );
		return { 1.f + amplitude * std::max( 0.f, spread / rest - 1.f ), D * ( spread - 1.f ) / u, we };
	}
};
// After first contact the two footprints persist briefly even though
// there is only one connected volume. Store the contact in plate
// coordinates. The liquid age measures elapsed time since the union.
struct Neck {
	V2 offsetMm{}, lagDifferenceMm{};
	float seconds{}, fraction{};
	unsigned outlines{};
	unsigned short tip{}, size{};
};
struct Bead {
	V2 position{}, velocity{}; // mm, mm/s
	float mm3{}, age{}, radiusMm{}, cosine{};
	Impact impact{};
	V2 stretch{};
	unsigned signature{}, source{};
	V2 pinningMm{};
	V2 runoutMm{}, trickleMm{}; // remaining radial and oblique wet advances
	bool satellite{}, separating{};
	// Exposure age starts at the union. The spreading sheet can
	// already be receding at that instant. Retain its own clock.
	float carriedSeconds{};
	Neck neck{};
	float sheetTime() const { return age + carriedSeconds; }
	float peakTime() const { return std::max( 0.f, impact.toPeak - carriedSeconds ); }
};
// Residual wetting at a pinned contact on the treated glass. Vary the
// footprint per contact, not per frame or screen coordinate. Position,
// wet volume and the fitted height must still describe one cap.
inline float restingFoot( unsigned key, const Coating& coat ) {
	if ( !key || coat.cosine < .66f )
		return coat.foot;
	const float patch = wetVariation( key, 12u );
	return coat.foot * ( .805f + .36f * patch );
}
inline float runoutTime( const Bead& b ) {
	return .037f + .043f * rimStrength( b.signature );
}
inline float trickleTime( const Bead& b ) {
	return .105f + .192f * wetVariation( b.signature, 17u );
}
// Evaluate finite travel on either side of the current instant.
// The shutter looks backwards along the same course as the integrator.
inline V2 wetAdvance( const Bead& b, float seconds ) {
	V2 delta{};
	if ( simd_any( b.runoutMm != 0.f ) )
		delta += b.runoutMm * -std::expm1( -seconds / runoutTime( b ) );
	if ( simd_any( b.trickleMm != 0.f ) )
		delta += b.trickleMm * -std::expm1( -seconds / trickleTime( b ) );
	return delta;
}
// State is a direction in the glass plane times the fractional
// elongation. Preserve plate coordinates over all draws and cuts.
inline V2 stretched( V2 signal ) {
	// Close the first mode smoothly before the contact nose loses
	// convexity or the linearised cap ceases to describe the sides.
	constexpr float limit = 1.92f;
	return signal * ( limit / std::sqrt( limit * limit + simd_length_squared( signal ) ) );
}
inline unsigned short footCode( V2 stretch ) {
	auto byte = []( float x ) { return unsigned( std::lround( x * 64.f ) ) & 255u; };
	return static_cast<unsigned short>( byte( stretch.x ) | ( byte( stretch.y ) << 8 ) );
}
inline WetFoot wetShape( const Bead& b ) {
	return wetFoot( b.stretch.x, b.stretch.y, b.cosine );
}
inline unsigned impression( const Bead& b ) {
	if ( !b.signature )
		return 0u;
	const float peak = b.impact.toPeak;
	const float age = b.sheetTime();
	const float step = peak > 0.f ? std::max( 0.f, age - peak ) / ( .073f + peak ) : 1.f;
	const float pulse = peak > 0.f ? std::min( 1.f, .55f + .45f * age / peak ) * std::exp( -step * step ) : 0.f;
	unsigned bend = 0;
	if ( simd_any( b.pinningMm != 0.f ) && b.radiusMm > 0.f ) {
		const auto f = unpackFoot( footCode( b.stretch ), b.cosine );
		const float lag = b.pinningMm.x * f.y - b.pinningMm.y * f.x;
		const float span = std::hypot( b.radiusMm, lag );
		bend = unsigned( std::lround( 63.f * lag / span ) ) & 127u;
	}
	return b.signature | ( unsigned( std::lround( pulse * 255.f ) ) << 16u ) | ( bend << 24u );
}
struct ContactLine {
	WetFoot foot;
	V2 axis, side;
	float radius;
	unsigned mark;
	explicit ContactLine( const Bead& b )
		: foot( b.signature ? unpackFoot( footCode( b.stretch ), b.cosine ) : wetShape( b ) ),
		  axis{ foot.x, foot.y }, side{ -foot.y, foot.x }, radius( b.radiusMm ), mark( impression( b ) ) {}
	V2 at( float direction ) const {
		// The irregularities have an orientation fixed to the plate, so
		// rotating the flowing water doesn't spin the contact pattern.
		const V2 p = V2{ std::cos( direction ), std::sin( direction ) } * rimAt( direction, mark ).radius;
		const float u = simd_dot( p, axis ), v = simd_dot( p, side );
		if ( mark ) {
			const auto form = runner( foot, mark );
			return radius *
				   ( runnerAt( form, u ) * axis + ( v / runnerSlope( form, u ) + turnAt( form, u ) ) * side );
		}
		return radius *
			   ( ( foot.stretch * u + foot.bow * ( v * v - foot.mean ) ) * axis + v * side / foot.stretch );
	}
	// A departing sheet follows the normal of its moving contact
	// line. Shear can take that normal far from the radial line.
	V2 outward( float direction ) const {
		const auto rim = rimAt( direction, mark );
		const V2 ray{ std::cos( direction ), std::sin( direction ) };
		const V2 p = ray * rim.radius;
		const V2 delta = ray * rim.derivative + V2{ -p.y, p.x };
		const float u = simd_dot( p, axis ), v = simd_dot( p, side );
		const float du = simd_dot( delta, axis ), dv = simd_dot( delta, side );
		const auto form = runner( foot, mark );
		const float s = runnerSlope( form, u );
		const float tx = mark ? s * du : foot.stretch * du + 2.f * foot.bow * v * dv;
		const float ty = mark ? ( dv - v * runnerBend( form, u ) * du / s ) / s + du * turnSlope( form, u )
							  : dv / foot.stretch;
		return simd_normalize( ty * axis - tx * side );
	}
	bool contains( V2 offset ) const {
		const auto form = runner( foot, mark );
		const float x = simd_dot( offset, axis ) / radius;
		const float y = simd_dot( offset, side ) / radius;
		const float a = mark ? runnerFrom( form, x ) : 0.f;
		const float v = mark ? ( y - turnAt( form, a ) ) * runnerSlope( form, a ) : y * foot.stretch;
		const float u = mark ? a : ( x - foot.bow * ( v * v - foot.mean ) ) / foot.stretch;
		const V2 p = u * axis + v * side;
		const float r = rimAt( std::atan2( p.y, p.x ), mark ).radius;
		return u * u + v * v < r * r;
	}
};

inline float capCosine( float volume, float r ) {
	const float cube = r * r * r;
	const float aspect = 2.f * std::sinh( std::asinh( 3.f * volume / ( pi * cube ) ) / 3.f );
	return ( 1.f - aspect * aspect ) / ( 1.f + aspect * aspect );
}

inline bool meetCaps( const Bead& a, const Bead& b, V2 relative );

// Return disjoint volume accounts for the two sides of an open neck.
// Both contact queries and the shutter use this same decomposition.
// Their centres close faster than their radii shrink. This produces
// a connected wet region before the secondary volume has drained.
inline bool lobes( const Bead& b, Bead& head, Bead& tip ) {
	const auto& neck = b.neck;
	if ( !( b.age < neck.seconds ) )
		return false;
	const float x = b.age / neck.seconds;
	const float live = ( 1.f - x ) * ( 1.f - x ) * ( 1.f + 2.f * x );
	const float width = std::sqrt( live );
	const float w = neck.fraction * live * width;
	if ( w < 1.e-8f )
		return false;
	const V2 span = neck.offsetMm * ( live * live );
	auto stretch = []( unsigned packed ) {
		auto part = []( unsigned n ) { return float( int( ( n + 128u ) & 255u ) - 128 ) / 64.f; };
		return V2{ part( packed ), part( packed >> 8u ) };
	};
	head = b;
	tip = b;
	head.neck = tip.neck = {};
	head.position = b.position - w * span;
	tip.position = head.position + span;
	head.pinningMm = b.pinningMm - w * neck.lagDifferenceMm;
	tip.pinningMm = head.pinningMm + neck.lagDifferenceMm;
	tip.mm3 = b.mm3 * w;
	head.mm3 = b.mm3 - tip.mm3;
	const float scale = float( neck.size ) * ( 1.f / 65535.f ) * width;
	tip.radiusMm = scale * b.radiusMm;
	head.radiusMm = std::sqrt( 1.f - scale * scale ) * b.radiusMm;
	tip.cosine = capCosine( tip.mm3, tip.radiusMm );
	head.cosine = capCosine( head.mm3, head.radiusMm );
	tip.signature = neck.tip;
	// A returning tip has no new sheet of its own.
	tip.impact = { 1.f, 0.f };
	tip.carriedSeconds = 0.f;
	head.stretch = b.stretch + live * ( stretch( neck.outlines ) - b.stretch );
	tip.stretch = stretch( neck.outlines >> 16u );
	// The contact line can withdraw faster than the neck closes.
	// Keep a connected support while it drains. Solve along the
	// original separation and preserve the combined first moment.
	// Clear the child necks above before querying their own rims.
	if ( x > 0.f && !ContactLine( head ).contains( span ) && !meetCaps( head, tip, {} ) ) {
		const auto place = [&]( float fraction ) {
			const V2 d = fraction * span;
			head.position = b.position - w * d;
			tip.position = head.position + d;
		};
		float lo = 0.f, hi = 1.f;
		for ( unsigned k = 0; k < 13; ++k ) {
			const float u = .5f * ( lo + hi );
			place( u );
			if ( meetCaps( head, tip, {} ) )
				lo = u;
			else
				hi = u;
		}
		place( lo );
	}
	return true;
}

inline float singleRange( const Bead& b ) {
	if ( !b.signature )
		return radialBound( wetShape( b ) ) * b.radiusMm;
	auto f = unpackFoot( footCode( b.stretch ), b.cosine );
	const float r = skinLimit( impression( b ) );
	return runnerBound( runner( f, impression( b ) ), r ) * b.radiusMm;
}
inline float rangeMm( const Bead& b ) {
	if ( b.neck.seconds > b.age ) {
		Bead a, c;
		if ( lobes( b, a, c ) )
			return std::max( singleRange( a ) + simd_length( a.position - b.position ),
							 singleRange( c ) + simd_length( c.position - b.position ) );
	}
	return singleRange( b );
}
// Bound the transformed disk and its full transverse bow along any
// world direction before considering individual wet fingers.
inline float reachMm( const ContactLine& q, V2 direction ) {
	const float r = skinLimit( q.mark );
	const float x = simd_dot( direction, q.axis ), y = simd_dot( direction, q.side );
	if ( q.mark ) {
		const auto form = runner( q.foot, q.mark );
		const float along = x * form.front, across = y / form.front;
		const float skew = y * form.transverse - x * form.tail;
		const float extra = std::max( 0.f, skew * r * r * r );
		return ( r * std::sqrt( along * along + across * across ) - .0485043636f * skew + extra ) * q.radius;
	}
	const float along = x * q.foot.stretch, across = y / q.foot.stretch;
	const float bow = x * q.foot.bow;
	const float limit =
		r * sqrt( along * along + across * across ) - bow * q.foot.mean + std::max( 0.f, bow * r * r );
	return limit * q.radius;
}
inline float ready( float c ) {
	return std::clamp( ( c - .60f ) / .06f, 0.f, 1.f );
}
inline void advanceLine( Bead& b, V2 initial, V2 g, const Design& a, const Coating& coat, float dt ) {
	// Approximate a mobile contact with one area-preserving mode. Use
	// the resting length during the thin initial spread. Dynamic line
	// drag and hydrostatic force act along their respective directions.
	const float r = restingFoot( b.signature, coat ) * std::cbrt( b.mm3 ) * .001f;
	const float resist = a.viscosityPaS * a.drag;
	const V2 slip = ( initial + b.velocity ) * .0005f;
	const V2 shear = slip * ( resist / a.tensionNm );
	const V2 pressure = g * ( density * r * r / a.tensionNm );
	// Hold the rear contact on the wetted glass while the nose travels.
	// Track the displacement that survives line relaxation in millimetres.
	// Its direction follows the actual slip, including a change of sign.
	if ( b.signature && dt > 0.f ) {
		const float pin = .075f + .51f * wetVariation( b.signature, 5u );
		const float mobile = std::clamp( ( b.sheetTime() - b.impact.toPeak ) / .042f, 0.f, 1.f );
		const float relax = pin * ( .65f + .35f * mobile );
		const float step = -std::expm1( -dt / relax );
		const V2 travel = mobile * slip * ( 1000.f * relax );
		b.pinningMm += step * ( travel - b.pinningMm );
	}
	const V2 rear = b.pinningMm / ( 2.f * r * 1000.f );
	const float pull = b.signature ? .54f + 1.41f * wetVariation( b.signature, 6u ) : 1.f;
	// The advancing edge is fed by the incoming tangent while the rear
	// contact is pinned. The local wetting direction breaks axial symmetry
	// on a normal hit. Relax it into the actual slide after the sheet opens.
	V2 feed{};
	if ( b.signature && b.impact.toPeak > 0.f && b.sheetTime() < 2.f * b.impact.toPeak ) {
		const float u = b.sheetTime() / b.impact.toPeak;
		const float bias = wetVariation( b.signature, 13u );
		const float heading = 2.f * pi * wetVariation( b.signature, 14u );
		const V2 axis{ std::cos( heading ), std::sin( heading ) };
		feed = u * ( 2.f - u ) *
			   ( ( .20f + .62f * bias ) * b.impact.incidence + ( .13f + .73f * bias * bias ) * axis );
	}
	// The drag response for a moving bead was also stretching
	// every new impact into the same long runner at maximum spread.
	// As the radial sheet opens, only the original contact area can
	// transmit sustained shear. Weight the mobile part by the
	// in-plane energy fraction. Restore the sliding law as it retreats.
	float carried = 1.f;
	if ( b.signature && b.impact.toPeak > 0.f ) {
		const float radial = std::max( 1.f, b.impact.ratio );
		const float oblique = std::min( 1.f, simd_length_squared( b.impact.incidence ) );
		const float u = std::clamp( ( b.sheetTime() / b.impact.toPeak - .78f ) / .99f, 0.f, 1.f );
		const float settling = u * u * ( 3.f - 2.f * u );
		carried = settling + ( 1.f - settling ) * oblique / ( radial * radial );
	}
	const V2 target =
		ready( coat.cosine ) * stretched( feed + 1.25f * pressure + pull * ( 20.f * carried * shear + rear ) );
	const V2 change = target - b.stretch;
	const float slope = ( 1.f - coat.cosine * coat.cosine ) * ( 2.f + coat.cosine );
	// As the contact arrests it can keep a residual deformation within
	// its hysteresis range. A moving line spends that margin on sliding.
	const float stop =
		std::max( 0.f, coat.retention / a.tensionNm - simd_length( shear ) ) / std::max( .1f, slope );
	const float norm = simd_length( change );
	if ( !( norm > stop ) )
		return;
	const float inertial = std::sqrt( density * b.mm3 * 1.e-9f / a.tensionNm );
	const float time =
		std::max( inertial, 2.f * resist * r / ( pi * a.tensionNm ) ) + ( b.signature ? .018f : 0.f );
	b.stretch += change * ( ( 1.f - stop / norm ) * -std::expm1( -dt / time ) );
}
inline V2 lineImpulse( const Bead& b, const Design& a, const Coating& coat ) {
	const float r = restingFoot( b.signature, coat ) * std::cbrt( b.mm3 ) * .001f;
	const V2 v = b.velocity * .001f;
	return ready( coat.cosine ) * stretched( v * ( density * simd_length( v ) * r / a.tensionNm ) );
}
// Support of the convex deformed base in direction n. The derivative
// across the normalised width is monotone because 2*K < L.
inline V2 supportMm( const Bead& b, V2 n ) {
	if ( simd_all( b.stretch == 0.f ) )
		return simd_normalize( n ) * b.radiusMm;
	const auto f = wetShape( b );
	const V2 axis{ f.x, f.y }, perp{ -f.y, f.x };
	const float x = simd_dot( n, axis );
	const float a = std::abs( x ) * f.stretch;
	const float c = 2.f * x * f.bow;
	const float d = simd_dot( n, perp ) / f.stretch;
	float lo = -1.f, hi = 1.f;
	for ( unsigned i = 0; i < 21; ++i ) {
		const float v = .5f * ( lo + hi );
		const float q = ( d + c * v ) * std::sqrt( std::max( 0.f, 1.f - v * v ) ) - a * v;
		if ( q > 0.f )
			lo = v;
		else
			hi = v;
	}
	const float v = .5f * ( lo + hi );
	const float u = std::copysign( std::sqrt( std::max( 0.f, 1.f - v * v ) ), x );
	return b.radiusMm * ( ( u * f.stretch + f.bow * ( v * v - f.mean ) ) * axis + ( v / f.stretch ) * perp );
}
// Each contact edge swept in translation spans a parallelogram. A fixed
// edge may cross it when neither end position intersects the other drop.
// Check the three edge normals after the inexpensive broad phase.
inline bool rimsMeet( const Bead& a, const Bead& b, V2 offset, V2 sweep ) {
	const ContactLine left( a ), right( b );
	auto clear = [&]( V2 n ) {
		const float d = simd_dot( offset, n ), q = simd_dot( offset - sweep, n );
		if ( d < 0.f && q < 0.f )
			return -std::max( d, q ) > reachMm( left, -n ) + reachMm( right, n );
		return std::min( d, q ) > reachMm( left, n ) + reachMm( right, -n );
	};
	if ( clear( offset ) || clear( left.side ) || clear( right.side ) || clear( left.axis ) ||
		 clear( right.axis ) )
		return false;
	if ( left.contains( offset ) || right.contains( -offset ) )
		return true;
	constexpr unsigned count = 144;
	struct Edge {
		V2 first, vector, lo, hi;
	};
	std::array<Edge, count> fixed;
	V2 p = left.at( 0.f ), q = right.at( 0.f ) + offset;
	const V2 end = q;
	for ( unsigned k = 1; k <= count; ++k ) {
		const V2 t = k == count ? fixed[0].first : left.at( 2.f * pi * k / count );
		fixed[k - 1] = { p, t - p, simd_min( p, t ), simd_max( p, t ) };
		p = t;
	}
	const auto cross = []( V2 x, V2 y ) { return x.x * y.y - x.y * y.x; };
	for ( unsigned k = 1; k <= count; ++k ) {
		const V2 t = k == count ? end : right.at( 2.f * pi * k / count ) + offset;
		const V2 e = t - q;
		const V2 lo = simd_min( t, q ) - simd_max( sweep, V2{} );
		const V2 hi = simd_max( t, q ) - simd_min( sweep, V2{} );
		for ( const auto& v : fixed ) {
			if ( simd_any( v.lo > hi ) || simd_any( v.hi < lo ) )
				continue;
			const V2 twice = ( q - v.first ) * 2.f + e - sweep - v.vector;
			auto separates = [&]( V2 n, V2 y, V2 z ) {
				return std::abs( cross( n, twice ) ) > std::abs( cross( n, y ) ) + std::abs( cross( n, z ) );
			};
			if ( !separates( v.vector, e, sweep ) && !separates( e, v.vector, sweep ) &&
				 !separates( sweep, v.vector, e ) )
				return true;
		}
		q = t;
	}
	return false;
}

inline bool meetCaps( const Bead& a, const Bead& b, V2 relative ) {
	const V2 offset = b.position - a.position;
	const float t = std::clamp(
		simd_dot( offset, relative ) / std::max( 1.e-12f, simd_length_squared( relative ) ), 0.f, 1.f );
	const V2 closest = offset - relative * t;
	const float d2 = simd_length_squared( closest );
	const float r = a.radiusMm + b.radiusMm;
	if ( a.signature || b.signature ) {
		const float bound = rangeMm( a ) + rangeMm( b );
		if ( d2 >= bound * bound )
			return false;
		return rimsMeet( a, b, offset, relative );
	}
	if ( d2 < .046f * r * r )
		return true;
	if ( simd_all( a.stretch == 0.f ) && simd_all( b.stretch == 0.f ) )
		return d2 < r * r;
	const float bound = rangeMm( a ) + rangeMm( b );
	if ( d2 >= bound * bound )
		return false;
	// Search separating axes for the two bases with a swept displacement.
	// The closest point anchors a half plane. Restricting n to n.q=|q|
	// leaves a convex function of one variable. At |s|=22 the two
	// inscribed radii already span the maximum possible centre distance.
	const V2 axis = simd_normalize( closest ), perp{ -axis.y, axis.x };
	float lo = -22.f, hi = 22.f;
	for ( unsigned j = 0; j < 20; ++j ) {
		const float s = .5f * ( lo + hi );
		const V2 n = axis + s * perp;
		const V2 endpoint = simd_dot( relative, n ) > 0.f ? offset - relative : offset;
		const V2 v = supportMm( a, n ) - supportMm( b, -n ) - endpoint;
		if ( simd_dot( n, v ) <= 0.f )
			return false;
		if ( simd_dot( v, perp ) > 0.f )
			hi = s;
		else
			lo = s;
	}
	return true;
}
inline bool shareLine( const Bead& a, const Bead& b, V2 relative = {} ) {
	if ( a.neck.seconds <= a.age && b.neck.seconds <= b.age )
		return meetCaps( a, b, relative );
	Bead first, second, third, fourth;
	const bool splitA = lobes( a, first, second );
	const bool splitB = lobes( b, third, fourth );
	const auto& mainA = splitA ? first : a;
	const auto& mainB = splitB ? third : b;
	return meetCaps( mainA, mainB, relative ) || ( splitA && meetCaps( second, mainB, relative ) ) ||
		   ( splitB && meetCaps( mainA, fourth, relative ) ) ||
		   ( splitA && splitB && meetCaps( second, fourth, relative ) );
}

// A rivulet is a finite deposit on the cover, in mm. Restrict the
// reservoir to the last mobile sections. Nothing here advects a pixel.
struct Rill {
	V2 first{}, last{};
	float radius{}, height{}, mm3{}, drainage{};
	unsigned source{};
	float fraction{ 1.f };
	float wetRadius() const { return radius * fraction; }
	float wetHeight() const { return height / fraction; }
	// Recede toward the equilibrium parabolic section. The drainage
	// reservoir remains expressed over its original area. The section
	// narrows and thickens at fixed water volume, even with no new rain.
	void retract( const Design& a, const Coating& coat, float dt ) {
		if ( !( coat.cosine > 0.f && radius > 0.f && height > 0.f && dt > 0.f ) )
			return;
		const float r = wetRadius(), h = wetHeight();
		const float slope = 2.f * h / r;
		const float target = std::sqrt( 1.f - coat.cosine * coat.cosine ) / coat.cosine;
		if ( slope >= target )
			return;
		const float width = r * std::sqrt( slope / target );
		const float delta = 1.f / std::hypot( 1.f, slope ) - coat.cosine;
		if ( !( delta > 0.f ) )
			return;
		const float ratio = r / h;
		// Long-wave viscous time and contact-line friction in series.
		// Both lengths are mm before conversion to SI.
		const float bulk = 3.f * r * ratio * ratio * ratio;
		const float edge = a.drag * ( r - width ) / delta;
		const float seconds = .001f * ( a.viscosityPaS / a.tensionNm ) * ( bulk + edge );
		const float relax = -std::expm1( -dt / std::max( 1.e-8f, seconds ) );
		fraction = std::max( .00001f, ( r + relax * ( width - r ) ) / radius );
	}
};
struct Furrow {
	static constexpr unsigned count = 256;
	Rill marks[count]{};
	unsigned used = 0;
	double volume() const {
		double sum = 0;
		for ( unsigned i = 0; i < used; ++i )
			sum += marks[i].mm3;
		return sum;
	}
};

struct Ledger {
	uint64_t impacts{}, merges{}, overflows{}, departures{}, sheltered{}, evaporated{};
	double caughtMm3{}, lostMm3{}, dryMm3{}, recoveredMm3{};
	uint64_t traceLimits{}, pinches{}, reunions{};
};
// The new contact starts its own age when the two old caps join.
// Keep the outgoing optical paths for the remaining open shutter.
// They carry no stored water, do not collide and never emit sound.
struct ExposureEnds {
	struct End {
		Bead bead;
		float delay;
	};
	std::array<End, 32> paths{};
	unsigned used{};
	void advance( float seconds ) {
		if ( seconds >= physics::fall::sample.sampleSeconds ) {
			used = 0;
			return;
		}
		for ( unsigned j = 0; j < used; ) {
			auto& e = paths[j];
			e.delay += seconds;
			if ( e.delay >= physics::fall::sample.sampleSeconds )
				paths[j] = paths[--used];
			else
				++j;
		}
	}
	void finish( const Bead& b, Ledger& sum ) {
		if ( !( b.age > 0.f ) )
			return;
		if ( used == paths.size() ) {
			++sum.traceLimits;
			return;
		}
		paths[used++] = { b, 0.f };
	}
};
struct Film {
	std::array<Bead, capacity> beads{};
	unsigned count{};
	Furrow trail{};
	// A short opening can admit several *separate* rain contacts.
	// The unused recovery interval follows the last one in the group.
	double guardSeconds{}, deferredSeconds{};
	unsigned following{};
	double wait{}; // exponential hazard, zero until the first supplied interval
	Ledger sum{};
	Arrivals contacts{};
	ExposureEnds closing{};
	V3 lastCentreCm{}, filteredMps{};
	V2 loadMps2{};
	bool tracking{};
	uint64_t revision{};
	double storedMm3() const {
		double water = trail.volume();
		for ( unsigned i = 0; i < count; ++i )
			water += beads[i].mm3;
		return water;
	}
	void erase( unsigned slot ) { beads[slot] = beads[--count]; }
};
struct Mounting {
	uint64_t seed, owner, key;
};
struct FilmStep {
	Mount mount;
	V3 velocityMps, gravityMps2;
	float seconds, airC, humidity;
	bool discontinuity = false, supplyActive = true;
};
// A retreating contact stops at the receding angle. Approximate the
// line friction of a circular rim by matching its integrated first mode
// to the measured sliding force per unit width. SI inside this function.
// The spread is still set by the impact. No extra water and no tail in
// screen coordinates.
inline float recoilTime( const Bead& b, const Design& a, const Coating& coat ) {
	const float peak = b.impact.ratio > 0.f ? b.impact.ratio : a.capSpread;
	if ( peak <= 1.f )
		return 0.f;
	const float ell = std::cbrt( b.mm3 );
	const float inertia = std::sqrt( density * 1.e-9f * b.mm3 / a.tensionNm );
	const float gradient = std::max( .001f, ( 1.f - coat.cosine * coat.cosine ) * ( 2.f + coat.cosine ) );
	const float line = 2.f * a.viscosityPaS * a.drag / pi;
	const float viscous = .001f * line * restingFoot( b.signature, coat ) * ell / a.tensionNm;
	// For x(t)=(1+t/tau) exp(-t/tau), the maximum slope is 1/(e tau).
	// cos(theta) is at most 1, so capillary drive cannot exceed
	// gamma (1-cos(theta_r)). Linearise separately at arrest.
	const float speed = .36787944117f * ( peak - 1.f ) / std::max( .0001f, 1.f - coat.cosine );
	const float wet = std::max( .55f * inertia, viscous * std::max( 1.f / gradient, speed ) );
	return b.signature ? wet + .046f + .030f * float( b.signature & 255u ) / 255.f : wet;
}

inline void shape( Bead& b, const Design& a, const Coating& coat ) {
	const float length = std::cbrt( b.mm3 );
	const float footprint = restingFoot( b.signature, coat );
	b.radiusMm = footprint * length;
	b.cosine = footprint == coat.foot ? coat.cosine : capCosine( 1.f, footprint );
	// Transient contact spreads before relaxing on a capillary time.
	// Invert V=pi*h*(3*a*a+h*h)/6, rather than changing the volume.
	const float tau = recoilTime( b, a, coat );
	const float after = b.age - b.peakTime();
	if ( after >= 12.f * tau )
		return;
	const float t = after >= 0.f ? after / tau : after / b.impact.toPeak;
	// The ratio of a joined sheet is its value at first touch.
	// Evaluate the remaining fraction of its old relaxation curve.
	const float prior = b.carriedSeconds > 0.f ? ( b.carriedSeconds - b.impact.toPeak ) / tau : 0.f;
	const float weight = after >= 0.f ? ( 1.f + t / ( 1.f + prior ) ) * std::exp( -t ) : 1.f - t * t;
	const float peak = b.impact.ratio > 0.f ? b.impact.ratio : a.capSpread;
	b.radiusMm *= 1.f + ( peak - 1.f ) * weight;
	b.cosine = capCosine( b.mm3, b.radiusMm );
}

inline bool valid( const FilmStep& f, const Catchment& rain ) {
	const auto& m = f.mount;
	if ( !( f.seconds > 0.f && f.seconds <= .05f && f.airC >= -100.f && f.airC <= 100.f && f.humidity >= 0.f &&
			f.humidity <= 1.f && simd_length_squared( m.centreCm ) < 1.e16f &&
			simd_length_squared( f.gravityMps2 ) < 1.e6f && simd_length_squared( f.velocityMps ) < 1.e10f &&
			std::abs( simd_length_squared( m.forward ) - 1.f ) < .0005f &&
			std::abs( simd_length_squared( m.right ) - 1.f ) < .0005f &&
			simd_length_squared( simd_cross( m.right, m.forward ) - m.down ) < 1.e-6f &&
			std::abs( simd_dot( m.right, m.forward ) ) < .0005f ) )
		return false;
	for ( const auto& b : rain )
		if ( !( b.kgM2S >= 0.f && std::isfinite( b.kgM2S ) && b.dropsM2S >= 0.f && b.dropsM2S < 1.e7f &&
				( b.dropsM2S == 0.f || ( b.radiusCm > 0.f && b.radiusCm < 1.f &&
										 simd_length_squared( b.relativeMps ) < 1.e10f ) ) ) )
			return false;
	return true;
}

inline void runOff( Film& film, unsigned i ) {
	film.sum.lostMm3 += film.beads[i].mm3;
	++film.sum.departures;
	film.erase( i );
}
inline void join( Bead& a, const Bead& b, const Design& design, const Coating& coat ) {
	const auto& large = a.mm3 >= b.mm3 ? a : b;
	const auto& small = a.mm3 >= b.mm3 ? b : a;
	Neck neck{};
	const float combined = a.mm3 + b.mm3;
	// Only a meeting of visibly separate, wetted deposits has a
	// closing neck. A direct new impact can still have its own
	// advancing sheet. A third arrival collapses any remaining fold.
	// Save before writing either operand. During a reunion the
	// dominant sheet keeps receding. Preserve its angular contact
	// pattern, without repeating the impulse or sending out new tips.
	const bool closing = large.signature && small.signature && large.age >= large.peakTime() &&
						 large.age > 0.f && small.age >= small.peakTime() && !rimRecoil( impression( small ) );
	const float carried = closing && rimRecoil( impression( large ) ) ? large.sheetTime() : 0.f;
	const auto crest = large.impact;
	if ( closing && small.age > 0.f && a.neck.seconds <= a.age && b.neck.seconds <= b.age &&
		 !ContactLine( large ).contains( small.position - large.position ) && meetCaps( a, b, {} ) ) {
		const float reach = std::hypot( large.radiusMm, small.radiusMm );
		const float capillary = std::sqrt( density * 1.e-9f * combined / design.tensionNm );
		const float friction = .001f * reach * design.drag * design.viscosityPaS / design.tensionNm;
		neck.offsetMm = small.position - large.position;
		neck.lagDifferenceMm = small.pinningMm - large.pinningMm;
		neck.fraction = small.mm3 / combined;
		// This is an authored wetting response. The contact line
		// relaxes more slowly than the initial capillary bridge.
		neck.seconds =
			3.f * ( .046f + .030f * rimStrength( large.signature ) + std::max( capillary, friction ) );
		neck.outlines =
			unsigned( footCode( large.stretch ) ) | ( unsigned( footCode( small.stretch ) ) << 16u );
		neck.tip = static_cast<unsigned short>( small.signature );
		neck.size = static_cast<unsigned short>(
			std::clamp( std::lround( 65535.f * small.radiusMm / reach ), 1l, 65534l ) );
	}
	a.neck = neck;
	const float w = b.mm3 / combined;
	const V2 separation = b.position - a.position;
	const V2 line = separation / std::max( .001f, a.radiusMm + b.radiusMm );
	const V2 motion = a.velocity + w * ( b.velocity - a.velocity );
	const V2 direction = simd_dot( line, motion ) < 0.f ? -line : line;
	a.stretch = stretched( a.stretch * ( 1.f - w ) + b.stretch * w +
						   ready( coat.cosine ) * direction * ( 4.6f * w * ( 1.f - w ) ) );
	a.pinningMm += w * ( b.pinningMm - a.pinningMm );
	a.velocity = motion;
	a.position += ( b.position - a.position ) * w;
	a.mm3 = combined;
	a.age = 0.f;
	const bool collectTip = a.satellite || b.satellite;
	a.runoutMm += w * ( b.runoutMm - a.runoutMm );
	a.trickleMm += w * ( b.trickleMm - a.trickleMm );
	a.separating = false;
	a.satellite = a.satellite && b.satellite;
	a.impact = {};
	a.carriedSeconds = carried;
	if ( carried > 0.f ) {
		a.impact.toPeak = crest.toPeak;
		a.impact.incidence = crest.incidence;
	}
	if ( collectTip || neck.seconds > 0.f || carried > 0.f ) {
		// Preserve the joined footprint at contact. A tiny deposit
		// cannot restart the impact spread of a much larger cap.
		const float rest = restingFoot( w > .5f ? b.signature : a.signature, coat ) * std::cbrt( combined );
		a.impact.ratio = std::max( 1.f, std::hypot( a.radiusMm, b.radiusMm ) / rest );
	}
	if ( w > .5f ) {
		a.signature = b.signature;
		a.source = b.source;
	}
	if ( a.signature && b.peakTime() > b.age ) {
		// Transfer only the excess spread of the incoming water.
		const float r = b.impact.ratio;
		a.impact.ratio = std::sqrt( 1.f + w * ( r * r - 1.f ) );
		a.impact.toPeak = b.peakTime() - b.age;
	}
	shape( a, design, coat );
}
inline void coalesce( Film& film, Bead& a, const Bead& b, const Design& design, const Coating& coat ) {
	film.closing.finish( a, film.sum );
	film.closing.finish( b, film.sum );
	film.sum.reunions += a.source && a.source == b.source;
	join( a, b, design, coat );
	++film.sum.merges;
}
inline void receiveDrop( Film& film, Bead b, const Design& design, const Coating& coat ) {
	shape( b, design, coat );
	b.source = unsigned( film.sum.impacts + 1 );
	b.stretch = lineImpulse( b, design, coat );
	if ( b.signature ) {
		const float speed = simd_length( b.velocity );
		const float az = float( b.signature & 127u ) * .0490873852f;
		V2 axis{ std::cos( az ), std::sin( az ) };
		const V2 kick =
			b.impact.toPeak > 0.f ? b.impact.incidence : ( speed > .001f ? b.velocity / speed : axis );
		b.stretch = stretched( .46f * kick + .16f * axis );
	}
	film.sum.caughtMm3 += b.mm3;
	++film.sum.impacts;
	for ( unsigned i = 0; i < film.count; ++i ) {
		auto& old = film.beads[i];
		if ( shareLine( old, b ) ) {
			coalesce( film, old, b, design, coat );
			return;
		}
	}
	if ( film.count == capacity ) {
		// The unresolved excess leaves the filter. Never assign that
		// water to another visible drop or to the weather receivers.
		film.sum.lostMm3 += b.mm3;
		++film.sum.overflows;
	} else
		film.beads[film.count++] = b;
}
// The weather column publishes six integrated bands. Resolve the
// incident volume within one band without changing its number rate or
// its expected water mass. Each band keeps its supplied velocity. A
// single-radius fixture outside the column remains monodisperse.
inline float arrivalRadiusMm( const physics::field::Arrival& b, unsigned band, double quantile ) {
	const float radius = 10.f * b.radiusCm;
	const auto& bin = physics::field::rainBins[band];
	if ( !( b.kgM2S > 0.f ) || std::abs( radius - bin.radiusMm ) > 1.e-5f )
		return radius;
	const auto cube = []( double x ) { return x * x * x; };
	const double low = cube( bin.leftMm ), high = cube( bin.rightMm ), mid = cube( radius );
	// E[q^k] = 1/(k+1) for a uniform draw. This monotone inverse CDF
	// spans the whole bin. It models the unresolved spectrum, not the
	// fall of a different simulated projectile.
	const double k = ( high - mid ) / ( mid - low );
	return float( std::cbrt( low + ( high - low ) * std::pow( quantile, k ) ) );
}

// The guard resolves individual splashes at an authored rate under a
// driving shower. It never creates an incident. Return to eligibility
// consumes local liquid flux, then wait for an actual delivered drop.
// Meter time in equivalent seconds of full rain on the exposed glass.
// Ground flux limits the frequency in drizzle, even when a fast-moving
// camera collects more drops per square metre than the ground. At grazing
// angles or with partial shelter, use the harmonic mean with the incoming
// normal flux. Both inputs already include precipitation strength. Multiplying
// them would count the same change in intensity twice.
inline double pumpRate( const Catchment& bins, float liquid ) {
	double arriving = 0.;
	for ( const auto& wet : bins )
		arriving += wet.kgM2S;
	const double peak = FOrraPrecipitation::LiquidKgM2S( 1.f );
	const double ground = FOrraPrecipitation::LiquidKgM2S( liquid );
	if ( !( ground > 0. ) || !( arriving > 0. ) )
		return 0.;
	return ( ground / peak ) * std::min( 1., 2. * arriving / ( ground + arriving ) );
}
inline void closeGroup( Film& film ) {
	film.guardSeconds += film.deferredSeconds;
	film.deferredSeconds = 0.;
	film.following = 0;
}
inline void holdNext( const Design& a, Film& film, Variation seed ) {
	const uint64_t hit = film.sum.impacts + 1;
	const double draw = seed.unit( 8, hit );
	const double usual = ( 1. + a.intervalVariation * ( 2. * draw - 1. ) ) * a.recoverySeconds;
	if ( !film.following ) {
		const double type = seed.unit( 10, hit );
		film.following = ( type < .48 ? 1u : ( type < .86 ? 2u : 3u ) );
	}
	film.guardSeconds = usual;
	if ( --film.following ) {
		// Move some of this recovery behind the next independent
		// arrival. A closed shutter, a sky obstruction or a dry step
		// cannot queue an impact. Eligibility still needs real flux.
		const double gap = usual * ( .062 + .263 * seed.unit( 11, hit ) );
		film.guardSeconds = gap;
		film.deferredSeconds += usual - gap;
	} else
		closeGroup( film );
}
inline bool intercepted( const Design& a, Film& film, V2 point, float radius, float approach, double chance,
						 Variation seed ) {
	if ( !( approach > 0.f ) )
		return true;
	if ( a.recoverySeconds == 0.f )
		return false;
	if ( film.guardSeconds > 0. ||
		 simd_any( simd_abs( point ) > V2{ a.clearHalfWidthMm, a.clearHalfHeightMm } ) )
		return true;
	// A larger impulse helps seat a drop. The guard preferentially
	// intercepts broad arrivals before they reach the clear plate.
	// Reject a whole candidate, keeping the accepted diameter and
	// momentum identical for the film, sound and optical surface.
	const double volume = sphere * double( radius ) * radius * radius;
	const double kick = density * 1.e-9 * volume * approach;
	const double load = volume / a.halfPassMm3;
	const double square = load * load;
	const double clear = 1. / ( 1. + square * square );
	if ( chance > clear * kick / ( kick + a.seatingImpulseNs ) )
		return true;
	// No credit stored while sheltered. A long blocked interval can
	// never produce a burst of backlogged optical or audible events.
	holdNext( a, film, seed );
	return false;
}

// Back-project the swept sphere onto the rectangular entrance. A
// glancing drop spans more of the opening than its own diameter.
// Keep the full incoming sequence even when the rim intercepts it.
inline bool passesHood( const Design& a, V2 point, V2 tangentMps, float approachingMps, float radiusMm ) {
	if ( !( approachingMps > 0.f ) )
		return false;
	if ( a.hoodMm == 0.f )
		return true;
	// Cross-multiply by closing speed to keep grazing directions finite.
	const V2 run = simd_abs( approachingMps * point - a.hoodMm * tangentMps );
	const V2 reach =
		radiusMm * V2{ std::hypot( approachingMps, tangentMps.x ), std::hypot( approachingMps, tangentMps.y ) };
	return simd_all( run + reach <= approachingMps * V2{ a.hoodHalfWidthMm, a.hoodHalfHeightMm } );
}

template <class Advance>
inline void supply( Film& film, const Design& a, const Coating& coat, const FilmStep& f, const Catchment& bins,
					Variation seed, Advance&& advance, float liquid = 1.f ) {
	film.contacts = {};
	double rate = 0.;
	for ( const auto& bin : bins )
		rate += bin.dropsM2S;
	if ( liquid <= 0.f )
		rate = 0.;
	if ( rate == 0. || f.discontinuity )
		closeGroup( film );
	if ( rate == 0. ) {
		advance( f.seconds );
		return;
	}
	auto sample = [&]( uint64_t channel ) {
		return ( double( seed.word( channel, film.sum.impacts + film.sum.sheltered + 1 ) ) + .5 ) * 0x1p-32;
	};
	if ( film.wait <= 0. ) {
		// Begin part way through an exposed interval. No input is
		// queued while the plate has no incident water.
		film.guardSeconds = ( .12 + .26 * seed.unit( 7 ) ) * a.recoverySeconds;
		film.wait = -std::log( sample( 1 ) );
	}
	const double dose = rate * ( double( a.outerMm ) * a.outerMm * pi * 1.e-6 ) * f.seconds;
	const double recharge = pumpRate( bins, liquid );
	auto elapse = [&]( float dt ) {
		film.guardSeconds = std::max( 0., film.guardSeconds - recharge * dt );
		advance( dt );
	};
	double remaining = dose;
	double last = 0.;
	while ( film.wait <= remaining ) {
		remaining -= film.wait;
		// Dose is linear in time on this accepted publication. Advance to
		// the contact itself. A late arrival has only part of an exposure.
		const double time = double( f.seconds ) * ( 1. - remaining / dose );
		elapse( float( time - last ) );
		last = time;
		double selection = rate * sample( 2 );
		for ( const auto& b : bins ) {
			selection -= b.dropsM2S;
			if ( selection >= 0. )
				continue;
			// The field is anchored in the city. Prefix only the spatial
			// proposal by the signed precipitation cell. Changing cells
			// cannot change the stream of times, sizes or incoming speeds.
			const auto cell = []( float x ) {
				return uint32_t( int32_t( std::floor( x / physics::rain_path::pitchCm ) ) );
			};
			const uint64_t place =
				( uint64_t( cell( f.mount.centreCm.x ) ) << 32u ) | cell( f.mount.centreCm.y );
			const auto spatial = seed.part( place );
			const auto onGlass = [&]( unsigned k ) {
				return float( ( double( spatial.word( k, film.sum.impacts + film.sum.sheltered + 1 ) ) + .5 ) *
							  0x1p-32 );
			};
			const float angle = 2.f * pi * onGlass( 3 );
			const V2 point = a.outerMm * std::sqrt( onGlass( 4 ) ) * V2{ std::cos( angle ), std::sin( angle ) };
			const V2 impulse = 1000.f * a.retainedVelocity * f.mount.tangent( b.relativeMps );
			const float r = arrivalRadiusMm( b, unsigned( &b - bins.data() ), sample( 5 ) );
			const float approaching = -simd_dot( b.relativeMps, f.mount.forward );

			if ( !passesHood( a, point, f.mount.tangent( b.relativeMps ), approaching, r ) ) {
				++film.sum.sheltered;
				break;
			}
			const double draw = sample( 6 );
			if ( intercepted( a, film, point, r, approaching, draw, spatial ) ) {
				++film.sum.sheltered;
				break;
			}
			auto hit = Impact::water( r, approaching, a, coat );
			const auto tag =
				coat.cosine < .66f
					? 0u
					: 1u + ( spatial.word( 9, film.sum.impacts + film.sum.sheltered + 1 ) & 0x7fffu );
			const float inertia = std::sqrt( density * 1.e-9f * sphere * r * r * r / a.tensionNm );
			// Keep the physical arrival. Deposit only a portion of
			// the maximum extension on the pinned front element.
			if ( tag ) {
				hit.incidence = f.mount.tangent( b.relativeMps ) / simd_length( b.relativeMps );
				const float looseness = wetVariation( tag, 1u );
				const float mobile = wetVariation( tag, 3u );
				const float spread = .075f + .165f * looseness + .51f * mobile * mobile;
				const float foot = restingFoot( tag, coat );
				const float gain = spread * std::max( 0.f, hit.ratio * coat.foot / foot - 1.f );
				// Limit only the excess above the wet footprint. On a large hit the
				// same momentum is distributed across a wider contact.
				const float excess = gain * foot * r * std::cbrt( sphere );
				const float capillary = 1000.f * std::sqrt( a.tensionNm / ( density * 9.80665f ) );
				hit.ratio = 1.f + gain / std::hypot( 1.f, excess / capillary );
				hit.toPeak += .041f + .079f * wetVariation( tag, 4u ) + 2.25f * inertia;
			}

			film.contacts.submit( { float( time / f.seconds ), approaching, 2.f * r, sphere * r * r * r,
									point.x / a.outerMm, simd_length( point ) / a.outerMm } );
			receiveDrop( film, { point, impulse, sphere * r * r * r, 0.f, 0.f, 0.f, hit, {}, tag }, a, coat );
			break;
		}
		film.wait = -std::log( sample( 1 ) );
	}
	film.wait -= remaining;
	elapse( float( double( f.seconds ) - last ) );
}

// Equivalent spherical radius-squared decay. Diffusion into stagnant air
// at filter temperature. Condensation and forced convection are omitted.
inline float drying( const FilmStep& f ) {
	const float c = std::clamp( f.airC, -40.f, 50.f );
	const float k = c + 273.15f;
	const float pressure = 611.21f * std::exp( ( 18.678f - c / 234.5f ) * c / ( 257.14f + c ) );
	const float vapour = pressure / ( 461.5f * k );
	const float diffusion = 2.5e-5f * std::pow( k / 298.15f, 1.81f );
	return 2.e6f * diffusion * vapour * ( 1.f - f.humidity ) / density;
}

struct Grain {
	V2 across;
	float resistance;
};
inline Grain grainAt( const Bead& b ) {
	const float lane = wetVariation( b.signature, 8u );
	const float heading =
		1.77f * ( lane - .5f ) + .31f * std::sin( .63f * b.position.y - .18f * b.position.x + 6.28f * lane );
	const float q = wetVariation( b.signature, 9u );
	return { { std::cos( heading ), -std::sin( heading ) }, 1.f + 5.5f * q * q };
}
inline void slide( Bead& b, const Design& surface, const Coating& coat, V2 gravity, float dt ) {
	// F/w = F0/w + beta*mu*U. Solve the viscous part exponentially
	// and apply the contact-line threshold in the impending direction.
	const float widthMass = ( .002f * b.radiusMm ) / ( density * 1.e-9f * b.mm3 );
	// The pinning threshold and mobility along the easy axis differ
	// between contact patches. A settled cap cannot be set in motion
	// by heterogeneity alone.
	const float lock = b.signature ? .41f + .74f * wetVariation( b.signature, 7u ) : 1.f;
	const float hold = widthMass * coat.retention * lock;
	if ( !( dt > 0.f ) )
		return;
	const V2 v = b.velocity * .001f;
	if ( simd_all( v == 0.f ) && simd_length_squared( gravity ) <= hold * hold )
		return;
	const float along = b.signature ? .58f + .43f * wetVariation( b.signature, 10u ) : 1.f;
	const float k = surface.drag * surface.viscosityPaS * widthMass * along;
	const float integrate = -std::expm1( -k * dt ) / k;
	V2 next = v + integrate * ( gravity - k * v );
	float speed = simd_length( next ), excess = speed - hold * integrate;
	const float alongTime = ( dt - integrate ) / ( k * integrate );
	V2 travel{};
	if ( b.signature && surface.retention > 0.f ) {
		const auto grain = grainAt( b );
		const V2 across = grain.across;
		const V2 axis = { -across.y, across.x };
		const float crossK = k * grain.resistance;
		const float crossTime = -std::expm1( -crossK * dt ) / crossK;
		const V2 response = { integrate, crossTime };
		const V2 motion = { simd_dot( v, axis ), simd_dot( v, across ) };
		const V2 load = { simd_dot( gravity, axis ), simd_dot( gravity, across ) };
		const V2 free = motion + response * ( load - V2{ k, crossK } * motion );
		// Check pinning in acceleration space. Comparing the more
		// strongly damped speed to the along-axis threshold would
		// stick even a heavy drop travelling across the grain.
		const V2 required = free / response;
		const float effort = simd_length( required );
		excess = ( effort - hold ) * integrate;
		if ( excess > 0.f ) {
			// Friction opposes the new slip. Find its speed r from
			// sum((free_i / (r + hold*response_i))^2) = 1. The
			// reciprocal norm is increasing and concave. Start at
			// an upper bound and refine it with bounded Newton steps.
			const V2 drag = hold * response;
			const float hi = std::max( 0.f, simd_length( free ) - std::min( drag.x, drag.y ) );
			float r = hi;
			for ( int i = 0; i < 7; ++i ) {
				const V2 inv = 1.f / ( r + drag );
				const V2 dir = free * inv;
				const float sum = simd_dot( dir, dir );
				const float h =
					( std::sqrt( sum ) - 1.f ) * sum / std::max( 1.e-12f, simd_dot( dir * dir, inv ) );
				r = std::clamp( r + h, 0.f, hi );
				if ( std::abs( h ) < 1.e-6f * hi )
					break;
			}
			const V2 slip = free * ( r / ( r + drag ) );
			next = slip.x * axis + slip.y * across;
			const V2 duration = { alongTime, ( dt - crossTime ) / ( crossK * crossTime ) };
			const V2 advance = motion * dt + ( slip - motion ) * duration;
			travel = advance.x * axis + advance.y * across;
		}
	} else if ( excess > 0.f ) {
		next *= excess / speed;
		travel = v * dt + ( next - v ) * alongTime;
	}
	if ( excess <= 0.f ) {
		const float elapsed =
			dt * std::min( 1.f, simd_length( v ) / std::max( 1.e-12f, simd_length( v ) - excess ) );
		b.position += .5f * elapsed * b.velocity;
		b.velocity = {};
		return;
	}
	b.position += 1000.f * travel;
	b.velocity = next * 1000.f;
}

// The shallow section left behind a moving cap has parabolic
// cross section. Book its volume once from the bead that passed.
inline void drain( Film& f, float dt, const Design& a, const Coating& coat ) {
	auto& g = f.trail;
	for ( unsigned i = 0; i < g.used; ) {
		auto& q = g.marks[i];
		const float remaining = std::max( 0.f, q.height - dt * q.drainage );
		const float ratio = remaining / q.height;
		f.sum.lostMm3 += ( 1. - double( ratio ) ) * q.mm3;
		if ( !( remaining > 0.f ) ) {
			q = g.marks[--g.used];
			continue;
		}
		q.height = remaining;
		q.mm3 *= ratio;
		q.retract( a, coat, dt );
		++i;
	}
}

// Recover stationary film when both ends of a deposited centreline
// pass under another contact. Its mass joins the cap at zero velocity.
// A cap is allowed to leave its own tail. Touching a previous trail is
// neither a new impact nor a second camera sound.
inline void collectTrace( Film& film, Bead& b ) {
	auto& trail = film.trail;
	if ( !trail.used || !b.source )
		return;
	const ContactLine line( b );
	const float bound = rangeMm( b );
	float caught = 0.f;
	for ( unsigned j = 0; j < trail.used; ) {
		const auto& q = trail.marks[j];
		const V2 pa = q.first - b.position;
		if ( q.source == b.source || simd_length_squared( pa ) >= bound * bound || !line.contains( pa ) ||
			 !line.contains( q.last - b.position ) ) {
			++j;
			continue;
		}
		caught += q.mm3;
		trail.marks[j] = trail.marks[--trail.used];
	}
	if ( caught > 0.f ) {
		b.velocity *= b.mm3 / ( b.mm3 + caught );
		b.mm3 += caught;
		film.sum.recoveredMm3 += caught;
	}
}

// During recoil a few wet fingers can hang back on the plate.
// Draw each from the volume of the parent sheet, with its real
// contact edge as the outer end. They are not new impact events.
inline void recedingEdge( Film& f, Bead& b, const Design& a, const Coating& coat ) {
	if ( !b.signature || b.impact.ratio < 1.3f || !b.source )
		return;
	const float radius = restingFoot( b.signature, coat ) * std::cbrt( b.mm3 );
	const ContactLine front( b );
	const V2 travel = simd_length_squared( b.stretch ) > 1.e-8f ? simd_normalize( b.stretch ) : V2{ 0, 1 };
	const float retreat = std::clamp( ( b.impact.ratio - 1.f ) / 1.8f, 0.f, 1.f );
	// Follow local maxima of the contact. Only the receding part of
	// the sheet can leave a mark. Coating variability sets capture.
	const float hold = rimStrength( b.signature );
	constexpr unsigned n = 96;
	constexpr float step = 2.f * pi / float( n );
	for ( unsigned j = 0; j < n; ++j ) {
		float t = float( j ) * step;
		const float r = rimAt( t, front.mark ).radius;
		if ( r < 1.08f || r < rimAt( t - step, front.mark ).radius ||
			 r <= rimAt( t + step, front.mark ).radius )
			continue;
		const V2 v = front.at( t );
		const float pin = std::clamp( .43f - simd_dot( simd_normalize( v ), travel ), 0.f, 1.f );
		if ( pin < .21f )
			continue;
		const float fraction = std::clamp( ( r - 1.f ) * 2.7f, .15f, 1.f ) * pin;
		const V2 first = b.position + .962f * v;
		const V2 last = b.position + ( .72f - .38f * fraction ) * v;
		const float width = radius * ( .072f + .126f * fraction );
		const float capillary =
			a.viscosityPaS * radius * .001f / ( a.tensionNm * std::max( .001f, recoilTime( b, a, coat ) ) );
		const float height = std::min( .035f, ( 1.3f + 3.7f * hold ) * radius * retreat * fraction *
												  std::pow( capillary, 2.f / 3.f ) );
		const float volume = height * ( 4.f / 3.f ) * width * simd_length( last - first );
		if ( !( volume > 1.e-7f && volume < .013f * b.mm3 ) )
			continue;
		if ( f.trail.used == Furrow::count ) {
			++f.sum.traceLimits;
			break;
		}
		f.trail.marks[f.trail.used++] = { first,   last, width, height, volume, .009f + .014f * ( 1.f - hold ),
										  b.source };
		b.mm3 -= volume;
	}
}

inline void drawOut( Film& f, Bead& b, V2 at, float dt, const Design& a, const Coating& coat ) {
	auto& g = f.trail;
	if ( b.signature == 0u || !( dt > 0.f ) || b.age < b.peakTime() )
		return;
	const float length = simd_length( b.position - at );
	if ( !( length > dt * .7f ) )
		return;
	const float slip = length / ( dt * 1000.f );
	const float radius = restingFoot( b.signature, coat ) * std::cbrt( b.mm3 );
	const float grain = float( b.signature & 255u ) / 255.f;
	const float capillary = a.viscosityPaS * slip / a.tensionNm;
	float height = std::min( .081f, ( 7.4f + 8.6f * grain ) * radius * std::pow( capillary, 2.f / 3.f ) );
	const float width = radius * ( .224f + .211f * grain );
	if ( b.satellite ) {
		// A small lobe can wet an extended path, but cannot supply the
		// full bulk thickness of a much larger cap moving at its speed.
		const float remaining = simd_length( b.runoutMm ) + simd_length( b.trickleMm );
		const float distance = std::max( { radius, length + remaining, 2.5f * length } );
		height = std::min( height, .75f * .31f * b.mm3 / ( width * distance ) );
	}
	const float volume = ( 4.f / 3.f ) * height * width * length;
	if ( !( volume > 0.f && volume < b.mm3 * .15f ) )
		return;
	const float clearance = ( .007f + .0075f * ( 1.f - grain ) ) * ( b.satellite ? .54f : 1.f );
	for ( unsigned j = g.used; j > 0; --j ) {
		auto& q = g.marks[j - 1];
		if ( q.source != b.source || !simd_all( q.last == at ) )
			continue;
		const V2 arm = q.last - q.first;
		// Bound the lateral shortcut by a fraction of the wet width.
		// Short, noisy headings on a single course need no extra joint.
		const V2 span = b.position - q.first;
		const float cross = std::abs( arm.x * span.y - arm.y * span.x );
		if ( simd_length( arm ) < ( b.satellite ? 3.75f : 1.23f ) * radius &&
			 simd_dot( b.position - at, arm ) > 0.f && cross <= .085f * q.radius * simd_length( span ) ) {
			q.last = b.position;
			q.mm3 += volume;
			q.height = .75f * q.mm3 / ( q.radius * simd_length( q.last - q.first ) );
			b.mm3 -= volume;
			return;
		}
		break;
	}
	// At capacity retain the water in its parent cap.
	if ( g.used == g.count ) {
		++f.sum.traceLimits;
		return;
	}
	g.marks[g.used++] = { at, b.position, width, height, volume, clearance, b.source };
	b.mm3 -= volume;
}

// When a ridge separates, charge both its new surface and the finite
// wetted course to the original impact. This reduced branch of the
// spreading sheet travels on the glass. It is not another rain packet.
inline void breakRim( Film& f, Bead& b, const Design& a, const Coating& coat, V2 load = {} ) {
	if ( !b.source || !b.signature || b.impact.ratio < 1.30f || b.impact.weber <= 80.f ||
		 !( a.retention > 0.f ) )
		return;
	const float loose = std::clamp( ( b.impact.weber - 80.f ) / 340.f, 0.f, 1.f );
	const float escape = wetVariation( b.signature, 1u );
	// Pinned or low-energy rims can spread without fragmenting.
	if ( escape + .21f * loose < .55f )
		return;
	const float arrest = std::clamp( coat.retention * 1360.f, 0.f, 1.f );
	const float original = b.mm3, diameter = 2.f * std::cbrt( original / sphere );
	// Work in units of surface tension times a square millimetre.
	// Reserve a small share of the normal kinetic energy for rupture.
	float allowance = .06f * original * b.impact.weber / ( 2.f * diameter );
	const ContactLine edge( b );
	constexpr unsigned n = 128;
	constexpr float step = ( 2.f * pi ) / n;
	// Visit the strongest tips first, so energy exhaustion has no
	// dependence on the zero angle of the contour parameterization.
	struct Tip {
		float theta, r;
	};
	std::array<Tip, 24> candidates;
	unsigned used = 0;
	for ( unsigned i = 0; i < n; ++i ) {
		const float t = i * step;
		const float r = rimAt( t, edge.mark ).radius;
		if ( r < 1.07f || r < rimAt( t - step, edge.mark ).radius || r <= rimAt( t + step, edge.mark ).radius )
			continue;
		if ( used < candidates.size() ) {
			float lo = t - step, hi = t + step;
			for ( unsigned j = 0; j < 9u; ++j ) {
				const float mid = .5f * ( lo + hi );
				if ( rimAt( mid, edge.mark ).derivative > 0.f )
					lo = mid;
				else
					hi = mid;
			}
			const float crest = .5f * ( lo + hi );
			candidates[used++] = { crest, rimAt( crest, edge.mark ).radius };
		}
	}
	std::sort( candidates.begin(), candidates.begin() + used,
			   []( Tip l, Tip r ) { return l.r > r.r || ( l.r == r.r && l.theta < r.theta ); } );
	for ( unsigned i = 0; i < used && f.count < capacity && f.trail.used < Furrow::count; ++i ) {
		const float t = candidates[i].theta;
		const float spur = std::clamp( ( candidates[i].r - 1.f ) / .45f, 0.f, 1.f );
		const V2 arm = edge.at( t );
		const V2 course = edge.outward( t );
		// A normal aimed into a fold cannot launch a free cap.
		if ( simd_dot( arm, course ) <= 0.f )
			continue;
		// A lamella advancing into the oncoming substrate can
		// fragment while the other side continues to spread.
		const float into = simd_dot( course, b.impact.incidence );
		const float release = .51f * spur + .65f * escape + .44f * into;
		if ( release < .74f )
			continue;
		const unsigned key =
			1u +
			( ( b.signature * 131u + ( unsigned( std::lround( t / step ) ) & ( n - 1u ) ) * 101u ) & 0x7fffu );
		const float flow = wetVariation( key, 16u );
		// Only the in-plane momentum can feed a directed secondary
		// sheet. Gravity acts on each separated volume in slide().
		const float sweep = std::min( 1.f, simd_length( b.impact.incidence ) );
		const float normal = .007f + .054f * spur;
		const float oblique = ( .009f + .079f * spur ) * ( .67f + .73f * flow );
		// Each crest draws from its own sector. Integrate the
		// footprint in polar area up to the two troughs. Stop at
		// the first local minimum or the opposing half of the rim.
		float area = 0.f;
		for ( float direction : { -1.f, 1.f } ) {
			float prev = candidates[i].r;
			for ( unsigned j = 1; j <= n / 2u; ++j ) {
				const float next = rimAt( t + direction * step * float( j ), edge.mark ).radius;
				if ( next > prev )
					break;
				area += .5f * ( prev * prev + next * next );
				prev = next;
			}
		}
		const float amount = original * loose *
							 std::min( area / float( n ), arrest * ( normal + sweep * ( oblique - normal ) ) *
															  std::min( 1.f, release ) );
		if ( amount < .0012f || b.mm3 - amount < .73f * original )
			continue;
		Bead tip{};
		tip.mm3 = amount;
		tip.signature = key;
		tip.source = b.source;
		tip.satellite = true;
		tip.impact.ratio = 1.f;
		tip.stretch = course * ( .22f + .41f * spur );
		shape( tip, a, coat );
		const float width = tip.radiusMm * .41f;
		const float reach = rangeMm( tip );
		// The first displacement is out of the rim. A wetted tip may
		// keep drawing a thinner streak along the inclined sheet. Vary
		// the mobility by contact, and constrain both distances by work.
		const float scale = edge.radius * loose * std::min( release, 1.18f );
		// A lobe on a sticky patch can stop next to the rim and be
		// picked up again. Couple that decision to its sliding threshold.
		const float sticking = wetVariation( key, 7u );
		const float mobility =
			std::clamp( ( flow - .24f - .38f * sticking ) / ( .76f - .28f * sticking ), 0.f, 1.f );
		const float normalReach = .11f + .88f * spur;
		const float slipReach = ( .105f + .68f * spur ) * ( .31f + .69f * mobility );
		const float radial = ( normalReach + sweep * ( slipReach - normalReach ) ) * scale;
		const float draw = 5.9f * sweep * mobility * mobility * scale;
		const V2 fall = load / std::max( 9.80665f, simd_length( load ) );
		const V2 tangent = ( .31f + .55f * spur ) * course + .62f * b.impact.incidence + fall;
		tip.position = b.position + arm + ( reach + .006f ) * course;
		tip.runoutMm = course * radial;
		tip.trickleMm = tangent * ( draw / std::max( .35f, simd_length( tangent ) ) );
		// Detached films encounter the same local resistance as
		// sliding caps. Apply it only to the slower wet advance,
		// leaving the outward release and its radial budget intact.
		if ( a.retention > 0.f ) {
			const auto grain = grainAt( tip );
			tip.trickleMm +=
				grain.across * ( ( 1.f / grain.resistance - 1.f ) * simd_dot( grain.across, tip.trickleMm ) );
		}
		const V2 start = b.position + .82f * arm;
		const float span = simd_length( start - tip.position );
		const float follow = simd_length( tip.trickleMm );
		const float length = radial + follow;
		const float speed = .001f * ( radial / runoutTime( tip ) + follow / trickleTime( tip ) );
		const float cost = 2.f * pi * tip.radiusMm * tip.radiusMm / ( 1.f + tip.cosine ) +
						   2.f * width * ( span + length ) +
						   .5f * density * .001f * amount * speed * speed / a.tensionNm;
		if ( cost > allowance || simd_length( tip.position ) + reach >= a.outerMm )
			continue;
		bool isolated = true;
		for ( unsigned j = 0; j < f.count; ++j ) {
			if ( shareLine( tip, f.beads[j] ) ) {
				isolated = false;
				break;
			}
		}
		if ( !isolated )
			continue;
		const float height = std::min( .052f, .75f * amount * .19f / ( width * span ) );
		const float stem = ( 4.f / 3.f ) * width * span * height;
		f.trail.marks[f.trail.used++] = { start, tip.position, width, height, stem, .022f, b.source };
		tip.mm3 -= stem;
		shape( tip, a, coat );
		b.mm3 -= amount;
		allowance -= cost;
		f.beads[f.count++] = tip;
		++f.sum.pinches;
	}
	shape( b, a, coat );
}

inline void move( Film& film, const Design& a, const Coating& coat, V2 gravity, float dt, float decay ) {
	film.closing.advance( dt );
	drain( film, dt, a, coat );
	std::array<V2, capacity> delta;
	std::array<bool, capacity> active;
	float largest = 0.f;
	unsigned mobile = 0;
	for ( unsigned i = 0; i < film.count; ) {
		auto& b = film.beads[i];
		if ( decay > 0.f ) {
			const float r = std::cbrt( b.mm3 / sphere );
			const float r2 = r * r - decay * dt;
			if ( r2 <= 0.f ) {
				film.sum.dryMm3 += b.mm3;
				++film.sum.evaporated;
				film.erase( i );
				continue;
			}
			const float volume = std::min( b.mm3, sphere * r2 * std::sqrt( r2 ) );
			film.sum.dryMm3 += b.mm3 - volume;
			b.mm3 = volume;
		}
		const V2 at = b.position;
		const float priorRadius = b.radiusMm;
		const auto priorMark = impression( b );
		b.age += dt;
		if ( b.neck.seconds > 0.f && b.age >= b.neck.seconds + physics::fall::sample.sampleSeconds )
			b.neck = {};
		shape( b, a, coat );
		const V2 v = b.velocity, priorShape = b.stretch;
		slide( b, a, coat, gravity, dt );
		// Integrate the remaining wet spread separately from the
		// sliding velocity of the whole cap. It has finite reach.
		const auto spend = [dt]( V2& remaining, float tau ) {
			if ( simd_all( remaining == 0.f ) )
				return V2{};
			const V2 advance = remaining * -std::expm1( -dt / tau );
			remaining -= advance;
			if ( simd_length_squared( remaining ) < 1.e-9f )
				remaining = {};
			return advance;
		};
		const V2 extension = spend( b.runoutMm, runoutTime( b ) ) + spend( b.trickleMm, trickleTime( b ) );
		b.position += extension;
		advanceLine( b, v + ( dt > 0.f ? 2.f / dt : 0.f ) * extension, gravity, a, coat, dt );
		collectTrace( film, b );
		if ( b.age >= b.peakTime() && b.age - dt < b.peakTime() && b.peakTime() > 0.f ) {
			recedingEdge( film, b, a, coat );
			b.separating = b.signature && b.impact.weber > 0.f;
		}
		drawOut( film, b, at, dt, a, coat );
		shape( b, a, coat );
		delta[i] = b.position - at;
		active[i] = simd_any( delta[i] != 0.f ) || b.age < .05f || b.neck.seconds > 0.f ||
					b.radiusMm != priorRadius || impression( b ) != priorMark ||
					simd_any( priorShape != b.stretch );
		largest = std::max( largest, rangeMm( b ) + simd_length( delta[i] ) );
		mobile += active[i];
		++i;
	}
	// Sweep relative motion across this local interval. A moving drop
	// can collect pinned neighbours even when both end caps are disjoint.
	if ( mobile )
		for ( unsigned i = 0; i < film.count; ) {
			if ( !active[i] ) {
				++i;
				continue;
			}
			bool recheck = false;
			auto& b = film.beads[i];
			for ( unsigned j = 0; j < film.count; ) {
				if ( j == i ) {
					++j;
					continue;
				}
				const auto& other = film.beads[j];
				const V2 offset = b.position - other.position;
				const float limit = largest + rangeMm( b ) + simd_length( delta[i] );
				if ( simd_length_squared( offset ) > limit * limit ) {
					++j;
					continue;
				}
				if ( !shareLine( b, other, delta[j] - delta[i] ) ) {
					++j;
					continue;
				}
				coalesce( film, b, other, a, coat );
				// Keep the collector at the same address unless it was last.
				const unsigned last = film.count - 1;
				delta[i] = {};
				largest = std::max( largest, rangeMm( b ) );
				film.erase( j );
				delta[j] = delta[last];
				active[j] = active[last];
				if ( i == last ) {
					i = j;
					recheck = true;
					break;
				}
				j = 0;
			}
			if ( !recheck )
				++i;
		}
	// All parent sweeps are settled. A newly isolated tip starts on
	// its actual wetted contour and cannot consume time before its birth.
	const unsigned before = film.count;
	for ( unsigned i = 0; i < before; ++i ) {
		auto& b = film.beads[i];
		if ( b.separating ) {
			b.separating = false;
			breakRim( film, b, a, coat, gravity );
		}
	}
	for ( unsigned i = 0; i < film.count; ) {
		if ( simd_length_squared( film.beads[i].position ) > a.outerMm * a.outerMm )
			runOff( film, i );
		else
			++i;
	}
}

struct Filter;
enum class Error { InvalidExposure };
struct Expose {
	using Receivers = Components<Filter>;
	using Error = wet_lens::Error;
	using Services = Catchment;
	using Reply = Film;
	FilmStep step;
	float liquid = 1.f;
	Reply initial() const { return {}; }
};
struct Filter {
	Instance<Design, Film, Mounting> glass;
	const Film& film() const { return glass.state; }
	const Design& dimensions() const { return glass.base->data; }
	auto receive( const Expose& exposure, const Film& ) const {
		return fx::defer<Film, Error, Catchment>( [self = *this, step = exposure.step,
												   liquid = exposure.liquid]( const Catchment& bins ) {
			using R = fx::Result<Film, Error>;
			if ( !( liquid >= 0.f && liquid <= 1.001f ) || !valid( step, bins ) )
				return R::failure( Error::InvalidExposure );
			const auto& a = self.dimensions();
			const auto& tag = self.glass.variant;
			const auto seed = Variation::at( self.glass.base->uuid, tag.seed, tag.owner, tag.key );
			const auto coat = Coating::from( a );
			Film next = self.film();
			V3 dv{};
			if ( next.tracking && !step.discontinuity ) {
				dv =
					( step.velocityMps - next.filteredMps ) * ( -std::expm1( -step.seconds / a.shakeSeconds ) );
				next.filteredMps += dv;
			} else
				next.filteredMps = {};
			next.tracking = step.supplyActive || next.count > 0 || next.trail.used;
			next.lastCentreCm = step.mount.centreCm;
			const V2 force = step.mount.tangent( step.gravityMps2 - dv / step.seconds );
			next.loadMps2 = force;
			const float decay = drying( step );
			supply(
				next, a, coat, step, bins, seed,
				[&]( float dt ) {
					if ( ( next.count || next.trail.used ) && dt > 0.f )
						move( next, a, coat, force, dt, decay );
				},
				liquid );
			++next.revision;
			return R::success( next );
		} );
	}
};

inline const Filter& read( const Registry& world, Entity camera ) {
	const auto* receiver = world.get<Filter>( camera );
	if ( !receiver )
		throw std::logic_error( "Missing camera cover" );
	return *receiver;
}
inline void attach( Registry& world, Entity camera, Mounting identity,
					const Resource<Design>& base = resources::CoverGlass::ClearFilter ) {
	(void)Coating::from( base.data );
	if ( !world.attach( camera, Filter{ { &base, {}, identity } } ) )
		throw std::logic_error( "Duplicate camera cover" );
}
void attach( Registry&, Entity, Mounting, const Resource<Design>&& ) = delete;
inline void clear( Registry& world, Entity camera ) {
	const auto& old = read( world, camera ).glass;
	if ( !world.replace( camera, Filter{ { old.base, {}, old.variant } } ) )
		throw std::logic_error( "Cannot reset a stale front element" );
}
inline void commit( Registry& world, Entity camera, FilmStep step, const Catchment& arrivals,
					float liquid = 1.f ) {
	const auto& old = read( world, camera ).glass;
	auto next = camera.send( Expose{ step, liquid } ).run( Context<Catchment>{ world, arrivals } );
	if ( !next )
		throw std::runtime_error( "Camera rejected a precipitation event" );
	if ( !world.replace( camera, Filter{ { old.base, std::move( next ).value(), old.variant } } ) )
		throw std::logic_error( "Lost front element on publication" );
}

// Called by the camera owner's motion/weather publication. Neither frame
// timing nor projection jitter is used to decide whether a drop arrived.
inline Mount mount( V3 worldEyeCm, V3 axis, const Design& a ) {
	const V3 up = std::abs( axis.z ) > .9999f ? V3{ 0, 1, 0 } : V3{ 0, 0, 1 };
	const V3 right = simd_normalize( simd_cross( up, axis ) );
	return { worldEyeCm + .1f * a.distanceMm * axis, right, simd_cross( right, axis ), axis };
}
inline bool active( const Filter& filter, const physics::field::Column& air ) {
	return air.air.rain > 0.f || filter.film().count != 0 || filter.film().trail.used || filter.film().tracking;
}
template <class Blocked>
inline void expose( Registry& world, Entity camera, const physics::field::Column& air, V3 gravity, Mount pose,
					float seconds, bool cut, bool sheltered, const Blocked& blocked ) {
	const auto& before = read( world, camera ).film();
	if ( !active( read( world, camera ), air ) )
		return;
	const V3 speed =
		( !cut && before.tracking ) ? ( .01f / seconds ) * ( pose.centreCm - before.lastCentreCm ) : V3{};
	const auto delivered = ( !sheltered && air.air.rain > 0.f )
							   ? physics::field::incident( air, pose.centreCm, speed, pose.forward, blocked )
							   : Catchment{};
	commit( world, camera,
			{ pose, speed, gravity, seconds, air.air.airC, air.air.humidity, cut, air.air.rain > 0.f },
			delivered, air.air.rain );
}

struct Packet {
	Index tiles;
	std::array<V4, capacity> caps;
	V4 scale; // plate size in mm, effective pupil radius in mm and n(water)
	unsigned visible{}, samples{};
	void project( const Filter& filter, V2 pixels, float focalPx, float aperturePxCm, float focusCm,
				  float ior ) {
		if ( !( simd_all( pixels > 0.f ) && focalPx > 0.f && aperturePxCm > 0.f && focusCm > 0.f && ior > 1.f &&
				ior < 2.f ) )
			throw std::invalid_argument( "Invalid lens projection" );
		const auto& film = filter.film();
		const float depth = filter.dimensions().distanceMm;
		const V2 extent = pixels * ( depth / focalPx );
		// The effective stop on the close cover is an authored directional
		// aperture. Keep scene exposure, focus and camera framing untouched.
		const float entranceMm = std::min( filter.dimensions().coverPupilMm, 10.f * aperturePxCm / focalPx );
		const float pupil = std::max( .0001f, entranceMm * std::abs( 1.f - depth / ( 10.f * focusCm ) ) );
		scale = { extent.x, extent.y, pupil, ior };
		const V2 tilesPerMm = V2{ float( columns ), float( rows ) } / extent;
		tiles = {};
		const auto gradient = ( density * 1.e-6f / filter.dimensions().tensionNm ) * film.loadMps2;
		tiles.acceleration[0] = gradient.x;
		tiles.acceleration[1] = gradient.y;
		visible = 0;
		samples = 0;
		auto emit = [&]( const Bead& bead, float fraction ) {
			const V2 centre = bead.position + .5f * extent;
			const auto packed = footCode( bead.stretch );
			const float bound =
				packed ? bead.radiusMm * radialBound( unpackFoot( packed, bead.cosine ) )
					   : projectedReach( bead.radiusMm, bead.cosine, .5f * simd_length( pixels ) / focalPx );
			const float reach = ( bead.signature ? singleRange( bead ) : bound ) + pupil + .0001f;
			if ( simd_any( centre + reach < 0.f ) || simd_any( centre - reach > extent ) )
				return;
			const V2 lo = ( centre - reach ) * tilesPerMm, hi = ( centre + reach ) * tilesPerMm;
			const unsigned bit = samples++;
			tiles.outline[bit] = packed;
			tiles.material[bit] = impression( bead );
			tiles.absent[bit] =
				static_cast<unsigned short>( std::lround( 65535.f * std::clamp( 1.f - fraction, 0.f, 1.f ) ) );
			caps[bit] = { bead.position.x, bead.position.y, bead.radiusMm, bead.cosine };
			for ( int y = std::max( 0, int( lo.y ) ); y <= std::min( int( rows ) - 1, int( hi.y ) ); ++y )
				for ( int x = std::max( 0, int( lo.x ) ); x <= std::min( int( columns ) - 1, int( hi.x ) );
					  ++x ) {
					const unsigned address = unsigned( y ) * columns + unsigned( x );
					tiles.present[address] |= 1u << ( bit / 32 );
					tiles.mask[address][bit / 32] |= 1u << ( bit % 32 );
				}
		};
		const auto& a = filter.dimensions();
		const auto coating = Coating::from( a );
		const float exposure = physics::fall::sample.sampleSeconds;
		const unsigned ended = std::min( film.closing.used, unsigned( capacity ) - film.count );
		const unsigned total = film.count + ended;
		for ( unsigned i = 0; i < total; ++i ) {
			const bool current = i < film.count;
			const auto* past = current ? nullptr : &film.closing.paths[i - film.count];
			const auto& b = current ? film.beads[i] : past->bead;
			const float open = current ? exposure : exposure - past->delay;
			if ( !( open > 0.f && b.age > 0.f ) )
				continue;
			const unsigned before = samples;
			const float end = b.peakTime() + 12.f * recoilTime( b, a, coating );
			const bool forming = b.neck.seconds > 0.f && b.age < b.neck.seconds + open;
			const bool runs =
				forming || ( b.signature && ( simd_length( b.velocity ) * exposure +
											  simd_length( wetAdvance( b, -open ) ) ) > pupil * .45f );
			if ( !runs && b.age >= open && ( b.impact.ratio == 0.f || b.age >= open + end ) )
				emit( b, open / exposure );
			else {
				const float lo = std::max( 0.f, b.age - open );
				const float peak = std::clamp( b.peakTime(), lo, b.age );
				const auto sample = [&]( float time, float weight ) {
					Bead p = b;
					p.position += ( time - b.age ) * b.velocity + wetAdvance( b, time - b.age );
					p.age = time;
					shape( p, a, coating );
					Bead head, tip;
					if ( forming && samples + total - i < capacity && lobes( p, head, tip ) ) {
						emit( head, weight );
						emit( tip, weight );
					} else
						emit( p, weight );
				};
				// Split the shutter at maximum spread. Two Gauss points
				// per side resolve the change of slope without smearing
				// the reconstructed scene or resampling dry sightlines.
				const auto integrate = [&]( float left, float right ) {
					if ( right <= left )
						return;
					const float centre = .5f * ( left + right ), half = .5f * ( right - left );
					sample( centre - .57735026919f * half, half / exposure );
					sample( centre + .57735026919f * half, half / exposure );
				};
				if ( before + total - i + ( forming ? 7u : 3u ) <= capacity ) {
					integrate( lo, peak );
					integrate( peak, b.age );
				} else if ( b.age > lo )
					sample( .5f * ( lo + b.age ), ( b.age - lo ) / exposure );
			}
			visible += samples != before;
		}
		const auto trace = [&]( const Rill& q ) {
			if ( samples == capacity )
				return;
			const float w = q.wetRadius() + pupil;
			const V2 lo = ( simd_min( q.first, q.last ) + .5f * extent - w ) * tilesPerMm;
			const V2 hi = ( simd_max( q.first, q.last ) + .5f * extent + w ) * tilesPerMm;
			if ( hi.x < 0.f || hi.y < 0.f || lo.x >= float( columns ) || lo.y >= float( rows ) )
				return;
			const unsigned bit = samples++;
			caps[bit] = simd_make_float4( q.first, q.last );
			tiles.material[bit] =
				0x80000000u | ( std::min( 32767u, unsigned( std::lround( q.wetRadius() * 4096.f ) ) ) << 16u ) |
				std::min( 65535u, unsigned( std::lround( q.wetHeight() * 262144.f ) ) );
			for ( int y = std::max( 0, int( lo.y ) ); y <= std::min( int( rows ) - 1, int( hi.y ) ); ++y )
				for ( int x = std::max( 0, int( lo.x ) ); x <= std::min( int( columns ) - 1, int( hi.x ) );
					  ++x ) {
					const unsigned place = unsigned( y ) * columns + unsigned( x );
					tiles.present[place] |= 1u << ( bit / 32 );
					tiles.mask[place][bit / 32] |= 1u << ( bit % 32 );
				}
		};
		for ( unsigned j = 0; j < film.trail.used; ++j )
			trace( film.trail.marks[j] );
	}
};
static_assert( offsetof( Packet, caps ) == sizeof( Index ) && sizeof( Packet ) <= 40000 );

inline uint64_t stamp( const Film& f ) {
	if ( !f.revision )
		return 0;
	uint64_t h = f.revision;
	auto add = [&]( uint64_t x ) { h = ( h ^ x ) * 1099511628211ULL; };
	auto number = [&]( float x ) { add( std::bit_cast<uint32_t>( x ) ); };
	add( f.count );
	add( std::bit_cast<uint64_t>( f.guardSeconds ) );
	add( std::bit_cast<uint64_t>( f.deferredSeconds ) );
	add( f.following );
	add( f.trail.used );
	add( f.sum.traceLimits );
	add( std::bit_cast<uint64_t>( f.sum.recoveredMm3 ) );
	for ( unsigned j = 0; j < f.trail.used; ++j ) {
		const auto& s = f.trail.marks[j];
		number( s.first.x );
		number( s.first.y );
		number( s.last.x );
		number( s.last.y );
		number( s.radius );
		number( s.height );
		number( s.fraction );
		number( s.mm3 );
		number( s.drainage );
		add( s.source );
	}
	number( f.loadMps2.x );
	number( f.loadMps2.y );
	add( f.tracking );
	add( std::bit_cast<uint64_t>( f.wait ) );
	add( f.sum.impacts );
	add( f.sum.merges );
	if ( f.sum.pinches )
		add( f.sum.pinches );
	if ( f.sum.reunions )
		add( f.sum.reunions );
	if ( f.sum.sheltered )
		add( f.sum.sheltered );
	add( f.sum.evaporated );
	add( f.sum.overflows );
	add( f.sum.departures );
	for ( unsigned i = 0; i < 3; ++i ) {
		number( f.lastCentreCm[i] );
		number( f.filteredMps[i] );
	}
	auto record = [&]( const Bead& b ) {
		number( b.position.x );
		number( b.position.y );
		number( b.velocity.x );
		number( b.velocity.y );
		number( b.mm3 );
		number( b.stretch.x );
		number( b.stretch.y );
		number( b.pinningMm.x );
		number( b.pinningMm.y );
		add( b.signature );
		add( b.source );
		number( b.age );
		number( b.radiusMm );
		number( b.cosine );
		number( b.impact.ratio );
		number( b.impact.toPeak );
		if ( b.carriedSeconds > 0.f )
			number( b.carriedSeconds );
		if ( b.impact.weber > 0.f || b.carriedSeconds > 0.f ) {
			number( b.impact.weber );
			number( b.impact.incidence.x );
			number( b.impact.incidence.y );
		}
		if ( simd_any( b.trickleMm != 0.f ) ) {
			number( b.trickleMm.x );
			number( b.trickleMm.y );
		}
		if ( simd_any( b.runoutMm != 0.f ) ) {
			number( b.runoutMm.x );
			number( b.runoutMm.y );
		}
		if ( b.satellite )
			add( 1u );
		if ( b.neck.seconds > 0.f ) {
			number( b.neck.offsetMm.x );
			number( b.neck.offsetMm.y );
			number( b.neck.lagDifferenceMm.x );
			number( b.neck.lagDifferenceMm.y );
			number( b.neck.seconds );
			number( b.neck.fraction );
			add( b.neck.outlines );
			add( b.neck.tip );
			add( b.neck.size );
		}
	};
	for ( unsigned i = 0; i < f.count; ++i )
		record( f.beads[i] );
	if ( f.closing.used ) {
		add( f.closing.used );
		for ( unsigned i = 0; i < f.closing.used; ++i ) {
			const auto& past = f.closing.paths[i];
			record( past.bead );
			number( past.delay );
		}
	}
	return h;
}
} // namespace orra::wet_lens
