#pragma once
#ifndef __METAL_VERSION__
#include "Game/Enemies/ApplauseSkin.h"
namespace orra {
#define ROOK_IN const
#else
#define ROOK_IN constant
#endif

// The caller excludes the fixed perch and unsupported charts. Values
// agree with rook::Part in both the receiver and the surface pass.
inline unsigned rookPart( int link, int material ) {
	if ( link == 0 )
		return 0;
	if ( link == 1 || link == 28 )
		return 1;
	if ( link == 2 )
		return material == 57 ? 3 : 2;
	if ( link == 3 )
		return 4;
	if ( link == 4 || link == 26 || link == 27 )
		return 5;
	if ( link == 5 || link == 29 )
		return 2;
	if ( link < 12 )
		return unsigned( ( link == 8 || link == 11 ? 8 : 6 ) + int( link >= 9 ) );
	if ( link < 18 )
		return unsigned( 12 + link % 2 );
	if ( link < 20 )
		return unsigned( 14 + link % 2 );
	if ( link < 24 )
		return unsigned( ( link < 22 ? 17 : 19 ) + 4 * ( link % 2 ) );
	if ( link < 26 )
		return unsigned( 8 + link - 24 );
	if ( link < 32 )
		return unsigned( 6 + link - 30 );
	if ( link < 36 )
		return unsigned( 16 + 2 * ( link - 32 ) );
	const int k = ( link - 40 ) % 20;
	return unsigned( ( k == 16 ? 10 : k >= 10 ? 8 : 6 ) + int( link >= 60 ) );
}

// Send only local damage into the surface pass. Do not darken the
// support, the opposite wing, the eye or the moving oral tissue.
inline float rookWear( PalmVector p, int link, int material, ROOK_IN BodyLoad& load ) {
	const unsigned slot = rookPart( link, material );
	if ( material == 57 && ( slot == 3 || slot == 4 ) ) {
		const float along = ( p.x - ( link == 2 ? 39.f : 31.f ) ) * .037f;
		return load.loss.x * ( along <= 0.f ? 0.f : along >= 1.f ? 1.f : along );
	}
	if ( slot == 10 || slot == 11 )
		return load.loss[slot - 9];
	if ( slot >= 6 && slot <= 9 && material != 57 )
		return .43f * load.impairment[slot % 2];
	if ( slot >= 16 && material == 57 )
		return .67f * load.impairment[2 + int( slot >= 20 )];
	return 0.f;
}

// The primaries in ORK1 are open, double-sided vanes. Keep the coverts
// and the root of the broken shaft while the tip peels away. One clip
// contour serves the camera, shadow and CPU contact queries.
inline float rookRetainedCm( PalmVector p, int link, ROOK_IN Fingers& f ) {
	if ( link != 56 && link != 76 )
		return 1.f;
	const float wear = f.sheet[4 + int( link == 76 )].w;
	if ( wear <= .6f )
		return 1.f;
	const float taper = ( wear - .6f ) * 2.5f;
	const float bevel = p.y * ( link == 56 ? .82f : -.82f );
	const float notch = ( bevel > 0 ? bevel : -bevel ) * .43f;
	return 143.f - 82.f * taper - p.x + bevel - notch;
}

// A draw of the Rook occupies its own 106 V4 records in the existing
// articulated draw slot. The first 30 are affine links in local bone cm.
// Their pivot words plus two pad records and the first two sheet words
// are the 20 quill orientations on each side. No hand shares this draw.
inline V4 rookFan( ROOK_IN Fingers& f, int k ) {
	if ( k < 30 )
		return f.link[k].pivot;
	if ( k >= 38 )
		return f.sheet[k - 38];
	const auto pad = f.pad[( k - 30 ) / 4];
	switch ( ( k - 30 ) & 3 ) {
		case 0:
			return pad.centre;
		case 1:
			return pad.front;
		case 2:
			return pad.side;
		default:
			return pad.up;
	}
}

// Attachment along the ulna for secondaries and the hand for primaries.
// Written in the parent link's own coordinates, +X along its long bone.
inline PalmVector rookSocket( int k ) {
	const bool outer = k >= 10;
	const float t = ( float( k % 10 ) + .45f ) * .1f;
	const float side = outer ? -1.f : 1.f;
	return PalmVector{ ( outer ? 42.f : 50.f ) * t, side * ( outer ? 1.45f : 1.95f ),
					   ( outer ? 1.18f : 2.44f ) - t * ( outer ? 1.44f : 1.07f ) };
}

inline PalmVector rookPoint( PalmVector p, PalmVector n, V4 uv, ROOK_IN Fingers& f, bool direction ) {
	const int bone = int( uv.z );
	if ( uv.w == 0.f )
		return direction ? n : p;
	if ( bone == 30 || bone == 31 ) {
		const int side = bone - 30, link = 6 + 3 * side;
		const auto shoulder = f.link[link].shift.xyz, elbow = f.link[link + 1].shift.xyz;
		const auto wrist = f.link[link + 2].shift.xyz;
		const auto span = ( wrist - shoulder ) * ( 1.f / 80.f );
		const auto chord = ( elbow - .5f * ( shoulder + wrist ) ) * ( 1.f / 32.f );
		const auto lift = f.sheet[4 + side].xyz;
		if ( !direction )
			return shoulder + span * p.x + chord * p.y + lift * p.z;
		const float sign = side ? 1.f : -1.f;
#ifdef __METAL_VERSION__
		return sign *
			   normalize( cross( chord, lift ) * n.x + cross( lift, span ) * n.y + cross( span, chord ) * n.z );
#else
		return sign * simd_normalize( simd_cross( chord, lift ) * n.x + simd_cross( lift, span ) * n.y +
									  simd_cross( span, chord ) * n.z );
#endif
	}
	if ( bone >= 32 && bone <= 35 ) {
		// Digit II and IV abduct around the toe pad before flexion.
		const int side = ( bone - 32 ) / 2;
		const float s = bone % 2 ? 1.f : -1.f;
		const auto q = f.sheet[6 + side];
		auto d = direction ? n : p;
		const float x = q.w * d.x + q.z * d.z;
		const float z = q.w * d.z - q.z * d.x;
		d = PalmVector{ q.y * x - s * q.x * d.y, s * q.x * x + q.y * d.y, z };
		return moveLink( d, f.link[20 + side], direction );
	}
	if ( bone >= 40 ) {
		const int quill = bone - 40, side = quill / 20, k = quill % 20;
		const auto link = f.link[7 + 3 * side + int( k >= 10 )];
		auto site = rookSocket( k );
		if ( side == 0 )
			site.y = -site.y;
		const auto root = moveLink( site, link, false );
		const FingerLink rotation{ rookFan( f, quill ), V4{}, V4{} };
		// A bend through the rachis with a load-dependent twist on the
		// vane. Differentiate in bind cm for both faces of every split.
		const float curve = f.sheet[2][side] * ( .39f + .032f * float( k ) );
		const float twist = f.sheet[2][2 + side] * ( .21f + .039f * float( k ) );
		const float x = p.x * .01f;
		const float fray = k == 16 ? -.021f * f.sheet[4 + side].w : 0.f;
		const float split = fray * x * p.y;
		if ( direction ) {
			n.x -= n.z * ( 2.f * curve * x + twist * p.y * .01f );
			n.x -= n.z * .02f * split * p.y;
			n.y -= n.z * ( twist + 2.f * split ) * x;
#ifdef __METAL_VERSION__
			n = normalize( n );
#else
			n = simd_normalize( n );
#endif
			return moveLink( n, rotation, true );
		}
		p.z += x * ( curve * p.x + ( twist + split ) * p.y );
		return root + moveLink( p, rotation, false );
	}
	// Load is carried by the keratin beyond the nares. A weakening
	// growth line bends only the tip. Pull normals through the same map.
	if ( ( bone == 2 || bone == 3 ) && f.link[bone].shift.w > 0.f ) {
		const float d = p.x - ( bone == 2 ? 45.f : 39.f );
		if ( d > 0.f ) {
			const float g = d * f.link[bone].shift.w;
			const float side = bone == 2 ? -.0023f : .0017f;
			if ( direction ) {
				n.x -= 2.f * g * ( side * n.y - .0041f * n.z );
#ifdef __METAL_VERSION__
				n = normalize( n );
#else
				n = simd_normalize( n );
#endif
			} else {
				p.y += side * g * d;
				p.z -= .0041f * g * d;
			}
		}
	}
	// The expanding breast and working throat share their deforming
	// surfaces with the roots of the contour plumage. Do this before
	// the anatomical link so the bend and normal turn together.
	if ( bone == 0 || bone == 1 || bone == 28 ) {
		const float y = bone == 0 ? f.sheet[3].x : f.sheet[3].z;
		const float z = bone == 0 ? f.sheet[3].y : f.sheet[3].w;
		if ( direction ) {
			n.y /= y;
			n.z /= z;
#ifdef __METAL_VERSION__
			n = normalize( n );
#else
			n = simd_normalize( n );
#endif
		} else {
			p.y *= y;
			p.z *= z;
		}
	}
	return moveLink( direction ? n : p, f.link[bone], direction );
}
#undef ROOK_IN
#ifndef __METAL_VERSION__
}
#endif
