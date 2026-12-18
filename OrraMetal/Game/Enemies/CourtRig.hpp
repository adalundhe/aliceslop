#pragma once
#include "Game/Enemies/CourtDrive.hpp"
#include "Game/Enemies/CourtSkin.h"

namespace orra::court {
using Rotation = simd_quatf;
inline Rotation turnX( float a ) {
	return simd_quaternion( a, V3{ 1, 0, 0 } );
}
inline Rotation turnY( float a ) {
	return simd_quaternion( a, V3{ 0, 1, 0 } );
}
inline Rotation turnZ( float a ) {
	return simd_quaternion( a, V3{ 0, 0, 1 } );
}
inline Rotation compose( Rotation a, Rotation b ) {
	return simd_normalize( simd_mul( a, b ) );
}
inline FingerLink seat( Rotation q, V3 rest, V3 placed, float load = 0.f ) {
	const auto shift = placed - simd_act( q, rest );
	return { q.vector, simd_make_float4( shift, load ), simd_make_float4( rest, 0.f ) };
}
inline Rotation along( V3 line ) {
	const V3 up = simd_normalize( line );
	const V3 side = simd_normalize( simd_cross( up, V3{ 1.f, 0.f, 0.f } ) );
	return simd_quaternion( simd_float3x3{ simd_cross( side, up ), side, up } );
}
inline float move( float a, float b, float u ) {
	return a + ( b - a ) * u;
}
inline bool valid( BodyLoad load ) {
	for ( int j = 0; j < 4; ++j )
		if ( !( load.pressure[j] >= 0.f && load.pressure[j] <= 1.f ) )
			return false;
	const V4 w = load.strain;
	return std::abs( w.x ) <= 15.f && std::abs( w.y ) <= .54f && std::abs( w.z ) <= 1.f &&
		   std::abs( w.w ) <= .338f;
}
inline constexpr float stoneTravel = 386.75123036f;
inline float shortfall( float loss ) {
	return stoneTravel * .94f * loss;
}
struct Pose {
	float travel, thigh, bow, pitch, turn, bend, neck, headPitch, headTurn, look, cant, gap;
};
inline Pose courtPose( BodyLoad load, float phase, float terminal ) {
	const auto p = load.pressure;
	const auto v = load.strain;
	const float jam = ease( terminal, .067f, .773f );
	const float raise = crest( phase, .021f, .382f, .453f, .584f );
	const float silence = crest( phase, .314f, .396f, .463f, .528f );
	const float falseStart = crest( phase, .066f, .127f, .144f, .198f );
	// A seized rocker lets the seated body attempt its greeting but
	// the head never reaches the street. The rollers and rods still
	// move with actual travel, including a short knock against the stop.
	const float lost = p.y;
	const float failed = ease( lost, .59f, .82f );
	const float bow = arrest( phase ) * ( 1.f - .81f * failed );
	const float impulse = std::clamp( v.z, 0.f, 1.f );
	const float knee = crest( phase, .426f, .613f, .783f, .984f ) * ( 1.f - .83f * failed );
	const float hips = .43f + .312f * p.x + .136f * raise + .036f * falseStart;
	const float thigh = move( hips + .102f * impulse, 1.245f, knee );
	// Tilt arrests at the calibrated support of the ground-flat temple.
	// These dimensions are in centimetres, including .01 cm clearance.
	constexpr float floorPitch = 2.05867421725f;

	const float coil = .707f - .391f * p.x - .114f * raise - .081f * silence + .098f * falseStart;
	const float pitch = move( coil + impulse * .122f + jam * .237f, floorPitch, bow );
	const float reach = driveArc( phase, .414f, .641f ) * ( 1.f - driveArc( phase, .767f, .996f ) );
	const float travel =
		( stoneTravel - shortfall( lost ) ) * ( reach + .178f * impulse * reach * ( 1.f - reach ) );
	const float check = crest( phase, .067f, .226f, .442f, .552f );
	const float drag = crest( phase, .765f, .837f, .883f, .984f );
	const float hinge = crest( phase, .485f, .606f, .814f, .951f ) * ( 1.f - .79f * failed );
	const float turn = ( -.073f + .144f * check - .061f * drag ) * ( 1.f - bow );
	const float bend =
		( .082f - .066f * raise + .027f * falseStart - .109f * drag + jam * .038f ) * ( 1.f - bow );
	const float neck = move( .459f - .17f * p.x + .073f * falseStart + .15f * jam, 2.42f, bow );
	const float headPitch =
		move( .239f - .081f * check - .049f * silence + .032f * falseStart + .087f * drag + jam * .27f, 1.21f,
			  hinge );
	const float headTurn = move( -.234f + .388f * check - .072f * drag, .28f, hinge );
	const float look = move( -.08f + .034f * check, -.92f, hinge );
	const float cant = move( -.122f + .13f * check - .172f * drag, -.15f, hinge );
	// The crank runs the loose plate back onto its support before the
	// cheek can touch. It catches late and only halfway on withdrawal.
	const float clear = 1.f - crest( phase, .513f, .582f, .798f, .847f );
	const float gap =
		( .252f * p.w + .122f * jam ) * clear + .43f * failed * crest( phase, .031f, .262f, .781f, .978f );
	return { travel, thigh, bow, pitch, turn, bend, neck, headPitch, headTurn, look, cant, gap };
}
} // namespace orra::court

namespace orra {
inline Fingers courtJoints( BodyLoad load, float phase, float terminal = 0.f ) {
	using namespace court;
	if ( !( phase >= 0.f && phase <= 1.f && terminal >= 0.f && terminal <= 1.f && valid( load ) ) )
		throw std::invalid_argument( "Courtier pose" );
	const auto p = load.pressure, v = load.strain;
	const auto a = courtPose( load, phase, terminal );
	const float jam = ease( terminal, .067f, .773f );
	const float shock = p.z;
	Fingers body{};
	auto& link = body.link;
	const V3 root{ a.travel, 0, 0 };
	const V3 knee{ 58, 0, 39 }, heel{ -84, 0, 16 }, wheel{ 58, 0, 24 };
	const V3 waist{ 0, 0, 145 }, throat{ 0, 0, 310 }, skull{ 0, 0, 386 };
	const Rotation identity = turnY( 0.f );
	link[0] = seat( identity, {}, root );
	link[1] = seat( turnY( a.travel / 24.f ), wheel, root + wheel );
	link[2] = seat( turnY( a.travel / 16.f ), heel, root + heel );
	const Rotation femur = turnY( a.thigh - 1.570796326795f );
	link[3] = seat( femur, knee, root + knee );
	const V3 hinge = moveLink( V3{ 58, 0, 169 }, link[3], false );
	const auto chest = compose( turnZ( a.turn ), compose( turnY( a.pitch ), turnX( a.bend ) ) );
	link[4] = seat( chest, waist, hinge );
	auto thorax = [&]( V3 r ) { return moveLink( r, link[4], false ); };
	const auto throatAxes = compose( turnZ( a.turn ), turnY( a.neck ) );
	link[8] = seat( throatAxes, throat, thorax( throat ) );
	const auto nape = moveLink( skull, link[8], false );
	const auto head = compose( compose( turnZ( a.headTurn ), turnY( a.headPitch ) ),
							   compose( turnZ( a.look ), turnX( a.cant ) ) );
	link[5] = seat( head, skull, nape );
	auto cranial = [&]( V3 r ) { return moveLink( r, link[5], false ); };
	const V3 socket{ 22.782f, 11.12f, 388.94f };
	const V3 right{ 22.782f, -11.123f, 388.94f };
	const V3 spindle{ -18.5f, 13.7f, 394.f };
	link[24] = seat( compose( head, turnZ( a.gap ) ), spindle, cranial( spindle ) );
	const auto ring = turnX( -a.gap * 2.78f + v.w * .49f - .073f * shock - .482f * jam );
	link[25] = seat( compose( head, ring ), socket, cranial( socket ) );
	for ( int i = 0; i < 2; ++i ) {
		const auto globe = i ? right : socket;
		const float focus = i ? .208f - v.w - .048f * shock : -.032f - v.w * .52f - a.gap * .63f;
		const float aim = i ? .064f + .13f * a.bow - 1.41f * jam : -.133f + v.w * .26f + .87f * jam;
		const auto mechanical = compose( turnZ( focus ), turnY( aim ) );
		link[6 + i] = seat( compose( head, mechanical ), globe, cranial( globe ) );
	}
	const V3 piston{ 45.5f, 5.9f, 289.f }, dog{ 46, 29, 244.5f };
	const float drop = 28.5f * p.x;
	link[9] = seat( chest, piston, thorax( piston - V3{ 0, 0, drop } ), drop );
	link[10] = seat( chest, dog, thorax( dog + V3{ 0, 6.59f * catchLift( phase, p.x, p.y ) + 2.f * jam, 0 } ) );
	const V3 key{ 51.f, 5.9f, 188.1f };
	const float keyRoll = -2.51f * p.x - .271f * v.z + .053f * shock + 1.73f * jam;
	link[23] = seat( compose( chest, turnX( keyRoll ) ), key, thorax( key ) );
	for ( int i = 0; i < 2; ++i ) {
		const float s = i ? -1.f : 1.f;
		// Gravity keeps the free braid nearly down until the stop.
		const V3 braid{ -4, 98.f * s, 301.f - 4.8f * float( 1 - i ) };
		const auto fringe =
			compose( turnY( .251f * a.pitch + v.y + .147f * shock ), turnX( s * ( .082f + .018f * v.x ) ) );
		link[11 + i] = seat( fringe, braid, thorax( braid ) );
		const V3 cap{ -5, s * 70, 301 };
		const auto elbow = compose( chest, turnX( s * ( .08f * v.y - .056f * shock + .046f * jam ) ) );
		link[13 + i] = seat( elbow, cap, thorax( cap ) );
		const int skirt = 15 + 2 * i;
		const V3 top{ -41, 22.f * s, 166 }, seam{ -41, 22.f * s, 102 };
		const float lag = .016f * v.x;
		const float swing = crest( phase, .423f, .591f, .708f, .935f ) * ( 1.f - .94f * p.y );
		const float angle = .68f + .654f * swing + lag + .079f * s - .04f * jam;
		const auto upper = compose( turnZ( -.08f * s ), turnY( angle ) );
		const auto hem = compose( turnZ( -.17f * s ), turnY( angle - .089f + .137f * v.y ) );
		link[skirt] = seat( upper, top, thorax( top ) );
		link[skirt + 1] = seat( hem, seam, moveLink( seam, link[skirt], false ) );
		const V3 base{ 58, s * 84, 39 }, pin{ -7, s * 79, 206 };
		const V3 bottom = base + root, collar = thorax( pin );
		const V3 axis = collar - bottom;
		const auto orientation = along( axis );
		const int ram = 19 + 2 * i;
		link[ram] = seat( orientation, base, bottom );
		link[ram + 1] = seat( orientation, pin, collar );
		// Reuse spare palette space for authored contact, support and
		// impact queries, all evaluated in the exact same object frame.
		body.pad[i].centre = simd_make_float4( nape, a.bow );
		body.pad[i].front = simd_make_float4( bottom, simd_length( axis ) );
		body.pad[i].side = simd_make_float4( collar, s );
		body.pad[i].up = simd_make_float4( hinge, shock );
	}
	return body;
}

} // namespace orra
