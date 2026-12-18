#pragma once
#include "Game/Characters/Garments/Dress.hpp"
#include "tests/GiltChecks.hpp"
#include "tests/PipeChecks.hpp"
#include "Game/Characters/Nell/NellCouching.hpp"
#include <cstdio>

namespace orra::trimCheck {
inline void ensure( bool ok, const char* message ) {
	if ( !ok )
		throw std::runtime_error( message );
}

// Independent reference in the solved carrier, including previous pose.
// One sampled section names its own four corners. Where a free fray
// follows the section, all its copies must retain their relative motion.
struct Report {
	giltCheck::Report gilt;
	pipeCheck::Report piping;
	std::vector<unsigned> pin, owner;
	std::vector<bool> frayed;
	struct Transfer {
		V3 now, prior;
	};
	std::vector<Transfer> corrections;
	size_t roots = 0, ties = 0, loose = 0, bridges = 0;
	float gap = 0, buried = 0, release = 0, stick = 0, remainder = 0, freeMotion = 0;

	void prepare( const Mesh& mesh, const DressStudy& dress ) {
		const auto& map = dress.ties;
		ensure( map.rows.size() == giltCheck::Report::lower + nellGilt::stations, "Missing hem station" );
		pin.assign( mesh.vertices.size(), UINT32_MAX );
		for ( unsigned i = 0; i < dress.pins.size(); ++i )
			pin.at( dress.pins[i].site ) = i;
		owner.assign( dress.pins.size(), UINT32_MAX );
		corrections.resize( map.rows.size() );
		frayed.assign( map.rows.size(), false );
		for ( unsigned i = 0; i < map.rows.size(); ++i ) {
			const auto& r = map.rows[i];
			for ( unsigned hit : { r.a, r.b, r.c } ) {
				const auto& v = mesh.vertices.at( hit );
				ensure( v.uv.w == 7.f && v.p.w == ( i < giltCheck::Report::lower ? 2.f : 3.f ) &&
							pin.at( hit ) != UINT32_MAX,
						"Wrong trim foundation" );
			}
			for ( unsigned j = 0; j < r.count; ++j ) {
				const auto site = map.copies.at( r.first + j );
				const auto& v = mesh.vertices.at( site );
				auto& k = owner.at( pin.at( site ) );
				ensure( v.uv.w == 7.f && ( v.p.w == 3.f || v.p.w == 4.f ) && k == UINT32_MAX,
						"Broken trim tie" );
				k = i;
			}
		}
		auto stationOf = [&]( unsigned id ) { return owner.at( pin.at( id ) ); };
		gilt.prepare( mesh, map, stationOf );
		piping.prepare( mesh, map, pin, owner.size() );
		auto invalid = [&]( auto change ) {
			auto copy = map;
			change( copy );
			try {
				copy.validate( mesh );
			} catch ( const std::invalid_argument& ) {
				return;
			}
			throw std::runtime_error( "Missing or invalid span survived" );
		};
		invalid( []( auto& c ) { c.bridges.clear(); } );
		invalid( []( auto& c ) { c.bridgeIndex.clear(); } );
		const auto first = std::find( map.bridgeIndex.begin(), map.bridgeIndex.end(), 1u );
		ensure( first != map.bridgeIndex.end(), "Missing arch contacts" );
		const auto k = size_t( first - map.bridgeIndex.begin() );
		invalid( [&]( auto& c ) { c.bridgeIndex[k] = 0; } );
		invalid( [&]( auto& c ) { c.bridgeIndex[k] = 2; } );
		invalid( []( auto& c ) { c.bridges[0].a = c.copies.front(); } );
		invalid( [&]( auto& c ) { c.bridges[0].other = unsigned( k ); } );
		invalid( []( auto& c ) { c.bridges[0].heightCm += .01f; } );
		std::printf(
			"Raised support %zu active, %zu stations, %zu bytes\n", map.bridges.size(), map.bridgeIndex.size(),
			map.bridges.size() * sizeof( StitchBridge ) + map.bridgeIndex.size() * sizeof( uint16_t ) );
		// A wool triangle has a legal index and weight layout but may
		// never carry the silk pattern.
		auto swapped = map;
		swapped.rows.at( giltCheck::Report::lower ).a = map.rows.front().a;
		bool rejected = false;
		try {
			giltCheck::Report broken;
			broken.prepare( mesh, swapped, stationOf );
		} catch ( const std::invalid_argument& ) {
			rejected = true;
		}
		ensure( rejected, "Crossed wool and silk supports survived" );
		unsigned refs = 0;
		nellCouching::panels( mesh, [&]( auto panel ) {
			if ( !panel.onFoundation() )
				return;
			nellCouching::cords( panel, [&]( auto kind, auto span, unsigned n, unsigned ) {
				ensure( n == 4, "Broken radial hem" );
				auto station = [&]( unsigned k ) { return owner.at( pin.at( span[k] ) ); };
				for ( auto id : span )
					ensure( owner.at( pin.at( id ) ) != UINT32_MAX, "Unbound trim site" );
				for ( unsigned k = 0; k + 24 <= span.size() - 12; k += 24 ) {
					auto a = station( k ), b = station( k + 5 );
					for ( unsigned j = 1; j < n; ++j )
						ensure( station( k + 6 * j ) == a && station( k + 6 * j + 5 ) == b, "Split hem ring" );
					ensure( ( kind == nellCouching::Detail::Fray ) == ( a == b ),
							"Severed fray or pinned free end" );
				}
				refs += span.size();
				if ( kind == nellCouching::Detail::Fray ) {
					const auto row = station( 0 );
					ensure( !frayed.at( row ), "Shared free strand" );
					frayed[row] = true;
					++roots;
				}
			} );
		} );
		ensure( roots == 57 && refs == 131196, "Omitted lower trim" );
		for ( size_t i = 0; i < giltCheck::Report::lower; ++i )
			ensure( map.rows[i].profile == ( frayed[i] ? LaidThread : RolledPiping ),
					"Lost section or free end" );
	}

	void inspect( const tailoring::TrimTies& map, const auto& at ) {
		gilt.inspect( at );
		for ( unsigned i = 0; i < map.rows.size(); ++i ) {
			const auto& row = map.rows[i];
			const V3 a = at( row.a ), v = at( row.b ) - a, w = at( row.c ) - a;
			const V3 n = simd_normalize( simd_cross( w, v ) );
			V3 center{};
			float bottom = 1.e6f, top = -1.e6f;
			for ( unsigned k = 0; k < 4; ++k ) {
				const V3 u = at( map.copies[row.first + k] ) - a;
				center += .25f * u;
				const float h = 10.f * simd_dot( n, u );
				bottom = std::min( bottom, h );
				top = std::max( top, h );
			}
			// The line and normal come from the three final backing sites.
			const auto seat =
				pipeCheck::Report::anchor( map, i, a + row.s * v + row.t * w - row.heightCm * n, at );
			const float err = 10.f * simd_distance( center + a, seat );
			ensure( std::isfinite( err + bottom + top ), "Degenerate posed seam triangle" );
			stick = std::max( stick, err );
			++ties;
			if ( i >= giltCheck::Report::lower )
				continue;
			gap = std::max( gap, bottom );
			buried = std::max( buried, -top );
			bridges += bottom > .5f || top < -.5f;
		}
	}

	// Existing DressTest subtracts the draw with its chart removed. A
	// stitched section also follows the difference of the two deformed
	// supports. Recover its translation from those three independent
	// wool sites and the four original trim chart weights.
	void compare( const DressStudy& study, const auto& held, const auto* erased, std::span<const V4> current,
				  std::span<const V4> previous ) {
		const auto& map = study.ties;
		piping.compare( study, pin, held, erased, current, previous );
		auto delta = [&]( const StitchTie& row, bool past, std::span<const V4> field ) {
			auto anchor = [&]( bool loaded ) {
				auto at = [&]( unsigned site ) -> V3 {
					const auto& q = loaded ? held[pin.at( site )] : erased[site];
					return past ? q.prior.xyz : q.pos.xyz;
				};
				const unsigned i = unsigned( &row - map.rows.data() );
				return pipeCheck::Report::anchor( map, i, tailoring::TrimTies::target( row, at ), at );
			};
			const V3 change = anchor( true ) - anchor( false );
			auto shift = [&]( unsigned site ) -> V3 { return study.pins[pin.at( site )].read( field ).xyz; };
			const V3 raw = map.center( row, shift );
			release = std::max( release, simd_distance( change, raw ) );
			return change - raw;
		};
		for ( unsigned i = 0; i < map.rows.size(); ++i ) {
			auto& row = map.rows[i];
			corrections[i] = { delta( row, false, current ), delta( row, true, previous ) };
			// Copies vary with material seams and vertex deduplication.
			if ( !frayed.at( i ) )
				continue;
			auto p = map.copies[row.first];
			for ( unsigned k = 4; k < row.count; ++k ) {
				const auto j = map.copies[row.first + k];
				const V3 rest = erased[j].pos.xyz - erased[p].pos.xyz;
				const V3 actual = held[pin[j]].pos.xyz - held[pin[p]].pos.xyz;
				freeMotion = std::max( freeMotion, simd_distance( rest, actual ) );
			}
			++loose;
		}
	}
	bool sewn( unsigned i ) const { return owner[i] != UINT32_MAX; }
	void check( unsigned i, V3 d, V3 e ) {
		if ( piping.points[i] != UINT32_MAX ) {
			const auto& s = piping.sites[piping.points[i]];
			remainder = std::max( { remainder, simd_distance( s.now, d ), simd_distance( s.old, e ) } );
			return;
		}
		const auto& s = corrections.at( owner[i] );
		remainder = std::max( { remainder, simd_distance( s.now, d ), simd_distance( s.prior, e ) } );
	}
	void finish( unsigned samples ) const {
		std::printf( "Trim %zu ties, %zu outside, %.5f high, %.5f buried, %.5f carrier residual mm. "
					 "Prior and current transfer %.6f cm. Omit %.4f cm. Loose %zu differential %.5f cm\n",
					 ties, bridges, gap, buried, stick, remainder, release, loose, freeMotion );
		gilt.finish( 1 + 28 );
		piping.finish( samples );
		ensure( ties == ( 1 + 28 ) * ( giltCheck::Report::lower + nellGilt::stations ) &&
					loose == samples * 57 && release > .05f && freeMotion > .001f,
				"Incomplete or insensitive hem checks" );
		ensure( stick < .002f && remainder < .0002f, "Drifting stitched trim" );
		ensure( !bridges, "Missed or buried hem anchor" );
	}
};
} // namespace orra::trimCheck
