#pragma once
#include "Game/Enemies/ApplauseSkin.h"
#include "Game/Combat/Flexure.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>

namespace orra::applause {
// Axes in cm. Build each hand in its own work space before separating
// the two. A finger and its vessels, nail and rings use the same links.
struct Ray {
	V3 a, b, c, d;
	float width;
};
// Joint centres in the evaluated palm cages. See Art/Anatomy/Applause/Phalanges.json.
inline constexpr Ray hand[2][5] = { { { { 6.23850f, 32.34550f, 110.96480f },
										{ 4.80750f, 27.67150f, 147.06560f },
										{ 11.40600f, 20.42680f, 167.12160f },
										{ 14.90400f, 18.08980f, 182.03280f },
										7.120f },
									  { { 5.84308f, 50.49620f, 113.66800f },
										{ 4.33050f, 49.24980f, 153.08240f },
										{ 10.29300f, 47.14650f, 177.58560f },
										{ 16.73250f, 45.74430f, 195.28720f },
										7.390f },
									  { { 7.05089f, 69.27316f, 109.56960f },
										{ 9.10068f, 70.96160f, 149.07120f },
										{ 16.89150f, 70.23920f, 170.87120f },
										{ 21.90000f, 69.12496f, 185.34640f },
										6.960f },
									  { { 11.44042f, 86.22481f, 104.16320f },
										{ 15.38153f, 96.32087f, 132.24160f },
										{ 19.43551f, 99.31704f, 149.50720f },
										{ 22.37700f, 101.26850f, 161.97680f },
										5.820f },
									  { { 19.11824f, 40.21340f, 48.70400f },
										{ 22.69500f, 13.88320f, 76.95680f },
										{ 25.55700f, -0.83990f, 96.40240f },
										{ 25.47750f, -7.07190f, 115.06320f },
										8.410f } },
									{ { { 6.23850f, 31.89294f, 110.96480f },
										{ 4.80750f, 26.45826f, 144.78531f },
										{ 11.40600f, 19.02846f, 162.89208f },
										{ 14.90400f, 16.68980f, 177.43280f },
										7.120f },
									  { { 5.84100f, 50.48793f, 113.66800f },
										{ 4.33050f, 49.19266f, 153.08240f },
										{ 10.29300f, 46.97781f, 177.58560f },
										{ 16.73250f, 45.48211f, 195.28720f },
										7.390f },
									  { { 7.24114f, 69.27010f, 109.56960f },
										{ 9.60639f, 70.90600f, 149.07120f },
										{ 17.21757f, 70.20490f, 170.87120f },
										{ 22.07841f, 69.11430f, 185.34640f },
										6.960f },
									  { { 12.33628f, 86.09650f, 104.16320f },
										{ 16.98084f, 95.44450f, 132.24160f },
										{ 21.00570f, 98.17100f, 149.50720f },
										{ 23.72989f, 100.11850f, 161.97680f },
										5.820f },
									  { { 19.11750f, 40.21340f, 48.70400f },
										{ 22.69500f, 13.87666f, 76.95680f },
										{ 25.55700f, -1.04731f, 96.40240f },
										{ 25.47750f, -7.64086f, 115.06320f },
										8.410f } } };
inline constexpr V3 X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 };
inline float side( int n ) {
	return n ? 1.f : -1.f;
}
inline constexpr float scale = 1.54f;
inline simd_quatf orient( V3 roll );
inline V3 suspension( int n ) {
	return n ? V3{ .113f, 1.476f, -.116f } : V3{ -.17f, .86f, .293f };
}
inline V3 palm( int n ) {
	return n ? V3{ 54, 187, 156 } : V3{ 71, -194, 133 };
}
inline V3 placed( int n, V3 p ) {
	const V3 offset = V3{ p.x - 6, ( p.y - 58 ) * side( n ), p.z - 90 };
	return palm( n ) + simd_act( orient( suspension( n ) ), offset * scale );
}
inline float ramp( float t, float a, float b ) {
	const float u = std::clamp( ( t - a ) / ( b - a ), 0.f, 1.f );
	return std::clamp( u * u * u * ( 10.f + u * ( 6.f * u - 15.f ) ), 0.f, 1.f );
}
inline float pulse( float t, float a, float b, float c, float d ) {
	return ramp( t, a, b ) - ramp( t, c, d );
}
inline V3 lerp( V3 a, V3 b, float w ) {
	return a + ( b - a ) * w;
}
inline V3 local( V3 p, float angle ) {
	const float c = cosf( angle ), s = sinf( angle );
	return V3{ c * p.x + s * p.y, c * p.y - s * p.x, p.z };
}

enum class Stroke { Swipe, Punch, Slap, Press };
inline Stroke stroke( int n, bool second ) {
	return second ? ( n ? Stroke::Slap : Stroke::Press ) : ( n ? Stroke::Punch : Stroke::Swipe );
}
inline bool leading( int n, bool second ) {
	return n == int( second );
}
inline float commit( bool lead ) {
	return lead ? .132f : .429f;
}
inline float accent( bool lead ) {
	return lead ? .298f : .626f;
}

// Each hand sights the player separately and stops tracking BEFORE it
// rushes in. A hit arrests only that hand. Retirement uses that exact mark.
struct SoftMotion {
	// Signed 8-bit displacements. Keep the simulation in SI units.
	std::array<int8_t, 4> wrist{};
	std::array<int8_t, 10> seam{};
};
struct Aim {
	std::array<uint8_t, 32> sheet{};
	V2 mark[2]{ { 640, 0 }, { 640, 0 } };
	std::array<V4, 10> activation{}; // MCP, PIP, DIP and abduction, or thumb joints and opposition
	V2 caught{};					 // phase of first touch, zero while free
	V4 backing[2]{};				 // Rebound axis and displacement in cm, fixed at entry.
	float pressLift = 0;			 // Signed cm, no XY tracking after commitment.
	std::array<bool, 2> turned{};
	SoftMotion motion{};
	uint32_t disabled = 0, detached = 0;
	V3 withdrawal[2]{}; // loss of travel, guarding, signed radial/ulnar recoil
	combat::FlexMotion flex[2]{};
};
inline float travelTime( const Aim& aim, int n, float t ) {
	return aim.caught[n] > 0 ? std::min( aim.caught[n], t ) : t;
}
inline M4 at( V3 pivot, V3 target, simd_quatf q ) {
	auto m = simd_matrix4x4( q );
	m.columns[3] = simd_make_float4( target - simd_act( q, pivot ), 1 );
	return m;
}
inline simd_quatf orient( V3 roll ) {
	return simd_mul( simd_quaternion( roll.z, Z ),
					 simd_mul( simd_quaternion( roll.y, Y ), simd_quaternion( roll.x, X ) ) );
}

// Lock the clock to the current call. The second two seconds run to
// phase .65, followed by the .85 second reply. A contact that straddles
// this seam must not change speed when the prompt becomes available.
inline float pressSeconds( float t, float caught ) {
	const auto seconds = []( float f ) {
		return std::min( f, .65f ) * ( 2.f / .65f ) + std::max( 0.f, f - .65f ) * ( .85f / .35f );
	};
	return std::max( 0.f, seconds( t ) - seconds( caught ) );
}
inline constexpr float holdSeconds = .308f;
inline M4 supported( int n, V3 centre, simd_quatf pose, const Aim& aim ) {
	const auto& flex = aim.flex[n];
	// The rotation vector is already in actor axes. Rotate around the
	// moving palm centre before translating, never about the actor root.
	const float squared = simd_length_squared( flex.turnRad );
	if ( squared > 0.f ) {
		const float angle = sqrtf( squared );
		pose = simd_mul( simd_quaternion( angle, flex.turnRad / angle ), pose );
	}
	return at( palm( n ), centre + flex.shiftCm, pose );
}
inline M4 flight( int n, float t, bool second, const Aim& aim ) {
	const float s = side( n ), clock = travelTime( aim, n, t );
	const V3 rest = palm( n );
	if ( t <= 0.f || t >= 1.f )
		return supported( n, rest, simd_quaternion( 0.f, Z ), aim );
	const V3 mark{ aim.mark[n].x, aim.mark[n].y, 0 };
	const bool lead = leading( n, second );
	const float gather = ramp( t, lead ? .004f : .207f, commit( lead ) );
	const float follow =
		pulse( t, lead ? .33f : .68f, lead ? .445f : .789f, lead ? .493f : .81f, lead ? .667f : .991f );
	const float drift = pulse( t, .005f, lead ? .064f : .213f, lead ? .122f : .236f, lead ? .248f : .409f );
	const float out = ramp( t, lead ? .312f : .694f, lead ? .604f : .996f );
	const float breathe =
		pulse( t, lead ? .501f : .045f, lead ? .732f : .14f, lead ? .76f : .183f, lead ? 1.f : .292f );
	V3 start, hit, turn, ready, back, twist;
	switch ( stroke( n, second ) ) {
		case Stroke::Swipe: {
			// The palm rolls edge-on, sails out wide and slices back across.
			const float arc = ramp( clock, .201f, .364f );
			start = { -44, -246, 163 };
			ready = { -.22f, .21f, 1.11f };
			hit = mark + V3{ -39 + 18 * sinf( arc * 3.14159265f ), -245 + 434 * arc, 157 - 39 * arc };
			turn = { .13f - .47f * arc, .61f - .42f * arc, 1.16f + .71f * arc };
			back = { 13, -184, 122 };
			twist = { .42f, -.39f, .78f };
			break;
		}
		case Stroke::Punch: {
			const float strike = ramp( clock, .494f, .631f );
			start = { -68, 198, 147 };
			ready = { -.42f, .68f, -.27f };
			hit = mark + V3{ -104 + 59 * strike, 17 + 59 * ( 1 - strike ), 163 + 14 * ( 1 - strike ) };
			turn = { .084f, 1.43f, -.115f - .115f * ( 1 - strike ) };
			back = { 30, 210, 154 };
			twist = { -.38f, -.37f, -.44f };
			break;
		}
		case Stroke::Slap: {
			const float strike = ramp( clock, .18f, .326f );
			start = { -12, 210, 202 };
			ready = { -.54f, .32f, -.78f };
			hit = mark + V3{ -54 + 31 * strike, 147 - 185 * strike, 207 - 68 * strike };
			turn = { -.25f + .41f * strike, .61f, -.68f + .23f * strike };
			back = { 56, 169, 126 };
			twist = { -.26f, .24f, -.94f };
			break;
		}
		case Stroke::Press: {
			const float down = ramp( clock, .516f, .632f );
			start = { 102, -196, 272 };
			ready = { .32f, 1.94f, .156f };
			// Swing the spread thumb across the mark, out of the lateral
			// escape. Settle on the raised heel after a missed press.
			// The final ground allowance begins below the crown catch.
			constexpr float bankIn = .21f;
			// Height from the evaluated loaded heel to its centre in this bank, cm.
			constexpr float heel = 44.30f;
			const V3 offset{ 6 + 5 * down - 18 * ramp( clock, .641f, .701f ), 38 - 22 * down,
							 348 - 307.79f * down + ( heel - 40.21f ) * ramp( clock, .599f, .632f ) };
			hit = mark + simd_act( simd_quaternion( bankIn, Z ), offset );
			turn = { .057f * ( 1 - down ), 1.68f - .109f * down, bankIn + .13f * ( 1 - down ) };
			back = { 102, -202, 198 };
			twist = { .21f, .084f, -.23f };
			break;
		}
	}
	const bool press = stroke( n, second ) == Stroke::Press;
	const float close = ramp( clock, commit( lead ), lead ? .287f : press ? .562f : .633f );
	const float set = ramp( clock, commit( lead ), lead ? .242f : .551f );
	const float bank = sin( .5f * 6.283185307f * out );
	V3 centre = lerp( lerp( rest, start, gather ), hit, close );
	V3 rotation = lerp( ready * gather, turn, set );
	centre = lerp( centre, rest, out ) + drift * V3{ 22, 8 * s, -12 } + breathe * V3{ 37, -19 * s, 23 };
	// Separate the spent palm from the next attack by banking out and
	// up. Never draw the heel straight back through the head.
	centre += ( back - rest ) * follow + bank * V3{ 0, s * ( lead ? 150.f : 98.f ), press ? 116.f : 55.f };
	// The broken radial edge is lower than the heel during the bank.
	// Lift through the crossing before turning the wrist away.
	if ( stroke( n, second ) == Stroke::Swipe )
		centre.z += 52.f * pulse( t, .186f, .279f, .383f, .531f );
	rotation = rotation * ( 1 - out ) + twist * follow + V3{ -.18f * s, .16f, -.11f * s } * breathe;
	if ( aim.caught[n] > 0 && t > aim.caught[n] ) {
		// The support owns the impact and the manifold owns separation.
		// Keep the subsequent bank and the sustained heel load.
		const float u = t - aim.caught[n];
		const float push = pulse( u, .004f, .094f, .113f, .212f );
		const float release = pulse( u, .037f, .151f, .161f, .286f );
		const float keep = 1 - out;
		if ( aim.turned[n] ) {
			const float tail = pulse( u, .032f, .129f, .143f, .262f );
			const float scaleLift = press ? 1.34f : 1.f;
			centre += keep * tail * V3{ -26.f, s * 52.f, scaleLift * 34.f };
			rotation += keep * tail * V3{ s * .19f, -.31f, s * -.08f };
		} else if ( press ) {
			// The ulnar heel rolls down over the crown while the fingers
			// float clear. Only a swept hit receives the surface correction.
			const float age = pressSeconds( t, aim.caught[n] );
			const float a = std::clamp( age / .207f, 0.f, 1.f );
			const float sink = a * a * ( 3.f - 2.f * a );
			const float unseat = ramp( age, holdSeconds, .443f );
			const float peel = ramp( age, holdSeconds, .515f );
			centre += keep * V3{ -7.f * sink - 12.f * peel, -5.f * sink - 9.f * peel,
								 -34.f * sink + 42.f * peel + ( 1.f - unseat ) * aim.pressLift };
			rotation += keep * V3{ -.038f * sink, -.053f * sink + .201f * peel, -.047f * sink + .118f * peel };
		} else if ( stroke( n, second ) == Stroke::Punch ) {
			const float retract = pulse( u, .006f, .068f, .109f, .206f );
			centre +=
				keep * V3{ -75.f * retract - 31.f * release, 26.f * retract + 24.f * release, 5.f * retract };
			rotation += keep * V3{ -.124f * push, .129f * push, .209f * release };
		} else if ( stroke( n, second ) == Stroke::Swipe ) {
			// Catch with the edge, roll over the shoulder, and lift the
			// spent wrist past the last glove on its own outward arc.
			centre += keep * V3{ -58.f * push, 2.f * push, 32.f * release + 22.f * push };
			rotation += keep * V3{ .08f * push, -.21f * release, .17f * push };
		} else {
			const float flick = pulse( u, .010f, .046f, .055f, .115f );
			centre += keep * V3{ -54.f * push - 8.f * flick, -10.f * push + 7.f * flick,
								 27.f * release + 23.f * push + 8.f * flick };
			rotation += keep * V3{ -.184f * push, -.162f * release, -.281f * push };
		}
	}
	rotation += suspension( n ) * ( 1 - gather + out );
	const auto guard = aim.withdrawal[n];
	if ( guard.x > 0.f ) {
		// Loss of carpal function retracts reach. Local guarding has no
		// second independent impulse on the entire suspended assembly.
		const float window = pulse( t, 0.f, .077f, .876f, 1.f );
		const float arc = 4.f * guard.x * ( 1.f - guard.x );
		const V3 refuge = rest + window * V3{ -27.f, 46.f * s, 36.f };
		centre = lerp( centre, refuge, guard.x ) + window * arc * V3{ 0, s * 113.f, 98.f };
		rotation = lerp( rotation, suspension( n ), guard.x );
	}
	centre += aim.backing[n].xyz * float( aim.backing[n].w );
	return supported( n, centre, simd_mul( orient( rotation ), simd_conjugate( orient( suspension( n ) ) ) ),
					  aim );
}
inline std::array<M4, 4> pose( float t, bool second, const Aim& aim = {} ) {
	if ( t <= 0 || t >= 1 )
		return { flight( 0, t, second, aim ), flight( 1, t, second, aim ), matrix_identity_float4x4,
				 matrix_identity_float4x4 };
	// The eye picks up the mark before the skull moves. It holds
	// remarkably still as the first hand crosses. The second stroke
	// brings the face directly forward, under a heavy, slanted brow.
	const float sideBias = second ? 1.f : -1.f;
	const float crouch = pulse( t, .01f, .176f, .282f, .45f );
	const float hold = pulse( t, .071f, .19f, .55f, .894f );
	const float close = pulse( t, .386f, .582f, .701f, .968f );
	const float check = pulse( t, .663f, .769f, .813f, .997f );
	const V3 ear{ -23, 0, 195 };
	const V3 reach{ 18 * hold + 112 * close - 9 * check, sideBias * ( 9 * crouch - 24 * close ),
					14 * crouch + 12 * hold - ( second ? 18.f : 24.f ) * close + 9 * check };
	const V3 turn{ sideBias * ( .127f * crouch - .195f * close + .047f * check ),
				   .355f * hold + .238f * close - .097f * check, sideBias * ( .04f * crouch - .054f * close ) };
	const auto head = at( ear, ear + reach, orient( turn ) );
	return { flight( 0, t, second, aim ), flight( 1, t, second, aim ), head, matrix_identity_float4x4 };
}

// Each ray has staggered flexor and extensor commands. These are
// inputs to the wrist mechanics, never sampled directly by the draw.
inline V2 recruitment( Stroke action, bool lead, float t, int i, int j ) {
	const float trail = .009f * ( i == 4 ? 6 : 3 - i );
	const float delay = trail + ( j == 1 ? 0.f : j == 0 ? .009f : .026f );
	const float cup = pulse( t, ( lead ? .014f : .20f ) + delay, ( lead ? .119f : .36f ) + delay,
							 lead ? .153f : .399f, lead ? .257f : .515f );
	const float peel = pulse( t, ( lead ? .304f : .668f ) + delay, ( lead ? .448f : .793f ) + delay,
							  lead ? .51f : .85f, lead ? .761f : 1.f );
	const float open = pulse( t, ( lead ? .119f : .36f ) + delay, ( lead ? .20f : .497f ) + delay * .45f,
							  lead ? .30f : .658f, lead ? .447f : .794f );
	const float search = pulse( t, .024f + float( i ) * .011f, .186f, .216f, .384f );
	float fold = .31f * cup + .39f * peel + ( lead ? .0f : .117f ) * search;
	if ( action == Stroke::Punch )
		fold = .16f * search + .09f * cup +
			   pulse( t, .294f + delay, .478f + delay, .679f + .37f * delay, .893f - .48f * delay );
	float wide = action == Stroke::Punch ? 0.f : open;
	if ( action == Stroke::Press ) {
		// Suspended tips trail the rising heel, open for contact, then
		// the heel lifts first and each fingertip peels away in turn.
		const float lift = pulse( t, .287f + delay, .439f + delay, .47f, .578f );
		const float unstick = pulse( t, .716f + delay * .22f, .81f, .837f, .992f );
		fold = .24f * lift + .277f * unstick;
		wide = pulse( t, .465f + delay * .5f, .577f, .711f + delay * .22f, .815f );
	}
	return { fold, wide };
}
inline Fingers articulate( const Aim& aim ) {
	Fingers bones{};
	bones.disabled = aim.disabled;
	bones.detached = aim.detached;
	// A float stores three bytes exactly. Keep each span's two displacements
	// separate from the fold weights, also in previous-camera poses.
	const auto packed = [&]( int first ) {
		uint32_t bits = 0;
		for ( int j = 0; j < 3 && first + j < int( aim.motion.seam.size() ); ++j )
			bits |= uint32_t( uint8_t( aim.motion.seam[first + j] ) ) << ( 8 * j );
		return float( bits );
	};
	for ( int i = 0; i < 32; ++i )
		bones.sheet[i / 4][i % 4] = float( aim.sheet[i] ) / 255.f;
	for ( int n = 0; n < 2; n++ ) {
		const auto axes = orient( suspension( n ) );
		const auto dir = [&]( V3 v ) { return simd_make_float4( simd_act( axes, v ), 0 ); };
		auto& pad = bones.pad[n];
		pad = { simd_make_float4( palm( n ), packed( 6 * n ) ), dir( X ), dir( Y ), dir( Z ) };
		pad.up.w = packed( 6 * n + 3 );
		pad.front.w = float( aim.motion.wrist[2 * n] ) * ( 4.9f / 127.f );
		pad.side.w = float( aim.motion.wrist[2 * n + 1] ) * ( 4.9f / 127.f );
		const float s = side( n );

		for ( int i = 0; i < 5; ++i ) {
			const auto& r = hand[n][i];
			const V3 sites[] = { placed( n, r.a ), placed( n, r.b ), placed( n, r.c ), placed( n, r.d ) };
			V3 base = sites[0];
			const auto& load = aim.activation[5 * n + i];
			for ( int j = 0; j < 3; j++ ) {
				const auto rest = orient( suspension( n ) );
				const auto direction =
					simd_act( simd_conjugate( rest ), simd_normalize( sites[j + 1] - sites[j] ) );
				const float fold = load[j], wide = load.w;
				simd_quatf q;
				if ( i == 4 ) {
					// Oppose the thumb around the radial saddle. Keep it
					// clear of the distal pads until the final roll.
					const V3 goals[] = {
						{ .446f, -.442f * s, .784f }, { .565f, .283f * s, .774f }, { .351f, .91f * s, .226f } };
					const auto gather = simd_quaternion( direction, simd_normalize( goals[j] ) );
					const V3 spread{ .027f, -.99f * s, .19f };
					const auto under = simd_quaternion( direction, simd_normalize( spread ) );
					const auto identity = simd_quaternion( 0.f, X );
					q = simd_mul( simd_slerp( identity, gather, fold ),
								  simd_slerp( identity, under, wide * .71f ) );
				} else {
					const float tilt = atan2f( direction.x, simd_length( direction.yz ) );
					const float fan = atan2f( -direction.y, direction.z );
					const float bend[] = { 1.762f, 3.582f, 4.894f };
					const float flatten = .002f;
					const float angle =
						( bend[j] - tilt + .035f * ( i - 1 ) ) * fold + wide * ( flatten - tilt );
					const float spread = wide * ( 1.53f - i ) * .082f * s - fold * fan;
					q = simd_mul( simd_quaternion( fan + spread, X ),
								  simd_mul( simd_quaternion( angle, Y ), simd_quaternion( -fan, X ) ) );
				}
				auto& bone = bones.link[3 * ( 5 * n + i ) + j];
				q = simd_mul( rest, simd_mul( q, simd_conjugate( rest ) ) );
				bone.rotation = q.vector;
				bone.shift = simd_make_float4( base - simd_act( q, sites[j] ), fold );
				bone.pivot = simd_make_float4( sites[j], r.width * scale );
				base += simd_act( q, sites[j + 1] - sites[j] );
			}
		}
	}
	return bones;
}
} // namespace orra::applause
