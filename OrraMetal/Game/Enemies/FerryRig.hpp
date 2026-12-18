#pragma once
#include "Game/Enemies/FerryDrive.hpp"
namespace orra::quay {
struct Frame {
	V3 i, j, k;
};
inline constexpr V3 up{ 0, 0, 1 }, ahead{ 1, 0, 0 }, port{ 0, 1, 0 };
inline V3 rotate( Frame f, V3 v ) {
	return f.i * v.x + f.j * v.y + f.k * v.z;
}
inline Frame nested( Frame f, Frame g ) {
	return { rotate( f, g.i ), rotate( f, g.j ), rotate( f, g.k ) };
}
inline Frame basis( float yaw, float incline, float roll ) {
	const float a = cosf( yaw ), b = sinf( yaw ), c = cosf( incline ), d = sinf( incline );
	const V3 i{ c * a, c * b, -d }, j{ -b, a, 0 }, k{ d * a, d * b, c };
	return { i, j * cosf( roll ) + k * sinf( roll ), k * cosf( roll ) - j * sinf( roll ) };
}
inline Frame parallel( V3 direction, V3 forward ) {
	const V3 k = simd_normalize( direction ), j = simd_normalize( simd_cross( k, forward ) );
	return { simd_cross( j, k ), j, k };
}
inline simd_quatf orientation( Frame f ) {
	const simd_float3x3 m{ f.i, f.j, f.k };
	return simd_normalize( simd_quaternion( m ) );
}
inline Frame dissolve( Frame start, Frame end, float fraction ) {
	const auto q = simd_slerp( orientation( start ), orientation( end ), fraction );
	return { simd_act( q, ahead ), simd_act( q, port ), simd_act( q, up ) };
}
inline FingerLink attach( Frame f, V3 rest, V3 point, float tension = 0 ) {
	const auto q = orientation( f );
	return { q.vector, simd_make_float4( point - simd_act( q, rest ), tension ),
			 simd_make_float4( rest, 0.f ) };
}
inline V3 hinge( V3 start, V3 end, V3 plane, float a, float b ) {
	const float distance = simd_distance( start, end );
	const V3 axis = ( end - start ) / distance;
	const float along = .5f * ( distance + ( a * a - b * b ) / distance );
	const float across = sqrtf( std::max( 0.f, a * a - along * along ) );
	return start + along * axis + across * simd_normalize( plane - axis * simd_dot( plane, axis ) );
}
inline V3 between( V3 a, V3 b, float w ) {
	return a + ( b - a ) * w;
}
} // namespace orra::quay

namespace orra {
// Only the ferryman uses these 30 stations. The skiff and the heel of
// the pole move in distinct frames. All resolved joints are in actor cm.
inline Fingers ferryJoints( BodyLoad load, float phase ) {
	using namespace quay;
	Fingers out{};
	auto& b = out.link;
	const V4 drift = load.pressure;
	const float recoil = load.loss.w;
	const float fare = paid( load );
	const float answer = ramp( fare, 0, .22f );
	const float t = phase + ( .706f - phase ) * answer;
	const float purchase = load.strain.y < 0.f ? 0.f : load.strain.w;
	const float reach = hold( t, .014f, .126f, .185f, .28f );
	const float set = hold( t, .133f, .235f, .417f, .539f );
	const float thrust = hold( t, .18f, .329f, .374f, .519f );
	const float check = hold( t, .3f, .419f, .477f, .565f );
	const float steer = hold( t, .427f, .51f, .575f, .669f );
	const float offer = hold( t, .52f, .643f, .854f, .989f );
	const float receive = ramp( fare, .239f, .38f );
	const float pocket = ramp( fare, .408f, .714f );
	const float watch = hold( fare, .27f, .423f, .624f, .861f );
	const float settle = hold( t, .716f, .799f, .84f, .952f ) * ( 1.f - answer );
	const float cant = hold( t, .31f, .392f, .577f, .647f ) * std::clamp( load.strain.z / 900.f, -.55f, .55f );

	const Frame course{ ferryWaterline( ahead ), ferryWaterline( port ), up };
	const Frame boat = nested( course, basis( 0, drift.w, drift.z ) );
	const V3 hull = course.i * drift.x + up * drift.y;
	const auto deck = [&]( V3 v ) { return hull + rotate( boat, v ); };
	b[0] = attach( boat, V3{}, hull );

	// One leg ahead of the other. Fixed heel and toe patches face into
	// the stroke. The knees flex as the weight goes to the near rail.
	const V3 seat = deck( V3{ -132.f - 5.f * recoil + 9 * reach + 13.f * thrust - 6.f * check + 5 * offer,
							  -19.f - 6.f * thrust - 4.f * offer,
							  178.f - 9.f * recoil - 4 * reach - 13 * thrust - 3 * offer - 2 * watch } );
	const Frame hips =
		nested( boat, basis( -.51f - .13f * set - .14f * offer, .088f + .13f * thrust, -.037f + .054f * set ) );
	b[1] = attach( hips, V3{ 0, 0, 160 }, seat );
	for ( int j = 0; j < 2; ++j ) {
		const float side = j ? -1.f : 1.f;
		const V3 hip = seat + 18.f * side * hips.j;
		const V3 ankle = deck( j ? V3{ -164, -34, 47 } : V3{ -94, -7, 47 } );
		const Frame foot = nested( boat, basis( j ? -.996f : -.286f, 0, 0 ) );
		const V3 fold = hinge( hip, ankle, foot.i + side * .18f * foot.j, 73, 73 );
		const int k = 6 + 3 * j;
		b[k] = attach( parallel( hip - fold, foot.i ), V3{ 0, 18 * side, 160 }, hip );
		b[k + 1] = attach( parallel( fold - ankle, foot.i ), V3{ 0, 18 * side, 87 }, fold );
		b[k + 2] = attach( foot, V3{ 0, 18 * side, 14 }, ankle );
		out.pad[j].front = simd_make_float4( ankle, side );
		out.pad[j].up = simd_make_float4( fold, side );
	}

	// The spine winds into the pole. The neck rights the head before
	// the shoulder turns back and the far hand leaves its upper grip.
	const Frame waist = nested(
		boat, basis( -.647f - .17f * thrust - .25f * offer,
					 .164f + .134f * reach + .22f * thrust - .14f * check + .097f * offer + .14f * watch,
					 .025f - .083f * thrust + .04f * offer ) );
	const V3 ribs = seat + waist.k * 26.f;
	b[2] = attach( waist, V3{ 0, 0, 160 }, seat );
	const Frame chest =
		nested( boat, basis( -.84f + .204f * reach - .271f * check - .317f * offer - .144f * pocket,
							 .157f - .171f * recoil + .073f * reach + .318f * thrust - .137f * check +
								 .144f * offer + .231f * watch,
							 -.035f + .064f * reach - .097f * thrust + .095f * check - .058f * offer ) );
	b[3] = attach( chest, V3{ 0, 0, 186 }, ribs, purchase );
	const V3 shoulders = ribs + 48.f * chest.k;
	const V3 throat = shoulders + 8.f * chest.k;
	const Frame neck = nested( boat, basis( -.984f + .13f * reach + .37f * cant - .08f * offer,
											.37f + .14f * set + .22f * watch - .09f * offer, .029f * settle ) );
	b[4] = attach( neck, V3{ 0, 0, 242 }, throat );
	const V3 nape = throat + 16.f * neck.k;
	const float nod = hold( t, .138f, .192f, .29f, .413f );
	const Frame head = nested(
		boat, basis( -1.062f + .18f * reach - .073f * nod + .69f * cant + .27f * watch - .25f * pocket,
					 .217f + .157f * nod - .063f * check - .092f * offer + .328f * watch + .061f * settle,
					 .058f + .17f * recoil - .084f * reach - .051f * offer + .127f * watch ) );
	b[5] = attach( head, V3{ 0, 0, 258 }, nape );

	// The buried brass shoe stays fixed in the river bed while the
	// hull advances. Both grips slide down the shaft on the drop,
	// stop sliding under load, then raise it through the recovery.
	const float fixed = hold( t, .125f, .224f, .428f, .566f );
	const V3 shoe =
		ferryWaterline( V3{ -133.f + ( 1.f - fixed ) * drift.x + 21.f * reach - 56.f * steer,
							-105.f - 15.f * steer, -18.f + 19.f * reach - 71.f * set + 13.f * steer } );
	const V3 guide = deck( V3{ -73.f + 17.f * reach + 15.f * thrust - 21.f * check - 13.f * offer,
							   -67.f + 7.f * thrust, 222.f - 14.f * check } );
	const Frame pole = parallel( guide - shoe, course.i );
	const float twist = .54f * steer - .14f * reach;
	b[18] = attach( nested( pole, basis( twist, 0, 0 ) ), V3{}, shoe );
	// Late fares can arrive after the hand has almost regained the
	// shaft. Open from that actual grip instead of running the end of
	// the offer backwards at the speed of the whole transition.
	const float startHand = hold( phase, .47f, .613f, .884f, .984f );
	const float freeHand = startHand + ( 1.f - startHand ) * ramp( fare, 0.f, .26f );
	const float close = ramp( fare, .285f, .423f );
	const float spreadAtReply = hold( phase, .451f, .498f, .965f, .999f );
	const float unfold = spreadAtReply + ( 1.f - spreadAtReply ) * ramp( fare, 0.f, .176f );
	V3 landing{};
	Frame palmFrame{};
	for ( int j = 0; j < 2; ++j ) {
		const float side = j ? -1.f : 1.f;
		const int k = 12 + 3 * j;
		const float distance = j ? 207.f + 72.f * set + 18.f * steer : 257.f + 124.f * set - 16.f * steer;
		const V3 grip = shoe + distance * pole.k;
		const V3 axis = -side * pole.k;
		const float wrap = j ? -.58f : .11f;
		const V3 tangent = cosf( wrap ) * pole.i + sinf( wrap ) * pole.j;
		const Frame onPole{ tangent, axis, simd_cross( tangent, axis ) };
		const V3 palm = deck( V3{ -59.f + 4.f * settle - 9.f * receive - 27.f * pocket,
								  -82.f + 3.f * receive + 28.f * pocket,
								  219.f - 7.f * settle - 6.f * receive - 25.f * pocket } );
		const V3 offset = up * ( 11.f * hold( t, .484f, .56f, .57f, .636f ) ) + boat.i * ( 6.f * offer );
		const V3 centre = j ? grip : between( grip, palm + offset, freeHand );
		const Frame rest = nested( boat, basis( -.834f + .31f * pocket, -.112f + .29f * receive,
												3.08f - .28f * watch - .74f * pocket ) );
		const Frame hand = j ? onPole : dissolve( onPole, rest, freeHand );
		const V3 wrist = centre + rotate( hand, V3{ -12, 0, 5.85f } );
		const V3 cap = shoulders + side * 31.f * chest.j +
					   chest.i * ( 2.f + 4.f * purchase + ( !j ? 5.f * offer : 0.f ) ) +
					   chest.k * ( j ? -2.f - 3.f * thrust : 3.f + 3.f * reach - 4.f * offer );
		const V3 away = side * chest.j - .64f * chest.k - .27f * chest.i;
		const V3 elbow = hinge( cap, wrist, away, 49.f, 47.f );
		const Frame upper = parallel( cap - elbow, chest.i + .31f * up );
		// Carry sleeve twist through the elbow before admitting a fraction
		// of the palm roll. The palm axis can align with the forearm on
		// a late fare and cannot define a stable frame by itself.
		const V3 bend = simd_normalize( elbow - wrist );
		const V3 cloth = simd_act( simd_quaternion( upper.k, bend ), upper.i );
		const Frame lower = parallel( bend, cloth + .43f * side * hand.j );
		b[k] = attach( upper, V3{ 0, 31 * side, 234 }, cap, purchase );
		b[k + 1] = attach( lower, V3{ 0, 31 * side, 185 }, elbow, purchase );
		b[k + 2] = attach( hand, V3{}, centre );
		out.pad[j].centre = simd_make_float4( wrist, distance );
		out.pad[j].side = simd_make_float4( elbow, purchase );
		out.pad[j].side.w = j ? fixed : freeHand;
		if ( !j ) {
			for ( int i = 0; i < 4; ++i ) {
				const float spread = std::clamp( unfold - .014f * i, 0.f, 1.f );
				const float curl = .194f + spread * ( -.181f + .009f * i ) + close * ( .141f - .006f * i );
				const V3 knuckle{ 0, ( -5.025f + 3.35f * i ), 5.22f };
				b[19 + i] = attach( hand, knuckle, centre + rotate( hand, knuckle ), curl );
			}
			const V3 root{ -8.1f, -5.2f, 5.3f };
			const Frame thumb =
				nested( hand, basis( -.34f * unfold + .29f * close, -.63f * unfold + .47f * close,
									 -.53f * unfold + .45f * close ) );
			b[23] = attach( thumb, root, centre + rotate( hand, root ) );
			landing = centre + rotate( hand, V3{ -2.4f, 0, 2.03f } );
			palmFrame = hand;
		}
	}
	// The greatcoat opens at the front. Each hem is supported by its
	// own knee. Only the free back vent trails the passing stroke.
	for ( int j = 0; j < 2; ++j ) {
		const float side = j ? -1.f : 1.f;
		const V3 knee = out.pad[j].up.xyz;
		const V3 drop = between( knee, seat, .16f ) + side * hips.j * 21.f - up * ( 18.f + 2.f * set ) -
						hips.i * ( 6.f + 5.f * load.strain.x );
		const Frame flap = nested(
			boat, basis( -.56f + .14f * side * offer, -.05f + .19f * thrust - .08f * steer, .11f * side ) );
		b[24 + j] = attach( flap, V3{ 0, 34.f * side, 84 }, drop );
	}
	const V3 jaw{ 20, 0, 257 };
	b[26] = attach(
		nested( head, basis( .04f * check, -.11f * thrust + .12f * steer - .24f * watch, .076f * steer ) ), jaw,
		moveLink( jaw, b[5], false ) );
	const V3 light{ 237, 0, 143 };
	b[28] = attach( nested( course, basis( 0, -.078f * set + .117f * steer + .021f * drift.y + .36f * recoil,
										   -.7f * drift.z ) ),
					light, moveLink( light, b[0], false ) );
	const V3 hem = seat - hips.i * ( 56.f + 18.f * load.strain.x ) - up * ( 92.f - 8.f * set );
	b[29] = attach( nested( boat, basis( -.55f + .17f * check, .09f - .14f * purchase, .08f * offer ) ),
					V3{ -43, 0, 68 }, hem );

	// The fare does not exist on the deck before a real reply.
	// Its centre seats in the hand before the thumb closes over it.
	const bool hasCoin = load.strain.y < 0.f;
	const float u = ramp( fare, .014f, .29f );
	const V3 toss = between( V3{ load.strain.w, load.strain.z, 188.f }, landing, u ) +
					up * ( 4.f * u * ( 1.f - u ) * 117.f );
	const Frame caught{ palmFrame.i, -palmFrame.j, -palmFrame.k };
	const Frame spin =
		nested( caught, basis( .36f * ( 1.f - u ), 12.56637061f * ( 1.f - u ), .19f * ( 1.f - u ) ) );
	b[27] = attach( spin, V3{}, hasCoin ? toss : V3{ 0, 0, -56 } );
	out.sheet[7] = simd_make_float4( landing, u );

	const auto front = wave( load );
	out.sheet[0] = front.front;
	out.sheet[1] = front.spill;
	out.sheet[5] = load.impairment;
	out.sheet[6] = load.loss;
	const float depth = passageDepth( load );
	if ( depth > 0.f ) {
		for ( auto& link : b )
			link.shift.z -= depth;
		for ( auto& pad : out.pad ) {
			pad.centre.z -= depth;
			pad.front.z -= depth;
			pad.side.z -= depth;
			pad.up.z -= depth;
		}
		out.sheet[7].z -= depth;
	}
	// The displaced surface keeps spreading after the rail and ferrule
	// have disappeared. The outer filaments drain into the basin last.
	const float wash = load.strain.x + .39f * hold( fare, .43f, .58f, .72f, .91f );
	out.sheet[2] = V4{ drift.x, 0, 1.f + .104f * wash, .31f + 1.73f * wash };
	const V3 surface = shoe - pole.k * ( shoe.z / pole.k.z );
	const float ring = hold( t, .135f, .203f, .468f, .563f );
	out.sheet[3] =
		V4{ surface.x, surface.y, .47f + 1.84f * ring + .81f * steer, .13f + ring * 1.4f + .59f * steer };
	out.sheet[4] =
		V4{ std::max( 0.f, 3.f * ( shoe.z - depth ) ), receive, pocket, 24.f * ramp( fare, .81f, .989f ) };
	return out;
}
} // namespace orra
