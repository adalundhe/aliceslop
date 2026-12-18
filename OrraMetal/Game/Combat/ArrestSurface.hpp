#pragma once
#include "Game/Combat/Arrest.hpp"
#include "Game/Combat/ArrivalSurface.hpp"

namespace orra::combat {
// Both endpoint poses and the centre measured at the actual axis solve.
// Do not sweep a stopped character through the unchecked destination.
// Transform small offsets relative to the face before interpolation.
class ArrestSurface {
	std::vector<ArrestFace> contacts;
	static void shift( physics::travel::Stop& h, V3 o ) {
		h.face.lowCm -= o;
		h.face.highCm -= o;
		h.centreCm -= o;
		h.axisPointCm -= o;
		h.zMinCm -= o.z;
		h.zMaxCm -= o.z;
	}

public:
	std::span<const ArrestFace> faces() const { return contacts; }
	template <class Skin>
	ArrestBill inspect( const Registry& world, ArrestBinding who, Arrests& charges,
						const physics::travel::Stops& stops, unsigned index, const Skin& skin, ArrivalPose old,
						ArrivalPose now ) {
		contacts.clear();
		if ( stops.count > stops.axes.size() || index >= stops.count || !std::isfinite( old.facing ) ||
			 !std::isfinite( now.facing ) || !patchfit::finite( old.rootCm ) ||
			 !patchfit::finite( now.rootCm ) )
			return {};
		auto local = stops;
		auto& r = local.axes[index];
		int axis = wall_fit::axis( r );
		if ( axis < 0 || simd_any( r.supportMps != V3{} ) )
			return {};
		const auto origin = r.axisPointCm;
		shift( r, origin );
		const auto motion = old.rootCm - origin;
		const int along = 1 - axis;
		const auto n = r.face.normal[axis];
		// Only fixed supports are currently published. Cross-check the
		// measured root and direction instead of borrowing an old pose.
		if ( ( motion[axis] - r.centreCm[axis] ) * n <= 0 ||
			 ( now.rootCm[axis] - origin[axis] ) != r.centreCm[axis] )
			return {};
		const auto mayMeet = [&]( V3 low, V3 high ) {
			return low[axis] <= 0 && high[axis] >= 0 && low.z <= r.zMaxCm && high.z >= r.zMinCm &&
				   low[along] <= r.face.highCm[along] && high[along] >= r.face.lowCm[along];
		};
		struct End {
			V3 bind, from, to;
		};
		constexpr unsigned slots = 256;
		std::array<uint32_t, slots> key{};
		End cache[slots];
		using arrival_surface::at;
		// The cluster bounds are rejection only. Never permit a contact
		// from a broad bound, including the movement cylinder itself.
		for ( const auto& group : skin.index.clusters ) {
			const auto& node = skin.index.nodes[group.top];
			const auto [l0, h0] = skin.clusterBounds( group, old.pose );
			const auto [l1, h1] = skin.clusterBounds( group, now.pose );
			const auto a = worldWindow( { l0, h0 }, {}, old.facing ),
					   b = worldWindow( { l1, h1 }, {}, now.facing );
			const auto low = simd_min( a.low + motion, at( a.low, b.low, r.axisFraction ) + r.centreCm );
			const auto high = simd_max( a.high + motion, at( a.high, b.high, r.axisFraction ) + r.centreCm );
			if ( !mayMeet( low, high ) )
				continue;
			for ( unsigned i = node.first; i < node.first + node.count; ++i ) {
				const auto& f = skin.faces[i];
				if ( f.site != group.site || f.site >= anatomy::Count )
					continue;
				ArrestFace face;
				face.feature = f.first;
				face.part = f.site;
				face.layer = f.site >= anatomy::joints ? ContactLayer::Fitting : ContactLayer::Body;
				V3 lo{}, hi{};
				for ( unsigned j = 0; j < 3; ++j ) {
					const uint32_t id = f.v[j], q = id % slots;
					auto& e = cache[q];
					if ( key[q] != id + 1 ) {
						key[q] = id + 1;
						auto from = worldPoint( skin.at( id, old.pose ), {}, old.facing );
						auto to = worldPoint( skin.at( id, now.pose ), {}, now.facing );
						e = { skin.bind( id ), from + motion, at( from, to, r.axisFraction ) + r.centreCm };
					}
					face.bind[j] = e.bind;
					face.from[j] = e.from;
					face.to[j] = e.to;
					auto bottom = simd_min( e.from, e.to ), top = simd_max( e.from, e.to );
					lo = j ? simd_min( lo, bottom ) : bottom;
					hi = j ? simd_max( hi, top ) : top;
				}
				if ( mayMeet( lo, hi ) )
					contacts.push_back( face );
			}
		}
		auto bill = charges.settle( world, who, local, index, contacts );
		if ( bill.transfer.accepted )
			bill.transfer.contact.pointCm += origin;
		return bill;
	}
};
} // namespace orra::combat
