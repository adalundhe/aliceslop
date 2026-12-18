#pragma once
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/FlatMap.hpp"
#include "Game/Characters/Garments/FoldContact.hpp"
#include "Game/Characters/Garments/LayerFit.hpp"

namespace orra::tailoring {
class FoldFit {
	using Fold = weave::Fold;
	struct Candidate {
		Fold::Stop stop;
		float distance;
		std::vector<Fold::Tap> taps;
	};
	Fold& fold;
	const std::span<weave::Guide> guides;
	const float reach, clearance;
	std::vector<Candidate> selected;
	::engine::core::FlatHashMap<uint32_t, size_t> lookup;
	std::vector<int> sewn;

public:
	FoldFit( Fold& out, std::span<weave::Guide> guide, float reachCm, const weave::Layers& allowance )
		: fold( out ), guides( guide ), reach( reachCm ), clearance( 2.f * allowance.clearanceCm ),
		  sewn( guide.size(), -1 ) {
		if ( !( clearance > 0 && reach > clearance && allowance.passes ) || !fold.stops.empty() ||
			 !fold.join.empty() || guide.size() > UINT16_MAX )
			throw std::invalid_argument( "Invalid fold fit" );
		// Two interfaces meet at this fold, one on either side.
		fold.passes = 2 * allowance.passes;
	}

	// Coincident texture and face splits have the same quantized
	// coordinates. A sewn site shares the shell's excursion limit.
	void join( const auto& shell, const auto& lining ) {
		if ( shell.st != lining.st )
			throw std::invalid_argument( "Fold charts do not meet" );
		auto site = weave::LayerSite::from( shell );
		for ( unsigned j = 0; j < 4; ++j ) {
			if ( site.weight[j] == 0 )
				continue;
			auto a = shell.tap( j ), b = lining.tap( j );
			if ( a >= guides.size() || b >= guides.size() || a == b ||
				 ( sewn[b] >= 0 && unsigned( sewn[b] ) != a ) )
				throw std::invalid_argument( "Ambiguous fold attachment" );
			if ( sewn[b] < 0 ) {
				sewn[b] = int( a );
				fold.join.push_back( { uint16_t( a ), uint16_t( b ) } );
				guides[b].freeM = guides[a].freeM;
			}
		}
	}

	size_t size() const { return selected.size(); }
	enum class Surface { Separate, Same };
	// Shell sites have already met the outer layer. Keep them fixed.
	// Turned lips, linings and trim may separate or move tangentially.
	void support( const FacingBacking& facing, V3 p, const auto& pin, const auto& bind, bool shell, bool trim,
				  Surface surface = Surface::Separate ) {
		ClosestLayer q( facing, p, reach, 1.f );
		if ( !q.found || q.range < 1.e-4f )
			return;
		Fold::Stop s{};
		s.point = p;
		s.backed = surface == Surface::Same;
		s.normal = ( p - q.point ) / q.range;
		// A chart may double back inside one cell. Keep a separate
		// closest witness for each facing direction and each trim layer.
		uint32_t dir = unsigned( ( atan2f( s.normal.y, s.normal.x ) * .15915494309f + 1.f ) * 8 ) & 7;
		uint32_t cell = ( pin.tap( 0 ) << 8 ) | ( unsigned( trim ) << 7 ) | ( ( pin.st >> 31 ) << 6 ) |
						( ( ( pin.st >> 15 ) & 1 ) << 4 ) | ( dir << 1 ) | unsigned( s.normal.z >= 0 );
		// Two sides of one cut can use the same four guides. Preserve
		// distinct signed sensitivities in separate quarter cells. Do
		// not let the unrelated hem and lining replace these contacts.
		if ( surface == Surface::Same )
			cell = ( 1u << 31 ) | ( pin.tap( 0 ) << 8 ) | ( ( pin.st >> 30 ) << 6 ) |
				   ( ( ( pin.st >> 14 ) & 3u ) << 4 ) | ( dir << 1 ) | unsigned( s.normal.z >= 0 );
		auto prev = lookup.find( cell );
		if ( prev != lookup.end() && selected[prev->second].distance <= q.range )
			return;
		for ( unsigned i = 0; i < 3; ++i )
			s.corner[i] = facing.mesh.vertices[facing.corners[q.corner + i]].p.xyz;
		auto u = s.corner[1] - s.corner[0], v = s.corner[2] - s.corner[0], r = q.point - s.corner[0];
		auto n = simd_cross( u, v );
		float b = simd_dot( simd_cross( r, v ), n ) / simd_length_squared( n );
		float c = simd_dot( simd_cross( u, r ), n ) / simd_length_squared( n );
		s.bary = { 1.f - b - c, b, c };
		// Reserve up to one clearance per face. Thin authored joins
		// retain at least one third of their original free travel.
		s.room = std::min( surface == Surface::Same ? .5f * clearance : clearance, ( 2.f / 3.f ) * q.range );
		::engine::core::FlatMap<uint16_t, float> weights;
		weights.reserve( 16 );
		auto add = [&]( const auto& chart, float scale ) {
			auto site = weave::LayerSite::from( chart );
			for ( unsigned j = 0; j < 4; ++j )
				weights[site.index[j]] += scale * site.weight[j];
		};
		add( pin, 1.f );
		for ( unsigned i = 0; i < 3; ++i )
			add( bind( facing.corners[q.corner + i] ), -s.bary[i] );
		std::vector<Fold::Tap> taps;
		float norm = 0;
		for ( bool free : { true, false } ) {
			for ( auto [id, w] : weights ) {
				if ( id >= guides.size() )
					throw std::invalid_argument( "Missing fold guide" );
				if ( std::abs( w ) < 1.e-6f )
					continue;
				bool movable = sewn[id] < 0 && guides[id].freeM > 0 && !( shell && w > 0 );
				if ( movable != free )
					continue;
				if ( free )
					norm += w * w;
				taps.push_back( { id, w } );
			}
			if ( free )
				s.moving = uint16_t( taps.size() );
		}
		if ( norm <= 1.e-10f )
			return;
		s.total = uint16_t( taps.size() );
		s.inverse = 1.f / norm;
		auto [it, inserted] = lookup.emplace( cell, selected.size() );
		if ( inserted )
			selected.emplace_back();
		selected[it->second] = { s, q.range, std::move( taps ) };
	}

	void finish() {
		for ( auto& trial : selected ) {
			trial.stop.first = uint32_t( fold.taps.size() );
			fold.stops.push_back( trial.stop );
			fold.taps.insert( fold.taps.end(), trial.taps.begin(), trial.taps.end() );
		}
		fold.validate( guides );
	}
};
} // namespace orra::tailoring
