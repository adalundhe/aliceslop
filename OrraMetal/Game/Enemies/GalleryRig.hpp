#pragma once
#include "Game/Enemies/GalleryMotion.hpp"
#include "Game/Enemies/GallerySkin.h"
#include "Game/Enemies/GalleryRoots.hpp"
namespace orra::fall {
struct Axes {
	V3 x, y, z;
};
inline V3 direction( V3 v ) {
	return simd_normalize( v );
}
inline V3 across( V3 a, V3 b ) {
	return simd_cross( a, b );
}
inline V3 origin( V3 a, Axes frame, V3 d ) {
	return a + frame.x * d.x + frame.y * d.y + frame.z * d.z;
}
inline Axes backwards( float pitch, float heading, float roll ) {
	const float s = sinf( pitch ), c = cosf( pitch ), u = sinf( heading ), v = cosf( heading );
	const V3 x{ -c * v, -c * u, s }, y{ u, -v, 0 }, z{ s * v, s * u, c };
	const float a = cosf( roll ), b = sinf( roll );
	return { x, a * y + b * z, a * z - b * y };
}
inline Axes along( V3 axis, V3 forward ) {
	const auto z = direction( axis );
	const auto y = direction( across( z, forward ) );
	return { across( y, z ), y, z };
}
// Transport the anatomical basis through the shortest swing. A fixed
// world-space 'front' can pass through the long axis and spin the skin
// by half a turn, even when both joint centres move continuously.
inline Axes carry( Axes from, V3 axis ) {
	const auto z = direction( axis );
	const auto v = across( from.z, z );
	const float d = 1.f + simd_dot( from.z, z );
	if ( d < .0001f )
		return along( axis, from.x );
	return along( axis, from.x + across( v, from.x ) + across( v, across( v, from.x ) ) / d );
}
// Return the point on a prescribed bend plane with the two limb
// lengths. No shortening between the loaded shoulder and the floor.
inline V3 elbow( V3 a, V3 b, V3 pole, float first, float second ) {
	const auto d = b - a;
	const float h = simd_length( d );
	const auto line = d / h;
	const float proj = ( h * h + first * first - second * second ) / ( 2.f * h );
	const float lift = sqrtf( std::max( 0.f, first * first - proj * proj ) );
	return a + line * proj + direction( pole - line * simd_dot( pole, line ) ) * lift;
}
inline FingerLink bind( Axes f, V3 pivot, V3 place, float pressure = 0.f ) {
	const simd_float3x3 matrix{ f.x, f.y, f.z };
	const auto q = simd_normalize( simd_quaternion( matrix ) );
	const V3 shift = place - simd_act( q, pivot );
	return { q.vector, simd_make_float4( shift, pressure ), simd_make_float4( pivot, 0.f ) };
}
} // namespace orra::fall

namespace orra {
// Gallery load channels belong to this rig. Impairment names the boot,
// bare foot, gloved catch and reaching chain. Loss.xyz is measured recoil
// in local centimetres. Loss.w carries five digit excursions and the bangle.
inline Fingers galleryJoints( BodyLoad load, float phase ) {
	using namespace fall;
	const auto t = targets( phase );
	const float slip = t.release, reach = t.reach, back = t.gather;
	const auto stress = load.pressure, strain = load.strain;
	if ( !( load.loss.w >= 0 && load.loss.w < 2097152.f && floorf( load.loss.w ) == load.loss.w &&
			std::isfinite( simd_length_squared( load.loss.xyz ) ) && simd_all( load.impairment >= V4{} ) &&
			simd_all( load.impairment <= V4{ 1, 1, 1, 1 } ) ) )
		throw std::invalid_argument( "Invalid Balcony response" );
	const auto grip = unsigned( load.loss.w );
	const float twistAway = load.loss.y * .0017f;
	const float arch = span( phase, .095f, .265f, .352f, .454f );
	const float loadSide = stress.z - stress.w;
	const float attempt = span( phase, .053f, .12f, .149f, .2f );
	const float stop = span( phase, .59f, .649f, .681f, .757f );
	const float swing = span( phase, .406f, .542f, .605f, .761f );
	// The hand searches while the rib cage is still falling. A second
	// ripple travels to the clavicles after the opposite hand checks.
	const float recoil = span( phase, .586f, .625f, .651f, .715f );
	const float whole = span( phase, .406f, .49f, .509f, .598f );
	const float shudder =
		span( phase, .097f, .132f, .14f, .226f ) - .46f * span( phase, .148f, .204f, .207f, .248f );
	const float bodyTurn = -.433f + .297f * slip - .155f * back + .045f * shudder - .031f * recoil;
	const float shift = .107f + .137f * arch - .088f * slip;
	const V3 up{ 0, 0, 1 };
	const V3 root = t.pelvis + V3{ -.29f * strain.x, 2.7f * ( stress.x - stress.y ), -strain.x };
	Fingers result{};
	if ( grip & ( 1u << 20 ) )
		result.detached = 1u << GalleryBracelet;
	const float freeGrip = ease( t.clearance.w / 37.f );
	for ( int d = 0; d < 5; ++d )
		result.sheet[d].x = freeGrip * float( ( grip >> ( 4 * d ) ) & 15u ) / 15.f;
	auto& link = result.link;
	const Axes pelvis = backwards( .31f + .21f * slip - .101f * back, bodyTurn + .145f, .088f - .103f * reach );
	link[0] = bind( pelvis, V3{ 0, 0, 253 }, root );
	constexpr float station[5] = { 253, 291, 335, 378, 422 };
	V3 line = root;
	Axes shoulder{};
	for ( int j = 0; j < 4; ++j ) {
		const float row = float( j ) / 3.f;
		const float lead = .037f * row;
		const float whip = span( phase, .408f + lead, .477f + lead, .481f + lead, .568f + lead ) -
						   .78f * span( phase, .538f + lead, .589f + lead, .614f + lead, .678f + lead ) +
						   .46f * span( phase, .674f + lead, .721f + lead, .738f + lead, .804f + lead );
		const float turn =
			bodyTurn + .085f * whip + ( .061f + .071f * attempt ) * row + .076f * reach * row + twistAway * row;
		const float lean = .028f * whip + .018f * shudder + .082f - .139f * row + .084f * arch * row -
						   .079f * stop + .048f * loadSide;
		const float bend = t.bend[j] + .038f * whip + .0017f * strain.y * ( 1.f - row ) + .033f * stop * row;
		auto rib = backwards( bend, turn, lean );
		link[1 + j] = bind( rib, V3{ 0, 0, station[j] }, line, .5f * ( stress.z + stress.w ) );
		line += rib.z * ( station[j + 1] - station[j] );
		shoulder = rib;
	}
	const float neckAngle =
		2.76f - .31f * swing + .158f * back + .14f * arch + strain.z * .59f + .136f * recoil;
	const Axes throat = backwards( neckAngle, bodyTurn - .14f, .214f - .193f * reach );
	link[5] = bind( throat, V3{ 0, 0, 422 }, line );
	V3 nape = line + 22.f * throat.z;
	// The lower limit arrests the head before the crown reaches the
	// paving. Let it continue rolling around that stop, not through it.
	const float gap = nape.z - 45.5f;
	nape.z += .5f * ( sqrtf( gap * gap + 4.0f ) - gap );
	const float listen = span( phase, .088f, .177f, .184f, .263f );
	const float recognise = span( phase, .479f, .566f, .632f, .743f );
	const float late = span( phase, .665f, .782f, .811f, .936f );
	const float roll =
		shift - .18f * attempt + .24f * back + .41f * strain.z - .162f * late + .215f * recognise;
	const float pitch =
		3.057f + .209f * attempt - .39f * slip + .284f * stop + strain.z - .144f * whole + .196f * late;
	const auto head = backwards(
		pitch, .69f - .58f * recognise + .211f * arch - .21f * back - .301f * listen + .148f * recoil, roll );
	link[6] = bind( head, V3{ 0, 0, 444 }, nape );
	link[6].shift.w = -.148f + .246f * span( phase, .045f, .103f, .176f, .228f ) +
					  .29f * span( phase, .38f, .441f, .664f, .77f ) - .143f * late;
	link[6].pivot.w = .39f * span( phase, .073f, .094f, .102f, .149f ) +
					  .46f * span( phase, .589f, .617f, .63f, .676f ) +
					  .19f * span( phase, .803f, .81f, .821f, .861f );
	link[5].shift.w = .33f * listen + .62f * recoil + .32f * late;
	for ( int i = 0; i < 2; ++i ) {
		const float s = i ? -1.f : 1.f;
		const int arm = 7 + 4 * i, leg = 15 + 3 * i;
		const auto hip = origin( root, pelvis, V3{ 0, 23.f * s, 0 } );
		const float facing = i ? -.29f : .185f;
		const float kick = i ? -.414f * span( phase, .364f, .405f, .407f, .439f ) -
								   .56f * span( phase, .448f, .501f, .518f, .59f ) -
								   .32f * span( phase, .706f, .75f, .771f, .795f ) -
								   .27f * span( phase, .839f, .877f, .885f, .91f )
							 : -.156f * span( phase, .158f, .193f, .209f, .263f ) -
								   .264f * span( phase, .41f, .467f, .524f, .593f ) -
								   .183f * span( phase, .761f, .806f, .829f, .883f ) -
								   .13f * span( phase, .892f, .927f, .94f, .967f );
		const float toe = i ? 20.f : 42.16f;
		const auto flat = backwards( 0, facing, 0 );
		const auto shoe = backwards( kick, facing, 0 );
		const V3 ankle = t.sole[i] + toe * ( flat.x - shoe.x ) + 18.f * ( shoe.z - flat.z );
		V3 palm = t.palm[i];
		// Throw the free wrist back into its own elbow. Remove both offsets
		// before floor contact. The support hand stays at its fixed catch.
		if ( i ) {
			palm += freeGrip * ( load.loss.xyz + reach * load.impairment.w * V3{ -55.f, 14.f, 5.f } );
		}
		const auto knee =
			elbow( hip, ankle, V3{ -1, -s * ( .57f + .21f * stress[i] + .15f * back ), .141f }, 115, 120 );

		const auto femur = carry( pelvis, hip - knee );
		const auto tibia = carry( shoe, knee - ankle );
		link[leg] = bind( femur, V3{ 0, 23.f * s, 253 }, hip, stress[i] );
		link[leg + 1] = bind( tibia, V3{ 0, 23.f * s, 138 }, knee, stress[i] );
		link[leg + 2] = bind( shoe, V3{ 0, 23.f * s, 18 }, ankle, stress[i] );
		link[leg + 2].pivot.w = kick;

		// A gliding shoulder follows reach. Hold the wrist fixed at
		// each arrest and let the elbow project on its own side.
		const float offer = i ? reach : back;
		const float fold = ( i ? -.64f : .81f ) * shudder + ( i ? 1.f : -.81f ) * recoil;
		const float transfer = ( i ? -.74f : 1.f ) * whole + ( i ? 1.f : -1.f ) * back;
		const V3 cap =
			origin( line, shoulder, V3{ 0, 39.f * s, 0 } ) +
			V3{ 8.f * offer + 2.3f * stress[2 + i] + 3.8f * fold, -.21f * s * strain.y + 3.25f * transfer,
				-strain.y * ( .46f + .55f * stress[2 + i] ) + ( i ? 4.f : -2.f ) * attempt + 4.1f * transfer -
					2.31f * fold };
		const float clearance = t.clearance[2 + i];
		const float rise = ease( clearance / 66.f );
		const float elbowOutside = ( i ? 1.22f - .77f * reach + .32f * attempt : .818f + .29f * stop ) +
								   .37f * load.impairment[2 + i] * rise;
		const auto hinge = elbow( cap, palm,
								  V3{ -.091f + .32f * back + .246f * shudder + .23f * transfer,
									  -s * elbowOutside, i ? .66f + .87f * reach : 1.086f + .098f * fold },
								  98, 97 );
		const float yaw = -s * ( ( i ? .37f : .61f ) + .129f * rise - .474f * offer * rise );
		const V3 tip{ cosf( yaw ), sinf( yaw ), 0 }, breadth = across( up, tip );
		const V3 thumb = -s * breadth;
		const auto upper = along( cap - hinge, palm - hinge );
		const float tilt = rise * ( .18f + .24f * back - .287f * reach + .251f * recoil - .148f * attempt ) +
						   ( i ? freeGrip * ( .0034f * load.loss.x + .23f * load.impairment.w ) : 0.f );
		const Axes hand{ thumb, s * ( up * cosf( tilt ) + tip * sinf( tilt ) ),
						 up * sinf( tilt ) - tip * cosf( tilt ) };
		// Keep the elbow crease on the inside of the hinge and apportion
		// roll to the radius. The held palm frame remains unchanged.
		const auto fore = carry( hand, hinge - palm );
		const float twist = -s * ( .88f + .124f * rise );
		const auto lower = along( hinge - palm, fore.x * cosf( twist ) + fore.y * sinf( twist ) );
		const float curl = tilt + rise * ( .19f + .19f * stop - .204f * swing + .147f * stress[i + 2] );
		const Axes fingers{ thumb, s * ( up * cosf( curl ) + tip * sinf( curl ) ),
							up * sinf( curl ) - tip * cosf( curl ) };
		link[arm] = bind( upper, V3{ 0, 39.f * s, 422 }, cap, stress[2 + i] );
		link[arm + 1] = bind( lower, V3{ 0, 39.f * s, 324 }, hinge, stress[2 + i] );
		link[arm + 2] = bind( hand, V3{ 0, 39.f * s, 227 }, palm, stress[2 + i] );
		link[arm + 3] = bind( fingers, V3{ 0, 39.f * s, 211 }, palm - 16.f * hand.z, stress[2 + i] );
		link[arm + 3].pivot.w = rise * ( i ? .69f + .37f * listen - .62f * swing + .44f * stop + .19f * late
										   : .57f + .28f * back - .43f * whole );
		link[arm + 2].pivot.w = rise * ( .23f + .4f * attempt + .64f * stop + .56f * back );
		result.pad[i].centre = simd_make_float4( palm, clearance );
		result.pad[i].front = simd_make_float4( t.sole[i], t.clearance[i] );
		result.pad[i].side = simd_make_float4( hinge, stress[2 + i] );
		result.pad[i].up = simd_make_float4( knee, stress[i] );

		// Side panels trail their corresponding knee. They separate at
		// the torn vent. Near the floor the lower border loses height
		// by drawing back, leaving the single exposed foot visible.
		const int gore = 21 + i * 2;
		const V3 middle{ 0, 0, 154 }, edge{ 0, 0, 70 };
		const float lag = strain.w;
		const float airborne = ease( std::min( t.clearance.x, t.clearance.y ) / 32.f );
		const auto above =
			backwards( .107f + .061f * slip + .0017f * lag, -.103f + .048f * s * back, .041f * s );
		const auto below = backwards( .022f + .0016f * lag, -.152f + .163f * back + .0041f * lag, .015f * s );
		const V3 mid{ .81f * knee.x + .19f * root.x - 18.f + .54f * lag,
					  .87f * knee.y + .13f * root.y + 29.f * s,
					  .36f * root.z + .38f * knee.z + 3.f + 6.f * airborne };
		const V3 hem{ mid.x - 76.f + lag - 15.f * stop, mid.y - 14.f * s + 18.f * back + .34f * lag,
					  15.f + 34.f * airborne + 13.f * rise + 10.f * slip };
		link[gore] = bind( above, middle, mid );
		link[gore + 1] = bind( below, edge, hem );
		const V3 ear{ -.3726f, 13.938f * s, 459.18f };
		const auto weight = origin( nape, head, ear - V3{ 0, 0, 444 } );
		const auto drop = backwards( 3.14159265f + .023f * lag - .103f * attempt, .499f + .262f * s,
									 .078f * stop + .14f * loadSide );
		link[27 + i] = bind( drop, ear, weight );
	}
	const float trail = strain.w, air = ease( std::min( t.clearance.x, t.clearance.y ) / 28.f );
	const auto pleat = backwards( .137f, bodyTurn * .38f, .031f );
	const auto edge = backwards( .021f, .036f, -.016f );
	link[25] = bind( pleat, V3{ 0, 0, 154 },
					 root + V3{ -107.f + .72f * trail, 4.f + 17.f * back, 6.f - .49f * root.z } );
	link[26] = bind( edge, V3{ 0, 0, 70 },
					 V3{ root.x - 208.f + trail - 26.f * slip, root.y + 19.f * back + .66f * trail,
						 12.f + 27.f * air + 10.f * slip } );
	const V3 brooch{ 19.62f, .38f, 410.f };
	link[29] = bind( backwards( 3.04f - .014f * trail, .21f, .116f * loadSide ), brooch,
					 moveLink( brooch, link[4], false ) );
	return result;
}

// Each point carries its current position and a packed transverse
// vector. Three unsigned bytes fit exactly in the integer range of
// an IEEE single, including at the last point of the longest guide.
namespace fall {
inline float pack( PalmVector axis ) {
	const auto code = []( float s ) { return unsigned( std::clamp( s * 127.5f + 128.f, 0.f, 255.f ) ); };
	return float( code( axis.x ) | ( code( axis.y ) << 8u ) | ( code( axis.z ) << 16u ) );
}
inline V3 transverse( V3 axis, V3 dir ) {
	V3 next = axis - dir * simd_dot( axis, dir );
	if ( simd_length_squared( next ) < .0005f )
		next = across( dir, std::abs( dir.z ) < .73f ? V3{ 0, 0, 1 } : V3{ 0, 1, 0 } );
	return direction( next );
}
inline void transport( GalleryLocks& now, const GalleryLocks* old, const Fingers& bones, int g ) {
	V3 axis = old ? fallAxis( old->point[g][0].w ) : moveLink( V3{ 0, 1, 0 }, bones.link[6], true );
	auto& p = now.point[g];
	for ( int k = 0; k < 9; ++k ) {
		const V3 t = fallUnit( p[k < 8 ? k + 1 : k].xyz - p[k > 0 ? k - 1 : k].xyz, V3{ 0, 0, -1 } );
		axis = transverse( axis, t );
		p[k].w = pack( axis );
	}
}
inline float restHeight( int k ) {
	return .37f + .49f * ( 1.f - float( k ) / 8.f );
}
inline V3 trail( int g ) {
	const float angle = .071f * float( g - 6 ) + .227f * sinf( 6.56f * float( g ) + .31f );
	return V3{ -cosf( angle ), sinf( angle ), 0 };
}
inline V3 touch( V3 base, V3 offset, float h, float span, V3 along ) {
	// The free centre bends onto the paving. Solve the remaining
	// horizontal run from rest length on the contact plane.
	if ( base.z + offset.z >= h )
		return base + offset;
	const float dz = h - base.z;
	const float run = sqrtf( std::max( 0.f, span * span - dz * dz ) );
	return base + V3{ 0, 0, dz } + fallUnit( V3{ offset.x, offset.y, 0 }, along ) * run;
}
} // namespace fall

inline GalleryLocks galleryRest( const Fingers& bones ) {
	using namespace fall;
	GalleryLocks locks{};
	for ( int g = 0; g < 13; ++g ) {
		auto& p = locks.point[g];
		const float step = fallRoot[g].w / 8.f;
		const V3 path = trail( g );
		const V3 root = moveLink( fallRoot[g].xyz, bones.link[6], false );
		const V3 skull = moveLink( V3{ .3f, 0, 465.6f }, bones.link[6], false );
		const V3 crown = direction( root - skull );
		p[0] = simd_make_float4( root, 0.f );
		for ( int k = 1; k <= 8; ++k ) {
			const float u = float( k ) / 8.f;
			const auto aim = direction( V3{ 0, 0, -1 } + ( .18f + .51f * u * u ) * path +
										crown * ( k == 1   ? .74f
												  : k == 2 ? .25f
														   : .0f ) );
			p[k] = simd_make_float4( touch( p[k - 1].xyz, aim * step, restHeight( k ), step, path ), 0.f );
		}
		fall::transport( locks, nullptr, bones, g );
	}
	return locks;
}

} // namespace orra
