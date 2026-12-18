#pragma once
#include "Game/Characters/Garments/Dress.hpp"
#include "tests/RuffleChecks.hpp"
#include <cstdio>

namespace orra::pickupChecks {
// Independent witnesses in the submitted topology. The return in the
// last silk course and the first wool course share a fold. Through the
// petticoat there are two thread returns per scallop.
struct Report {
	struct Eye {
		unsigned ring[4];
		V3 center( const auto& point ) const {
			V3 p{};
			for ( auto id : ring )
				p += point( id );
			return .25f * p;
		}
	};
	struct Turn {
		Eye main, split, tucked;
		unsigned cloth;
	};
	struct Scallop {
		Eye start, end;
		unsigned startCloth, endCloth;
		Turn turn[2];
	};
	struct Gaps {
		float silk = 0, base = 0, split = 0, returning = 0;
		void measure( float& high, V3 a, V3 b ) {
			float d = 10.f * simd_distance( a, b );
			if ( !std::isfinite( d ) )
				throw std::runtime_error( "Invalid submitted seam" );
			high = std::max( high, d );
		}
		void print( const char* label ) const {
			std::printf( "Hem %s, peaks in mm. Facing %.5f, scallop %.5f, branch %.5f, pickup %.5f\n", label,
						 silk, base, split, returning );
		}
	} gaps;
	std::array<std::array<unsigned, 2>, 396> fold{};
	std::array<Scallop, 38> loop{};
	unsigned histories = 0;
	float omittedMm = 0;
	void checkEdge( const auto& point ) const {
		for ( auto pair : fold )
			if ( !( simd_distance( point( pair[0] ), point( pair[1] ) ) <= .0001f ) )
				throw std::runtime_error( "Open submitted fold" );
	}
	void checkField( const DressStudy& study, std::span<const V4> field ) {
		for ( auto [a, b] : study.fold.join ) {
			if ( !simd_equal( field[a].xyz, field[b].xyz ) )
				throw std::runtime_error( "Open fold guide" );
		}
		if ( omittedMm > 1.f )
			return;
		// Remove only the turned side of the binding. The shared
		// carrier cancels at coincident bind points.
		auto omitted = std::vector<V4>( field.begin(), field.end() );
		for ( auto [a, b] : study.fold.join )
			omitted[b].xyz = V3{};
		auto at = [&]( unsigned id ) {
			auto site = std::lower_bound( study.pins.begin(), study.pins.end(), id,
										  []( const DressPin& a, unsigned i ) { return a.site < i; } );
			if ( site == study.pins.end() || site->site != id )
				throw std::runtime_error( "Unbound fold site" );
			return site->read( omitted ).xyz;
		};
		for ( auto pair : fold )
			omittedMm = std::max( omittedMm, 10.f * simd_distance( at( pair[0] ), at( pair[1] ) ) );
	}
	void prepare( const Mesh& mesh, const DressStudy& study, const std::vector<unsigned>& type ) {
		using S = DressStudy;
		std::vector<unsigned> cut( mesh.vertices.size(), S::Cuts ), wool, silk, cotton;
		for ( unsigned i = 0; i < study.pins.size(); ++i )
			cut.at( study.pins[i].site ) = type.at( i );
		for ( unsigned id : mesh.indices ) {
			switch ( cut.at( id ) ) {
				case S::Skirt:
					wool.push_back( id );
					break;
				case S::Border:
					silk.push_back( id );
					break;
				case S::Under:
					cotton.push_back( id );
					break;
				default:
					break;
			}
		}
		if ( wool.size() < 6 * 396 * 77 || silk.size() < 6 * 396 * 4 || cotton.size() != 3 * 14136 )
			throw std::runtime_error( "Incomplete return or petticoat" );
		ruffleChecks::check( mesh, study, cotton );
		for ( unsigned i = 0; i < fold.size(); ++i )
			fold[i] = { wool[6 * i], silk[6 * ( 3 * 396 + i ) + 5] };
		for ( unsigned i = 0; i < loop.size(); ++i ) {
			const auto first = 3 * ( 8208 + i * 156 );
			auto eye = [&]( unsigned off, unsigned n, unsigned k ) {
				const unsigned base = first + 3 * off + 24 * std::min( k, n - 1 ) + ( k == n ? 5 : 0 );
				return Eye{ { cotton[base], cotton[base + 6], cotton[base + 12], cotton[base + 18] } };
			};
			auto& a = loop[i];
			a.start = eye( 0, 10, 0 );
			a.end = eye( 0, 10, 10 );
			a.startCloth = cotton[6 * ( 12 * i )];
			a.endCloth = cotton[6 * ( 12 * ( i + 1 ) % 456 )];
			for ( unsigned side = 0; side < 2; ++side ) {
				const unsigned base = 84 + 36 * side;
				a.turn[side] = { eye( 0, 10, 3 + 4 * side ), eye( base, 4, 0 ), eye( base, 4, 4 ),
								 cotton[6 * ( 456 + 12 * i + 4 + side * 4 )] };
			}
		}
	}
	void inspect( const auto& point ) {
		auto& g = gaps;
		for ( auto& w : fold )
			g.measure( g.silk, point( w[0] ), point( w[1] ) );
		for ( auto& a : loop ) {
			g.measure( g.base, point( a.startCloth ), a.start.center( point ) );
			g.measure( g.base, point( a.endCloth ), a.end.center( point ) );
			for ( auto& b : a.turn ) {
				g.measure( g.split, b.main.center( point ), b.split.center( point ) );
				g.measure( g.returning, b.tucked.center( point ), point( b.cloth ) );
			}
		}
		++histories;
	}
	void rest( const auto& point ) {
		inspect( point );
		gaps.print( "bind" );
		if ( gaps.silk > .001f || gaps.base > .01f || gaps.split > .01f || gaps.returning > .01f )
			throw std::runtime_error( "Detached pickup or return at bind" );
		auto displaced = *this;
		displaced.loop[0].turn[0].cloth = loop[1].turn[0].cloth;
		displaced.fold[0][1] = fold[1][1];
		displaced.inspect( point );
		if ( displaced.gaps.silk < .1f || displaced.gaps.returning < .1f )
			throw std::runtime_error( "Missed moved seam witness" );
		histories = 0;
		gaps = {};
	}
	void finish() const {
		gaps.print( "moving" );
		std::printf( "Fold ablation %.5f mm\n", omittedMm );
		if ( histories != 28 || gaps.silk > .001f || omittedMm < 1.f || gaps.base > .25f || gaps.split > .25f ||
			 gaps.returning > .25f )
			throw std::runtime_error( "Loose moving lace or missing histories" );
	}
};
} // namespace orra::pickupChecks
