#pragma once
#include "Game/Combat/PanelAddress.hpp"
#include <bit>
#include <memory>
#include <numeric>

namespace orra::fabric {
// Dense edge order is solver-local. A snapshot may only restore it
// against the exact same cut and rest chart, including its sew lines.
// All addressing and coefficients are immutable between installations.
struct Layout {
	std::vector<uint32_t> offset, edges;
	uint64_t key = 14695981039346656037ull;
	static bool loadBearing( weave::Axis axis ) {
		return axis == weave::Axis::Stitch || axis == weave::Axis::Fill || axis == weave::Axis::Warp;
	}
	explicit Layout( const DressStudy& s ) {
		const auto& p = s.panel;
		if ( p.edge.size() > UINT32_MAX / 2 || p.guide.size() > UINT32_MAX - 1 )
			throw std::length_error( "Excess garment constraints" );
		const auto put = [&]( uint64_t x ) { key = ( key ^ x ) * 1099511628211ull; };
		const auto real = [&]( float x ) {
			if ( !std::isfinite( x ) )
				throw std::invalid_argument( "Invalid garment rest metric" );
			put( std::bit_cast<uint32_t>( x ) );
		};
		put( 1 );
		put( p.guide.size() );
		put( p.edge.size() );
		put( s.pins.size() );
		for ( const auto& c : s.cut ) {
			put( c.base );
			put( c.columns );
			put( c.rows );
			put( c.pattern );
			put( unsigned( c.part ) );
			if ( !c.columns && !c.rows )
				continue;
			const auto& material = profile( c.material );
			for ( auto b : material.uuid.bytes )
				put( b );
			const auto& spec = material.data;
			for ( auto value : { spec.warpJcm2, spec.fillJcm2, spec.sewnJcm2, spec.slipJcm2, spec.wearAt } )
				real( value );
		}
		for ( const auto& g : p.guide ) {
			for ( int k = 0; k < 3; ++k ) {
				real( g.restCm[k] );
				real( g.normal[k] );
			}
			real( g.freeM );
			real( g.areaM2 );
			real( g.seamKg );
			put( g.part );
			put( g.fabric );
		}
		for ( const auto& pin : s.pins ) {
			put( pin.site );
			put( pin.ab );
			put( pin.cd );
			put( pin.st );
		}
		offset.resize( p.guide.size() + 1 );
		for ( const auto& e : p.edge ) {
			if ( e.a >= p.guide.size() || e.b >= p.guide.size() || e.a == e.b )
				throw std::invalid_argument( "Invalid sewing address" );
			put( e.a );
			put( e.b );
			put( unsigned( e.axis ) );
			real( e.restM );
			real( e.k );
			real( e.kFold );
			real( e.slack );
			real( e.allowance );
			if ( loadBearing( e.axis ) ) {
				++offset[e.a + 1];
				++offset[e.b + 1];
			}
		}
		std::partial_sum( offset.begin(), offset.end(), offset.begin() );
		edges.resize( offset.back() );
		auto write = offset;
		for ( uint32_t i = 0; i < p.edge.size(); ++i ) {
			const auto& e = p.edge[i];
			if ( loadBearing( e.axis ) ) {
				edges[write[e.a]++] = i;
				edges[write[e.b]++] = i;
			}
		}
		if ( !key )
			key = 1;
	}
	std::span<const uint32_t> around( unsigned id ) const {
		if ( id >= offset.size() - 1 )
			throw std::out_of_range( "Unknown cloth guide" );
		return std::span( edges ).subspan( offset[id], offset[id + 1] - offset[id] );
	}
};
} // namespace orra::fabric
