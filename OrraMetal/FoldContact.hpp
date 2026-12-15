#pragma once
#include "LayerContact.hpp"

namespace orra::weave {
// The two sides of a turned edge share its sewn stations. Elsewhere
// either sheet slides until it meets the other side of the actual fold.
struct Fold {
	struct Join {
		uint16_t shell, turned;
	};
	struct Tap {
		uint16_t id;
		float weight;
	};
	struct Stop {
		V3 point, normal;
		V3 corner[3], bary;
		float room, inverse;
		uint32_t first;
		uint16_t moving, total;
	};
	std::vector<Join> join;
	std::vector<Stop> stops;
	std::vector<Tap> taps;
	unsigned passes = 0;

	void validate( std::span<const Guide> guide ) const {
		if ( join.empty() || stops.empty() || !passes || passes > 24 )
			throw std::invalid_argument( "Missing fold closure or supports" );
		std::vector<uint8_t> sewn( guide.size() );
		for ( auto [a, b] : join ) {
			if ( a >= guide.size() || b >= guide.size() || a == b || sewn[a] || sewn[b] ||
				 !( guide[a].freeM > 0 && guide[a].freeM == guide[b].freeM ) )
				throw std::invalid_argument( "Broken fold closure" );
			sewn[a] = sewn[b] = 1;
		}
		size_t next = 0;
		for ( auto& s : stops ) {
			if ( s.first != next || !s.moving || s.moving > s.total || s.total > 16 ||
				 s.total + next > taps.size() || !( s.room > 0 && s.inverse > 0 &&
					std::abs( simd_length_squared( s.normal ) - 1.f ) < .001f &&
					simd_all( s.bary >= -.001f ) && std::abs( simd_reduce_add( s.bary ) - 1.f ) < .001f ) )
				throw std::invalid_argument( "Invalid fold contact" );
			float sum = 0, norm = 0;
			for ( unsigned i = 0; i < s.total; ++i ) {
				auto [id, w] = taps[next++];
				if ( id >= guide.size() || ( i < s.moving && ( sewn[id] || guide[id].freeM <= 0 ) ) )
					throw std::invalid_argument( "Invalid fold support" );
				sum += w;
				if ( i < s.moving )
					norm += w * w;
			}
			if ( !( std::abs( sum ) < .0001f && std::abs( s.inverse * norm - 1.f ) < .0001f ) )
				throw std::invalid_argument( "Invalid fold balance" );
		}
		if ( next != taps.size() )
			throw std::invalid_argument( "Trailing fold contacts" );
	}
};

struct FoldState {
	std::vector<LayerPlane> planes;
	void prepare( const Fold& fold ) { planes.resize( fold.stops.size() ); }

	void project( const Fold& fold, std::span<const Guide> guides, const auto& surface, const M4& carrier,
				  std::span<const Support> frame, float floorCm, std::span<V4> field, std::span<uint8_t> changed ) {
		if ( planes.size() != fold.stops.size() || field.size() != guides.size() ||
			 field.size() != changed.size() || frame.size() != field.size() )
			throw std::logic_error( "Stale fold support" );
		for ( auto [a, b] : fold.join ) {
			field[b].xyz = field[a].xyz;
			changed[b] = 1;
		}
		// A long triangle stays straight between its displaced endpoints.
		// Transform each corner first, then recover the barycentric site.
		for ( size_t i = 0; i < fold.stops.size(); ++i ) {
			auto& s = fold.stops[i];
			auto origin = surface( s.point );
			V3 d = origin.cm;
			for ( int j = 0; j < 3; ++j )
				d -= s.bary[j] * surface( s.corner[j] ).cm;
			V3 normal = origin.carry( s.normal );
			auto n2 = simd_length_squared( normal );
			if ( !( n2 > 1.e-12f ) )
				throw std::runtime_error( "Degenerate fold" );
			normal *= 1.f / std::sqrt( n2 );
			auto axis = simd_mul( carrier, simd_make_float4( normal, 0.f ) ).xyz;
			float gap = simd_dot( d, normal ) - s.room;
			for ( unsigned j = s.moving; j < s.total; ++j ) {
				auto [id, w] = fold.taps[s.first + j];
				gap += w * simd_dot( axis, field[id].xyz );
			}
			planes[i] = { axis, gap };
		}
		for ( unsigned pass = 0; pass < fold.passes; ++pass ) {
			bool any = false;
			for ( size_t i = 0; i < planes.size(); ++i ) {
				auto& s = fold.stops[i];
				auto [normal, gap] = planes[i];
				auto* start = fold.taps.data() + s.first;
				for ( unsigned j = 0; j < s.moving; ++j )
					gap += start[j].weight * simd_dot( normal, field[start[j].id].xyz );
				if ( gap >= -1.e-6f )
					continue;
				any = true;
				auto step = -gap * s.inverse * normal;
				for ( unsigned j = 0; j < s.moving; ++j ) {
					auto [id, w] = start[j];
					auto q = limited( field[id].xyz + w * step, 100.f * guides[id].freeM );
					q.z = std::max( q.z, -std::max( 0.f, frame[id].cm.z - floorCm ) );
					field[id].xyz = q;
					changed[id] = 1;
				}
			}
			if ( !any )
				break;
		}
	}
};
} // namespace orra::weave
