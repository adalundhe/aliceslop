#pragma once
#include "Game/Characters/Nell/Groom.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace orra {
struct FibreSeat {
	unsigned first, joint, triangle;
	V3 barycentric;
};

// Join a floating pin to evaluated skin. The new stem ends at the original
// material site with the original tangent. It shares vertices with that
// site, preserving its arc zero in both current and previous guide poses.
class FibreSeats {
	struct Insert {
		unsigned at, begin, count;
	};
	std::vector<Insert> runs;
	std::vector<Knot> stems;

public:
	template <class Ground>
	void add( Groom& g, unsigned first, unsigned owner, V3 anchor, V3 normal, const Ground& depth,
			  unsigned triangle, V3 weights, std::vector<FibreSeat>& bindings ) {
		auto& root = g.knots.at( first );
		const auto delta = root.p.xyz - anchor;
		const float length = simd_length( delta );
		if ( !( length > .00001f && length <= .6f ) || g.links.at( first ) || root.t.w != 0.f )
			throw std::runtime_error( "Invalid follicle base" );
		const auto axis = delta / length;
		const auto cosine = std::clamp( simd_dot( axis, root.t.xyz ), -1.f, 1.f );
		const float theta = std::acos( cosine );
		const auto radial = root.t.xyz - axis * cosine;
		const float sine = simd_length( radial );
		const bool circular = sine > .01f;
		const auto side = circular ? radial / sine : V3{};
		const float radius = circular ? .5f * length / sine : 0.f;
		const unsigned count =
			std::max( 1u, std::min( unsigned( ceilf( theta * 8.2f ) ), unsigned( length / .00038f ) ) );
		auto& path = g.paths.at( owner );
		if ( path.fixed )
			throw std::runtime_error( "Duplicate follicle binding" );
		path.fixed = uint8_t( count );
		const unsigned begin = unsigned( stems.size() );
		runs.push_back( { first, begin, count } );
		bindings.push_back( { first + begin, first + begin + count, triangle, weights } );
		const auto next = g.knots.at( first + 1 );
		const float lead = next.t.w * length / ( length + simd_distance( root.p.xyz, next.p.xyz ) );
		// At a resolved turn, sample the circular arc whose tangent
		// reaches the exact measured direction at the original pin.
		for ( unsigned j = 0; j < count; ++j ) {
			const float t = float( j ) / count;
			const float phi = ( 2.f * t - 1.f ) * theta;
			const float s = std::sin( phi ), c = std::cos( phi );
			V3 p = anchor;
			if ( j )
				p += circular ? radius * ( ( s + sine ) * axis + ( cosine - c ) * side ) : t * delta;
			if ( j )
				p += normal * std::max( 0.f, -depth( p ) );
			const V3 tangent = circular ? c * axis + s * side : axis;
			const float r = root.p.w * ( .61f + .39f * t * t * ( 3.f - 2.f * t ) );
			stems.push_back( { simd_make_float4( p, r ), simd_make_float4( tangent, t * lead ), root.d } );
		}
		root.t.w = lead;
	}
	unsigned size() const { return unsigned( stems.size() ); }
	unsigned shifted( unsigned id ) const {
		auto it = std::upper_bound( runs.begin(), runs.end(), id,
									[]( unsigned j, const Insert& r ) { return j < r.at; } );
		return id + ( it == runs.begin() ? 0u : ( it - 1 )->begin + ( it - 1 )->count );
	}
	void apply( Groom& g ) const {
		if ( runs.empty() )
			return;
		unsigned last = unsigned( g.knots.size() );
		g.knots.resize( last + stems.size() );
		g.links.resize( last + stems.size() );
		for ( auto it = runs.rbegin(); it != runs.rend(); ++it ) {
			const unsigned first = it->at, end = last + it->begin + it->count, start = first + it->begin;
			std::move_backward( g.knots.begin() + first, g.knots.begin() + last, g.knots.begin() + end );
			std::move_backward( g.links.begin() + first, g.links.begin() + last, g.links.begin() + end );
			std::copy_n( stems.begin() + it->begin, it->count, g.knots.begin() + start );
			std::fill_n( g.links.begin() + start, it->count, 0u );
			last = first;
		}
	}
};
} // namespace orra
