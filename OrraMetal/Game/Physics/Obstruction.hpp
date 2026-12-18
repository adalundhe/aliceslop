#pragma once
#include "Game/Physics/RigidQuery.hpp"
#include <optional>

namespace orra::physics::obstruction {
// The controller owns vertical support and landing. Static fixtures
// constrain travel through the same walking envelope at every location.
inline constexpr float stepCm = 18.f, heightCm = 165.f;
inline constexpr float middleCm = .5f * ( heightCm + stepCm );

inline void bind( std::optional<RigidIndex>& out, std::span<const Collider> boxes, V3 origin, V3 focus ) {
	if ( !rigid::bounded( origin, 1.e7f ) || !rigid::bounded( focus, 1.e7f ) )
		throw std::invalid_argument( "Invalid walk fixture origin" );
	constexpr size_t limit = rigid::Tree::capacity - maxBodies;
	if ( boxes.size() > limit )
		throw std::length_error( "Walk fixture capacity" );
	bool ordered = true;
	uint64_t previous = 0;
	for ( const auto& c : boxes ) {
		ordered &= c.id > previous;
		previous = c.id;
		rigid::check( c );
		if ( c.shape.kind != Geometry::Box || simd_any( c.velocityMps != V3{} ) ||
			 simd_any( c.angularRadS != V3{} ) )
			throw std::invalid_argument( "Walk fixtures require static oriented boxes" );
	}
	// Validate the next snapshot before replacing a live tree. Production
	// placements arrive sorted. Unordered providers must still be unique.
	if ( !ordered ) {
		std::array<uint64_t, limit> ids;
		for ( size_t i = 0; i < boxes.size(); ++i )
			ids[i] = boxes[i].id;
		const auto end = ids.begin() + boxes.size();
		std::sort( ids.begin(), end );
		if ( std::adjacent_find( ids.begin(), end ) != end )
			throw std::invalid_argument( "Duplicate walk fixture" );
	}
	if ( !out && boxes.empty() )
		return;
	if ( !out )
		out.emplace();
	out->build( boxes );
}

struct Capsule {
	float radius, halfAxis;
	explicit Capsule( float r ) : radius( r ), halfAxis( std::max( 0.f, middleCm - stepCm - r ) ) {
		if ( !( r >= 0.f && r <= 2.e5f ) )
			throw std::invalid_argument( "Invalid walking radius" );
	}
};

// Return the vector from the closest box point to the capsule axis.
// In box space each coordinate contributes either zero or a squared
// distance to one face. The six face crossings partition the segment
// into intervals with an analytic minimum on each one.
inline V3 nearest( V3 p, V3 up, V3 half, float length ) {
	auto residual = [&]( V3 q ) { return q - simd_clamp( q, -half, half ); };
	if ( !length || ( up.x == 0 && up.y == 0 ) ) {
		p.z -= std::clamp( p.z, -length, length );
		return residual( p );
	}
	float cuts[8]{ -length, length };
	unsigned count = 2;
	for ( int axis = 0; axis < 3; ++axis ) {
		if ( !up[axis] )
			continue;
		for ( float side : { -half[axis], half[axis] } ) {
			const float t = ( side - p[axis] ) / up[axis];
			if ( !( t > -length && t < length ) )
				continue;
			unsigned i = count++;
			while ( cuts[i - 1] > t ) {
				cuts[i] = cuts[i - 1];
				--i;
			}
			cuts[i] = t;
		}
	}
	V3 best = residual( p );
	for ( unsigned j = 1; j < count; ++j ) {
		const float lo = cuts[j - 1], hi = cuts[j];
		const V3 mid = p + ( .5f * ( lo + hi ) ) * up;
		float slope = 0, square = 0;
		for ( int axis = 0; axis < 3; ++axis ) {
			if ( std::abs( mid[axis] ) <= half[axis] )
				continue;
			slope += up[axis] * ( p[axis] - std::copysign( half[axis], mid[axis] ) );
			square += up[axis] * up[axis];
		}
		const float t = square > 0 ? std::clamp( -slope / square, lo, hi ) : lo;
		const V3 d = residual( p + up * t );
		if ( simd_length_squared( d ) < simd_length_squared( best ) )
			best = d;
	}
	return best;
}

struct Gap {
	V3 normal;
	float cm;
};

struct Sweep {
	rigid::Frame box;
	Capsule body;
	V3 centre, travel;
	V3 up;
	Sweep( const rigid::Frame& fixture, Capsule body, V3 from, V3 delta )
		: box( fixture ), body( body ), centre( from + V3{ 0, 0, middleCm } - box.centre ), travel( delta ),
		  up( box.local( { 0, 0, 1 } ) ) {}
	Gap sample( float fraction ) const {
		const auto distance = nearest( box.local( centre + fraction * travel ), up, box.half, body.halfAxis );
		const float length = simd_length( distance );
		return { length > 0 ? simd_mul( box.axes, distance / length ) : V3{}, length - body.radius };
	}

	// Starting inside the rounded shell normally has a closest-point
	// direction. If the axis itself intersects the solid, consider the
	// faces of the box extruded along the vertical segment as well.
	Gap escape( Gap gap ) const {
		Gap best{ {}, -INFINITY };
		auto consider = [&]( V3 n, float cm ) {
			const float horizontal = simd_length( n.xy );
			if ( horizontal < 1.e-6f )
				return;
			cm /= horizontal;
			n = simd_make_float3( n.xy / horizontal, 0 );
			if ( cm > best.cm || ( cm == best.cm && simd_dot( n, travel ) > simd_dot( best.normal, travel ) ) )
				best = { n, cm };
		};
		consider( gap.normal, gap.cm );
		for ( int j = 0; j < 3; ++j ) {
			const V3 axis = box.axis( j );
			for ( V3 n : { axis, V3{ -axis.y, axis.x, 0 } } ) {
				const float length = simd_length( n );
				if ( length < 1.e-6f )
					continue;
				n /= length;
				const float d = simd_dot( centre, n );
				const float limit = box.radius( n ) + body.halfAxis * std::abs( n.z ) + body.radius;
				if ( d < 0 || ( !d && simd_dot( n, travel ) < 0 ) )
					n = -n;
				consider( n, std::abs( d ) - limit );
			}
		}
		return best;
	}

	// Conservative advancement approaches a tangent asymptotically.
	// Confirm that a nearly parallel cast actually enters the solid.
	bool grazes( float low ) const {
		float high = 1;
		for ( int i = 0; i < 23; ++i ) {
			const float t = .5f * ( low + high );
			const auto gap = sample( t );
			if ( gap.cm < -rigid::toleranceCm )
				return false;
			if ( simd_dot( gap.normal, travel ) < 0 )
				low = t;
			else
				high = t;
		}
		return true;
	}
	struct Hit {
		float fraction = 2, depth = 0;
		V2 normal{};
	};
	Hit cast() const {
		float t = 0;
		V3 preceding{};
		for ( int i = 0; i < 28; ++i ) {
			Gap gap = sample( t );
			if ( !t && ( gap.cm < -rigid::toleranceCm || !simd_length_squared( gap.normal ) ) ) {
				const auto leave = escape( gap );
				const float toward = simd_dot( leave.normal, travel );
				// Let a complete outward step pass unchanged. A small
				// sideways or outward move must still clear the shell.
				if ( toward > 0 && toward >= -leave.cm )
					return {};
				if ( leave.cm < -rigid::toleranceCm || toward < 0 )
					return { 0, std::max( 0.f, -leave.cm - std::max( 0.f, toward ) ), leave.normal.xy };
				return {};
			}
			if ( !simd_length_squared( gap.normal ) )
				gap.normal = preceding;
			const float closing = -simd_dot( gap.normal, travel );
			if ( closing <= 0 )
				return {};
			if ( gap.cm <= rigid::toleranceCm || t + gap.cm / closing <= t ) {
				const float side = simd_length( gap.normal.xy );
				if ( side <= 1.e-6f || simd_dot( gap.normal.xy, travel.xy ) >= 0 )
					return {};
				if ( body.radius > rigid::toleranceCm &&
					 closing * closing < .0025f * simd_length_squared( travel ) && grazes( t ) )
					return {};
				return { t, 0, gap.normal.xy / side };
			}
			preceding = gap.normal;
			t += gap.cm / closing;
			if ( t > 1 )
				return {};
		}
		return {};
	}
};

// In two dimensions the nearest feasible motion lies at the requested
// vector, on a single plane, or at the intersection of two planes.
inline V2 clip( V2 wish, std::span<const V2> planes ) {
	const float slack = 1.e-6f * simd_length( wish );
	auto feasible = [&]( V2 v ) {
		for ( const V2 n : planes )
			if ( simd_dot( n, v ) < -slack )
				return false;
		return true;
	};
	if ( feasible( wish ) )
		return wish;
	V2 best{};
	for ( const V2 n : planes ) {
		const V2 candidate = wish - simd_dot( n, wish ) * n;
		if ( feasible( candidate ) &&
			 simd_distance_squared( candidate, wish ) < simd_distance_squared( best, wish ) )
			best = candidate;
	}
	return best;
}

inline V3 constrained( V3 from, V3 to, float radius, const std::optional<RigidIndex>& boxes, V3 origin,
					   const auto& include ) {
	if ( !boxes )
		return to;
	const Capsule body( radius );
	if ( !rigid::bounded( from, 1.e7f ) || !rigid::bounded( to, 1.e7f ) )
		throw std::invalid_argument( "Invalid walk fixture motion" );
	V3 a = from - origin, b = to - origin;
	const float magnitude = simd_reduce_max( simd_max( simd_abs( from.xy ), simd_abs( to.xy ) ) );
	const float skin = std::max( rigid::skinCm, std::nextafter( magnitude, INFINITY ) - magnitude );
	std::array<V2, 8> planes;
	unsigned active = 0;
	for ( unsigned pass = 0; pass < planes.size(); ++pass ) {
		Sweep::Hit first;
		uint64_t owner = 0;
		const V3 delta = b - a;
		const float height = body.radius + body.halfAxis;
		const V3 offset{ 0, 0, middleCm };
		const auto bounds = rigid::swept( a + offset, b + offset, V3{ radius, radius, height } );
		boxes->visit( bounds, [&]( const rigid::Target& c ) {
			if ( !include( c ) )
				return;
			const Sweep query( c.motion.initial, body, a, delta );
			const auto extent = query.box.extent();
			if ( query.box.centre.z + extent.z <= bounds.low.z ||
				 query.box.centre.z - extent.z >= bounds.high.z )
				return;
			const auto hit = query.cast();
			if ( hit.fraction < first.fraction ||
				 ( hit.fraction == first.fraction &&
				   ( hit.depth > first.depth || ( hit.depth == first.depth && c.id < owner ) ) ) ) {
				first = hit;
				owner = c.id;
			}
		} );
		if ( !owner ) {
			// An unobstructed dash compares proposed coordinates exactly.
			if ( !pass )
				return to;
			return simd_make_float3( b.xy + origin.xy, to.z );
		}
		if ( first.fraction * simd_length( delta.xy ) > 2 * skin )
			active = 0;
		planes[active++] = first.normal;
		const V3 at = a + first.fraction * delta;
		const auto remaining = clip( b.xy - at.xy, { planes.data(), active } );
		a = at;
		a.xy += first.normal * ( skin + first.depth );
		b.xy = a.xy + remaining;
	}
	// A closed pocket can exhaust the iteration limit. Do not apply
	// the unswept tail of the requested displacement.
	return simd_make_float3( a.xy + origin.xy, to.z );
}
// A proposed move belongs to the same driven group as its physical
// stations. A target that refuses this mover cannot shorten its travel.
inline V3 travel( V3 from, V3 to, float radius, const std::optional<RigidIndex>& boxes, V3 origin ) {
	return constrained( from, to, radius, boxes, origin, []( const rigid::Target& c ) {
		return acceptsPair( CollisionFilter{ drivenGroup, ~0u }, c );
	} );
}

// Explicit selectors are geometric queries. As with sweepSphere they
// may inspect a query-only target without imposing contact response.
inline V3 travel( V3 from, V3 to, float radius, const std::optional<RigidIndex>& boxes, V3 origin,
				  CollisionQuery selector ) {
	return constrained( from, to, radius, boxes, origin,
						[selector]( const rigid::Target& c ) { return selector.sees( c ); } );
}
} // namespace orra::physics::obstruction
