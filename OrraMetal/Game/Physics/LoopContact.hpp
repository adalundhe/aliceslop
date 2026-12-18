#pragma once
#include "Game/Physics/PressureShell.hpp"
#include "Game/Physics/FacetContact.hpp"
#include <span>
namespace orra::physics {
// A freely threaded rigid island bears against the hand at its rim,
// not its pivot. Rim vectors point from the measured sites to the
// centre, as in the existing cloth support. Work in actor cm.
template <unsigned Capacity> struct LoopContact {
	using Boundary = cloth::MovingBoundary<Capacity>;
	Boundary hands[2];
	explicit LoopContact( const auto& pose ) {
		for ( unsigned i = 0; i < 2; ++i )
			hands[i].fit( pose.side[i] );
	}
	struct Load {
		V3 axis{};
		float depth{};
		bool engaged() const { return depth > 0.f; }
	};
	Load pressure( V3 centre, simd_quatf rotation, std::span<const V3> rim, float radius, V3 fallback,
				   float gap ) const {
		if ( !( radius > 0.f && gap >= 0.f ) || rim.empty() )
			throw std::invalid_argument( "Missing loop profile" );
		const auto a = hands[0].near( centre, radius + gap ), b = hands[1].near( centre, radius + gap );
		if ( !( a | b ) )
			return {};
		typename Boundary::Pressure contacts{};
		for ( auto local : rim ) {
			const V3 p = centre - simd_act( rotation, local );
			if ( a )
				hands[0].gather( p, fallback, a, gap, contacts, 0 );
			if ( b )
				hands[1].gather( p, fallback, b, gap, contacts, 1 );
		}
		const auto h = contacts.result();
		const float magnitude = simd_length( h.direction );
		if ( magnitude <= 1.e-5f )
			return {};
		return { h.direction / magnitude, h.amountCm * magnitude };
	}
	// Preserve compression against the backing. A transverse load can
	// slide a loop along the surface. A directly opposing one cannot
	// manufacture room behind its seat.
	static V3 travel( V3 axis, float depth, V3 outward, float room, float maxStep ) {
		if ( depth <= 0.f || maxStep <= 0.f )
			return {};
		V3 d = FacetContact::separate( axis, depth, outward, std::max( 0.f, room ), maxStep );
		float length = simd_length( d );
		return length <= maxStep ? d : d * ( maxStep / length );
	}
};
} // namespace orra::physics
