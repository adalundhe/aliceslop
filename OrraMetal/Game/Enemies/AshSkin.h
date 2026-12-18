#pragma once
#ifndef __METAL_VERSION__
#include "Game/Enemies/AshSites.h"
#include "Game/Enemies/ApplauseSkin.h"
#include <cmath>
namespace orra {
#define ASH_CONST const
#define ASH_REF
#define ASH_SIN sinf
#define ASH_COS cosf
#define ASH_CROSS simd_cross
#define ASH_UNIT simd_normalize
#else
#define ASH_CONST constant
#define ASH_REF thread
#define ASH_SIN sin
#define ASH_COS cos
#define ASH_CROSS cross
#define ASH_UNIT normalize
#endif

// Each side has a narrow core and an outer fringe. These are anatomical
// identities. Exchanging the two altitudes does not exchange injuries.
enum AshRegion { AshThorax, AshFace, AshLeft, AshRight, AshAbdomen, AshRegions };
inline bool ashUpper( int j ) {
	return j == 1 || j == 4 || j == 7 || j == 8 || j == 9 || j == 12 || j == 13 || j == 15 || j == 19 ||
		   j == 21 || j == 22 || j == 23 || j == 25 || j == 27;
}
inline int ashGroup( int team ) {
	const bool fringe = team == 2 || team == 8 || team == 12 || team == 18 || team == 21 || team == 23 ||
						team == 25 || team == 27 || team == 28;
	return ( ashUpper( team ) ? 1 : 0 ) + ( fringe ? 2 : 0 );
}
inline int ashRegion( int part, float marker ) {
	return part == 1   ? AshFace
		   : part == 2 ? ( marker < 0.f ? AshLeft : AshRight )
		   : part == 4 ? AshAbdomen
					   : AshThorax;
}
inline int ashSite( int animal, int part, float marker ) {
	return ashGroup( animal / 6 ) * AshRegions + ashRegion( part, marker );
}

// Sheet 2..5 carry (animal, organ, inhibition, signed wing loss).
// Sheet 6 carries local wind and water. Sheet 7 stores structural wear.
inline V4 ashFault( int team, ASH_CONST Fingers& f ) {
	return f.sheet[2 + ashGroup( team )];
}
inline float ashInjury( V4 uv, float marker, ASH_CONST Fingers& f ) {
	const V4 fault = ashFault( int( uv.z ) / 6, f );
	if ( fault.x != uv.z || uv.w == 3.f || int( fault.y ) != ashRegion( int( uv.w ), marker ) )
		return 0.f;
	return f.sheet[7][ashGroup( int( uv.z ) / 6 )];
}
// Clip membrane, veins and marginal bristles against the same damaged
// contour in both projections. Their parameterizations are different.
inline float ashRetained( AshV p, V4 uv, float marker, ASH_CONST Fingers& f ) {
	if ( uv.w != 2.f )
		return 1.f;
	const float loss = ashInjury( uv, marker, f );
	if ( loss <= 0.f )
		return 1.f;
	const float span = marker * p.y - 1.63f;
	const float split = .41f * ASH_SIN( p.x * 5.73f + uv.z ) + .25f * ASH_COS( p.x * 9.17f );
	return 9.f - span - loss * ( 5.15f + split - .41f * p.x );
}

// Every animal has six limbs and two separate hinges. C.w is a signed
// link identifier, not light. The thin foil, costal edge and cross-veins
// receive identical twist in both projections.
inline AshV ashRoll( AshV p, float a ) {
	float c = ASH_COS( a ), s = ASH_SIN( a );
	return { p.x, p.y * c - p.z * s, p.z * c + p.y * s };
}
inline AshV ashPitch( AshV p, float a ) {
	float c = ASH_COS( a ), s = ASH_SIN( a );
	return { p.x * c + p.z * s, p.y, p.z * c - p.x * s };
}
inline AshV ashYaw( AshV p, float a ) {
	float c = ASH_COS( a ), s = ASH_SIN( a );
	return { p.x * c - p.y * s, p.y * c + p.x * s, p.z };
}
inline AshV ashTurn( AshV p, V4 q ) {
	return p + 2.f * ASH_CROSS( q.xyz, ASH_CROSS( q.xyz, p ) + q.w * p );
}
inline float ashScale( int team, int slot ) {
	// Enlarged adult lengths vary continuously within each fixed cohort.
	if ( slot == 0 ) {
		if ( team < 3 )
			return team == 0 ? 2.14f : team == 1 ? 1.95f : 1.786f;
		return .924f + .047f * float( ( team * 11 + 2 ) % 9 ) + .127f * float( team % 3 );
	}
	return .357f + .0294f * float( ( team * 17 + slot * 11 + slot * team ) % 13 );
}
inline AshV ashSlide( int team, int slot, ASH_CONST Fingers& f ) {
	if ( slot == 0 )
		return {};
	const float u = f.sheet[0].x, launch = f.link[team].pivot.z;
	const float seed = float( team * 6 + slot );
	// Slow recirculation continues beneath the fast wing motor. Every
	// phase wraps at the same eight-second boundary without a visible reset.
	const float a = u * float( 3 + ( ( team + slot * 2 ) % 9 ) ) + 2.39996f * seed;
	const float b = u * float( 5 + ( ( team * 3 + slot * 7 ) % 8 ) ) + 1.68539f * seed;
	const float r = 14.7f + 2.15f * float( slot ) + 5.48f * ASH_COS( b ) + 9.f * f.sheet[0].w;
	const float bank = f.link[team].pivot.x;
	const float lateral = ASH_SIN( a ) * r;
	const float trail = ( slot % 2 == 0 ? -1.f : 1.f ) * ( 9.6f + 3.47f * float( slot ) ) +
						7.9f * ASH_COS( a ) - launch * float( slot ) * 8.87f;
	float high = ASH_SIN( b ) * ( 12.37f + 1.17f * float( slot ) ) + .32f * bank * lateral;
	// Keep each follower clear, even when the leader is already
	// banking away from a lower player. Smooth at the join.
	const float need = 11.2f * ashScale( team, slot ) * f.sheet[0].z + 14.f - f.link[team].shift.z - high;
	if ( need > 0.f )
		high += need * need / ( need + 14.f );
	// Trailing flies cannot race past the locked head during the bite.
	return ashYaw( AshV{ trail, lateral, high }, f.sheet[0].y );
}
inline AshV ashPoint( AshV p, V4 uv, float marker, ASH_CONST Fingers& f, bool shade, ASH_REF AshV& normal ) {
	const int id = int( uv.z ), team = id / 6, slot = id - team * 6;
	const int part = int( uv.w );
	const float side = marker < 0.f ? -1.f : 1.f;
	const float beat = f.link[team].shift.w + slot * 2.51327f + float( ( slot * team ) % 7 ) * .336f +
					   f.sheet[0].x * float( ( slot * 3 + team * slot ) % 11 );
	const float slip = slot ? .263f * ( f.sheet[1].x - f.sheet[1].y ) : 0.f;
	const float bank = f.link[team].pivot.x + slip;
	const V4 fault = ashFault( team, f );
	const float local = fault.x == uv.z ? fault.z : 0.f;
	const int organ = int( fault.y );
	const float wet = f.sheet[6].w;
	const float motor = f.link[team].pivot.y * ( 1.f - ( organ == AshThorax ? .79f : .18f ) * local );
	const float rush = f.link[team].pivot.z;
	const float brake = f.link[team].pivot.w;
	const float tide = f.sheet[0].x;
	const float seed = 1.731f * float( id );
	const float bob = ASH_SIN( tide * float( 5 + id % 9 ) + seed );
	const float twitch = ASH_SIN( tide * float( 13 + ( team + slot ) % 17 ) + seed );
	const float amount = ashScale( team, slot ) * f.sheet[0].z;
	if ( part == 2 ) {
		// A damped elastic trailing edge. Rotation about the span is followed
		// by bank-dependent sweep. The derivative of both the chord twist
		// and tip bend contributes to the inverse-transpose surface normal.
		const AshV base = ashHinge( side );
		AshV q = p - base;
		const float t = q.y * side * ( 1.f / 8.54f );
		// The surviving sector leads the stroke on the torn side.
		// The opposite wing reduces its stroke to arrest the roll.
		const float trim = fault.x == uv.z ? side * fault.w : 0.f;
		const float lock = trim > 0.f ? trim * trim : 0.f;
		const float a = beat + .087f * bank * side + .264f * trim;
		const float climb = ASH_SIN( a );
		const float reverse = ASH_COS( a );
		const float slope = .318f * reverse - .124f * climb;
		const float twist = .144f - .613f * reverse + .082f * brake + t * slope;
		const float sag =
			( -.39f * reverse + .172f * climb ) * ( .74f + .46f * motor ) - .36f * wet - .66f * lock;
		q = ashPitch( q, twist );
		if ( shade ) {
			normal = ashPitch( normal, twist );
			normal.y -= side * ( 1.f / 8.54f ) *
						( normal.x * slope * q.z + normal.z * ( 2.f * t * sag - slope * q.x ) );
		}
		q.z += t * t * sag;
		const float stroke =
			side * ( .28f + .15f * brake +
					 climb * ( .632f + .181f * motor + .19f * trim ) * ( 1.f - .81f * lock - .084f * wet ) +
					 .051f * twitch ) +
			bank * .178f;
		const float sweep = side * ( .279f + .21f * brake - .073f * rush + .207f * reverse );
		p = base + ashYaw( ashRoll( q, stroke ), sweep );
		if ( shade )
			normal = ashYaw( ashRoll( normal, stroke ), sweep );
	} else if ( part == 3 ) {
		const int index = int( side * marker ) - 1;
		const int row = index / 3, distal = index - row * 3;
		const float spread = ( .11f + .189f * brake + .127f * twitch - .109f * rush ) * side;
		const float lag = .36f * float( row );
		const float flex =
			( .182f + .166f * float( row ) ) * ( .28f + 1.17f * rush ) - .214f * brake + .06f * bob;
		if ( distal >= 2 ) {
			const AshV ankle = ashAnkle( row, side );
			const float foot = .29f * twitch - .34f * brake + .239f * rush;
			p = ankle + ashPitch( p - ankle, foot );
			if ( shade )
				normal = ashPitch( normal, foot );
		}
		if ( distal >= 1 ) {
			const AshV knee = ashKnee( row, side );
			const float fold =
				.094f + .52f * rush + .115f * ASH_SIN( 8.f * tide + seed + lag + side ) - .324f * brake;
			p = knee + ashPitch( p - knee, fold );
			if ( shade )
				normal = ashPitch( normal, fold );
		}
		const AshV hip = ashHip( row, side );
		p = hip + ashRoll( ashPitch( p - hip, flex ), spread );
		if ( shade )
			normal = ashRoll( ashPitch( normal, flex ), spread );
	} else if ( part == 1 ) {
		// Counter-roll leaves the broad corneal surfaces near level while
		// the wing plane banks. Only the cervical joint carries the aristae.
		const float sight = organ == AshFace ? 1.f - local : 1.f;
		const float a = -.73f * bank * sight + .053f * twitch - .54f * ( 1.f - sight );
		const float b = -.302f * bank + .067f * bob;
		const AshV base = ashNeck();
		p = base + ashYaw( ashRoll( p - base, a ), b );
		if ( shade )
			normal = ashYaw( ashRoll( normal, a ), b );
	} else if ( part == 4 ) {
		const float a = -.089f - .176f * brake + .138f * rush + .036f * bob + .014f * ASH_SIN( beat );
		const float b = .174f * bank + ( organ == AshAbdomen ? .54f * local : 0.f );
		const AshV base = ashPetiole();
		p = base + ashYaw( ashPitch( p - base, a ), b );
		if ( shade )
			normal = ashYaw( ashPitch( normal, a ), b );
	} else if ( marker != 0.f ) {
		const float a = side * ( -.918f * ASH_SIN( beat ) + .091f );
		const AshV base = ashHalter( side );
		p = base + ashRoll( p - base, a );
		if ( shade )
			normal = ashRoll( normal, a );
	}
	// Dorsal compression and longitudinal rebound are opposed. Apply the
	// strain after articulation so every duplicated socket still coincides.
	const float compress =
		.012f * ASH_SIN( beat ) * ( .39f + .86f * motor ) + ( organ == AshThorax ? .084f * local : 0.f );
	const AshV scale{ 1.f + compress, 1.f - .122f * compress, 1.f - .88f * compress };
	p *= scale;
	if ( shade )
		normal /= scale;
	if ( slot ) {
		const float a = ( .862f - .582f * rush ) * bob + .182f * twitch;
		const float b = -.224f * twitch;
		p = ashYaw( ashPitch( ashRoll( p, slip ), b ), a );
		if ( shade )
			normal = ashYaw( ashPitch( ashRoll( normal, slip ), b ), a );
	}
	const auto q = f.link[team].rotation;
	if ( shade )
		normal = ASH_UNIT( ashTurn( normal, q ) );
	return f.link[team].shift.xyz + ashSlide( team, slot, f ) + amount * ashTurn( p, q );
}

#undef ASH_CONST
#undef ASH_REF
#undef ASH_SIN
#undef ASH_COS
#undef ASH_CROSS
#undef ASH_UNIT
#ifndef __METAL_VERSION__
}
#endif
