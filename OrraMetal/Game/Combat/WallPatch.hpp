#pragma once
#include "Game/Combat/ContactPatch.hpp"
#include "Game/Physics/TravelTrace.hpp"
#include <algorithm>

namespace orra::combat {
// The axis solve has already acted on the root. The following reads
// only the material that entered its bounded face on the same interval.
struct WallPatch {
	double areaCm2{};
	V3 weights{}, pointCm{};
	double crossing{};
};
namespace wall_fit {
inline int axis( const physics::travel::Stop& r ) noexcept {
	const auto& f = r.face;
	if ( !f || !r.surface ||
		 !( r.axisFraction > 0 && r.axisFraction < 1 && r.massKg > 0 && r.removedJ > 0 && r.normalNs > 0 &&
			std::isfinite( r.normalNs + r.massKg + r.removedJ ) ) ||
		 !patchfit::finite( f.normal ) || !patchfit::finite( f.lowCm ) || !patchfit::finite( f.highCm ) ||
		 !patchfit::finite( r.axisPointCm ) || !patchfit::finite( r.centreCm ) ||
		 !patchfit::finite( r.supportMps ) || !patchfit::finite( r.relativeBeforeMps ) ||
		 !patchfit::finite( r.relativeAfterMps ) || simd_any( f.lowCm > f.highCm ) ||
		 !( r.zMinCm >= f.lowCm.z && r.zMaxCm <= f.highCm.z && r.zMinCm < r.zMaxCm ) )
		return -1;
	const int a = f.normal.x == 0 ? 1 : 0;
	if ( std::abs( f.normal[a] ) != 1 || f.normal[1 - a] != 0 || f.normal.z != 0 ||
		 r.axisPointCm[a] != ( f.normal[a] < 0 ? f.lowCm[a] : f.highCm[a] ) )
		return -1;
	const double before = -double( r.relativeBeforeMps[a] ) * f.normal[a];
	const double after = -double( r.relativeAfterMps[a] ) * f.normal[a];
	if ( !( before > after && after >= 0 ) )
		return -1;
	// Speeds pass through a float witness. Bound the round-trip error
	// against both full terms, especially on a very shallow arrest.
	const double eps = 8. * std::numeric_limits<float>::epsilon();
	if ( std::abs( r.normalNs - r.massKg * ( before - after ) ) > eps * r.massKg * before ||
		 std::abs( r.removedJ - .5 * r.normalNs * ( before + after ) ) > eps * r.normalNs * before )
		return -1;
	return a;
}
} // namespace wall_fit
// Both poses in the same space as the wall. 'atStop' ends at the actual
// axis fraction. Use a moving wall frame upstream for a moving support.
[[nodiscard]] inline WallPatch wallPatch( const physics::travel::Stop& r, const std::array<V3, 3>& from,
										  const std::array<V3, 3>& atStop ) noexcept {
	using namespace patchfit;
	const int a = wall_fit::axis( r );
	if ( a < 0 )
		return {};
	const auto& f = r.face;
	const int b = 1 - a;
	const D centre = wide( r.axisPointCm );
	D before[3], after[3];
	D was{}, now{};
	for ( int i = 0; i < 3; ++i ) {
		if ( !finite( from[i] ) || !finite( atStop[i] ) )
			return {};
		before[i] = wide( from[i] ) - centre;
		after[i] = wide( atStop[i] ) - centre;
		was[i] = before[i][a] * f.normal[a];
		now[i] = -after[i][a] * f.normal[a];
	}
	if ( simd_reduce_max( was ) <= 0 || simd_reduce_max( now ) < 0 )
		return {};
	// Use the closing instant of each material point at the face.
	// Clipping the terminal silhouette overcharges a patch entering
	// sideways and loses one that left through the end of the wall.
	const D advance = was + now;
	const D clip = simd_all( now == D{} ) ? D{ 1., 1., 1. } : now;
	const D approach[]{ was, clip };
	auto seed = interior( approach, 1. );
	if ( !( seed.area > 0. ) )
		return {};
	const auto at = []( D bary, const D( &tri )[3] ) {
		return tri[0] * bary.x + tri[1] * bary.y + tri[2] * bary.z;
	};
	Section clipped{};
	D witness{};
	double u{};
	for ( int k = 0; k < 8; ++k ) {
		const double close = simd_dot( advance, seed.weights );
		if ( !( close > 0. ) )
			return {};
		u = simd_dot( was, seed.weights ) / close;
		if ( !( u > 0. && u <= 1. ) )
			return {};
		const D delta = ( at( seed.weights, after ) - at( seed.weights, before ) ) / close;
		D along{}, up{}, posed[3];
		for ( int j = 0; j < 3; ++j ) {
			posed[j] = before[j] + u * ( after[j] - before[j] );
			// Tangent of the time-of-arrival map in barycentric space.
			// Exact for a translation or a common crossing time. For a
			// rotating surface solve again at the clipped centroid.
			const D p = centre + posed[j] + ( was[j] - u * advance[j] ) * delta;
			along[j] = p[b];
			up[j] = p.z;
		}
		// Count projected material at contact, not the area swept over
		// time. Sliding alone cannot amplify this area's contribution.
		const double twice = -simd_cross( posed[1] - posed[0], posed[2] - posed[0] )[a] * f.normal[a];
		if ( !( twice > 0. ) )
			return {};
		const D planes[]{ was,
						  clip,
						  along - double( f.lowCm[b] ),
						  double( f.highCm[b] ) - along,
						  up - double( r.zMinCm ),
						  double( r.zMaxCm ) - up };
		clipped = interior( planes, twice );
		if ( !( clipped.area > 0. ) )
			return {};
		if ( simd_length_squared( clipped.weights - seed.weights ) <= 1.e-20 )
			break;
		if ( k == 7 )
			return {};
		seed = clipped;
	}
	const D start = at( clipped.weights, before ), finish = at( clipped.weights, after );
	if ( !( start[a] * f.normal[a] > 0 && finish[a] * f.normal[a] <= 0 ) )
		return {};
	u = start[a] / ( start[a] - finish[a] );
	witness = centre + ( 1. - u ) * start + u * finish;
	witness[a] = centre[a];
	if ( !( witness[b] >= f.lowCm[b] && witness[b] <= f.highCm[b] && witness.z >= r.zMinCm &&
			witness.z <= r.zMaxCm ) )
		return {};
	return { clipped.area, narrow( clipped.weights ), narrow( witness ), u * r.axisFraction };
}
} // namespace orra::combat
