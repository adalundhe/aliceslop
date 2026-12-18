#pragma once
#ifdef __METAL_VERSION__
namespace wet_lens {
using Pair = float2;
using Direction = float3;
#else
#include "Game/Runtime/Shared.h"
#include "Game/Lighting/Transport.h"
#include "Lighting/Pupil.h"
namespace orra::wet_lens {
using Pair = V2;
using Direction = V3;
#endif

// A bundle of parallel rays inside a spherical water cap. The pupil is
// a disk on the contact plane. Lengths here are in curvature radii.
// Local X points toward the centre of the pupil. Clipping the transverse
// distance |origin x ray| to 1/n removes the region of total reflection.

// A first variation of the sessile surface about a pinned circular base.
// The pressure gradient is tangent to the filter plane. Use r0 (contact
// radius) to scale Bond here, not the radius of the parent sphere.
// The rim is fixed and the angular mean of volume perturbation is zero.
inline float scalarProduct( Direction a, Direction b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline float loadLimit( float cosine ) {
	// First order only. Keep the apex slope small, fade to the spherical
	// solution for an initial lamella or a cap with an overhanging rim.
	const float a = min( 1.f, max( 0.f, ( cosine - .5f ) * 10.f ) );
	const float b = min( 1.f, max( 0.f, ( .997f - cosine ) * 26.f ) );
	return a * b * .50f;
}
inline Pair boundedLoad( Pair accel, float contactMm, float cosine ) {
	const float limit = loadLimit( cosine );
	if ( !( limit > 0.f ) )
		return { 0.f, 0.f };
	const Pair b = accel * ( contactMm * contactMm );
	const float d = b.x * b.x + b.y * b.y;
	return b * ( limit / sqrt( limit * limit + d ) );
}
inline Direction sagNormal( Direction n, Direction w, float ci, float cosine, Pair bond ) {
	if ( !( ci > .02f && n.z >= cosine && cosine > .5f && cosine < .997f ) )
		return n;
	const float k = 1.f / ( 3.f * ( 1.f - cosine * cosine ) );
	const float iz = 1.f / ( 1.f + n.z );
	const float z = ( n.z - cosine ) / ( 1.f + cosine );
	// log(1+z) plus the reciprocal term. Here 0 <= z <= 1/3.
	const float t = z / ( 2.f + z );
	const float t2 = t * t;
	const float G = k * ( 2.f * t * ( 1.f + t2 * ( 1.f / 3.f + t2 * ( .2f + t2 / 7.f ) ) ) + iz * z );
	const float Gz = k * ( 2.f + n.z ) * iz * iz;
	const float d = n.x * bond.x + n.y * bond.y;
	// The ray intersection also moves along w. Just changing the
	// normal at the original intersection gives the wrong sign at
	// oblique incidence on the advancing edge.
	const Direction grad = { bond.x * G, bond.y * G, d * Gz };
	const Direction delta = ( d * G / ci ) * w - grad;
	const Direction out = n + delta - n * scalarProduct( n, delta );
	return out / sqrt( max( 1.e-10f, scalarProduct( out, out ) ) );
}

struct Pencil {
	Direction water;
	float centre, pupil, base, cosine, ior;
	float mid, halfWidth, invY;
	Pair load;
};
inline Pencil pencil( float pupil, float base, float distance, float cosine, float ior, Pair tangent,
					  Pair load = Pair{ 0.f, 0.f } ) {
	const float curvature = sqrt( max( 0.f, 1.f - cosine * cosine ) ) / base;
	const float p = pupil * curvature, r = base * curvature, d = distance * curvature;
	const float x = tangent.x / ior, y = tangent.y / ior;
	const float z = sqrt( max( 0.f, 1.f - x * x - y * y ) );
	const float centre = cosine * x / z;
	const float width = sqrt( 1.f - y * y ) / ( ior * z );
	const bool loaded = ( load.x != 0.f || load.y != 0.f );
	const float lo = max( max( -r, d - p ), loaded ? -r : centre - width );
	const float hi = min( min( r, d + p ), loaded ? r : centre + width );
	return { { x, y, z },			d,	 p, r, cosine, ior, .5f * ( hi + lo ), .5f * max( 0.f, hi - lo ),
			 1.f / ( 1.f - y * y ), load };
}
// Cosine-spaced midpoint quadrature. The X nodes integrate a circle
// exactly. Normalise the transverse weights to integrate a chord exactly.
#ifdef __METAL_VERSION__
constant Pair
#else
inline constexpr Pair
#endif
	along[8] = { { -0.9807852804f, 0.0766117903f }, { -0.8314696123f, 0.2181719203f },
				 { -0.5555702330f, 0.3265173532f }, { -0.1950903220f, 0.3851534790f },
				 { 0.1950903220f, 0.3851534790f },	{ 0.5555702330f, 0.3265173532f },
				 { 0.8314696123f, 0.2181719203f },	{ 0.9807852804f, 0.0766117903f } },
	across[6] = { { -0.9659258263f, 0.1339745962f }, { -0.7071067812f, 0.3660254038f },
				  { -0.2588190451f, 0.5000000000f }, { 0.2588190451f, 0.5000000000f },
				  { 0.7071067812f, 0.3660254038f },	 { 0.9659258263f, 0.1339745962f } };
struct Stripe {
	float x, mid, halfHeight, area;
};
inline Stripe stripe( Pencil b, unsigned i ) {
	const Pair t = along[i];
	const float x = b.mid + b.halfWidth * t.x;
	const float dx = x - b.centre;
	const float h = sqrt( max( 0.f, min( b.base * b.base - x * x, b.pupil * b.pupil - dx * dx ) ) );
	if ( b.load.x != 0.f || b.load.y != 0.f )
		return { x, 0.f, h, t.y * b.halfWidth * h };
	const float offset = x * b.water.z - b.cosine * b.water.x;
	const float centre = b.water.y * ( x * b.water.x + b.cosine * b.water.z ) * b.invY;
	const float span = sqrt( max( 0.f, ( 1.f / ( b.ior * b.ior ) - offset * offset * b.invY ) * b.invY ) );
	const float low = max( -h, centre - span );
	const float high = min( h, centre + span );
	const float hh = .5f * max( 0.f, high - low );
	return { x, .5f * ( low + high ), hh, t.y * b.halfWidth * hh };
}
struct Exit {
	Direction ray;
	float solidAngle;
	float fraction;
};
inline Exit refractAt( Pencil b, Stripe s, unsigned j ) {
	const Pair t = across[j];
	const float y = s.mid + t.x * s.halfHeight;
	const Direction o = { s.x, y, b.cosine };
	const float axis = o.x * b.water.x + o.y * b.water.y + o.z * b.water.z;
	const float ci0 = sqrt( max( 0.f, 1.f + axis * axis - o.x * o.x - o.y * o.y - o.z * o.z ) );
	const Direction hit = o + ( ci0 - axis ) * b.water;
	const bool loaded = b.load.x != 0.f || b.load.y != 0.f;
	const Direction normal = loaded ? sagNormal( hit, b.water, ci0, b.cosine, b.load ) : hit;
	const float ci = loaded ? min( 1.f, max( 0.f, scalarProduct( normal, b.water ) ) ) : ci0;
	const auto out = transport::dielectric( ci, b.ior );
	if ( out.cosT <= 0.f )
		return {};
	const float slope = b.ior * ci - out.cosT;
	const Direction ray = b.ior * b.water - slope * normal;
	const float da = s.area * t.y;
	// The solid-angle Jacobian is sin(theta_t-theta_i)/r times the
	// derivative of that angle with respect to r=sin(theta_i).
	const float omega = da * b.water.z * slope * slope / max( 1.e-10f, ci * out.cosT );
	return { ray, omega, da * ( 1.f - out.reflection ) / ( 3.14159265359f * b.pupil * b.pupil ) };
}

// A clear ray may leave the filter outside the contact disk, then enter
// the raised portion of the bead. Rotate local +x toward the chief ray.
// All lengths are in curvature radii, sphere centred on the origin,
// substrate at z=cos(theta). The air path exists only above that plane.

// Ray bundle through an elongated contact. Local X follows the liquid
// and local Y runs across it. Scale lengths by the parent sphere radius.
// Integrate on the physical glass, so extension along X never stretches
// the pupil or the camera image.
struct Stream {
	WetFoot foot;
	Direction water;
	Pair centre, load;
	float p, r, c, ior, mid, halfWidth;
};
inline Stream stream( WetFoot f, Pair offset, Pair view, Pair load, float aperture, float radius, float cosine,
					  float ior ) {
	const float r = sqrt( max( 0.f, 1.f - cosine * cosine ) );
	const float curvature = r / radius;
	const float p = aperture * curvature;
	const Pair delta = offset * curvature;
	const Pair xy = view / ior;
	const float lo = max( -r / f.stretch, delta.y - p );
	const float hi = min( r / f.stretch, delta.y + p );
	return { f,
			 { xy.x, xy.y, sqrt( max( 0.f, 1.f - xy.x * xy.x - xy.y * xy.y ) ) },
			 delta,
			 load,
			 p,
			 r,
			 cosine,
			 ior,
			 .5f * ( lo + hi ),
			 .5f * max( 0.f, hi - lo ) };
}
inline Stripe chord( Stream b, Pair t ) {
	const auto f = b.foot;
	const float y = b.mid + b.halfWidth * t.x;
	const float dy = y - b.centre.y;
	const float v = f.stretch * y;
	const float x = f.bow * ( v * v / b.r - f.mean * b.r );
	const float wx = f.stretch * sqrt( max( 0.f, b.r * b.r - v * v ) );
	const float px = sqrt( max( 0.f, b.p * b.p - dy * dy ) );
	const float lo = max( x - wx, b.centre.x - px );
	const float hi = min( x + wx, b.centre.x + px );
	const float hh = .5f * max( 0.f, hi - lo );
	return { y, .5f * ( lo + hi ), hh, t.y * b.halfWidth * hh };
}
inline Stripe acrossFlow( Stream b, unsigned i ) {
	return chord( b, along[i] );
}

// A clipped chord can change endpoints inside one of the broad
// directional panels. Refine the covered fraction separately from
// bending the rays. Full coverage and dry chords need no refinement.
#ifdef __METAL_VERSION__
constant Pair
#else
inline constexpr Pair
#endif
	glassNodes[16] = {
		{ 0.9987954562f, 0.0048172077f }, { 0.9891765100f, 0.0144052306f }, { 0.9700312532f, 0.0238545234f },
		{ 0.9415440652f, 0.0330740840f }, { 0.9039892931f, 0.0419751231f }, { 0.8577286100f, 0.0504719189f },
		{ 0.8032075315f, 0.0584826425f }, { 0.7409511254f, 0.0659301462f }, { 0.6715589548f, 0.0727427066f },
		{ 0.5956993045f, 0.0788547150f }, { 0.5141027442f, 0.0842073094f }, { 0.4275550934f, 0.0887489413f },
		{ 0.3368898534f, 0.0924358724f }, { 0.2429801799f, 0.0952325956f }, { 0.1467304745f, 0.0971121768f },
		{ 0.0490676743f, 0.0980565146f } };
inline float projectedFilm( Stream b, float sampleArea ) {
	const auto f = b.foot;
	const float L = f.stretch;
	const float v = L * b.centre.y;
	const float u = ( b.centre.x - f.bow * ( v * v / b.r - f.mean * b.r ) ) / L;
	// Bound the change in the inverse map over the pupil. The
	// diagonal part has norm L and the shear adds at most
	// |K| times the maximum transverse sum divided by r.
	const float reach = b.p * ( L + f.bow * ( 2.f * max( v, -v ) + b.p * L ) / b.r );
	const float distance2 = u * u + v * v;
	const float inside = b.r - reach;
	if ( inside > 0.f && distance2 <= inside * inside )
		return 1.f;
	if ( distance2 >= ( b.r + reach ) * ( b.r + reach ) )
		return 0.f;
	const float limit = min( 1.f, b.r * b.r / ( b.p * b.p ) );
	if ( sampleArea <= 0.f )
		return 0.f;
	const float span = b.p - radialBound( f ) * b.r;
	if ( span > 0.f && b.centre.x * b.centre.x + b.centre.y * b.centre.y <= span * span )
		return limit;
	float integral = 0.f;
	for ( unsigned i = 0u; i < 16u; ++i ) {
		const Pair t = glassNodes[i];
		integral += chord( b, t ).area + chord( b, Pair{ -t.x, t.y } ).area;
	}
	return min( limit, integral * 2.f / ( 3.14159265359f * b.p * b.p ) );
}

inline Direction streamHit( Stream b, float x, float y ) {
	const WetFoot f = b.foot;
	const float v = f.stretch * y;
	const float u = ( x - f.bow * ( v * v / b.r - f.mean * b.r ) ) / f.stretch;
	const Direction o = { u, v, b.c };
	const float vRay = f.stretch * b.water.y;
	const float uRay = b.water.x / f.stretch - 2.f * f.bow * v * b.water.y / b.r;
	const Direction d = { uRay, vRay, b.water.z };
	const float bend = f.bow * b.water.y * vRay / b.r;
	const float alongRay = scalarProduct( o, d );
	const float k = scalarProduct( d, d );
	const float rise = max( 0.f, b.r * b.r - u * u - v * v );
	float t = rise / max( 1.e-8f, alongRay + sqrt( alongRay * alongRay + k * rise ) );
	// The curved shift makes the sphere equation quartic. Start with
	// the tangent map, then correct the height along the actual ray.
	for ( unsigned j = 0u; j < 4u; ++j ) {
		Direction h = o + t * d;
		h.x -= bend * t * t;
		const float derivative = scalarProduct( h, d ) - 2.f * h.x * bend * t;
		t = max( 0.f, t - .5f * ( scalarProduct( h, h ) - 1.f ) / max( 1.e-6f, derivative ) );
	}
	Direction h = o + t * d;
	h.x -= bend * t * t;
	return h;
}
inline Exit throughFlow( Stream b, Stripe span, unsigned j ) {
	const Pair t = across[j];
	const float x = span.mid + t.x * span.halfHeight;
	const WetFoot f = b.foot;
	const Direction h = streamHit( b, x, span.x );
	const float mixTerm = -2.f * f.bow * h.y / b.r;
	const Direction d = { b.water.x / f.stretch + mixTerm * b.water.y, b.water.y * f.stretch, b.water.z };
	const Direction n = sagNormal( h, d, scalarProduct( h, d ), b.c, b.load );
	const Direction m = { n.x / f.stretch, n.y * f.stretch + mixTerm * n.x, n.z };
	const float m2 = max( 1.e-9f, scalarProduct( m, m ) );
	const Direction normal = m / sqrt( m2 );
	const float ci = min( 1.f, max( 0.f, scalarProduct( normal, b.water ) ) );
	const auto optical = transport::dielectric( ci, b.ior );
	if ( optical.cosT <= 0.f )
		return {};
	const float slope = b.ior * ci - optical.cosT;
	const Direction ray = b.ior * b.water - slope * normal;
	const float area = t.y * span.area;
	const float curvature =
		( 1.f - 2.f * f.bow * h.x * ( 1.f - h.y * h.y ) / ( f.stretch * b.r ) ) / ( m2 * m2 );
	const float omega = area * curvature * b.water.z * slope * slope / max( 1.e-10f, ci * optical.cosT );
	const float admitted = area * ( 1.f - optical.reflection ) / ( 3.14159265359f * b.p * b.p );
	return { ray, omega, admitted };
}

struct Crown {
	float s, z, cosine, base, pupil, x, y, lo, hi, ior;
};
inline Crown crown( float pupil, float base, Pair localCentre, float cosine, float ior, float s, float z ) {
	if ( !( cosine < s && z > 0.f && base > 0.f && pupil > 0.f && ior > 1.f ) )
		return {};
	const float r = sqrt( max( 0.f, 1.f - cosine * cosine ) );
	const float scale = r / base;
	const float p = pupil * scale;
	const float x = localCentre.x * scale, y = localCentre.y * scale;
	// Transverse separation from a ray to the sphere centre is
	// (z*x - cosine*s)^2 + y^2. Require a forward first intersection.
	const float lo = max( x - p, ( cosine * s - 1.f ) / z );
	float hi = min( x + p, ( cosine * s + 1.f ) / z );
	if ( s > 0.f )
		hi = min( hi, -cosine * z / s );
	if ( !( hi > lo && y - p < 1.f && y + p > -1.f ) )
		return {};
	return { s, z, cosine, r, p, x, y, lo, hi, ior };
}
struct Crescent {
	float x, mid, halfHeight, area;
};
// Split at both ends of the contact chord. Integrate each side of the
// uncovered pupil separately so no air-side ray is also counted as a
// ray admitted through the wet interface.
inline Crescent crescent( Crown c, unsigned panel, unsigned node, bool upper ) {
	const float lo = panel == 0 ? c.lo : max( c.lo, panel == 1 ? -c.base : c.base );
	const float hi = panel == 2 ? c.hi : min( c.hi, panel == 0 ? -c.base : c.base );
	if ( !( hi > lo ) )
		return {};
	const auto nx = along[node];
	const float halfX = .5f * ( hi - lo );
	const float x = .5f * ( hi + lo ) + halfX * nx.x;
	const float h = x * c.z - c.cosine * c.s;
	const float radius = sqrt( max( 0.f, 1.f - h * h ) );
	const float gate = sqrt( max( 0.f, c.pupil * c.pupil - ( x - c.x ) * ( x - c.x ) ) );
	const float throat = sqrt( max( 0.f, c.base * c.base - x * x ) );
	float left = max( -radius, c.y - gate );
	float right = min( radius, c.y + gate );
	if ( upper )
		left = max( throat, left );
	else
		right = min( -throat, right );
	if ( !( right > left ) )
		return {};
	const float halfY = .5f * ( right - left );
	return { x, .5f * ( right + left ), halfY, nx.y * halfX * halfY };
}
struct Exterior {
	Exit through, reflected;
	float covered;
};
inline Exterior acrossCrown( Crown c, Crescent a, Pair ny ) {
	const float y = a.mid + ny.x * a.halfHeight;
	const float dot = c.s * a.x + c.z * c.cosine;
	const float q = a.x * c.z - c.cosine * c.s;
	const float ci = sqrt( max( 0.f, 1.f - q * q - y * y ) );
	const float eta = 1.f / c.ior;
	const auto f = transport::dielectric( ci, eta );
	const float da = a.area * ny.y;
	const float cover = da / ( 3.14159265359f * c.pupil * c.pupil );
	const float disk = da * c.z;
	const Direction d = { c.s, 0.f, c.z };
	const Direction o = { a.x, y, c.cosine };
	const Direction n = o - ( dot + ci ) * d;
	const Direction bounce = d + 2.f * ci * n;
	const float slope = f.cosT - eta * ci;
	const Direction water = d * eta - slope * n;
	const Direction end = n + ( 2.f * f.cosT ) * water;
	const Direction outRay = c.ior * water - ( c.ior * slope ) * end;
	// For deflection D=2(i-t), dOmega/dA=sin(D)*dD/db/b, b=sin(i).
	// The mirror branch maps a disk to 4 dA on the unit sphere.
	const float cosineHalf = ci * f.cosT + eta * ( 1.f - ci * ci );
	const float jacobian = 4.f * slope * slope * cosineHalf / max( 1.e-8f, ci * f.cosT );
	const float transmitted = 1.f - f.reflection;
	return { { outRay, disk * jacobian, end.z > c.cosine ? cover * transmitted * transmitted : 0.f },
			 { bounce, disk * 4.f, cover * f.reflection },
			 cover };
}
#ifdef __METAL_VERSION__
constant Pair
#else
inline constexpr Pair
#endif
	crossCrown[3] = {
		{ -.77459666924f, .55555555556f }, { 0.f, .88888888889f }, { .77459666924f, .55555555556f } };

inline float intercepted( Crown c, float baseFraction, float estimate ) {
	if ( !( c.hi > c.lo ) || !( estimate > 0.f ) )
		return 0.f;
	const float cap = 1.f - baseFraction;
	float area = estimate;
	if ( c.s < 1.e-6f ) {
		area = overlap( c.pupil, 1.f, sqrt( c.x * c.x + c.y * c.y ) ).fraction - baseFraction;
	} else {
		const float off = c.x - c.cosine * c.s / c.z;
		const float projected = c.x * c.z - c.cosine * c.s;
		if ( sqrt( off * off + c.y * c.y ) + 1.f / c.z <= c.pupil ) {
			// When the whole silhouette fits in the pupil, subtract the
			// portion clipped by the contact plane from the ellipse.
			const float pi = 3.14159265359f;
			if ( c.cosine <= -c.s )
				area = ( 1.f / c.z - c.base * c.base ) / ( c.pupil * c.pupil );
			else {
				const float t = c.cosine / c.s;
				const float h = sqrt( max( 0.f, 1.f - t * t ) );
				area =
					( segment( 1.f, t, h ) / c.z - segment( c.base, t * c.z, h ) ) / ( pi * c.pupil * c.pupil );
			}
		} else if ( sqrt( projected * projected + c.y * c.y ) + c.pupil <= 1.f &&
					( c.x + c.pupil ) * c.s + c.z * c.cosine <= 0.f ) {
			area = cap;
		}
	}
	return max( 0.f, min( cap, area ) );
}

} // namespace wet_lens
