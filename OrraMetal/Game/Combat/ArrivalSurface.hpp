#pragma once
#include "Game/Combat/ContactPatch.hpp"
#include "Game/Combat/FaceChart.hpp"
#include "Game/Combat/SurfaceSweep.hpp"

namespace orra::combat {
struct ArrivalPose {
	V3 rootCm;
	float facing;
	const ReceivingPose& pose;
};

[[nodiscard]] inline physics::Arrival unfittedArrival( const physics::Arrival& a ) noexcept {
	auto out = a;
	out.chart = false;
	out.bindCm = {};
	out.bindNormal = {};
	out.patchAreaCm2 = 0;
	return out;
}

// World heading is positive about Z. Rotate each local endpoint before
// interpolation, including endpoints with different headings and roots.
inline V3 worldPoint( V3 local, V3 rootCm, float yaw ) noexcept {
	const float c = cosf( yaw ), s = sinf( yaw );
	return rootCm + V3{ c * local.x - s * local.y, s * local.x + c * local.y, local.z };
}
inline ContactWindow worldWindow( const ContactWindow& local, V3 rootCm, float yaw ) noexcept {
	const auto [lo, hi] = local;
	const float c = cosf( yaw ), s = sinf( yaw );
	const V3 x0{ c * lo.x, s * lo.x, lo.z }, x1{ c * hi.x, s * hi.x, hi.z };
	const V3 y0{ -s * lo.y, c * lo.y, 0 }, y1{ -s * hi.y, c * hi.y, 0 };
	const V3 size = simd_max( simd_abs( lo ), simd_abs( hi ) );
	// Same arithmetic envelope as the posed contact sweep. No skin is
	// added to a triangle or the source shape.
	const V3 pad = 16.f * std::numeric_limits<float>::epsilon() *
				   ( simd_abs( rootCm ) + V3{ size.x + size.y, size.x + size.y, size.z } + 1.f );
	return { rootCm + ( simd_min( x0, x1 ) + simd_min( y0, y1 ) ) - pad,
			 rootCm + ( simd_max( x0, x1 ) + simd_max( y0, y1 ) ) + pad };
}

namespace arrival_surface {
using D = simd_double3;
inline D wide( V3 p ) noexcept {
	return { p.x, p.y, p.z };
}
inline V3 at( V3 lo, V3 hi, double t ) noexcept {
	return __builtin_convertvector( ( 1. - t ) * wide( lo ) + t * wide( hi ), V3 );
}
// faceChart maps tangent vectors from world to bind. A normal needs the
// inverse transpose. Its positive determinant drops out on normalization.
// https://www.pbr-book.org/4ed/Geometry_and_Transformations/Applying_Transformations section 3.10.3
inline V3 outward( const simd_float3x3& chart, V3 normal ) noexcept {
	const D x = wide( chart.columns[0] ), y = wide( chart.columns[1] ), z = wide( chart.columns[2] );
	const D yz = face_sweep::cross( y, z );
	if ( !( simd_dot( x, yz ) > 0 ) )
		return {};
	const D n = -( yz * double( normal.x ) + face_sweep::cross( z, x ) * double( normal.y ) +
				   face_sweep::cross( x, y ) * double( normal.z ) );
	const double length = simd_length( n );
	if ( !( length > 0 ) )
		return {};
	return __builtin_convertvector( n / length, V3 );
}
} // namespace arrival_surface

// The owner verifies the driven address, pose history and attachment.
// Bounds and endpoint positions use world axes relative to originCm.
// Select one real clipped face by centroid distance to Physics's witness,
// then the original submitted corner. Its area is not a sum across seams.
[[nodiscard]] inline physics::Arrival fitArrivalSurface( const physics::Arrival& a, const auto& skin,
														 uint8_t region, const auto& bounds, const auto& pose,
														 const auto& accepts, V3 originCm = {} ) {
	using namespace arrival_surface;
	auto out = unfittedArrival( a );
	const auto& index = skin.index;
	if ( !a.serial || !a.source || !a.site || !a.instance || a.cause != physics::Arrival::Cause::Dynamic ||
		 a.part >= impact::Location::capacity || region >= index.regions.size() ||
		 index.regions[region].tops.empty() ||
		 !impact::Contact{ a.worldCm, a.normal, {}, {}, a.fraction }.valid() )
		return out;
	auto source = out;
	source.sourceCentreCm -= originCm;
	const D centre = wide( source.sourceCentreCm ), witness = wide( a.worldCm ) - wide( originCm );
	const D half = wide( source.sourceShape.halfCm );
	// Circumscribed radius only skips clusters and faces. Every award
	// still passes the analytic sphere or oriented box intersection.
	const double radius = source.sourceShape.kind == physics::Geometry::Sphere ? half.x : simd_length( half );
	if ( !( radius > 0 && std::isfinite( radius ) && std::isfinite( simd_length_squared( centre ) ) ) )
		return out;
	const auto misses = [&]( V3 lo, V3 hi ) {
		return simd_any( wide( lo ) - centre > radius ) || simd_any( centre - wide( hi ) > radius );
	};
	// Bounded direct-mapped cache. A collision only recomputes a vertex.
	constexpr unsigned slots = 256;
	uint32_t key[slots]{};
	VertexMotion motion[slots];
	double best = std::numeric_limits<double>::infinity();
	uint32_t feature = UINT32_MAX;
	for ( uint32_t top : index.regions[region].tops ) {
		const auto& node = index.nodes[top];
		const auto& group = index.clusters[node.group];
		if ( group.site != region )
			continue;
		const auto box = bounds( group );
		if ( misses( at( box.from.low, box.to.low, a.fraction ),
					 at( box.from.high, box.to.high, a.fraction ) ) )
			continue;
		for ( uint32_t k = node.first; k < node.first + node.count; ++k ) {
			const auto& face = skin.faces[k];
			if ( face.site != region || !accepts( face ) )
				continue;
			FaceMotion ends;
			std::array<V3, 3> p;
			for ( int j = 0; j < 3; ++j ) {
				const uint32_t id = face.v[j], slot = id % slots;
				if ( key[slot] != id + 1 ) {
					motion[slot] = pose( id );
					key[slot] = id + 1;
				}
				ends.from[j] = motion[slot].from;
				ends.to[j] = motion[slot].to;
				p[j] = at( ends.from[j], ends.to[j], a.fraction );
			}
			if ( misses( simd_min( p[0], simd_min( p[1], p[2] ) ), simd_max( p[0], simd_max( p[1], p[2] ) ) ) )
				continue;
			const auto patch = contactPatch( source, p );
			if ( !( patch.areaCm2 > 0 ) )
				continue;
			const double d2 = simd_length_squared( wide( patch.pointCm ) - witness );
			if ( !( d2 < best || ( d2 == best && face.first < feature ) ) )
				continue;
			const V3 bind[]{ skin.bind( face.v[0] ), skin.bind( face.v[1] ), skin.bind( face.v[2] ) };
			const auto chart = faceChart( bind, ends, a.fraction, [] { return simd_float3x3{}; } );
			const V3 normal = outward( chart, a.normal ), local = combine( bind, patch.barycentric );
			if ( !impact::Location{ local, normal, a.part }.valid() )
				continue;
			best = d2;
			feature = face.first;
			out.chart = true;
			out.patchAreaCm2 = patch.areaCm2;
			out.bindCm = local;
			out.bindNormal = normal;
			out.worldCm = originCm + patch.pointCm;
		}
	}
	return out;
}

[[nodiscard]] inline physics::Arrival arrivalSurface( const physics::Arrival& a, const ReceivingSkin& skin,
													  ArrivalPose from, ArrivalPose to ) {
	if ( a.instance != impact::nell || a.part >= anatomy::Count || !std::isfinite( from.facing ) ||
		 !std::isfinite( to.facing ) || !std::isfinite( simd_length_squared( from.rootCm ) ) ||
		 !std::isfinite( simd_length_squared( to.rootCm ) ) )
		return unfittedArrival( a );
	const V3 travel = to.rootCm - from.rootCm;
	return fitArrivalSurface(
		a, skin, a.part,
		[&]( const SurfaceIndex::Cluster& group ) {
			MovingBounds box;
			const auto [l0, h0] = skin.clusterBounds( group, from.pose );
			const auto [l1, h1] = skin.clusterBounds( group, to.pose );
			box.from = worldWindow( { l0, h0 }, {}, from.facing );
			box.to = worldWindow( { l1, h1 }, travel, to.facing );
			return box;
		},
		[&]( uint32_t id ) {
			return VertexMotion{ worldPoint( skin.at( id, from.pose ), {}, from.facing ),
								 worldPoint( skin.at( id, to.pose ), travel, to.facing ) };
		},
		[]( const auto& ) { return true; }, from.rootCm );
}
} // namespace orra::combat
