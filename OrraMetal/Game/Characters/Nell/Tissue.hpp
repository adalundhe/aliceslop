#pragma once
#ifndef __METAL_VERSION__
#include "Game/Runtime/Shared.h"
#include <cmath>
namespace orra {
using FleshVec = V3;
#else
using FleshVec = float3;
#endif

// Local response to the owner's stroke. X is mandibular rotation (radians)
// or axial compression (cm). Y is the delayed throat response (cm).
// Z is roll of the rib wall in cm. W is the one retiring echo's age.
#ifndef __METAL_VERSION__
inline V4 tissueDrive( int action, float phase, float elapsed = 0 ) {
	const float t = phase >= 1.f ? phase - 1.f : phase;
	const auto ramp = [&]( float a, float b ) { return 1 - lightFalloff( ( t - a ) / ( b - a ) ); };
	const auto arc = [&]( float a, float b, float c, float d ) { return ramp( a, b ) - ramp( c, d ); };
	if ( action == 4 )
		return { 0, 0, 0, elapsed };
	if ( action == 2 || action == 3 )
		return { 0, 0, 0, elapsed };
	const float draw = arc( .06f, .44f, .48f, .64f );
	const float commit = arc( .49f, .648f, .683f, .98f );
	const float recoil = arc( .683f, .78f, .795f, 1.f );
	if ( action == 22 )
		return { 0, 0, 0, elapsed };
	if ( action == 12 || action == 31 )
		return { 0, 0, 0, elapsed };
	if ( action == 23 )
		return { 0, 0, 0, elapsed };
	if ( action == 36 ) {
		const float jaw = ( phase >= 1 ? .22f : .164f ) * commit - .123f * draw - .038f * recoil;
		return { jaw, 1.71f * arc( .53f, .70f, .735f, .96f ) - .56f * draw,
				 1.37f * draw - 1.9f * commit + .38f * recoil, elapsed };
	}
	if ( action == 21 ) {
		const float flinch = arc( .084f, .273f, .328f, .475f );
		const float snap = arc( .405f, .621f, .694f, .873f );
		// The chamber catches two distinct bearings before the hands commit.
		const float catchFirst = arc( .016f, .104f, .136f, .225f );
		const float catchNext = arc( .288f, .388f, .436f, .53f );
		const float catchBreath = arc( .571f, .69f, .717f, .893f );
		const float aperture =
			( .832f * catchFirst + catchNext + .214f * catchBreath ) * lightFalloff( elapsed / .21f );
		return { .28f * flinch + ( phase > 1 ? .51f : .42f ) * snap - .12f * recoil, aperture, 0, elapsed };
	}
	if ( action == 7 ) {
		// The pale and dark folds carry opposite signed weights. Gather
		// twice on the broken call, once under the held shoulders on the repeat.
		const float throat =
			phase >= 1.f
				? -.29f * arc( .041f, .226f, .474f, .59f ) + .377f * arc( .505f, .633f, .708f, .812f ) +
					  .152f * arc( .827f, .874f, .884f, .969f )
				: -.19f * arc( .025f, .105f, .146f, .214f ) + .119f * arc( .141f, .188f, .212f, .279f ) -
					  .237f * arc( .235f, .427f, .458f, .584f ) + .315f * arc( .485f, .626f, .675f, .807f ) -
					  .069f * arc( .783f, .835f, .857f, .95f );
		return { throat, 0, 0, 0 };
	}

	if ( action == 19 ) {
		// A dry double intake on the first question. On the second,
		// hold an open mouth and let the throat catch after the jaw.
		const bool second = phase >= 1.f;
		float bite =
			second ? .083f * arc( .041f, .214f, .366f, .503f ) + .226f * arc( .436f, .572f, .676f, .91f ) -
						 .032f * arc( .728f, .852f, .874f, .99f )
				   : .06f * arc( .082f, .194f, .23f, .33f ) - .044f * arc( .235f, .388f, .446f, .555f ) +
						 .172f * arc( .468f, .613f, .706f, .965f );
		float larynx = second ? 1.15f * arc( .121f, .268f, .413f, .565f ) -
									1.86f * arc( .529f, .658f, .714f, .836f ) +
									.74f * arc( .768f, .871f, .897f, .991f )
							  : .64f * arc( .12f, .23f, .27f, .39f ) + 1.43f * arc( .32f, .51f, .56f, .705f ) -
									1.25f * arc( .613f, .74f, .79f, .984f );
		float shoulder =
			second ? 1.35f * arc( .032f, .276f, .43f, .56f ) - 2.97f * arc( .452f, .609f, .69f, .966f )
				   : -1.35f * arc( .09f, .322f, .393f, .559f ) + 2.31f * arc( .433f, .67f, .765f, .995f );
		return { bite, larynx, shoulder, elapsed };
	}
	float compression = .39f * commit - .216f * draw - .079f * recoil;
	if ( action == 14 )
		compression = .4f * arc( .42f, .625f, .74f, .98f ) - .13f * draw;
	return { compression, 0, 0, 0 };
}
inline V4 actorResponse( int action, float phase ) {
	const bool repeat = phase >= 1;
	const float t = phase - float( repeat );
	auto arc = [&]( float a, float b, float c, float d ) {
		return lightFalloff( ( t - c ) / ( d - c ) ) - lightFalloff( ( t - a ) / ( b - a ) );
	};
	if ( action == 23 )
		return V4{};
	if ( action == 36 ) {
		float lid = repeat ? .91f * arc( .09f, .36f, .412f, .59f ) - .48f * arc( .61f, .69f, .72f, .87f )
						   : -.54f * arc( .108f, .195f, .22f, .31f ) + arc( .34f, .54f, .693f, .92f );
		return { 0, 0, 0, lid };
	}
	if ( action == 21 ) {
		const float draw = arc( .06f, .247f, .293f, .435f ) - .74f * arc( .332f, .43f, .451f, .631f );
		const float toss = arc( .421f, .598f, .63f, .792f ) - .69f * arc( .678f, .787f, .819f, .981f );
		return { -5.2f * draw - 9.2f * toss, ( repeat ? 1.f : -1.f ) * ( 6.7f * draw - 4.8f * toss ),
				 1.6f * draw + 2.81f * toss,
				 1.52f * arc( .29f, .37f, .398f, .58f ) - 1.84f * arc( .65f, .725f, .76f, .962f ) };
	}
	if ( action != 19 )
		return {};
	float lip = repeat ? 1.12f * arc( .042f, .214f, .405f, .49f ) - .86f * arc( .45f, .617f, .69f, .857f )
					   : -.57f * arc( .097f, .261f, .326f, .416f ) + .95f * arc( .385f, .58f, .712f, .906f );
	float brace = repeat ? -.46f * arc( .05f, .211f, .38f, .56f ) + arc( .44f, .54f, .685f, .939f )
						 : -.89f * arc( .042f, .258f, .33f, .501f ) + .81f * arc( .434f, .61f, .721f, .951f );
	float drag = repeat ? -3.1f * arc( .15f, .354f, .414f, .642f ) + 6.7f * arc( .499f, .692f, .735f, .938f ) -
							  1.08f * arc( .841f, .921f, .93f, 1 )
						: 2.16f * arc( .167f, .38f, .47f, .657f ) - 4.45f * arc( .527f, .735f, .78f, .985f );
	float eye = repeat ? arc( .146f, .384f, .736f, .903f ) : -arc( .242f, .501f, .76f, .972f );
	return { lip, brace, drag, eye };
}
#endif

// Rotate the inset arch in its own oblique frame. The lateral component
// along the hinge is invariant. Add a small forward glide as the jaw opens.
inline FleshVec hingeDelta( FleshVec p, FleshVec front, FleshVec up, float angle ) {
#ifdef __METAL_VERSION__
	float x = dot( p, front ), z = dot( p, up ), s = sin( angle ), c = cos( angle ) - 1;
#else
	float x = simd_dot( p, front ), z = simd_dot( p, up ), s = sinf( angle ), c = cosf( angle ) - 1;
#endif
	return ( x * c + z * s ) * front + ( z * c - x * s ) * up;
}
inline FleshVec tissueOffset( FleshVec p, float material, float group, float weight, int action, V4 drive,
							  bool normal ) {
	const FleshVec X{ 1, 0, 0 }, Z{ 0, 0, 1 };
	if ( action == 19 && group == 4 && material >= 38 && material <= 40 ) {
		const float a = drive.x * weight;
		const FleshVec relative = normal ? p : p - FleshVec{ 12, 0, 158 };
		return hingeDelta( relative, X, Z, a ) + ( normal ? 0.f : 27.f * a * a ) * X;
	}
	if ( action == 36 ) {
		if ( group == 2 ) {
			const FleshVec front{ .987778f, .153332f, -.027996f };
			const FleshVec up{ -.004919f, .210193f, .977648f };
			if ( normal )
				return hingeDelta( p, front, up, drive.x * weight );
			const FleshVec relative = p - FleshVec{ 22.77f, -.15f, 174.6f };
			return hingeDelta( relative, front, up, drive.x * weight ) +
				   ( 11.f * drive.x * drive.x * weight ) * front;
		}
		if ( !normal && group == 1 && material >= 39 && material <= 40 )
			return FleshVec{ weight * drive.z, .053f * weight * drive.y * p.y, weight * drive.y };
	} else if ( action != 19 && !normal && ( material == 39 || material == 40 ) ) {
		return X * ( weight * drive.x );
	}
	return FleshVec{ 0, 0, 0 };
}
// Displacement in the creature frame, before the local rigid transforms.
// Side-specific expressions stay continuous at all section borders.
inline FleshVec responseOffset( V4 position, V4 uv, int action, V4 drive, V4 response ) {
	const auto p = position.xyz;
	const float side = p.y < 0 ? -1.f : 1.f;
	const float lat = side * p.y;
	const float mat = position.w;
	if ( action == 36 && uv.w == 2 && uv.y >= 99 && uv.y <= 101 ) {
		const float edge = uv.y - 100.f;
		const float lid = ( edge < 0 ? -1.f : 1.f ) * edge;
		return ( FleshVec{ -.004919f, .210193f, .977648f } * ( .511f * edge ) -
				 FleshVec{ .987778f, .153332f, -.027996f } * ( .152f * lid ) ) *
			   ( ( p.y > 0 ? .8f : 1.f ) * response.w );
	}
	if ( action == 21 && uv.w == 3 && uv.y >= 340.f && uv.y <= 341.f ) {
		const float bias = p.y / ( lat + 9.f );
		return ( .37f * ( uv.y - 340.f ) ) *
			   FleshVec{ response.x + bias * response.w, response.y, response.z - bias * response.w };
	}
	if ( action != 19 )
		return FleshVec{};
	if ( uv.w == 4 ) {
		if ( uv.y == 54.f )
			return FleshVec{};
		if ( mat == 37 || mat == 32 ) {
			float free = lightFalloff( ( p.z - 97 ) / 64 ) * ( 1 - lightFalloff( ( lat - 25 ) / 11 ) );
			return FleshVec{ .44f, -1, .38f } * ( response.z * free );
		}
		float free = lightFalloff( ( p.z - 152 ) / 7 ) * lightFalloff( ( 145 - p.z ) / 4 ) *
					 ( 1 - lightFalloff( ( p.x - 18 ) / 9 ) );
		float pad = lightFalloff( ( lat - 8 ) / 9 ) * ( 1 - lightFalloff( ( lat - 2 ) / 6 ) ) * free;
		float lift = ( .48f + side * .52f ) * response.x;
		return FleshVec{ .31f * response.x, side * ( response.y * .85f + .32f * lift ),
						 .92f * lift + .49f * response.x } *
			   pad;
	}
	if ( uv.w == 0 ) {
		float throat = lightFalloff( ( lat - 7 ) / 12 ) * lightFalloff( ( p.z - 124 ) / 9 ) *
					   lightFalloff( ( 106 - p.z ) / 13 );
		const FleshVec gather =
			FleshVec{ 1.6f * drive.y, p.y * .081f * response.y, 1.86f * response.y } * throat;
		const FleshVec shoulder{ 0, 0, side * .95f * drive.z };
		if ( uv.y == -13 || uv.y == -15 )
			return gather;
		if ( uv.y == -14 )
			return shoulder;
		if ( uv.y >= 32 && uv.y <= 36 ) {
			float t = uv.y - 32;
			float curl = uv.z * ( ( .96f - .125f * t ) * response.y + ( .09f + .095f * t ) * drive.y );
			return shoulder + ( gather - shoulder ) * uv.x +
				   FleshVec{ 2.14f * curl, side * .63f * curl, ( .67f - .36f * t ) * curl };
		}
		if ( uv.y == -12 ) {
			float load = lightFalloff( ( p.z - 143 ) / 12 ) * ( 1 - lightFalloff( ( p.z - 54 ) / 45 ) );
			return FleshVec{ 1.73f * response.y, .031f * response.y * p.y,
							 drive.z * .026f * p.y + .7f * drive.y } *
				   load;
		}
	}
	if ( uv.w == 2 || uv.w == 3 ) {
		if ( uv.y == 53.f ) {
			float lead = response.w * side;
			return FleshVec{ .41f * lead, 2.54f * response.w, 1.44f * lead };
		}
	}
	return FleshVec{};
}
#ifndef __METAL_VERSION__
}
#endif
