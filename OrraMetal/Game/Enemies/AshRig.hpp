#pragma once
#include "Game/Enemies/AshSkin.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace orra {
namespace carrion {
inline constexpr int companies = 30, seats = 6;
inline constexpr float turn = 6.283185307179586f;
inline constexpr float commit = .257f;
inline float ease( float t, float a, float b ) {
	const float s = std::clamp( ( t - a ) / ( b - a ), 0.f, 1.f );
	return s * s * ( 3.f - 2.f * s );
}
inline float window( float t, float a, float b, float c, float d ) {
	return ease( t, a, b ) * ( 1.f - ease( t, c, d ) );
}
// The open pennant is broad at shoulder height on the right, with a
// broken trailing edge low on the opposite side. First two places are
// the nearest lower and upper flies. All offsets below are centimetres.
inline constexpr V3 watch[companies] = {
	{ 85, 23, 103 },  { 46, 103, 148 },	 { 52, -124, 69 },	{ 32, 87, 73 },	   { -18, 63, 102 },
	{ 19, -19, 82 },  { -8, -81, 53 },	 { -57, 33, 109 },	{ 24, 115, 108 },  { -37, 75, 135 },
	{ -44, -3, 63 },  { 28, 24, 72 },	 { -11, 156, 100 }, { 13, 57, 149 },   { -11, -93, 92 },
	{ -69, 94, 140 }, { -52, 11, 82 },	 { 57, 70, 86 },	{ -41, -164, 70 }, { -7, 36, 124 },
	{ 23, -56, 48 },  { -46, 108, 101 }, { 31, -6, 112 },	{ -86, 145, 116 }, { -77, -57, 84 },
	{ -11, 186, 77 }, { -54, 94, 66 },	 { 52, 139, 116 },	{ -61, -116, 57 }, { -9, -35, 64 } };
inline bool upper( int j ) {
	return ashUpper( j );
}

// One address per animal and organ. Reserve six bits for measured
// structural wear. The fractional part carries continuous inhibition,
// with at least 192 steps even for the largest address. Metal receives
// the decoded fields. The two histories are never blended as addresses.
inline float encodeFault( int animal, int region, float inhibition, float wear ) {
	const auto address = 1 + animal * AshRegions + region;
	return float( address * 64 ) + roundf( wear * 63.f ) + .75f * inhibition;
}
inline V4 fault( BodyLoad load, int group ) {
	const float packed = load.impairment[group];
	if ( packed == 0.f )
		return {};
	if ( !( packed >= 64.f && packed <= encodeFault( companies * seats, AshRegions - 1, 1.f, 1.f ) ) )
		throw std::invalid_argument( "Invalid Ashmouth impairment" );
	const int address = int( packed ) / 64 - 1;
	const int animal = address / AshRegions;
	const int organ = address % AshRegions;
	const float inhibition = ( packed - floorf( packed ) ) / .75f;
	if ( inhibition > 1.f || ( animal < companies * seats && ashGroup( animal / seats ) != group ) )
		throw std::invalid_argument( "Invalid Ashmouth flight site" );
	const float side = organ == AshLeft ? -1.f : organ == AshRight ? 1.f : 0.f;
	return { float( animal ), float( organ ), inhibition, side * inhibition };
}

struct Flight {
	V3 centre;
	float bank, yaw, pitch, rush, brake, motor, cycle;
};

// Shared support and attention centres. A turn begins with a transient
// bank. The heading follows while the high and low rows keep the middle
// empty. The lower edge sweeps left and back through the original mark.
inline Flight travel( int j, float t, float u, BodyLoad load, float away ) {
	const float seed = float( j ) * 2.39996323f;
	const auto injury = fault( load, ashGroup( j ) );
	const float affected = injury.z * ( int( injury.x ) / seats == j ? 1.f : .29f );
	const float steering = int( injury.y ) == AshFace ? affected : 0.f;
	const float weakness = int( injury.y ) == AshThorax ? affected : 0.f;
	const float balance = int( injury.y ) == AshAbdomen ? affected : 0.f;
	const float twist = injury.w * ( int( injury.x ) / seats == j ? 1.f : .29f );
	const float wet = load.loss.w;
	const bool second = load.pressure.w < 0.f;
	const float stagger = second ? -1.f : 1.f;
	const int lead = second ? 1 : 0;
	if ( second )
		load.pressure.w = -1.f - load.pressure.w;
	const bool high = upper( j ) != second;
	const float delay = j == lead ? 0.f : float( ( j * 7 ) % 19 ) * .00371f;
	const float e = t - delay;
	const float side = high ? 1.f : -1.f;
	const float twitch = u * float( 4 + j % 7 ) + seed;
	const float ion = u * float( 6 + ( j * 3 ) % 8 ) + seed * .7341f;
	const float split = window( e, .064f, .282f, .697f, .927f );
	const float rush = window( e, .28f, .547f, .583f, .905f );
	const float turnOut = ease( e, .474f, .67f );
	const float bankIn = window( e, .223f, .326f, .34f, .462f );
	const float bankOut = window( e, .472f, .562f, .614f, .715f );
	const float drift = window( e, .592f, .689f, .724f, .896f );
	const float direct = window( e, .262f, .442f, .729f, .923f );
	const float seek = ease( e, .276f, .399f );
	const V3 target = load.pressure.xyz;
	const float angle = atan2f( target.y, target.x );
	const V3 along{ cosf( angle ), sinf( angle ), 0.f }, across{ -along.y, along.x, 0.f };
	const float size = ashScale( j, 0 );
	// Acceleration under drag varies with projected area over mass.
	// Permit crosswind drift between course corrections. Wet loads
	// reduce thrust and increase the roll needed for an equal turn.
	const float drag = ( 1.f + .37f * wet ) / size;
	const float crosswind = simd_dot( load.loss.xyz, across );
	const float response = load.strain.y + ( load.strain.z - load.strain.y ) * ease( size, .53f, 2.14f );
	const float flare = window( e, .464f, .581f, .647f, .842f );
	float brake = std::clamp( bankOut + .66f * flare + .51f * load.pressure.w, 0.f, 1.f );
	float motor = std::clamp( .19f + .54f * load.strain.x + .39f * rush + .122f * sinf( twitch ), 0.f, 1.f );
	auto perch = watch[j] + V3{ 14.6f * sinf( twitch ), 10.7f * cosf( ion ) + 5.33f * cosf( twitch ),
								9.36f * sinf( ion ) + 4.44f * cosf( twitch ) };
	// A brief intake compresses the tail and holds its leading edge.
	const float draw = window( e, .028f, .145f, .178f, .332f );
	perch.x -= draw * ( 46.f + 17.51f * sinf( seed ) );
	perch.y *= 1.f - .37f * draw;
	// Split around a raking gap. The two edges approach at different depths.
	const float spread = ( high ? 67.f : -38.f ) + .62f * watch[j].y + 18.f * sinf( ion );
	const float rake = high ? ( second ? 253.f : 232.f ) + 19.f * sinf( seed )
							: ( second ? 97.f : 65.f ) + 15.f * cosf( seed );
	V3 position{ perch.x, perch.y + split * ( spread - perch.y ),
				 perch.z + split * ( rake + 6.f * sinf( twitch ) - perch.z ) };
	const float pass = window( e, .377f, .555f, .56f, .705f );
	const float advance = high ? 11.f + 38.f * cosf( seed ) : 13.6f + 10.7f * cosf( seed );
	const float cross = stagger * ( high ? 63.f + 43.f * sinf( seed ) - 127.f * turnOut
										 : ( j == lead ? 0.f : 46.f * sinf( seed ) ) * 1.26f - 74.f +
											   151.f * ease( e, .428f, .669f ) );
	const float scatter = load.pressure.w * ( high ? 13.f : 60.f );
	const float splay = side * ( 93.f * drift + scatter + 23.f * response );
	const float swish = ( 1.f - .74f * pass ) * 17.f * cosf( twitch );
	const V3 mark = target + along * advance + across * ( cross + swish );
	position.xy +=
		( mark.xy - position.xy ) * rush + across.xy * splay * seek * ( 1.f - ease( e, .78f, .923f ) );
	position.z += rush * ( target.z + 5.6f * cosf( ion ) ) + scatter * .29f + 6.5f * response * split;
	// A sensory failure peels away from the intended lane. A struck
	// motor loses height. An asymmetric wing loss rolls toward the
	// injured side. Tail trim alters pitch and the braking interval.
	const float flutter = .71f + .29f * sinf( ion );
	const float driftCm = ( 5.2f + 1.73f * cosf( ion ) ) * drag * ( 1.f - .42f * rush );
	position += load.loss.xyz * driftCm;
	position += across * ( side * steering * ( 28.f + 53.f * rush ) + twist * ( 15.f + 24.f * rush ) );
	position -= along * ( 49.f * weakness + 25.f * balance + 7.6f * wet ) * rush;
	position.z -= ( 38.f * weakness + 15.f * std::abs( twist ) + drag * 9.7f * wet ) * flutter;
	brake += ( .54f * balance + .32f * steering ) * ( 1.f - brake );
	motor *= 1.f - .73f * weakness - .069f * wet;
	// A continuous pull-up near the known street plane. Preserve one
	// full body radius beneath the articulated tips. Extend the
	// landing legs and recruit the downstroke before skimming.
	const float clearance = 12.f * size + 6.f;
	const float proximity = 1.f - ease( position.z, clearance, clearance + 34.f );
	const float below = std::max( 0.f, clearance + 24.f - position.z );
	position.z += below * below / ( below + 24.f );
	brake += .37f * proximity * ( 1.f - brake );
	motor += .32f * proximity * ( 1.f - motor );
	const float rebound = .24f * sinf( ion ) + .16f * cosf( twitch );
	const float bank = stagger * side * ( .616f * bankIn - .842f * bankOut + .451f * drift ) + rebound +
					   .19f * response + .152f * load.pressure.w * cosf( seed ) + .54f * twist -
					   .043f * drag * crosswind;
	const float pitch = -.103f + .142f * sinf( ion ) - .36f * bankIn * side + .197f * brake +
						.21f * drift * side - .22f * proximity + .407f * balance * flutter + .127f * wet;
	const float normalHeading =
		( j == 0 ? .21f : .812f * sinf( seed + .36f ) ) + .181f * sinf( twitch ) + .188f * cosf( ion );
	const float loop = stagger * side * 3.14159265f * ( ease( e, .543f, .688f ) + ease( e, .77f, .924f ) );
	const float yaw =
		( 1.f - direct ) * normalHeading + angle * direct + loop + .127f * bank + .68f * steering * side;
	// The released flights escape on independent bearings. Keep both
	// histories alive until the last insect has travelled out of sight.
	const float freedom = ease( away, .05f + delay, .95f );
	const float orbit = std::remainder( seed, turn ) + .57f * sinf( ion );
	position += freedom * V3{ ( 257.f + j * 13.6f ) * cosf( orbit ), 779.f * sinf( orbit ),
							  321.f + 118.f * cosf( seed ) + 93.f * ( 1.f - side ) };
	const float rate = float( 61 + ( j * 13 ) % 36 );
	const float cycle = std::remainder( u * rate + seed + .717f * load.strain.x, turn );
	return { position, bank, yaw + freedom * ( orbit + loop - yaw ), pitch - .471f * freedom, rush, brake,
			 motor,	   cycle };
}
inline float heading( BodyLoad load, float t ) {
	return atan2f( load.pressure.y, load.pressure.x ) * window( t, .268f, .407f, .765f, .939f );
}
} // namespace carrion

inline Fingers ashJoints( BodyLoad load, float phase, float away = 0.f ) {
	if ( !( phase >= 0.f && phase <= 2.f && away >= 0.f && away <= 1.f &&
			std::isfinite( simd_dot( load.pressure, load.pressure ) + simd_dot( load.strain, load.strain ) +
						   simd_dot( load.loss, load.loss ) ) &&
			load.loss.w >= 0.f && load.loss.w <= 1.f && simd_length_squared( load.loss.xyz ) <= 64.f ) )
		throw std::invalid_argument( "Invalid Ashmouth flight" );
	const bool idle = phase > 1.f;
	const float t = idle ? 0.f : phase;
	const float u = carrion::turn * ( idle ? phase - 1.f : load.strain.w * .125f );
	Fingers f{};
	f.sheet[0] = { u, carrion::heading( load, t ), 1.f - .999f * carrion::ease( away, .61f, .981f ),
				   load.pressure.w < 0.f ? -1.f - load.pressure.w : load.pressure.w };
	f.sheet[1] = { load.strain.y, load.strain.z, 0, 0 };
	for ( int g = 0; g < 4; ++g ) {
		f.sheet[2 + g] = carrion::fault( load, g );
		f.sheet[7][g] = float( int( load.impairment[g] ) % 64 ) / 63.f;
	}
	f.sheet[6] = load.loss;
	for ( int j = 0; j < carrion::companies; ++j ) {
		const auto a = carrion::travel( j, t, u, load, away );
		const auto roll = simd_quaternion( a.bank, V3{ 1, 0, 0 } );
		const auto pitch = simd_quaternion( a.pitch, V3{ 0, 1, 0 } );
		const auto turn = simd_quaternion( a.yaw, V3{ 0, 0, 1 } );
		f.link[j].rotation = simd_mul( turn, simd_mul( pitch, roll ) ).vector;
		f.link[j].shift = simd_make_float4( a.centre, a.cycle );
		f.link[j].pivot = { a.bank, a.motor, a.rush, a.brake };
	}
	return f;
}
inline V3 ashFocus( BodyLoad load, float phase, int j = 0 ) {
	const float t = phase > 1.f ? 0.f : phase;
	const float u = carrion::turn * ( phase > 1.f ? phase - 1.f : load.strain.w * .125f );
	return carrion::travel( j, t, u, load, 0 ).centre;
}
} // namespace orra
