#pragma once
// Material coordinates in a spherical emitter. A surface of revolution
// rotated by an angle depending only on its axis and radius preserves
// each annulus and the volume measure. Compose two transverse twists.
// Every sample has a persistent identity and a calculable prior point,
// even when its emitter entered between submissions.
#ifdef __METAL_VERSION__
namespace carrier_cloud {
using Point = float3;
#else
#include "Game/Physics/FieldHash.h"
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
namespace carrier_cloud {
using Point = orra::V3;
using std::cos;
using std::sin;
using std::sqrt;
#endif
#ifdef __METAL_VERSION__
constant float tau = 6.28318530717958647692f;
#else
inline constexpr unsigned samples = 384;
inline constexpr float tau = 6.28318530717958647692f;
#endif
struct Material {
	Point birth;
	float rank;
};
// Equal optical area, stratified mass coordinate. A body-centred
// sampling law leaves a diffuse outer region and a dense interior.
inline Material material( unsigned key, unsigned lane, unsigned count ) {
	const unsigned seed = field_sample::mixBits( key + lane * 0x9e3779b9u );
	const float u = ( float( lane ) + .5f ) / float( count );
	const float phi = tau * field_sample::unitSample( seed ^ 0xbd8b2d4fu );
	const float z = 2.f * field_sample::unitSample( seed ^ 0xb61e5823u ) - 1.f;
	const float base = sqrt( ( 1.f - z ) * ( 1.f + z ) );
	const float radius = sqrt( u * sqrt( u ) );
	return { Point{ base * cos( phi ), base * sin( phi ), z } * radius, 2.f * u - 1.f };
}
inline float rate( unsigned key ) {
	return 3.4f + 2.4f * field_sample::unitSample( key ^ 0xd6e8feb9u );
}
inline Point transport( Point p, float phase ) {
	const float a = phase + .92f * p.z * sin( phase );
	const float ca = cos( a ), sa = sin( a );
	const float y = sa * p.x + ca * p.y;
	const float x = ca * p.x - sa * p.y;
	const float b = -phase + .89f * x * sin( phase );
	const float cb = cos( b ), sb = sin( b );
	return Point{ x, cb * y - sb * p.z, sb * y + cb * p.z };
}
// Redistribution is balanced over the full rank interval. At fixed
// total energy a cooler rim can surround a hotter broad-spectrum core.
inline Point spectrum( Point input, float rank ) {
	return input * ( Point{ 1.f, 1.f, 1.f } - Point{ .65f, .91f, .17f } * rank );
}
} // namespace carrier_cloud
