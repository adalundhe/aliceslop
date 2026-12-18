#pragma once
#ifdef __METAL_VERSION__
namespace daylight {
using Channels = float4;
using Direction = float3;
#else
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
namespace orra::daylight {
using Channels = V4;
using Direction = V3;
using std::max;
using std::min;
#endif

// Hemispherical irradiance of an isotropic sky relative to an
// unobstructed horizontal receiver. A volume uses mean visibility
// and half the sphere. Vertical rain interception is independent.
inline float cloudProjection( float normalZ, float visible ) {
	return max( 0.f, min( visible, 1.f ) ) * max( 0.f, min( .5f * normalZ + .5f, 1.f ) );
}

// RGBA8Unorm with horizontal first moments centred on code 128.
// A surface passes its unit shading normal. A volume passes zero.
// The geometric normal used to select donors is deliberately separate.
inline float access( Channels q, Direction n ) {
	if ( !( q.w > 0.f ) )
		return 0.f;
	if ( n.x == 0.f && n.y == 0.f )
		return n.z > 0.f ? q.z : q.w;
	const float z = max( 0.f, min( n.z, 1.f ) );
	const float h = ( ( q.x - 128.f / 255.f ) * n.x + ( q.y - 128.f / 255.f ) * n.y ) * ( 255.f / 254.f );
	// Integrate a linear fit to incident visibility on a sky hemisphere.
	// The side coefficient is 8/pi - 3. Below the horizon, approach
	// the mean as the receiving side turns toward the ground.
	const float side = q.w - .45352091f * ( q.z - q.w ) * ( 1.f + min( n.z, 0.f ) );
	const float f = side + z * ( q.z - side ) + h;
	// 2m <= (1+z) F <= 2m + 1-z follows by integrating the positive
	// cosine over both the visible sky and its invisible complement.
	const float twice = 2.f * ( h + z * q.z );
	const float D = 1.f + z;
	const float projected = max( twice, min( f * D, twice + ( 1.f - z ) ) );
	return max( 0.f, min( projected / D, 1.f ) );
}
}
