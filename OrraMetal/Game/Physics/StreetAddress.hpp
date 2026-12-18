#pragma once
#include "Game/Physics/StreetFace.hpp"
#include "Game/Physics/RigidQuery.hpp"
namespace orra::physics::street_film {
// A neighbouring floor can own the sample only through a flush
// positive-width edge reached by the segment from the *actual* witness.
// Joining slabs at a corner or across even a narrow joint does not suffice.
inline bool joined( const Addressed& from, V2 p, V2 q, V3 lo, V3 hi ) {
	if ( hi.z != from.highCm.z || !simd_all( q >= lo.xy ) || !simd_all( q <= hi.xy ) )
		return false;
	for ( unsigned axis = 0; axis < 2; ++axis ) {
		const int side = 1 - axis;
		if ( p[axis] == q[axis] )
			continue;
		const bool positive = p[axis] < q[axis];
		const auto end = positive ? from.highCm[axis] : from.lowCm[axis];
		if ( end != ( positive ? lo[axis] : hi[axis] ) )
			continue;
		const auto t = ( double( end ) - p[axis] ) / ( double( q[axis] ) - p[axis] );
		if ( !( t >= 0. && t <= 1. ) )
			continue;
		const auto along = p[side] + t * ( double( q[side] ) - p[side] );
		if ( std::max( float( from.lowCm[side] ), float( lo[side] ) ) < along &&
			 along < std::min( float( from.highCm[side] ), float( hi[side] ) ) )
			return true;
	}
	return false;
}
inline bool crosses( V2 p, V2 q, V2 lo, V2 hi ) {
	double first = 0., last = 1.;
	for ( unsigned i = 0; i < 2; ++i ) {
		if ( q[i] == p[i] ) {
			if ( p[i] < lo[i] || p[i] > hi[i] )
				return false;
			continue;
		}
		const double scale = 1. / ( double( q[i] ) - p[i] );
		const auto a = ( double( lo[i] ) - p[i] ) * scale, b = ( double( hi[i] ) - p[i] ) * scale;
		first = std::max( first, std::min( a, b ) );
		last = std::min( last, std::max( a, b ) );
	}
	return first <= last && last > 0.;
}
struct SegmentSupport {
	bool flush{}, wall{}, occupied{};
};
template <class Street>
inline SegmentSupport traceSupport( const Addressed& a, uint64_t id, V3 from, V3 to, const RigidIndex& scene,
									const Street& street ) {
	SegmentSupport support{};
	const auto lo = simd_min( from.xy, to.xy ), hi = simd_max( from.xy, to.xy );
	scene.visit(
		{ simd_make_float3( lo, -.01f ), simd_make_float3( hi, .01f ) }, [&]( const rigid::Target& t ) {
			// Match the same immutable town stock used to chart the signed grade.
			if ( t.id == id || ( t.id >> 60 ) != 1 )
				return;
			const auto& f = t.motion.initial;
			const auto half = f.extent();
			const auto minCm = f.centre - half, maxCm = f.centre + half;
			if ( !f.sphere && !f.halfSpineCm && simd_all( f.axis( 0 ) == V3{ 1, 0, 0 } ) &&
				 upperFace( f.axis( 2 ) ) && street( t.id ) && joined( a, from.xy, to.xy, minCm, maxCm ) )
				support.flush = true;
			if ( minCm.z <= .01f && maxCm.z > .01f ) {
				support.occupied |= simd_all( to.xy >= minCm.xy ) && simd_all( to.xy <= maxCm.xy );
				support.wall |= crosses( from.xy, to.xy, minCm.xy, maxCm.xy );
			}
		} );
	return support;
}
// A centre hidden under static masonry is not a valid hydraulic owner.
// Only that case may project the impact to the closest open cardinal
// neighbour on the same floor, within one grid spacing. The deposit
// moves on the storage grid. Its impact, energy and ejection stay put.
template <class Street, class Valid>
inline std::optional<V3> pavingSite( std::span<const Collider> fixed, const RigidIndex& scene,
									 const Street& street, const Valid& valid, uint64_t id, V3 p, V3 n ) {
	if ( !street( id ) )
		return {};
	const auto face = upperCell( fixed, id, p, n );
	if ( !face || std::abs( face->highCm.z ) > .01f )
		return {};
	const auto base = face->centreCm;
	const bool own = encloses( *face, base.xy );
	const bool live = valid( base );
	if ( own && live )
		return base;
	constexpr float step = spacingCm(), bound = .5f * width() * step;
	if ( simd_any( base.xy < -bound ) || simd_any( base.xy >= bound ) )
		return {};
	const auto original = traceSupport( *face, id, p, base, scene, street );
	if ( live && original.flush && !original.wall )
		return base;
	if ( !own || !original.occupied )
		return {};
	std::optional<V3> result;
	double best = double( step ) * step;
	for ( V3 offset : { V3{ -step, 0, 0 }, V3{ 0, -step, 0 }, V3{ 0, step, 0 }, V3{ step, 0, 0 } } ) {
		const auto q = base + offset;
		const double x = double( q.x ) - p.x, y = double( q.y ) - p.y, d = x * x + y * y;
		if ( d > best || ( result && d == best ) || !encloses( *face, q.xy ) || !valid( q ) )
			continue;
		if ( traceSupport( *face, id, p, q, scene, street ).wall )
			continue;
		result = q;
		best = d;
	}
	return result;
}
} // namespace orra::physics::street_film
