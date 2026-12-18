#pragma once
#include "Game/Enemies/VowAnatomy.hpp"

namespace orra::vow {
// The armature uses cm. +X faces the aisle. A hinge's local +Z is
// measured down the link. The tall pointed panes instead use +Z up.
constexpr V3 X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 };
constexpr float period = 5.5f, window = 1.925f;
constexpr float thigh = 93.f, calf = 91.f, upper = 61.f, lower = 63.f;
constexpr float pointLength = 159.f;
constexpr V3 neutralMark{ 632.f, 20.5f, 115.f };

inline float step( float t, float a, float b ) {
	// Evaluate the closing half from its nearer endpoint. Subtractive
	// cancellation in the expanded float polynomial used to send a
	// valid contact above unit travel at the start of the hold.
	const double v = std::clamp( ( double( t ) - a ) / ( double( b ) - a ), 0., 1. );
	const double x = std::min( v, 1. - v );
	const double q = x * x * x * ( 10. + x * ( 6. * x - 15. ) );
	return float( v <= .5 ? q : 1. - q );
}
inline float beat( float t, float a, float b, float c, float d ) {
	return step( t, a, b ) - step( t, c, d );
}
inline float mix( float a, float b, float k ) {
	return a + ( b - a ) * k;
}
inline V3 mix( V3 a, V3 b, float k ) {
	return a + ( b - a ) * k;
}
inline simd_quatf tilt( float pitch, float yaw = 0, float roll = 0 ) {
	return simd_mul( simd_quaternion( yaw, Z ),
					 simd_mul( simd_quaternion( pitch, Y ), simd_quaternion( roll, X ) ) );
}
struct Frame {
	V3 at;
	simd_quatf q;
	V3 axis( V3 v ) const { return simd_act( q, v ); }
	V3 operator()( V3 v ) const { return at + axis( v ); }
	Frame next( V3 v, simd_quatf r ) const { return { ( *this )( v ), simd_mul( q, r ) }; }
	FingerLink pack() const { return { q.vector, simd_make_float4( at, 0.f ), {} }; }
};
inline Frame along( V3 a, V3 b, V3 front ) {
	const auto axis = simd_normalize( b - a );
	const auto side = simd_normalize( simd_cross( axis, front ) );
	return { a, simd_quaternion( simd_matrix( simd_cross( side, axis ), side, axis ) ) };
}
inline V3 elbow( V3 a, V3 b, float u, float v, V3 hint ) {
	const auto direction = simd_normalize( b - a );
	const float d = simd_distance( a, b );
	const float half = .5f * ( d + ( u * u - v * v ) / d );
	const auto radial = simd_normalize( hint - direction * simd_dot( hint, direction ) );
	return a + direction * half + radial * sqrtf( std::max( 0.f, u * u - half * half ) );
}
inline V3 site( const Fingers& pose, int link, V3 local ) {
	return moveLink( local, pose.link[link], false );
}
inline V3 tip( const Fingers& pose ) {
	return site( pose, Needle, Z * pointLength );
}
inline V3 grasp( const Fingers& pose ) {
	return site( pose, OpenHand, Z * 16.51f );
}
inline bool threat( float phase, BodyLoad load ) {
	const float t = phase > 1.f ? phase - 1.f : phase;
	return t >= .535f && t <= .656f && load.strain.y < .61f && load.pressure.w <= 0.f;
}

struct Clock {
	float t;
	bool second;
	explicit Clock( float p ) : t( p > 1.f ? p - 1.f : p ), second( p > 1.f ) {
		if ( !( p >= 0 && p <= 2 ) )
			throw std::invalid_argument( "Invalid Handclasp phase" );
	}
	float advance() const {
		// Speed in centimetres per phase. Preserve the incoming velocity
		// across the transfer instead of freezing over each planted shoe.
		static constexpr struct Key {
			float t, x, speed;
		} path[] = { { 0, 0, 0 },		   { .12f, -9, 0 },		  { .176f, 0, 292 },   { .292f, 68, 731 },
					 { .397f, 158, 921 },  { .50f, 257, 938 },	  { .595f, 326, 782 }, { .649f, 362, 0 },
					 { .693f, 341, -792 }, { .815f, 162, -1341 }, { .896f, 62, -964 }, { .958f, 9, -397 },
					 { 1, 0, 0 } };
		for ( size_t k = 1; k < std::size( path ); ++k ) {
			const auto a = path[k - 1], b = path[k];
			if ( t > b.t )
				continue;
			const float h = b.t - a.t, u = ( t - a.t ) / h, v = 1 - u;
			return a.x + ( b.x - a.x ) * u * u * ( 3 - 2 * u ) + u * v * h * ( a.speed * v - b.speed * u );
		}
		return 0;
	}
};
struct Shoe {
	Frame ankle, toe;
	float lift;
};
inline Shoe foot( Clock score, bool right, float reach ) {
	float t = score.t;
	float sign = right ? 1.f : -1.f;
	float x = right ? 63.f : -10.f, y = sign * 32.f;
	float tiltY = 0, yaw = sign * .19f, toeRelease = 0, lift = 0;
	auto stride = [&]( float a, float b, float x2, float y2, float facing, float arc ) {
		const auto u = std::clamp( ( t - a ) / ( b - a ), 0.f, 1.f );
		const auto v = step( u, 0, 1 );
		const float bow = 4.f * u * ( 1.f - u );
		lift += arc * bow * bow;
		x = mix( x, x2, v );
		y = mix( y, y2, v ) + sign * bow * bow * 7.6f;
		yaw = mix( yaw, facing, v );
		const float heel = beat( u, 0, .28f, .36f, .78f );
		const float opening = beat( u, .43f, .72f, .79f, 1.f );
		const float pitch = ( a < .65f ? .43f : -.27f ) * heel - ( a < .65f ? .23f : -.41f ) * opening;
		tiltY += pitch;
		toeRelease += pitch * ( 1.f - .88f * bow * bow );
	};
	const float offset = score.second ? 16.f : 0.f;
	if ( right ) {
		stride( .157f, .304f, 148.f, 28.f + offset, .079f, 25.f );
		stride( .453f, .623f, 415.f + reach, 23.f - offset, .038f, score.second ? 24.f : 36.f );
		stride( .685f, .791f, 148.f, 31.f + offset, .104f, 21.f );
		stride( .904f, .998f, 63.f, 32.f, .19f, 18.f );
	} else {
		stride( .309f, .45f, 264.f + .48f * reach, -21.f - offset, -.223f, 30.f );
		stride( .795f, .899f, -10.f, -32.f, -.19f, 24.f );
	}
	// Pivot about the heel or the distal sole. Neither tread may
	// pass through the street on the first or last fraction of a step.
	const auto q = tilt( tiltY, yaw );
	const auto hinge = simd_act( q, V3{ 16.f, 0, -15.f } );
	const auto distal = tilt( tiltY - toeRelease, yaw );
	const auto heel = simd_act( q, V3{ -14.f, 0, -18.f } );
	const auto metatarsal = simd_act( q, V3{ 16.f, 0, -18.f } );
	const auto tip = hinge + simd_act( distal, V3{ 17.f, 0, -3.f } );
	const float floor = std::min( { heel.z, metatarsal.z, tip.z } );
	V3 at = { x, y, lift - floor };
	return { { at, q }, { at + hinge, distal }, lift };
}

struct Gait {
	Frame waist, chest, head;
	Shoe right, left;
};
inline Gait body( Clock c, BodyLoad load ) {
	const float t = c.t;
	const bool off = c.second;
	const float jointLoss = load.strain.z;
	const float knee = std::abs( jointLoss );
	const float request = load.pressure.x;
	const auto r = foot( c, true, request * .56f ), l = foot( c, false, request * .56f );
	const float wind = beat( t, .016f, .11f, .15f, .298f );
	const float coil = beat( t, .289f, .48f, .5f, .622f );
	const float entry = beat( t, .494f, .636f, .675f, .766f );
	const float fall = beat( t, .565f, .651f, .694f, .803f );
	const float recoil = load.pressure.w;
	const float give = step( t, .505f, .65f ) - step( t, .69f, .81f );
	float x = c.advance() + request * .29f * beat( t, .238f, .50f, .69f, .89f ) + 4.f * fall - 6.f * recoil;
	float slope = -beat( t, .085f, .174f, .219f, .341f ) + beat( t, .259f, .351f, .378f, .484f ) -
				  beat( t, .394f, .499f, .523f, .634f ) + beat( t, .548f, .625f, .676f, .75f ) -
				  beat( t, .666f, .724f, .755f, .812f ) + beat( t, .75f, .816f, .84f, .903f ) -
				  beat( t, .84f, .899f, .938f, 1.f );
	const float y = ( off ? 22.f : 13.f ) * slope - 11.f * jointLoss;
	const float pivot = .14f + .22f * ( 1.f - beat( t, .11f, .29f, .79f, .963f ) ) - .43f * coil -
						.53f * entry + .13f * wind - .14f * slope;
	const auto pelvis = tilt( .037f + .13f * fall, pivot, .101f * slope - .073f * jointLoss );
	float h = 190.f - 29.f * ( 1.f - beat( t, .119f, .266f, .761f, .979f ) ) - 15.f * wind - 32.f * coil -
			  ( off ? 61.f : 46.f ) * fall - 10.f * entry - 11.f * knee - 11.f * knee * give + 6.f * recoil -
			  13.f * load.strain.x - 14.f * beat( t, .219f, .307f, .329f, .396f ) -
			  9.f * beat( t, .772f, .847f, .88f, .951f );
	// Finish over the shorter leg with a C1 compression band. The
	// thigh and calf never change length to rescue an unreachable step.
	for ( int i = 0; i < 2; i++ ) {
		auto hip = simd_act( pelvis, V3{ 0, i ? -17.f : 17.f, 0 } );
		auto delta = V3{ x, y, 0 } + hip - ( i ? l : r ).ankle.at;
		constexpr float span = thigh + calf - 5.f;
		float bound = sqrtf( std::max( 1.f, span * span - simd_length_squared( delta.xy ) ) ) - delta.z;
		float soften = .5f * std::max( 0.f, 18.f - std::abs( bound - h ) );
		h = std::min( h, bound ) - soften * soften / 18.f;
	}
	Frame waist{ V3{ x, y, h }, pelvis };
	const float twist = -.201f * ( 1.f - beat( t, .11f, .29f, .769f, .978f ) ) + .34f * wind +
						( off ? 1.05f : .58f ) * coil - ( off ? .78f : .53f ) * entry + .15f * recoil;
	const float pitch = .084f + .24f * ( 1.f - beat( t, .10f, .26f, .78f, .939f ) ) + wind * .13f +
						coil * ( off ? .36f : .18f ) + fall * ( off ? .76f : .56f ) - .106f * recoil +
						.14f * knee;
	Frame chest{ waist( Z * 31.f ),
				 tilt( pitch, pivot + twist, -.11f * slope + ( off ? .3f : -.15f ) * entry ) };
	const float survey = beat( t, .007f, .085f, .124f, .241f );
	const float bow = beat( t, .46f, .605f, .644f, .769f );
	Frame head{ chest( Z * 71.f ),
				tilt( .211f + .27f * survey + .22f * bow - .16f * recoil,
					  -.36f * survey + .21f * coil + .13f * slope, .224f - .26f * survey - .296f * entry ) };
	return { waist, chest, head, r, l };
}
inline void legs( Fingers& rig, const Gait& carriage ) {
	for ( int i = 0; i < 2; i++ ) {
		int k = i ? LeftThigh : RightThigh;
		float sign = i ? -1.f : 1.f;
		auto s = i ? carriage.left : carriage.right;
		const V3 hip = carriage.waist( sign * 17.f * Y );
		const auto pole = simd_normalize( .33f * carriage.waist.axis( X ) + X + Y * ( .29f * sign ) );
		const auto knee = elbow( hip, s.ankle.at, thigh, calf, pole );
		const auto axis = simd_normalize( simd_cross( s.ankle.at - hip, pole ) );
		rig.link[k] = along( hip, knee, simd_cross( axis, knee - hip ) ).pack();
		rig.link[k + 1] = along( knee, s.ankle.at, simd_cross( axis, s.ankle.at - knee ) ).pack();
		rig.link[k + 2] = s.ankle.pack();
		rig.link[i ? LeftToe : RightToe] = s.toe.pack();
	}
}
inline V3 wrist( Fingers& rig, const Gait& carriage, int slot, V3 goal, V3 pole ) {
	const auto socket = carriage.chest( V3{ 0, slot == LeadArm ? 34.f : -34.f, 53.f } );
	V3 ray = goal - socket;
	float distance = simd_length( ray );
	const float limit = upper + lower - 1.9f;
	const float approach = std::max( 0.f, 1.f - std::abs( distance - limit ) / 11.f );
	const float curl = std::max( 0.f, 1.f - std::abs( distance - 28.f ) / 11.f );
	V3 hand = socket + simd_normalize( ray ) * ( std::clamp( distance, 28.f, limit ) +
												 2.75f * ( curl * curl - approach * approach ) );
	if ( slot == LeadArm ) {
		pole = simd_act( simd_quaternion( X, simd_normalize( ray ) ), pole );
	}
	const auto joint = elbow( socket, hand, upper, lower, pole );
	const auto axis = simd_normalize( simd_cross( hand - socket, pole ) );
	rig.link[slot] = along( socket, joint, simd_cross( axis, joint - socket ) ).pack();
	rig.link[slot + 1] = along( joint, hand, simd_cross( axis, hand - joint ) ).pack();
	return hand;
}
// Digit lengths along each proximal, middle and distal phalanx in cm.
constexpr V3 lengths[] = { { 6.9f, 4.7f, 4.f },
						   { 8.1f, 5.9f, 4.65f },
						   { 8.9f, 6.5f, 4.9f },
						   { 8.2f, 6.1f, 4.6f },
						   { 6.4f, 4.4f, 3.78f } };
// Inhibition rises quickly enough to stop scoring contact on the
// first disabled tick. A heavy casting continues to travel as its
// motor releases. Separate the two effects without another clock.
inline float yielding( float loss ) {
	auto v = std::min( 1.f, -.123f * logf( std::max( .0001f, 1.f - loss ) ) );
	return .11f * loss + .89f * v * v * ( 3.f - 2.f * v );
}
inline V3 swing( V3 from, V3 to, float amount ) {
	if ( amount <= 0.f )
		return from;
	if ( amount >= 1.f )
		return to;
	const auto ray = simd_normalize( from );
	const auto rotation = simd_quaternion( ray, simd_normalize( to ) );
	const auto partial = simd_slerp( tilt( 0.f ), rotation, amount );
	return simd_act( partial, ray ) * mix( simd_length( from ), simd_length( to ), amount );
}
inline void offer( Fingers& rig, Clock c, const Gait& carriage, BodyLoad load ) {
	float t = c.t;
	float lose = yielding( load.strain.x );
	float out = beat( t, .036f, .226f, .438f, .637f );
	float sweep = beat( t, .424f, .60f, .676f, .824f );
	float trail = beat( t, .61f, .74f, .79f, .965f );
	const auto& frame = carriage.chest;
	auto goal = frame( V3{ 67, -89, -29 } );
	const auto elbowLift = c.second ? V3{ 82, -77, 87 } : V3{ 114, -86, 44 };
	goal = mix( goal, frame( elbowLift ), out );
	goal = mix( goal, frame( V3{ c.second ? 99.f : 62.f, -122.f, c.second ? -14.f : 114.f } ), sweep );
	goal += V3{ 17.f * trail, 0, -24.f * trail };
	const auto socket = frame( V3{ 0, -34.f, 53.f } );
	goal = socket + swing( goal - socket, V3{ 17, -52, -102 }, lose );
	const V3 palm = wrist( rig, carriage, OpenArm, goal, frame.axis( V3{ -.8f, -1.26f, -.92f } ) );
	const auto hand = frame
						  .next( {}, tilt( mix( 2.18f - .92f * out + .3f * sweep, 2.84f, lose ),
										   mix( -.32f + .34f * out - .65f * sweep, -.11f, lose ),
										   mix( .43f - .27f * sweep - .36f * out, .25f, lose ) ) )
						  .q;
	// The palm starts facing out and rolls up. The thumb opens later
	// than the middle finger and never shares its curl axis.
	const Frame plate{ palm, simd_mul( hand, simd_quaternion( 3.14159265f, Z ) ) };
	rig.link[OpenHand] = plate.pack();
	for ( int j = 0; j < 5; j++ ) {
		const float offset = j == 0 ? .034f : .008f * ( j - 1 );
		const float bend = .32f - .29f * beat( t, .08f + offset, .24f + offset, .395f, .52f ) +
						   .47f * beat( t, .439f + offset, .542f + offset, .668f, .817f + offset ) +
						   .14f * trail - .072f * lose;
		const float spread = j == 0 ? -.874f - .16f * out : ( j - 2.4f ) * ( .069f + .110f * out );
		float lateral = j == 0 ? -8.1f : ( j - 2.5f ) * 4.6f;
		float at = j == 0 ? 6.3f : 20.1f - .91f * std::abs( j - 2 );
		const auto stub =
			plate.next( V3{ .72f, lateral, at } * 1.27f, tilt( bend, j == 0 ? -.84f : 0.f, -spread ) );
		auto& link = rig.link[Thumb + j];
		link = stub.pack();
		float middle = -1.46f * bend, last = -.84f * bend;
		link.pivot =
			V4{ 1.27f * lengths[j].x, sinf( last ), cosf( last ), 1.27f * ( lengths[j].x + lengths[j].y ) };
		rig.sheet[j] = { cosf( middle ), sinf( middle ), 0, 0 };
	}
}

inline void arm( Fingers& rig, Clock c, const Gait& carriage, BodyLoad load ) {
	const float t = c.t, lose = yielding( load.strain.y ), response = load.pressure.w;
	const auto& frame = carriage.chest;
	const float wind = beat( t, .173f, .436f, .504f, .625f );
	const float extend = beat( t, .475f, .64f, .66f, .801f );
	const float returnArc = beat( t, .658f, .772f, .813f, .986f );
	const auto socket = frame( V3{ 0, 34.f, 53.f } );
	V3 goal = frame( V3{ 2, 73, -29 } );
	goal = mix( goal, frame( c.second ? V3{ 6, 125, 67 } : V3{ -47, 81, 112 } ), wind );
	V3 mark = neutralMark + load.pressure.xyz +
			  V3{ c.second ? 7.42f : 5.13f, c.second ? -2.83f : -3.31f, c.second ? -.82f : .56f };
	auto aim = simd_normalize( mark - socket );
	const auto wristMark = mark - pointLength * aim;
	goal = mix( goal, wristMark, extend ) +
		   V3{ 0, c.second ? 25.f : 39.f, 17.f } * ( 4.f * extend * ( 1.f - extend ) );
	goal += frame.axis( V3{ -1.5f, 28.f, 23.f } ) * returnArc;
	goal += V3{ -19.f, 13.f, 18.f } * response;
	goal = socket + swing( goal - socket, V3{ 18, 42, -102 }, lose );
	const auto palm = wrist( rig, carriage, LeadArm, goal, V3{ 0, 1.f, -.61f } );
	auto spoke = V3{ .428f, .726f, -.706f };
	spoke = mix( spoke, c.second ? V3{ .06f, 1.f, .29f } : V3{ .32f, .21f, .96f }, wind );
	spoke = mix( spoke, aim, beat( t, .487f, .631f, .673f, .79f ) );
	spoke = mix( spoke, V3{ .34f, .81f, .64f }, returnArc );
	spoke += V3{ -.061f, .182f, .241f } * response;
	spoke = swing( spoke, V3{ .29f, .47f, -.88f }, lose );
	// No ornamental point can submerge below the paving. The hinge
	// rolls outward when a broken arm loses its motor.
	spoke = simd_normalize( spoke );
	const float drop = std::clamp( ( palm.z - 4.f ) / pointLength, .0f, .98f );
	if ( spoke.z < -drop ) {
		const auto xy = simd_normalize( spoke.xy ) * sqrtf( 1.f - drop * drop );
		spoke = simd_make_float3( xy, -drop );
	}
	Frame item = along( palm, palm + spoke, V3{ -.36f, -.2f, 1 } );
	item.q = simd_mul( item.q, simd_quaternion( -.72f + .98f * extend - .29f * response + .59f * wind, Z ) );
	rig.link[LeadHand] = item.pack();
	rig.link[Needle] = item.pack();
}
inline Fingers joints( BodyLoad load, float phase, float age = 0.f ) {
	if ( !std::isfinite( simd_length_squared( load.pressure ) + simd_length_squared( load.strain ) ) ||
		 !( age >= 0.f && age <= 1.f ) || simd_any( load.pressure < V4{ -85.f, -38.f, -32.f, -1.f } ) ||
		 simd_any( load.pressure > V4{ 8.f, 46.f, 37.f, 1.f } ) ||
		 simd_any( load.strain < V4{ 0, 0, -1, 0 } ) || simd_any( load.strain > V4{ 1, 1, 1, 1 } ) )
		throw std::invalid_argument( "Invalid Handclasp load" );
	Clock c( phase );
	const float t = c.t;
	Fingers rig{};
	const auto carriage = body( c, load );
	const auto& chest = carriage.chest;
	rig.link[Seat] = carriage.waist.pack();
	rig.link[Rib] = chest.pack();
	rig.link[Helm] = carriage.head.pack();
	legs( rig, carriage );
	offer( rig, c, carriage, load );
	arm( rig, c, carriage, load );
	const float fold = beat( t, .38f, .60f, .657f, .856f );
	const float open = beat( t, .055f, .252f, .31f, .493f );
	const float broken = load.strain.w;
	const float recoil = load.pressure.w;
	Frame rose = chest.next( V3{ -30, -18, 36 }, tilt( -.52f + .12f * fold, .164f + .39f * fold,
													   .38f - .28f * open + .05f * fold ) );
	rig.link[Rose] = rose.pack();
	rig.link[Thorn] =
		rose.next( V3{ 0, -33, 82 }, tilt( -.041f - .39f * fold, .058f - .1f * recoil, .31f * broken ) ).pack();
	rig.link[Stalk] =
		rose.next( V3{ 0, -57, 7 }, tilt( .065f + .15f * open, -.113f, -.13f - .43f * broken ) ).pack();
	rig.link[Crest] = carriage.head.next( V3{ -7, 1, 37 }, tilt( -.17f - .068f * fold ) ).pack();
	rig.link[Pendant] =
		chest.next( V3{ 23, -7, 18 }, tilt( .041f - .38f * fold + .22f * recoil, 0, .2f * open ) ).pack();
	rig.link[Heart] = chest.next( V3{ 16, 6, 36 }, tilt( .07f + .19f * open - .11f * fold ) ).pack();
	rig.link[Mantle] =
		chest.next( V3{ -7, 29, 57 }, tilt( -.17f + .07f * recoil, .09f, .14f + .27f * fold ) ).pack();
	// The dismissed panes shrink about their own hinge. Foreground,
	// occlusion and motion history use identical placement.
	if ( age > 0.f ) {
		for ( unsigned i = 0; i < Count; i++ ) {
			float u = step( age, .008f * float( i ), 1.f );
			auto& f = rig.link[i];
			f.shift.xyz = mix( f.shift.xyz, carriage.chest.at + 32.f * Z, u );
			f.shift.w = u;
		}
	}
	return rig;
}
} // namespace orra::vow
