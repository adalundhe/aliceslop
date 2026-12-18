#pragma once
#ifndef __METAL_VERSION__
#include "Game/Enemies/ApplauseSkin.h"
#endif
#ifdef __METAL_VERSION__
#define GALLERY_IN constant
#define GAL_SQRT sqrt
#define GAL_COS cos
#define GAL_SIN sin
#else
namespace orra {
#define GALLERY_IN const
#define GAL_SQRT sqrtf
#define GAL_COS cosf
#define GAL_SIN sinf
#endif

// OSS1's spare fourth coordinate carries one of these values after validation.
// The entire bracelet is a closed island. No limb is cut at an open seam.
enum GallerySite {
	GalleryLittle,
	GalleryRing,
	GalleryMiddle,
	GalleryIndex,
	GalleryThumb,
	GalleryPalm,
	GalleryWrist,
	GalleryBracelet,
	GalleryForearm,
	GalleryUpper,
	GalleryGlove,
	GallerySupport,
	GalleryBoot,
	GallerySole,
	GalleryShin,
	GalleryBodice,
	GalleryTrain,
	GalleryFace,
	GalleryHair,
	GalleryChest,
	GalleryPearls,
	GallerySleeveLeft,
	GallerySleeveRight,
	GalleryStocking,
	GalleryCount
};

struct GalleryLocks {
	V4 point[13][9];
	FingerLink silver[2];
};
struct GalleryHistory {
	GalleryLocks now, previous;
};
static_assert( sizeof( GalleryHistory ) == 3936 );

inline float fallRamp( float first, float last, float t ) {
	const float x = ( t - first ) / ( last - first );
	return x <= 0 ? 0 : x >= 1 ? 1 : x * x * ( 3.f - 2.f * x );
}
inline float fallDot( PalmVector a, PalmVector b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline PalmVector fallUnit( PalmVector a, PalmVector axis ) {
	const float d = fallDot( a, a );
	return d > 1.e-10f ? a / GAL_SQRT( d ) : axis;
}
inline PalmVector fallSide( PalmVector u, PalmVector v ) {
	return PalmVector{ u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x };
}
inline PalmVector fallAxis( float packed ) {
	const unsigned a = unsigned( packed );
	return PalmVector{ float( a & 255u ) - 127.5f, float( ( a >> 8u ) & 255u ) - 127.5f,
					   float( ( a >> 16u ) & 255u ) - 127.5f } /
		   127.5f;
}
// The packed axes travel along the rod. Never derive a new ribbon
// orientation from a fixed world axis when a strand turns vertical.
inline PalmVector wetLock( PalmVector p, V4 uv, GALLERY_IN GalleryLocks& locks, bool normal ) {
	const int g = int( uv.y ) - 1000;
	const float x = 8.f * uv.z;
	const int k = x >= 8.f ? 7 : int( x );
	const float u = x - float( k );
	const V4 a = locks.point[g][k], b = locks.point[g][k + 1];
	const PalmVector c = a.xyz + u * ( b.xyz - a.xyz );
	const PalmVector inDir = a.xyz - locks.point[g][k > 0 ? k - 1 : 0].xyz;
	const PalmVector outDir = locks.point[g][k < 7 ? k + 2 : 8].xyz - b.xyz;
	const PalmVector tangent =
		fallUnit( ( b.xyz - a.xyz ) + ( 1.f - u ) * inDir + u * outDir, PalmVector{ 0, 0, -1 } );
	const PalmVector frame = ( 1.f - u ) * fallAxis( a.w ) + u * fallAxis( b.w );
	const PalmVector y = fallUnit( fallSide( tangent, frame ), PalmVector{ 0, 1, 0 } );
	const PalmVector left = fallUnit( fallSide( y, tangent ), PalmVector{ 1, 0, 0 } );
	// Pressure spreads the cross section along the floor. A smooth support
	// transform shortens the underside, retaining a full upper silhouette.
	const float height = c.z;
	const float breadth = 1.f + .27f * ( 1.f - fallRamp( 1.f, 5.f, height ) );
	const float thin = height / GAL_SQRT( height * height + 29.f );
	PalmVector v = left * p.x + y * p.y;
	if ( normal ) {
		v += tangent * p.z;
		v = PalmVector{ v.x / breadth, v.y / breadth, v.z / ( .04f + .96f * thin ) };
		return fallUnit( v, y );
	}
	v.x *= breadth;
	v.y *= breadth;
	if ( v.z < 0 )
		v.z *= height / ( height - v.z + .0001f );
	else
		v.z *= .17f + .83f * thin;
	return c + v;
}

inline PalmVector galleryAxial( PalmVector p, PalmVector centre, float angle, int axis, bool direction ) {
	const float c = GAL_COS( angle ), s = GAL_SIN( angle );
	if ( !direction )
		p -= centre;
	if ( axis == 0 )
		p = PalmVector{ p.x, c * p.y - s * p.z, s * p.y + c * p.z };
	else if ( axis == 1 )
		p = PalmVector{ c * p.x - s * p.z, p.y, s * p.x + c * p.z };
	else
		p = PalmVector{ c * p.x - s * p.y, s * p.x + c * p.y, p.z };
	if ( !direction )
		p += centre;
	return p;
}
// Complete the grip within each articulated chain. Flexion through
// the web fades to zero before a neighbouring finger can separate.
inline PalmVector galleryGrip( PalmVector p, V4 uv, GALLERY_IN Fingers& bones, bool direction ) {
	const int side = int( uv.x ) >= 11 ? 1 : 0;
	const float hand = side ? -1.f : 1.f;
	const int d = int( uv.y ) / 100 - 2;
	const float travel = 4.f * ( uv.y - float( int( uv.y ) ) );
	const float closed = bones.link[side ? 14 : 10].pivot.w;
	const float sweep = bones.link[side ? 13 : 9].pivot.w;
	const float taking = bones.link[side ? 13 : 9].shift.w;
	const float x = d == 0 ? -6.45f : d == 1 ? -2.27f : d == 2 ? 3.66f : d == 3 ? 8.02f : 10.61f;
	const float z = d == 0 ? 202.3f : d == 1 ? 201.8f : d == 2 ? 201.2f : d == 3 ? 202.21f : 217.1f;
	const float spread = d == 0 ? -.181f : d == 1 ? -.05f : d == 2 ? .037f : d == 3 ? .104f : .32f;
	const float amount = d == 0 ? 1.19f : d == 1 ? .97f : d == 2 ? .41f : d == 3 ? .67f : .49f;
	const PalmVector centre{ x, hand * 33.5f, z };
	const float crease = fallRamp( .084f, .4f, travel );
	// At an arrest the affected tendon loses excursion. The neighbours
	// continue to close. The web and a weight-bearing finger remain seated.
	const float release = side ? bones.sheet[d].x : 0.f;
	const float bend = closed * amount * ( 1.f - .78f * release ) + .19f * release;
	const float check = ( .033f + .115f * taking ) * ( d == 0 || d == 3 ? 1.f : .36f );
	if ( d != 4 )
		p = galleryAxial( p, centre - PalmVector{ 0, 0, 4.52f },
						  -hand * .54f * bend * fallRamp( .58f, .88f, travel ), 0, direction );
	p = galleryAxial( p, centre, -hand * crease * bend, 0, direction );
	p = galleryAxial( p, centre + PalmVector{ 0, 0, 6.64f }, hand * check * crease, 0, direction );
	p = galleryAxial( p, centre + PalmVector{ 0, 0, 4.63f },
					  spread * ( .51f + 1.62f * sweep - .19f * taking ) * fallRamp( 0.f, .36f, travel ), 1,
					  direction );
	return p;
}

// Two-sided skin attachment. The child's pivot is the common point
// on an anatomical seam. Interpolate the rotation there to retain
// volume through the extreme inversion. Textile edges also blend
// between displaced anchors. All distances use local centimetres.
inline PalmVector galleryPoint( PalmVector p, V4 uv, GALLERY_IN Fingers& bones, GALLERY_IN GalleryLocks& locks,
								bool direction ) {
	if ( uv.y >= 1000.f )
		return wetLock( p, uv, locks, direction );
	const int i = int( uv.x ), j = int( uv.y ) % 100;
	const float weight = 4.f * ( uv.y - float( int( uv.y ) ) );
	if ( uv.y >= 920.f ) {
		p = galleryAxial( p, PalmVector{ 20, -23, 0 }, -weight * bones.link[20].pivot.w, 1, direction );
	} else if ( uv.y >= 906.f ) {
		if ( !direction ) {
			p.z -= bones.link[5].shift.w * weight;
			p.x -= .41f * bones.link[5].shift.w * weight;
		}
	} else if ( uv.y >= 706.f ) {
		if ( !direction ) {
			const float nearSide = p.y > 0 ? .7f : 1.f;
			const float blink = weight * nearSide * bones.link[6].pivot.w;
			p.z += ( uv.y < 800.f ? -1.36f : .67f ) * blink;
			p.x += .48f * blink;
		}
	} else if ( uv.y >= 200.f ) {
		p = galleryGrip( p, uv, bones, direction );
	} else if ( uv.y == 106.f ) {
		const PalmVector pivot =
			uv.z > .5f ? PalmVector{ 13.754f, 5.994f, 463.7317f } : PalmVector{ 13.632f, -5.998f, 463.775f };
		p = galleryAxial( p, pivot, bones.link[6].shift.w * ( uv.z > .5f ? 1.f : .41f ), 2, direction );
	}
	if ( uv.w == float( GalleryBracelet ) && ( bones.detached & ( 1u << GalleryBracelet ) ) ) {
		// Split arcs retain their bind chart and normal in both projections.
		const auto shard = locks.silver[uv.z > .5f ? 1 : 0];
		if ( shard.pivot.w <= 0.f )
			return direction ? p : PalmVector{};
		if ( !direction )
			p = shard.pivot.xyz + ( p - shard.pivot.xyz ) * shard.pivot.w;
		return moveLink( p, shard, direction );
	}
	const auto a = bones.link[i];
	if ( i == j || uv.z <= 0.f )
		return moveLink( p, a, direction );
	const auto b = bones.link[j];
	if ( uv.z >= 1.f )
		return moveLink( p, b, direction );
	const auto qa = a.rotation;
#ifdef __METAL_VERSION__
	const auto qb = dot( qa, b.rotation ) < 0.f ? -b.rotation : b.rotation;
	const auto rotation = normalize( qa + ( qb - qa ) * uv.z );
#else
	const auto qb = simd_dot( qa, b.rotation ) < 0.f ? -b.rotation : b.rotation;
	const auto rotation = simd_normalize( qa + ( qb - qa ) * uv.z );
#endif
	const FingerLink q{ rotation, V4{}, V4{} };
	if ( direction )
		return moveLink( p, q, true );
	const PalmVector pivot = b.pivot.xyz;
	const auto from = moveLink( pivot, a, false );
	const auto to = moveLink( pivot, b, false );
	return from + ( to - from ) * uv.z + moveLink( p - pivot, q, true );
}
#undef GALLERY_IN
#undef GAL_SQRT
#undef GAL_COS
#undef GAL_SIN
#ifndef __METAL_VERSION__
}
#endif
