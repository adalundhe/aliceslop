#pragma once
#include "Game/Characters/Nell/NellCouching.hpp"
#include "Game/Characters/Nell/NellGilt.hpp"

namespace orra::nellBraid {
// Raised threads on Art/nell_atelier.py::overskirt and ::bustle.
// Follow each authored rail independently of the motion binding.
inline void visit( const Mesh& mesh, const auto& cord, std::span<const uint16_t> tags = {} ) {
	using Corners = nellCouching::Corners;
	std::vector<unsigned> silk;
	for ( auto id : mesh.indices ) {
		const auto& v = mesh.vertices.at( id );
		if ( v.uv.w == 7 && v.p.w == 3 )
			silk.push_back( id );
	}
	Corners strip = silk;
	auto take = [&]( unsigned triangles, unsigned tag ) {
		const size_t count = 3 * triangles;
		if ( count > strip.size() )
			throw std::invalid_argument( "Missing raised silk strip" );
		auto points = strip.first( count );
		strip = strip.subspan( count );
		if ( !tags.empty() )
			for ( unsigned id : points )
				if ( id >= tags.size() || tags[id] != tag )
					throw std::invalid_argument( "Invalid silk thread order" );
		return points;
	};
	auto yarn = [&]( unsigned intervals, unsigned sides, unsigned tag ) {
		cord( take( 2 * ( intervals + 1 ) * sides - 4, tag ), sides );
	};
	constexpr unsigned panel = 771, ribbon = 1283, bow = 1795;
	take( 42808, 515 ); // lower fold and separate couched hem
	take( nellGilt::faceCount + nellGilt::returnCount, panel );
	nellGilt::trace(
		take( nellGilt::patternCount, panel ), [&]( nellGilt::Work, Corners s, unsigned n ) { cord( s, n ); },
		[]( Corners ) {} );
	for ( unsigned side = 0; side < 2; ++side ) {
		take( 2 * 66 * 43, panel );
		for ( unsigned span : { 44, 44, 66, 66 } )
			yarn( span, 5, panel );
		take( 2 * 18 * 40, bow );
		yarn( 36, 5, bow );
		yarn( 36, 5, bow );
		take( 2 * 18 * 42, ribbon );
		for ( unsigned span : { 45, 45, 12, 12 } )
			yarn( span, 5, ribbon );
	}
	take( 2 * 24 * 11, bow );
	for ( unsigned i = 0; i < 3; ++i )
		yarn( 22, 5, bow );
	if ( !strip.empty() )
		throw std::invalid_argument( "Unbound silk trim" );
}
} // namespace orra::nellBraid
