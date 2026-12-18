#pragma once
#include "Game/Physics/StreetFilm.hpp"
#include "Game/Physics/Rigid.hpp"
#include "Game/Physics/StreetFace.hpp"
#include "Engine/Physics/Collision/RigidGeometry.hpp"
#include "Game/Core/EngineBindings.hpp"

namespace orra::physics::street_film {
// Use the colliding shape's projected footprint, never its artwork or the
// area of the entire cell. This is a hydrodynamic upper bound for the
// squeezed layer beneath a tipped block, not a measured material patch.
inline float footprint( const Body& b ) {
	const V3 h = b.shape.halfCm * .01f;
	if ( b.shape.kind == Geometry::Sphere )
		return float( std::numbers::pi ) * h.x * h.x;
	const auto basis = rigid::frame( b.positionCm, b.shape, b.rotation );
	const auto projection = simd_abs( basis.local( V3{ 0, 0, 1 } ) );
	return 4.f * simd_dot( projection, h.yzx * h.zxy );
}
inline Receipt exchange( StreetFilm& film, RigidWorld& world, const Body& b, const Collision& h,
						 std::span<const Collider> fixed ) {
	if ( b.asleep || h.normal.z <= 0.f )
		return {};
	const float normal = simd_dot( h.normal, h.impulseNs );
	if ( !( normal > 0.f ) )
		return {};
	// The material address and the shear footprint must resolve the
	// same edge. A positive component of a diagonal is insufficient.
	const auto it = std::lower_bound( fixed.begin(), fixed.end(), h.b,
									  []( const Collider& item, uint64_t id ) { return item.id < id; } );
	if ( it == fixed.end() || it->id != h.b ||
		 !upperContact( rigid::frame( it->positionCm, it->shape, it->rotation ), h.pointCm, h.normal ) )
		return {};
	auto sheet = film.sample( h.pointCm );
	if ( !sheet.valid || !( sheet.depthCm > 0.f ) )
		return {};
	// Convert the first contact chart to the current frame. The point
	// velocity already contains every normal and tangent solver impulse.
	const V3 armCm = simd_act( simd_quaternion( b.rotation ), h.localPointACm );
	const V3 armM = .01f * armCm;
	const V3 relative = b.velocityMps + simd_cross( b.angularRadS, armM );
	const V2 slip = relative.xy - sheet.velocityMps;
	const float speed = simd_length( slip );
	if ( !( speed > 0.f ) )
		return {};
	const V3 position = b.positionCm + armCm;
	const auto response = world.pointResponse( b.id, position );
	const float inverse = response.along( simd_make_float3( slip / speed, 0.f ) );
	const auto pair = film.shear( { h.pointCm, relative, footprint( b ), normal, inverse } );
	if ( simd_any( pair.bodyNs != V3{} ) )
		world.impulse( b.id, pair.bodyNs, position );
	return pair;
}
} // namespace orra::physics::street_film
