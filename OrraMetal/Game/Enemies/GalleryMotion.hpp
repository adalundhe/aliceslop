#pragma once
#include "Game/Runtime/Shared.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace orra::fall {
struct FallKey {
	float t;
	float value[14];
};
inline constexpr FallKey keys[] = {
	FallKey{ 0, { -45, 151, 68, 102, 148, 177, -162, 0, -55, 0, 150, 0, 48, 0 } },
	FallKey{ .060f, { -54, 148, 71, 99, 146, 178, -162, 0, -55, 0, 150, 0, 48, 0 } },
	FallKey{ .118f, { -42, 154, 62, 96, 142, 174, -162, 0, -55, 0, 150, 0, 134, 31 } },
	FallKey{ .166f, { -22, 166, 64, 100, 149, 174, -162, 0, -55, 0, 150, 0, 207, 0 } },
	FallKey{ .214f, { -8, 170, 63, 101, 154, 179, -113, 11, -55, 0, 150, 0, 207, 0 } },
	FallKey{ .265f, { 8, 176, 57, 101, 156, 183, -91, 0, -55, 0, 150, 0, 207, 0 } },
	FallKey{ .352f, { 8, 176, 57, 101, 156, 183, -91, 0, -55, 0, 150, 0, 207, 0 } },
	FallKey{ .406f, { 16, 150, 61, 95, 146, 177, -91, 0, -31, 14, 150, 0, 207, 0 } },
	FallKey{ .442f, { 29, 139, 62, 93, 136, 171, -91, 0, 9, 0, 150, 0, 207, 0 } },
	FallKey{ .472f, { 52, 151, 59, 92, 133, 169, -76, 9, 9, 0, 176, 15, 240, 43 } },
	FallKey{ .497f, { 90, 176, 60, 96, 129, 165, -55, 26, 9, 0, 241, 42, 294, 86 } },
	FallKey{ .536f, { 155, 190, 60, 89, 122, 153, 0, 39, 65, 40, 352, 69, 390, 131 } },
	FallKey{ .568f, { 216, 174, 61, 86, 118, 143, 73, 56, 132, 51, 432, 50, 465, 175 } },
	FallKey{ .607f, { 292, 140, 56, 89, 115, 130, 152, 27, 213, 26, 500, 0, 563, 158 } },
	FallKey{ .633f, { 329, 127, 60, 82, 110, 128, 164, 0, 248, 0, 500, 0, 607, 142 } },
	FallKey{ .650f, { 339, 122, 64, 81, 110, 127, 164, 0, 248, 0, 500, 0, 619, 110 } },
	FallKey{ .673f, { 344, 116, 66, 82, 110, 128, 164, 0, 248, 0, 500, 0, 628, 74 } },
	FallKey{ .704f, { 341, 115, 62, 82, 110, 128, 164, 0, 248, 0, 500, 0, 615, 65 } },
	FallKey{ .741f, { 314, 134, 55, 89, 119, 136, 164, 0, 248, 0, 500, 0, 550, 13 } },
	FallKey{ .761f,
			 { 289.54f, 140.86f, 53.19f, 93.19f, 124.07f, 140.2f, 164, 0, 205.06f, 30.83f, 500, 0, 537, 0 } },
	FallKey{ .768f, { 279, 143, 53, 94, 125, 142, 164, 0, 183, 37, 500, 0, 537, 0 } },
	FallKey{
		.777f,
		{ 263.5f, 145.65f, 53.17f, 94.25f, 125.37f, 145.31f, 164, 0, 144.44f, 27.85f, 486.5f, 7.1f, 537, 0 } },
	FallKey{ .796f, { 225, 151, 54, 95, 126, 153, 164, 0, 79, 0, 423, 28, 478, 17 } },
	FallKey{ .823f, { 163, 160, 55, 98, 134, 160, 103, 33, 79, 0, 322, 0, 349, 40 } },
	FallKey{ .858f, { 89, 171, 60, 100, 141, 164, -19, 31, 79, 0, 322, 0, 210, 0 } },
	FallKey{ .884f, { 40, 178, 59, 99, 148, 169, -100, 0, 27, 19, 241, 30, 210, 0 } },
	FallKey{ .910f, { 2, 161, 64, 101, 145, 174, -100, 0, -55, 0, 150, 0, 210, 0 } },
	FallKey{ .939f, { -29, 146, 66, 96, 143, 176, -136, 15, -55, 0, 150, 0, 132, 21 } },
	FallKey{ .968f, { -46, 153, 69, 102, 150, 179, -162, 0, -55, 0, 150, 0, 48, 0 } },
	FallKey{ 1, { -45, 151, 68, 102, 148, 177, -162, 0, -55, 0, 150, 0, 48, 0 } },
};
struct Targets {
	V3 pelvis;
	V4 bend;
	V3 sole[2], palm[2];
	V4 clearance;
	float release, reach, gather, catching;
};
inline float ease( float x ) {
	x = std::clamp( x, 0.f, 1.f );
	return x * x * x * ( 10.f + x * ( 6.f * x - 15.f ) );
}
inline float span( float t, float a, float b, float c, float d ) {
	return ease( ( t - a ) / ( b - a ) ) - ease( ( t - c ) / ( d - c ) );
}
inline Targets targets( float t ) {
	if ( !( t >= 0 && t <= 1 ) )
		throw std::invalid_argument( "Third Balcony fall phase" );
	constexpr int last = int( sizeof( keys ) / sizeof( keys[0] ) ) - 1;
	int i = 0;
	while ( i < last - 1 && keys[i + 1].t <= t )
		++i;
	const auto& a = keys[i];
	const auto& b = keys[i + 1];
	const float h = b.t - a.t, q = ( t - a.t ) / h;
	// A stationary contact retains a zero tangent on both sides of
	// the knot. Through motion uses the harmonic mean of two speeds.
	const auto slope = []( int k, int j ) {
		if ( k <= 0 || k >= last )
			return 0.f;
		const auto& p = keys[k - 1];
		const auto& m = keys[k];
		const auto& n = keys[k + 1];
		const float left = ( m.value[j] - p.value[j] ) / ( m.t - p.t );
		const float right = ( n.value[j] - m.value[j] ) / ( n.t - m.t );
		return left * right <= 0 ? 0.f : 2.f * left * right / ( left + right );
	};
	float x[14]{};
	for ( int j = 0; j < 14; ++j ) {
		const float slope0 = h * slope( i, j ), slope1 = h * slope( i + 1, j );
		x[j] = a.value[j] + q * q * ( 3 - 2 * q ) * ( b.value[j] - a.value[j] ) +
			   q * ( 1 - q ) * ( ( 1 - q ) * slope0 - q * slope1 );
	}
	const float rise = span( t, .085f, .265f, .352f, .471f );
	const float reach = span( t, .49f, .637f, .688f, .761f );
	const float free = span( t, .422f, .57f, .68f, .908f );
	const float gather = span( t, .697f, .798f, .856f, .963f );
	const float check = span( t, .586f, .66f, .704f, .763f );
	const float sway = span( t, .069f, .155f, .204f, .265f );
	// A split push, a short free interval, then one hand arrests the
	// travel. During flight the hip collects above a ballistic centre.
	if ( t > .497f && t < .607f ) {
		const float f = ( t - .497f ) / .11f, g = f * ( 1.f - f );
		constexpr float seconds = .11f * 2.06f / .65f;
		const float arc = 176.f - 36.f * f + 490.5f * seconds * seconds * g;
		const float w = 16.f * g * g;
		x[1] += w * ( arc + 11.f * w - x[1] );
	}
	Targets out{};
	out.pelvis = { x[0], 21.f - 14.f * free - 6.f * rise + 11.f * gather + 8.f * sway, x[1] };
	out.bend = V4{ x[2], x[3], x[4], x[5] } * .01745329252f;
	out.sole[0] = { x[6], -59.f, 18.f + x[7] };
	out.sole[1] = { x[8], 80.f, 18.f + x[9] };
	out.palm[0] = { x[10], -110.f, 8.f + x[11] };
	out.palm[1] = { x[12], 97.f - 97.f * reach, 8.f + x[13] };
	out.clearance = V4{ x[7], x[9], x[11], x[13] };
	out.release = free;
	out.reach = reach;
	out.gather = gather;
	out.catching = check;
	return out;
}
} // namespace orra::fall
