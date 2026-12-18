#pragma once
#include "Game/Characters/Garments/FoldedStitch.hpp"
#include "Game/Characters/Nell/NellGilt.hpp"
#include <optional>

namespace orra::nellCouching {
namespace cord = tailoring::couching;
using Corners = cord::Corners;
using Support = tailoring::FacingBacking;

// Cut-relative ORR2 topology, in triangles, from Art/nell_tailor.py.
// The sleeve cap shell is 80 x 91 with two end fans. The velvet has
// two turned edges. The two front facings differ by two repair stitches.
struct Panel {
	enum Kind { Shoulder, Velvet, Front, Border, Hem } kind;
	Corners cloth, thread;
	std::span<const uint8_t> run{};
	bool onFoundation() const { return kind == Border || kind == Hem; }
};
inline void panels( const Mesh& mesh, const auto& accept, std::span<const uint16_t> tags = {} ) {
	std::vector<unsigned> sleeves[2], bands[2], front;
	std::vector<unsigned> wool, border, hem;
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		auto id = mesh.indices[i];
		const auto& v = mesh.vertices.at( id );
		const int part = int( v.uv.w );
		std::vector<unsigned>* cut = nullptr;
		if ( part == 1 || part == 2 ) {
			if ( v.p.w == 2.f )
				cut = &sleeves[part - 1];
			if ( v.p.w == 3.f && ( tags.empty() ? v.p.z > 110.f : tags[id] == 2051 ) )
				cut = &bands[part - 1];
		}
		if ( part == 7 ) {
			if ( v.p.w == 2.f )
				cut = &wool;
			if ( v.p.w == 3.f )
				cut = &border;
			if ( v.p.w == 4.f )
				cut = &hem;
		}
		if ( part == 3 && v.p.w == 3.f )
			cut = &front;
		if ( cut )
			cut->insert( cut->end(), mesh.indices.begin() + i, mesh.indices.begin() + i + 3 );
	}
	for ( unsigned i = 0; i < 2; ++i ) {
		Corners arm = sleeves[i], band = bands[i];
		if ( arm.size() != 3 * 18796 || band.size() != 3 * 1328 )
			throw std::invalid_argument( "Missing ORR2 sleeve piping" );
		accept( Panel{ Panel::Shoulder, arm.first( 3 * 14716 ), arm.subspan( 3 * 14716 ) } );
		accept( Panel{ Panel::Velvet, band.subspan( 3 * 72, 3 * 432 ), band.subspan( 3 * 576 ) } );
	}
	if ( front.size() != 3 * 28444 )
		throw std::invalid_argument( "Missing ORR2 facing embroidery" );
	const Corners silk = front;
	accept( Panel{ Panel::Front, silk.subspan( 3 * 800, 3 * 42 * 46 ), silk.subspan( 3 * 7590, 3 * 1804 ) } );
	accept(
		Panel{ Panel::Front, silk.subspan( 3 * 12154, 3 * 42 * 46 ), silk.subspan( 3 * 18968, 3 * 1804 ) } );
	// Art/nell_atelier.py foundation and wear. Material runs can be
	// split by the separate lining. Stop before the pleats and rosettes.
	constexpr unsigned shell = 396 * 77 * 2, edge = 396 * 4 * 2, piping = 4 * 3172,
					   flowers = 57 * ( 132 + 4 * 68 ) + 9 * 436;
	constexpr unsigned wear = 102 * 20 + 57 * 36;
	if ( wool.size() < 3 * shell || border.size() < 3 * ( edge + piping + flowers ) || hem.size() < 3 * wear )
		throw std::invalid_argument( "Missing Night skirt stitches" );
	const Corners base = Corners( wool ).first( 3 * shell );
	accept( Panel{ Panel::Border, base, Corners( border ).subspan( 3 * edge, 3 * ( piping + flowers ) ) } );
	const Corners broken = Corners( hem ).last( 3 * wear );
	// The two-span basting and four-span fray are interleaved. A
	// two-span end fan repeats the first corner of each final section.
	std::vector<uint8_t> run;
	for ( Corners span = broken; !span.empty(); ) {
		if ( span.size() < 60 )
			throw std::invalid_argument( "Missing hem fan" );
		auto eq = [&]( unsigned i, unsigned j ) {
			return simd_equal( mesh.vertices.at( span[i] ).p.xyz, mesh.vertices.at( span[j] ).p.xyz );
		};
		bool end = eq( 29, 54 ) && eq( 35, 55 ) && eq( 41, 56 ) && eq( 47, 59 );
		unsigned count = end ? 60 : 108;
		if ( count > span.size() )
			throw std::invalid_argument( "Partial hem fray" );
		run.push_back( end ? 2 : 4 );
		span = span.subspan( count );
	}
	if ( run.size() != 159 || std::count( run.begin(), run.end(), 2 ) != 102 )
		throw std::invalid_argument( "Lost basting or free end" );
	accept( Panel{ Panel::Hem, base, broken, run } );
}
enum class Detail { Ridge, Tack, Piping, Stem, Sprig, Leaf, Edge, Vine, Petal, Line, Baste, Fray, Count };
inline void cords( Panel panel, const auto& visit ) {
	auto next = [&]( Detail name, unsigned steps, unsigned n, unsigned index = 0 ) {
		const auto count = 3 * ( 2 * ( steps + 1 ) * n - 4 );
		if ( count > panel.thread.size() )
			throw std::invalid_argument( "Missing cord" );
		visit( name, panel.thread.first( count ), n, index );
		panel.thread = panel.thread.subspan( count );
	};
	if ( panel.kind == Panel::Shoulder ) {
		for ( unsigned j = 0; j < 10; ++j ) {
			next( Detail::Ridge, 36, 5 );
			if ( j % 2 )
				for ( unsigned k = 0; k < 7; ++k )
					next( Detail::Tack, 1, 4, k );
		}
	} else if ( panel.kind == Panel::Hem ) {
		for ( auto steps : panel.run )
			next( steps == 2 ? Detail::Baste : Detail::Fray, steps, 4 );
	} else if ( panel.kind == Panel::Border ) {
		for ( unsigned k = 0; k < 4; ++k )
			next( Detail::Edge, 396, 4 );
		for ( unsigned j = 0; j < 57; ++j ) {
			next( Detail::Vine, 16, 4 );
			for ( unsigned k = 0; k < 4; ++k )
				next( Detail::Petal, 8, 4 );
		}
		for ( unsigned k = 0; k < 9; ++k )
			next( Detail::Line, 54, 4 );
	} else if ( panel.kind == Panel::Front ) {
		next( Detail::Stem, 31, 5 );
		for ( unsigned j = 0; j < 6; ++j ) {
			next( Detail::Sprig, 9, 5 );
			next( Detail::Leaf, 7, 5 );
			next( Detail::Leaf, 7, 5 );
		}
	} else {
		for ( unsigned j = 0; j < 2; ++j )
			next( Detail::Piping, 37, 5 );
	}
	if ( !panel.thread.empty() )
		throw std::invalid_argument( "Unused cord" );
}

// The measured upper-arm tape is folded at a different sample spacing
// from its piping. Its backing must hold in the fitted shape as well as
// under the live carrier. Use OF01's bind key, independent of play time.
inline std::vector<unsigned> attach( Mesh& mesh, std::span<const uint16_t> tags, const auto& displacement,
									 tailoring::TrimTies& ties ) {
	if ( tags.size() != mesh.vertices.size() || mesh.indices.size() % 3 )
		throw std::invalid_argument( "Missing garment labels" );
	Instance<cord::Pattern, std::vector<unsigned>> fit( &resources::Couching::Night );
	const auto& p = fit.base->data;
	const auto rest = [&]( unsigned id ) -> V3 { return mesh.vertices[id].p.xyz; };
	const auto formed = [&]( unsigned id ) -> V3 {
		const auto& v = mesh.vertices[id];
		if ( v.uv.z < 0 )
			throw std::invalid_argument( "Missing OF01 band" );
		const float t = std::clamp( ( v.p.z - 115.f ) * .125f, 0.f, 1.f );
		return rest( id ) + ( t * t * ( 3.f - 2.f * t ) ) * displacement( unsigned( v.uv.z ) );
	};
	panels(
		mesh,
		[&]( Panel panel ) {
			if ( panel.onFoundation() ) {
				for ( auto id : panel.cloth )
					if ( tags[id] != 514 || mesh.vertices[id].uv.w != 7.f )
						throw std::invalid_argument( "Missing wool under embroidery" );
				for ( auto id : panel.thread )
					if ( tags[id] != ( panel.kind == Panel::Border ? 515 : 516 ) ||
						 mesh.vertices[id].uv.w != 7.f )
						throw std::invalid_argument( "Wrong hem material" );
				const Support backing( mesh, panel.cloth );
				cords( panel, [&]( Detail detail, Corners sites, unsigned sides, unsigned ) {
					auto path = cord::rings( sites, sides, rest );
					const auto region = cord::patch( path, backing );
					const Support shell( mesh, region );
					const bool freeEnd = detail == Detail::Fray;
					cord::stitch( path, shell, p, detail == Detail::Edge, freeEnd );
					cord::bind( mesh, sites, path, fit.state );
					// Let the distance and angle between neighbouring stitches
					// change with their own moving triangles. A section still
					// has a round core when the cloth buckles under it.
					// A loose strand has only its root bound to the panel.
					cord::anchor( ties, shell, sites, freeEnd, sides, freeEnd ? LaidThread : RolledPiping );
				} );
				return;
			}
			const unsigned label = panel.kind == Panel::Shoulder ? 2050u
								   : panel.kind == Panel::Velvet ? 2051u
																 : 3u;
			for ( auto sites : { panel.cloth, panel.thread } )
				for ( auto id : sites )
					if ( id >= tags.size() || tags[id] != label ||
						 ( ( label != 2050 || mesh.vertices[id].p.z > 115.f ) && mesh.vertices[id].uv.z < 0 ) )
						throw std::invalid_argument( "Untracked ORR2 embroidery" );
			Support backing( mesh, panel.cloth );
			Mesh pose;
			std::optional<Support> fitted;
			if ( panel.kind == Panel::Velvet ) {
				for ( auto id : panel.cloth ) {
					Vertex v = mesh.vertices[id];
					v.p.xyz = formed( id );
					pose.indices.push_back( unsigned( pose.vertices.size() ) );
					pose.vertices.push_back( v );
				}
				fitted.emplace( pose, pose.indices );
			}
			cord::Cord ridge;
			cords( panel, [&]( Detail detail, Corners sites, unsigned sides, unsigned k ) {
				auto path = cord::rings( sites, sides, rest );
				if ( detail == Detail::Piping ) {
					auto other = cord::rings( sites, sides, formed );
					cord::loop( path, other, backing, *fitted, p );
				} else {
					cord::seat( path, backing, p );
					if ( detail == Detail::Ridge )
						ridge = path;
					if ( detail == Detail::Tack ) {
						// The grey bars secure a braid at its two authored
						// stations. Preserve the crown whilst drawing it in.
						for ( unsigned j = 0; j < 2; ++j ) {
							const float t = ( .05f + .12f * k + .029f * j ) * 36.f;
							unsigned i = unsigned( t );
							const auto& a = ridge.at( i );
							const auto& b = ridge.at( i + 1 );
							const auto edge = cord::Seat( backing, a, b, t - i );
							const V3 station = a.station() + ( t - i ) * ( b.station() - a.station() );
							const V3 axis = simd_normalize( b.station() - a.station() );
							const V3 up = simd_normalize( edge.axis - axis * simd_dot( edge.axis, axis ) );
							path[j].shift = station + up * ( p.shoulder * edge.top ) - path[j].center;
						}
						cord::length( path, p.loopEase, false );
					}
				}
				cord::bind( mesh, sites, path, fit.state );
			} );
		},
		tags );
	nellGilt::apply( mesh, tags, p, ties, fit.state );
	ties.validate( mesh );
	std::sort( fit.state.begin(), fit.state.end() );
	if ( std::adjacent_find( fit.state.begin(), fit.state.end() ) != fit.state.end() )
		throw std::invalid_argument( "Two bindings at one thread site" );
	return std::move( fit.state );
}
} // namespace orra::nellCouching
