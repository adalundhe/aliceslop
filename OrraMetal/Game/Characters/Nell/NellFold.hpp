#pragma once
#include "Game/Characters/Garments/FoldFit.hpp"
#include "Game/Characters/Nell/NellFacing.hpp"
#include "Game/Characters/Nell/NellRuffle.hpp"
#include <set>

namespace orra::nellFold {
// Art/nell_atelier.py, part 7. First four silk courses turn inside
// the wool shell. Behind them sit the cotton ruffle and its 38 cords.
class Cut {
	static constexpr unsigned columns = nellFacing::woolColumns, courses = 4;
	static constexpr unsigned width = 456, rows = 9, loops = 38;
	const Mesh& mesh;
	std::vector<uint32_t> silk, cotton;
	std::set<std::array<float, 3>> lip;
	V3 point( unsigned i ) const { return mesh.vertices[i].p.xyz; }
	static std::array<float, 3> place( V3 p ) { return { p.x, p.y, p.z }; }

public:
	Cut( const Mesh& m, std::span<const uint16_t> tags ) : mesh( m ) {
		if ( tags.size() != mesh.vertices.size() )
			throw std::invalid_argument( "Missing lower dress labels" );
		for ( auto id : mesh.indices ) {
			if ( id >= tags.size() )
				throw std::invalid_argument( "Invalid lower dress index" );
			if ( tags[id] == 515 && mesh.vertices[id].uv.w == 7 && silk.size() < 6 * columns * courses )
				silk.push_back( id );
			if ( tags[id] == 1028 && mesh.vertices[id].uv.w == 7 )
				cotton.push_back( id );
		}
		if ( silk.size() != 6 * columns * courses || cotton.size() != 6 * width * rows + loops * 156 * 3 )
			throw std::invalid_argument( "Incomplete silk return or cotton ruffle" );
		for ( unsigned i = 0; i < columns; ++i )
			lip.insert( place( point( silk[6 * i] ) ) );
		if ( lip.size() != columns )
			throw std::invalid_argument( "Missing lip station" );
	}

	tailoring::CourseMap ruffle() const {
		return nellRuffle::fit( cotton, width, rows, loops, [&]( unsigned i ) { return point( i ); } );
	}

	// Reuse the true sheet runs. The lower cotton label also contains
	// free scalloped cords that can touch the ground below the sheet.
	void interior( const auto& dress, const auto& accept ) const {
		accept( std::span<const uint32_t>( mesh.indices ).subspan( dress.woolIndex, nellFacing::woolCorners ) );
		accept( std::span<const uint32_t>( silk ) );
		accept( std::span<const uint32_t>( cotton ).first( 6 * width * rows ) );
	}

	template <class Dress> auto pin( const Dress& dress, unsigned id ) const {
		auto p = point( id );
		if ( lip.contains( place( p ) ) ) {
			// The lip and the sewn rim can be at the same height in
			// different folds. Assign the free lip its own material
			// course. The actual rest point, area and mass are unchanged.
			auto& chart = dress.cut[Dress::Border];
			if ( chart.rows <= courses )
				throw std::invalid_argument( "Insufficient silk chart" );
			p.z = chart.bottom + courses * ( chart.top - chart.bottom ) / float( chart.rows - 1 );
		}
		return dress.pin( Dress::Border, p, id );
	}

	template <class Dress> void fit( Dress& dress ) const {
		if ( dress.woolIndex > mesh.indices.size() ||
			 mesh.indices.size() - dress.woolIndex < nellFacing::woolCorners )
			throw std::invalid_argument( "Missing shell at the fold" );
		const auto* wool = mesh.indices.data() + dress.woolIndex;
		const auto& shell = dress.cut[Dress::Skirt];
		const auto& inner = dress.cut[Dress::Under];
		const float reach = shell.excursionCm + inner.excursionCm + 2.f * dress.layers.clearanceCm;
		const tailoring::FacingBacking panel( mesh, silk );
		tailoring::FoldFit fold( dress.fold, dress.panel.guide, reach, dress.layers );
		for ( unsigned i = 0; i < columns; ++i ) {
			auto a = wool[6 * i], b = silk[6 * ( columns * ( courses - 1 ) + i ) + 5];
			if ( !simd_equal( point( a ), point( b ) ) )
				throw std::invalid_argument( "Open silk turn at bind" );
			fold.join( dress.pin( Dress::Skirt, point( a ), a ), pin( dress, b ) );
		}
		auto lining = [&]( unsigned i ) { return pin( dress, i ); };
		auto support = [&]( V3 p, bool outer, bool trim ) {
			auto sample = dress.pin( outer ? Dress::Skirt : Dress::Under, p, 0 );
			fold.support( panel, p, sample, lining, outer, trim );
		};
		constexpr unsigned end = 6 * rows * width;
		// The sewn course itself has no relative displacement.
		for ( unsigned i = 6 * columns; i < nellFacing::woolCorners; i += 6 )
			support( point( wool[i] ), true, false );
		for ( unsigned i = 0; i < end; i += 6 )
			support( point( cotton[i] ), false, false );
		for ( unsigned i = 0; i < end; i += 6 )
			support( .5f * ( point( cotton[i] ) + point( cotton[i + 5] ) ), false, false );
		for ( unsigned i = end; i < cotton.size(); i += 6 )
			support( point( cotton[i] ), false, true );
		// The free lip can slip between a pair of cotton witnesses.
		// Check that edge from the opposite side as well.
		const tailoring::FacingBacking ruffle( mesh, std::span( cotton ).first( end ) );
		auto inset = [&]( unsigned i ) { return dress.pin( Dress::Under, point( i ), i ); };
		for ( unsigned i = 0; i < columns; ++i ) {
			auto id = silk[6 * i];
			fold.support( ruffle, point( id ), lining( id ), inset, false, false );
		}
		// The sparse return chord behind an applied facing can enter
		// its own front panel when the whole cut flexes sharply. Sample
		// dense outer courses against the long triangle on the inside.
		// Each side retains its actual endpoint weights and chart. The
		// final sewn edge and the decorative bands are not free surfaces.
		const auto first = dress.pleatIndex;
		if ( first > mesh.indices.size() ||
			 mesh.indices.size() - first < ( nellFacing::rows + 1 ) * nellFacing::stride )
			throw std::invalid_argument( "Missing upper return" );
		const auto skin = std::span<const uint32_t>( mesh.indices ).subspan( first );
		const tailoring::FacingBacking reverse(
			mesh, skin.subspan( nellFacing::rows * nellFacing::stride, nellFacing::stride ) );
		const auto priorStops = fold.size();
		auto bindSilk = [&]( unsigned id ) { return dress.pin( Dress::Pleat, point( id ), id ); };
		for ( unsigned j = 0; j < std::size( nellFacing::drop ); ++j )
			for ( unsigned c = 0; c < nellFacing::sectors; ++c ) {
				const auto id = skin[( nellFacing::start + j ) * nellFacing::stride + 6 * c];
				fold.support( reverse, point( id ), bindSilk( id ), bindSilk, false, false,
							  tailoring::FoldFit::Surface::Same );
			}
		if ( fold.size() == priorStops )
			throw std::invalid_argument( "Upper facing has no self-contact support" );
		fold.finish();
	}
};
} // namespace orra::nellFold
