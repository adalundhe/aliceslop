#pragma once
#include "Engine/Physics/Collision/RigidGeometry.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/PorousMaterial.hpp"

namespace orra::physics {
// Volume and inertia are those of the collision primitive, with uniform
// mass distribution. Effective moving mass at a contact is a separate quantity.
inline float volumeM3( const Shape& shape ) {
	rigid::validate( shape );
	const auto h = shape.halfCm * .01f;
	return shape.kind == Geometry::Sphere ? 4.f * std::numbers::pi_v<float> / 3.f * h.x * h.x * h.x
										  : 8.f * h.x * h.y * h.z;
}
namespace rigid {
inline float dryKg( float volume, float densityKgM3 ) {
	if ( !( densityKgM3 >= .001f && densityKgM3 <= 1.e6f ) )
		throw std::invalid_argument( "Invalid rigid density" );
	return densityKgM3 * volume;
}
} // namespace rigid
inline float massKg( const Shape& shape, float densityKgM3 ) {
	return rigid::dryKg( volumeM3( shape ), densityKgM3 );
}
inline float massKg( const Body& body ) {
	const float volume = volumeM3( body.shape );
	const float dry = rigid::dryKg( volume, body.densityKgM3 );
	if ( body.poreKg == 0. )
		return dry;
	if ( !( body.poreKg > 0. && body.poreKg <= porous::capacityKg( body.material, volume ) ) )
		throw std::invalid_argument( "Rigid pore mass exceeds material storage" );
	return float( double( dry ) + body.poreKg );
}
inline float bulkDensityKgM3( const Body& body ) {
	if ( body.poreKg == 0. )
		return body.densityKgM3;
	return massKg( body ) / volumeM3( body.shape );
}
// A source can return this pre-force state to the integrator. Transfer
// changes momentum at acquisition. The remaining force increments are
// continuous and still use the solver's two half kicks.
struct MassExchange {
	V3 velocityMps{}, angularRadS{};
	double liquidKg{}, rainKg{}, evaporatedKg{};
};
namespace rigid {
inline V3 diagonalKgM2( const Shape& shape, float mass ) {
	const V3 h = .01f * shape.halfCm;
	const V3 sq = h * h;
	return shape.kind == Geometry::Sphere ? ( .4f * mass ) * sq : ( mass / 3.f ) * ( sq.yzx + sq.zxy );
}
} // namespace rigid
inline V3 inertiaKgM2( const Body& body ) {
	return rigid::diagonalKgM2( body.shape, massKg( body ) );
}
// Input a world-space torque (or angular impulse) in SI units.
inline V3 inverseInertia( const Body& body, V3 torqueWorld ) {
	const auto q = simd_quaternion( body.rotation );
	return simd_act( q, simd_act( simd_conjugate( q ), torqueWorld ) / inertiaKgM2( body ) );
}
inline void impulse( Body& body, V3 impulseNs, V3 atCm ) {
	rigid::check( body );
	if ( !rigid::bounded( atCm, 1.e7f ) || !rigid::bounded( impulseNs, 1.e10f ) )
		throw std::invalid_argument( "Invalid point impulse" );
	const float mass = massKg( body );
	if ( simd_all( impulseNs == V3{} ) )
		return;
	const V3 moment = simd_cross( .01f * ( atCm - body.positionCm ), impulseNs );
	const auto angular = body.angularRadS + inverseInertia( body, moment );
	const auto velocity = body.velocityMps + impulseNs / mass;
	if ( !rigid::bounded( angular, 1.e4f ) || !rigid::bounded( velocity, 1.e4f ) )
		throw std::invalid_argument( "Rigid impulse exceeds motion range" );
	body.angularRadS = angular;
	body.velocityMps = velocity;
	body.sleepTicks = 0;
	body.asleep = false;
}
} // namespace orra::physics
