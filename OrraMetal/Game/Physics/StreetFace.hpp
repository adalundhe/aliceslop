#pragma once
#include "Engine/Physics/Collision/RigidGeometry.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/StreetFilm.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <span>

// A box can have adjacent faces inside the contact skin. Prefer the
// nearest plane. Only within that ambiguity can the dominant contact
// direction choose the plane instead. With no witness, ties keep the
// address order X, Y, Z, independent of body or district allocation.
namespace orra::physics::surface {
inline int major( V3 v ) {
	const V3 a = simd_abs( v );
	return a.x >= a.y && a.x >= a.z ? 0 : a.y >= a.z ? 1 : 2;
}
struct BoxFace {
	int axis;
	float sign;
	V3 normal() const {
		V3 n{};
		n[axis] = sign;
		return n;
	}
};
inline BoxFace boxFace( V3 half, V3 p, V3 outward = {} ) {
	const V3 d = simd_abs( simd_abs( p ) - half );
	int k = d.x <= d.y && d.x <= d.z ? 0 : d.y <= d.z ? 1 : 2;
	const int axis = major( outward );
	if ( std::abs( outward[axis] ) > .5f && d[axis] <= d[k] + rigid::skinCm )
		k = axis;
	const float sign = ( p[k] == 0 ? outward[k] : p[k] ) < 0 ? -1.f : 1.f;
	return { k, sign };
}

// A swept normal is a world-space witness. Receivers with no face
// ambiguity may keep their three-argument material-only contract.
template <class Deposit, class Packet>
inline auto deliverOnFace( const Deposit& commit, uint64_t id, V3 localCm, const Packet& contents, V3 normal ) {
	if constexpr ( requires { commit( id, localCm, contents, normal ); } )
		return commit( id, localCm, contents, normal );
	else
		return commit( id, localCm, contents );
}
struct Incidence {
	float closingMps{}, slipMps{};
};
// A pre-captured transfer has no incoming motion. Moving dust carries
// the actual contact-frame velocities before restitution and friction.
template <class Deposit>
inline auto deliverOnFace( const Deposit& commit, uint64_t id, V3 localCm, float kg, V3 normal,
						   const Incidence& speed ) {
	if constexpr ( requires { commit( id, localCm, kg, normal, speed ); } )
		return commit( id, localCm, kg, normal, speed );
	else
		return deliverOnFace( commit, id, localCm, kg, normal );
}
} // namespace orra::physics::surface

namespace orra::physics::street_film {
// A tagged city box is axis-aligned. Water rides its positive Z face,
// never a rounded proxy, an edge's vertical wall, or the underside.
inline bool upperFace( V3 selected ) {
	return simd_all( selected == V3{ 0, 0, 1 } );
}
inline bool upperContact( const auto& frame, V3 pointCm, V3 outward ) {
	if constexpr ( requires { frame.halfSpineCm; } )
		if ( frame.halfSpineCm )
			return false;
	if ( frame.sphere || !( outward.z > 0.f ) || !upperFace( frame.axis( 2 ) ) )
		return false;
	const auto face =
		surface::boxFace( frame.half, frame.local( pointCm - frame.centre ), frame.local( outward ) );
	return upperFace( face.normal() );
}
// Water hitting a finite street uses the cell owned by that actual upper
// face. The real witness remains on the collision for impulse and work.
// The hydraulic grid is half-open. At an exact upper edge only, choose
// the cell to its inside. Neighbouring unsupported points stay unclaimed.
struct Addressed {
	V3 centreCm, lowCm, highCm;
};
inline std::optional<Addressed> upperCell( std::span<const Collider> fixed, uint64_t id, V3 p, V3 outward ) {
	if ( !id || !( simd_length_squared( p ) < 1.e14f && simd_length_squared( outward ) > 0.f ) )
		return {};
	const auto it = std::lower_bound( fixed.begin(), fixed.end(), id,
									  []( const Collider& item, uint64_t key ) { return item.id < key; } );
	if ( it == fixed.end() || it->id != id )
		return {};
	const auto frame = rigid::frame( it->positionCm, it->shape, it->rotation );
	if ( !upperContact( frame, p, outward ) || !simd_all( frame.axis( 0 ) == V3{ 1, 0, 0 } ) )
		return {};
	const V3 low = frame.centre - frame.half, high = frame.centre + frame.half;
	if ( std::abs( p.z - high.z ) > rigid::skinCm || std::abs( high.z ) > contactToleranceCm() )
		return {};
	V3 site = p;
	for ( int a : { 0, 1 } ) {
		const double x = p[a], lo = low[a], hi = high[a];
		if ( !( x >= lo && x <= hi && hi > lo ) )
			return {};
		const double address = x / double( spacingCm() );
		double cell = std::floor( address );
		if ( x == hi && cell == address )
			cell -= 1.;
		const double centre = ( cell + .5 ) * spacingCm();
		site[a] = float( centre );
	}
	return Addressed{ site, low, high };
}
inline bool encloses( const Addressed& region, V2 q ) {
	return simd_all( q >= region.lowCm.xy ) && simd_all( q <= region.highCm.xy );
}
inline std::optional<V3> receivingCell( std::span<const Collider> fixed, uint64_t id, V3 p, V3 outward ) {
	const auto a = upperCell( fixed, id, p, outward );
	if ( !a || !encloses( *a, a->centreCm.xy ) )
		return {};
	return a->centreCm;
}
} // namespace orra::physics::street_film
