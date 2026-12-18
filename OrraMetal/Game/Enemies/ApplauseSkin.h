#pragma once
#ifndef __METAL_VERSION__
#include "Game/Runtime/Shared.h"
namespace orra {
using PalmVector = V3;
#define PALM_CONSTANT const
#else
using PalmVector = float3;
#define PALM_CONSTANT constant
#endif

// Only the free hands use this palette. Each link holds a unit quaternion
// and a translation in the rest frame of the apparition, before palm travel.
struct FingerLink {
	V4 rotation, shift, pivot; // pivot.w is the local pad radius in cm
};
struct PalmAxes {
	V4 centre, front, side, up;
};
struct Fingers {
	PalmAxes pad[2];
	FingerLink link[30];
	V4 sheet[8];
	// Bits use the receiver's part numbers on both sides of the CPU/Metal boundary.
	unsigned disabled, detached;
};
struct FingerHistory {
	Fingers now, previous;
};
static_assert( sizeof( FingerHistory ) == 3424 );

// Only the hand skin, never the thumb web or an adjacent digit, crosses
// the second joint's half weight. Both draws must cut that same contour.
inline bool carpalBundle( float tag ) {
	return tag == 348.f || tag == 356.f || tag == 357.f || tag == 358.f || tag == 359.f;
}
inline bool sectionCap( V4 uv ) {
	return uv.z == 354.f || uv.z == 355.f;
}
inline float digitDistance( V4 uv, int digit ) {
	if ( digit < 0 || digit >= 10 || uv.w != float( 1 + digit / 5 ) || uv.y != float( 200 + digit ) )
		return -1.f;
	if ( sectionCap( uv ) )
		return uv.z == 355.f ? 1.f : -1.f;
	// A duplicated proximal endpoint closes a crossing skin triangle
	// on the loose side without changing its weight in the original rig.
	return uv.x < 0.f || uv.x >= 1.5f ? 1.f : -1.f;
}
inline float separationDistance( V4 uv, PALM_CONSTANT Fingers& bones ) {
	const bool cap = sectionCap( uv );
	if ( !bones.detached || uv.y < 200.f || uv.y > 209.f )
		return cap ? -1.f : 1.f;
	const int digit = int( uv.y ) - 200;
	const unsigned bit = 1u << ( 1 + digit + 2 * ( digit / 5 ) );
	if ( !( bones.detached & bit ) )
		return cap ? -1.f : 1.f;
	return -digitDistance( uv, digit );
}

// Only #21 uses these otherwise spare components. Gallery owns
// its own palette and never goes through this deformation.
inline float repairComponent( PALM_CONSTANT Fingers& bones, int lane ) {
	const auto h = bones.pad[lane / 6];
	const unsigned word = unsigned( lane % 6 < 3 ? h.centre.w : h.up.w );
	const int i = int( ( word >> ( 8 * ( lane % 3 ) ) ) & 255u );
	return float( i > 127 ? i - 256 : i ) * ( 1.f / 127.f );
}
inline PalmVector repairPoint( PalmVector p, PalmVector normal, V4 uv, PALM_CONSTANT Fingers& bones,
							   bool direction ) {
	const int seam = int( uv.y ) - 200;
	const float weight = uv.z - 344.f;
	if ( seam < 0 || seam > 4 || weight <= 0.f )
		return direction ? normal : p;
	const auto h = bones.pad[0];
	const auto shift = h.front.xyz * ( 1.2f * repairComponent( bones, 2 * seam ) ) +
					   h.side.xyz * ( 1.7f * repairComponent( bones, 2 * seam + 1 ) );
	if ( !direction )
		return p + weight * shift;
	// The author's double-ended quartic has zero slope where the
	// repair enters skin. The shift is transverse so height is invariant.
	const float origin[] = { 59.69932f, 60.36245f, 59.49449f, 54.08818f, 50.87035f };
	const float centre = ( origin[seam] - 90.f ) * 1.54f;
#ifdef __METAL_VERSION__
	const float z = dot( p - h.centre.xyz, h.up.xyz );
	const float root = sqrt( weight );
	const float t = ( z < centre ? -1.f : 1.f ) * sqrt( 1.f - root );
#else
	const float z = simd_dot( p - h.centre.xyz, h.up.xyz );
	const float root = sqrtf( weight );
	const float t = ( z < centre ? -1.f : 1.f ) * sqrtf( 1.f - root );
#endif
	const float slope = -4.f * t * root / ( 7.f * .57485f * 1.54f );
#ifdef __METAL_VERSION__
	return normalize( normal - h.up.xyz * ( slope * dot( shift, normal ) ) );
#else
	return simd_normalize( normal - h.up.xyz * ( slope * simd_dot( shift, normal ) ) );
#endif
}

// Blender exports a rest surface and a compression solve on the same
// mesh. Keep its signed motion in material centimetres. The second normal
// travels with the same patch, including the reflected left hand.
inline PalmVector foldPoint( PalmVector p, PalmVector normal, V4 uv, float encoded, int side,
							 PALM_CONSTANT Fingers& bones, bool direction ) {
	if ( sectionCap( uv ) ) {
		// The two outer rims duplicate a skin ring, including its fold
		// displacement. The inward courses instead carry signed tissue.
		if ( direction || encoded <= 1.f )
			return direction ? normal : p;
		uv.z = encoded;
	}
	if ( uv.z <= 0.f || uv.z == 352.f || uv.z == 353.f )
		return direction ? normal : p;
	const auto h = bones.pad[side];
	if ( uv.z >= 324.f ) {
		if ( uv.z >= 344.f && uv.z <= 345.f )
			return repairPoint( p, normal, uv, bones, direction );
		if ( carpalBundle( uv.z ) ) {
			// Roots belong to the same material as the bed. Only the free
			// portion contracts with that ray. Encoded is a smooth arc weight.
			const int k = 3 * ( int( uv.y ) - 200 );
			const float arch = bones.sheet[7][2 + side];
			const float pull = bones.sheet[k / 4][k % 4];
			const float tendon = uv.z == 356.f ? 1.f : 0.f;
			const float draw = tendon * ( .58f * pull + .26f * arch ) +
							   ( 1.f - tendon ) * ( uv.z == 357.f ? .19f : .39f ) * arch;
			const auto slide = ( .17f * h.front.xyz + .08f * h.side.xyz ) * draw;
			if ( !direction )
				return p + encoded * ( h.up.xyz * draw + slide );
			// Screen-facing shear, maximal in the free middle third.
			const float cone = .27f * encoded * ( 1.f - encoded );
#ifdef __METAL_VERSION__
			return normalize( normal + h.up.xyz * ( cone * dot( normal, slide ) ) );
#else
			return simd_normalize( normal + h.up.xyz * ( cone * simd_dot( normal, slide ) ) );
#endif
		}
		if ( direction )
			return normal;
		if ( uv.z == 336.f ) {
			const float slide = .72f * bones.sheet[4].x + .28f * bones.sheet[3].w;
			return p - slide * ( 1.44f * h.up.xyz + .24f * h.front.xyz );
		}
		return p - bones.sheet[7][2 + side] * ( .43f * h.up.xyz + .18f * h.front.xyz );
	}
	const int k = int( .125f * uv.z + .5f ) - 1;
	// The heel, radial bank and distal pad do not gather together.
	// Read existing solved material channels for this palm only. A
	// raised thumb without a wrapped fist must still close the thumb fan.
	const int ray = side * 15;
	const float arch = bones.sheet[7][2 + side];
	float load;
	if ( k < 32 )
		load = bones.sheet[k / 4][k % 4];
	else if ( k < 34 )
		load = .72f * bones.sheet[( ray + 12 ) / 4][( ray + 12 ) % 4] + .28f * arch;
	else if ( k < 36 )
		load = .23f * arch + .23f * bones.sheet[ray / 4][ray % 4] +
			   .32f * bones.sheet[( ray + 3 ) / 4][( ray + 3 ) % 4] +
			   .22f * bones.sheet[( ray + 6 ) / 4][( ray + 6 ) % 4];
	else {
		// The tether follows the radial pad or index root. The lift at
		// the torn edge follows the annular or little finger instead.
		const int hinge = ray + ( k == 36 ? 12 : k == 37 ? 0 : k == 38 ? 6 : 9 );
		load = .47f * arch + .53f * bones.sheet[hinge / 4][hinge % 4];
	}
	if ( !direction )
		return p + normal * ( 1.54f * ( uv.z - 8.f * float( k + 1 ) ) * load );
	const unsigned packed = unsigned( encoded );
	const float x = float( packed & 2047u ) * ( 2.f / 2047.f ) - 1.f;
	const float y = float( packed >> 11u ) * ( 2.f / 2047.f ) - 1.f;
	const float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
	const float z = 1.f - ax - ay;
	const auto n = h.front.xyz * ( z < 0 ? ( x < 0 ? ay - 1.f : 1.f - ay ) : x ) +
				   h.side.xyz * ( ( side ? 1.f : -1.f ) * ( z < 0 ? ( y < 0 ? ax - 1.f : 1.f - ax ) : y ) ) +
				   h.up.xyz * z;
#ifdef __METAL_VERSION__
	return normalize( normal + load * ( normalize( n ) - normal ) );
#else
	return simd_normalize( normal + load * ( simd_normalize( n ) - normal ) );
#endif
}
inline PalmVector moveLink( PalmVector p, FingerLink bone, bool direction ) {
	const auto q = bone.rotation.xyz;
#ifdef __METAL_VERSION__
	const auto rotation = 2.f * cross( q, cross( q, p ) + bone.rotation.w * p );
#else
	const auto rotation = 2.f * simd_cross( q, simd_cross( q, p ) + bone.rotation.w * p );
#endif
	return p + rotation + ( direction ? PalmVector{} : bone.shift.xyz );
}
inline PalmVector moveDigit( PalmVector p, PALM_CONSTANT Fingers& bones, int digit, float weight,
							 bool direction ) {
	const int first = int( weight );
	const int start = 3 * digit;
	const auto a = first ? moveLink( p, bones.link[start + first - 1], direction ) : p;
	if ( weight == float( first ) || first >= 3 )
		return a;
	// Adjacent rigid links agree at the joint. Interpolate their
	// rotations about that common point, instead of mixing the chord
	// of two posed skin points and collapsing the knuckle on flexion.
	const auto b = bones.link[start + first];
	const float u = weight - float( first );
	const V4 qa = first ? bones.link[start + first - 1].rotation : V4{ 0, 0, 0, 1 };
#ifdef __METAL_VERSION__
	const auto qb = dot( qa, b.rotation ) < 0.f ? -b.rotation : b.rotation;
	const auto q = normalize( qa + u * ( qb - qa ) );
#else
	const auto qb = simd_dot( qa, b.rotation ) < 0.f ? -b.rotation : b.rotation;
	const auto q = simd_normalize( qa + u * ( qb - qa ) );
#endif
	const FingerLink bent{ q, V4{}, V4{} };
	if ( direction )
		return moveLink( p, bent, true );
	const auto r = p - b.pivot.xyz;
	return moveLink( b.pivot.xyz, b, false ) + moveLink( r, bent, true );
}
// uv.x traverses the proximal, middle and terminal links. The web also
// interpolates across the two neighbouring proximal links in uv.y.
inline PalmVector fingerPoint( PalmVector p, V4 uv, PALM_CONSTANT Fingers& bones, bool direction ) {
	if ( uv.x < 0.f )
		uv.x = -uv.x;
	if ( uv.y < 200.f || uv.y > 209.f || uv.x <= 0.f || uv.x > 3.f )
		return p;
	const int digit = int( uv.y ) - 200;
	const auto a = moveDigit( p, bones, digit, uv.x, direction );
	const float w = uv.y - float( 200 + digit );
	if ( w == 0.f || digit == 9 )
		return a;
	return a + ( moveDigit( p, bones, digit + 1, uv.x, direction ) - a ) * w;
}
// A pad thickens over the metacarpals as the neighbouring flexors
// shorten. On contact it spreads across the palm and unloads in depth.
// Derive the inverse-transpose normal from those same material axes.
inline PalmVector palmLoad( PalmVector v, PalmVector rest, int side, BodyLoad load,
							PALM_CONSTANT Fingers& bones, bool normal ) {
	const float depth = side ? load.pressure.y : load.pressure.x;
	const float curl = side ? load.strain.y : load.strain.x;
	const auto h = bones.pad[side];
	const auto d = rest - h.centre.xyz;
	const auto dir = h.front.xyz, across = h.side.xyz, up = h.up.xyz;
#ifdef __METAL_VERSION__
	const float x = dot( d, dir ), y = dot( d, across ), z = dot( d, up );
#else
	const float x = simd_dot( d, dir ), y = simd_dot( d, across ), z = simd_dot( d, up );
#endif
	// The cuff ends where the pad's existing compact falloff is zero.
	// Carry the outer skin farther than the two deeply seated cores,
	// with continuous position and slope through the transition.
	if ( z < -103.f ) {
		const float a = z <= -128.f ? 1.f : ( -z - 103.f ) * .04f;
		const float height = a * a * ( 3.f - 2.f * a );
		const float rx = ( x + 5.f ) / 27.f, ry = y / 36.f;
		const float r = rx * rx + ry * ry, inv = 1.f / ( .28f + r );
		const float give = .16f + .84f * r * inv;
		const auto shift = dir * h.front.w + across * h.side.w;
		if ( !normal )
			return ( height * give ) * shift;
		const auto radial = dir * ( 2.f * rx / 27.f ) + across * ( 2.f * ry / 36.f );
		const auto gradient =
			up * ( -.24f * a * ( 1.f - a ) * give ) + radial * ( .84f * .28f * height * inv * inv );
#ifdef __METAL_VERSION__
		return normalize( v - gradient * ( dot( v, shift ) / ( 1.f + dot( shift, gradient ) ) ) ) - v;
#else
		return simd_normalize( v -
							   gradient * ( simd_dot( v, shift ) / ( 1.f + simd_dot( shift, gradient ) ) ) ) -
			   v;
#endif
	}
	if ( depth + curl <= .000001f )
		return PalmVector{};
	// Tension gathers the pad toward the radial web before the
	// thumb arrives. Keep the open palm's original centre of pressure.
	const float bridge = curl * curl * curl;
	const float centre = bridge * ( side ? -26.f : 26.f );
	const float u = ( x - 14.f ) / 35.f, w = ( y - centre ) / 64.f, t = ( z + 21.f - 9.f * bridge ) / 82.f;
	const float fall = 1.f - u * u - w * w - t * t;
	if ( fall <= 0 )
		return PalmVector{};
	const float ball = fall * fall;
	const float crown = 7.7f * curl + 6.5f * bridge - 4.7f * depth;
	const float width = .131f * depth - .041f * curl;
	const PalmVector warp = dir * crown + across * ( y * width );
	if ( !normal )
		return ball * warp;
	const auto gradient = -4.f * fall * ( dir * ( u / 35.f ) + across * ( w / 64.f ) + up * ( t / 82.f ) );
	const auto stretch = width * ball;
#ifdef __METAL_VERSION__
	const auto a = v - across * ( dot( v, across ) * stretch / ( 1.f + stretch ) );
	const auto b = gradient - across * ( dot( gradient, across ) * stretch / ( 1.f + stretch ) );
	return normalize( a - b * ( dot( warp, a ) / ( 1.f + dot( warp, b ) ) ) ) - v;
#else
	const auto a = v - across * ( simd_dot( v, across ) * stretch / ( 1.f + stretch ) );
	const auto b = gradient - across * ( simd_dot( gradient, across ) * stretch / ( 1.f + stretch ) );
	return simd_normalize( a - b * ( simd_dot( warp, a ) / ( 1.f + simd_dot( warp, b ) ) ) ) - v;
#endif
}

#undef PALM_CONSTANT
#ifndef __METAL_VERSION__
} // namespace orra
#endif
