#pragma once
#include "Game/Enemies/ApplauseHunt.hpp"
#include "Game/Combat/ArrivalSurface.hpp"

namespace orra::combat {
// The owner has already resolved the driver, station and interval. The
// palm frames use the same locked actor axes as ContactFaces.inl.
[[nodiscard]] inline physics::Arrival
fitArrivalPalm( const physics::Arrival& a, int n, const applause::ContactSkin::Palm& low,
				const applause::ContactSkin::Palm& high, const StrikingSkin& skin,
				const applause::PalmBounds& envelope, V3 originCm, float yaw, V3 endCm, float endYaw ) {
	if ( !std::isfinite( endYaw ) || !std::isfinite( simd_length_squared( endCm ) ) )
		return unfittedArrival( a );
	if ( unsigned( n ) >= 2 || a.part / 7 != n || a.instance == impact::nell || !std::isfinite( yaw ) ||
		 !std::isfinite( simd_length_squared( originCm ) ) || envelope.size() != skin.index.clusters.size() )
		return unfittedArrival( a );
	// A disabled receiver is still material. The renderer uses separationDistance
	// for actual removal. No topology time is known inside this pose interval.
	const bool before = a.fraction < 1.f, after = a.fraction > 0.f;
	const auto removed = ( before ? low.pose.detached : 0u ) | ( after ? high.pose.detached : 0u );
	if ( removed & ( 1u << a.part ) )
		return unfittedArrival( a );
	const auto& from = before ? low : high;
	const auto& to = after ? high : low;
	// Keep cluster tests and triangle edges relative to the same actor
	// origin. Large world translations would otherwise erase thin faces.
	const V3 start = before ? V3{} : endCm - originCm, finish = after ? endCm - originCm : V3{};
	const float first = before ? yaw : endYaw, last = after ? endYaw : yaw;
	const auto bounds = [&]( const SurfaceIndex::Cluster& group ) {
		auto box = envelope.bounds( group.ordinal, n, from, to );
		box.from = worldWindow( box.from, start, first );
		box.to = worldWindow( box.to, finish, last );
		return box;
	};
	const auto pose = [&]( uint32_t id ) {
		const auto& v = skin.points[id];
		return VertexMotion{ worldPoint( from.at( v, n ), start, first ),
							 worldPoint( to.at( v, n ), finish, last ) };
	};
	const auto accepts = [&]( const StrikingSkin::Face& face ) {
		for ( auto id : face.v ) {
			const auto uv = skin.points[id].uv;
			if ( uv.w != float( n + 1 ) || sectionCap( uv ) ||
				 ( before && separationDistance( uv, low.pose ) <= 0.f ) ||
				 ( after && separationDistance( uv, high.pose ) <= 0.f ) )
				return false;
		}
		// A flat material tag belongs to the first submitted corner even
		// when another corner carries most of the centroid's weight.
		return applause::part( skin.points[face.v[0]] ) == a.part;
	};
	// Each hand has its own StrikingSkin. Its index has one region.
	return fitArrivalSurface( a, skin, 0, bounds, pose, accepts, originCm );
}
[[nodiscard]] inline physics::Arrival
fitArrivalPalm( const physics::Arrival& a, int n, const applause::ContactSkin::Palm& low,
				const applause::ContactSkin::Palm& high, const StrikingSkin& skin,
				const applause::PalmBounds& envelope, V3 originCm, float yaw ) {
	return fitArrivalPalm( a, n, low, high, skin, envelope, originCm, yaw, originCm, yaw );
}
} // namespace orra::combat
