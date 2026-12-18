#pragma once
#include "Game/Combat/ReceivingSkin.hpp"
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

namespace orra::combat::verification {
// Offline oracle. Walk the actual submitted faces independently of the
// sparse key lists. A shared border must lie inside *each* owning box.
struct HeadBoundsProbe {
	struct Stats {
		uint32_t groups{}, faces{}, vertices{};
	};
	static Stats inspect( const ReceivingSkin& skin, const ReceivingPose& pose, const auto& boxForOrdinal,
						  const auto& project ) {
		const auto& index = skin.index;
		const auto& head = index.regions[anatomy::Head];
		const auto& root = index.nodes.at( head.top );
		std::vector<V3> posed( skin.size() );
		std::vector<uint32_t> listed( skin.size(), UINT32_MAX ), checked( skin.size(), UINT32_MAX );
		Stats s{};
		for ( auto top : head.tops ) {
			const auto& node = index.nodes.at( top );
			const auto& c = index.clusters.at( node.group );
			const auto ordinal = s.groups++;
			if ( !node.count || node.first != root.first + s.faces || node.count > index.capacity ||
				 c.top != top || c.ordinal != ordinal || c.site != anatomy::Head )
				throw std::logic_error( "Broken head cover" );
			const auto [lo, hi] = boxForOrdinal( ordinal );
			for ( int k = 0; k < 3; ++k )
				if ( !( std::isfinite( lo[k] ) && std::isfinite( hi[k] ) && lo[k] <= hi[k] ) )
					throw std::logic_error( "Invalid head box" );
			for ( uint32_t j = c.first; j < c.first + c.count; ++j ) {
				const auto id = index.keys.at( j );
				if ( listed.at( id ) == ordinal )
					throw std::logic_error( "Duplicate head key" );
				listed[id] = ordinal;
			}
			uint32_t unique = 0;
			for ( auto i = node.first; i < node.first + node.count; ++i ) {
				const auto& face = skin.faces.at( i );
				if ( face.site != anatomy::Head )
					throw std::logic_error( "Wrong face in head cover" );
				for ( auto id : face.v ) {
					if ( listed.at( id ) != ordinal || skin.site( id ) != anatomy::Head )
						throw std::logic_error( "Missing head key" );
					if ( checked[id] == ordinal )
						continue;
					if ( checked[id] == UINT32_MAX ) {
						++s.vertices;
						posed[id] = project( skin.at( id, pose ) );
					}
					++unique;
					checked[id] = ordinal;
					const auto p = posed[id];
					for ( int k = 0; k < 3; ++k )
						if ( !( lo[k] <= p[k] && p[k] <= hi[k] ) )
							throw std::logic_error(
								"Head escaped group " + std::to_string( ordinal ) + " source " +
								std::to_string( skin.source( id ) ) + " axis " + std::to_string( k ) +
								" position " + std::to_string( p[k] ) + " interval " + std::to_string( lo[k] ) +
								" to " + std::to_string( hi[k] ) );
				}
			}
			if ( unique != c.count )
				throw std::logic_error( "Unreferenced head key" );
			s.faces += node.count;
		}
		if ( !s.groups || s.faces != root.count || s.vertices != head.count )
			throw std::logic_error( "Incomplete head cover" );
		return s;
	}
	static Stats inspect( const ReceivingSkin& skin, const ReceivingPose& pose ) {
		return inspect(
			skin, pose, [&]( uint32_t ordinal ) { return skin.headBounds( ordinal, pose ); },
			[]( V3 p ) { return p; } );
	}
};
} // namespace orra::combat::verification
