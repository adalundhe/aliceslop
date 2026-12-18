#pragma once
#include "Game/Characters/Garments/ThreadSurface.h"
#include "Game/Characters/Nell/NellCouching.hpp"
#include "Game/Characters/Nell/NellBraid.hpp"
#include <map>

namespace orra::threadSurface {
// Read the radial ordering of the applied strip, including cap copies.
// Assign identical data to all UV, normal and finish splits at each point.
inline void bindStrip( Mesh& mesh, tailoring::couching::Corners span, unsigned sides ) {
	auto point = [&]( unsigned id ) -> V3 { return mesh.vertices.at( id ).p.xyz; };
	const auto path = tailoring::couching::rings( span, sides, point );
	auto xyz = []( V3 p ) { return std::array<float, 3>{ p.x, p.y, p.z }; };
	using Site = std::pair<unsigned, unsigned>;
	std::map<std::array<float, 3>, Site> at;
	for ( unsigned i = 0; i < path.size(); ++i ) {
		// Match both ends of a closed cord, even with an odd edge count.
		const bool end = i == 0 || ( i + 1 == path.size() && i > 1 );
		const unsigned band = end ? 0 : 1 + ( i & 1 );
		for ( unsigned j = 0; j < sides; ++j ) {
			const Site section{ j + 1, band };
			auto [it, inserted] = at.emplace( xyz( path[i].points[j] ), section );
			if ( !inserted && it->second != section )
				throw std::invalid_argument( "Inconsistent cord rail at welded point" );
		}
	}
	for ( auto id : span ) {
		auto& v = mesh.vertices[id];
		auto [rail, band] = at.at( xyz( v.p.xyz ) );
		auto site = read( v.n.w );
		if ( site.rail && ( site.rail != rail || site.band != band ) )
			throw std::invalid_argument( "One thread vertex on two rails" );
		if ( !site.rail )
			v.n.w = pack( site.roughness, rail, band );
	}
}
inline void bind( Mesh& mesh, std::span<const uint16_t> tags ) {
	nellCouching::panels(
		mesh,
		[&]( nellCouching::Panel panel ) {
			nellCouching::cords( panel, [&]( auto, auto points, unsigned sides, unsigned ) {
				bindStrip( mesh, points, sides );
			} );
		},
		tags );
	nellBraid::visit( mesh, [&]( auto span, unsigned n ) { bindStrip( mesh, span, n ); }, tags );
}
} // namespace orra::threadSurface
