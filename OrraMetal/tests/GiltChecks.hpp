#pragma once
#include "NellGilt.hpp"
#include <cstdio>

namespace orra::giltCheck {
inline void require( bool value, const char* reason ) {
	if ( !value )
		throw std::invalid_argument( reason );
}
struct Report {
	using Span = nellGilt::Span;
	static constexpr unsigned lower = 5467;
	std::vector<unsigned> panel, pattern;
	unsigned frames = 0, sections = 0, joins = 0, missing = 0;
	float peakGap = 0, shown = 1.e6f, open = -1.e6f;
	void prepare( const Mesh& mesh, const tailoring::TrimTies& ties, const auto& station ) {
		nellGilt::visit( mesh, [&]( Span host, Span raised ) {
			panel.assign( host.begin(), host.end() );
			pattern.assign( raised.begin(), raised.end() );
		} );
		require( panel.size() == 3 * 33408 && pattern.size() == 58788, "Incomplete silk or raised trim" );
		std::vector<bool> silk( mesh.vertices.size() );
		for ( auto id : panel )
			silk.at( id ) = true;
		unsigned first = lower;
		auto check = [&]( Span piece, unsigned count ) {
			for ( auto id : piece ) {
				const unsigned row = station( id );
				require( row >= first && row < first + count, "Shared or missing raised station" );
			}
			for ( unsigned i = first; i < first + count; ++i ) {
				const auto& row = ties.rows.at( i );
				require( row.profile == ( i < lower + 698 ? RolledPiping : LaidThread ),
						 "Missing bias cord type" );
				require( silk.at( row.a ) && silk.at( row.b ) && silk.at( row.c ),
						 "Gilt seated on wrong layer" );
			}
			first += count;
		};
		auto strand = [&]( nellGilt::Work, Span piece, unsigned n ) {
			const unsigned count = ( piece.size() + 12 ) / ( 6 * n );
			for ( unsigned s = 0; s + 1 < count; ++s ) {
				for ( unsigned j = 0; j < n; ++j ) {
					const unsigned k = 6 * ( n * s + j );
					require( station( piece[k] ) == first + s && station( piece[k + 5] ) == first + s + 1,
							 "Crossed or severed ring" );
				}
			}
			check( piece, count );
		};
		nellGilt::trace( pattern, strand, [&]( Span bead ) { check( bead, 1 ); } );
		require( first == ties.rows.size() && first == lower + 2258, "Incomplete silk gauge" );
	}
	// Measure each complete section on the closest actual outward
	// triangle of the final panel, independent of the assigned seat.
	void inspect( const auto& at ) {
		Mesh copy;
		copy.vertices.reserve( panel.size() );
		copy.indices.reserve( panel.size() );
		for ( unsigned id : panel ) {
			Vertex v{};
			v.p = simd_make_float4( at( id ), 1.f );
			copy.indices.push_back( unsigned( copy.vertices.size() ) );
			copy.vertices.push_back( v );
		}
		const tailoring::FacingBacking silk( copy, copy.indices );
		auto sample = [&]( std::span<const V3> q ) {
			V3 center{};
			for ( V3 v : q )
				center += v;
			center /= float( q.size() );
			const tailoring::ClosestLayer near( silk, center, .65f, -1.f );
			require( near.found, "Detached gilt" );
			float bottom = 1.e6f, top = -1.e6f;
			for ( V3 v : q ) {
				float value = 10.f * simd_dot( near.normal, v - near.point );
				require( std::isfinite( value ), "Invalid raised profile" );
				bottom = std::min( bottom, value );
				top = std::max( top, value );
			}
			++sections;
			peakGap = std::max( peakGap, bottom );
			shown = std::min( shown, top );
			missing += bottom > .5f || top < 0.f;
		};
		std::vector<std::array<V3, 4>> tips;
		auto yarn = [&]( nellGilt::Work work, Span strip, unsigned sides ) {
			const unsigned count = ( strip.size() + 12 ) / ( 6 * sides );
			std::array<V3, 5> q{};
			for ( unsigned i = 0; i + 1 < count; ++i ) {
				for ( unsigned f = i == 0 ? 0 : 1; f <= 3; ++f ) {
					for ( unsigned j = 0; j < sides; ++j ) {
						const unsigned k = ( sides * i + j ) * 6;
						const V3 a = at( strip[k] ), b = at( strip[k + 5] );
						q[j] = a + float( f ) / 3.f * ( b - a );
					}
					sample( { q.data(), sides } );
				}
			}
			if ( work == nellGilt::Work::Petal )
				tips.push_back( { q[0], q[1], q[2], q[3] } );
		};
		auto head = [&]( Span bead ) {
			require( bead.size() == 108 && tips.size() == 2, "Incomplete finial" );
			std::array<V3, 108> q{};
			V3 center{};
			for ( unsigned k = 0; k < q.size(); ++k ) {
				q[k] = at( bead[k] );
				center += q[k];
			}
			sample( q );
			center /= float( q.size() );
			for ( const auto& tip : tips ) {
				float best = 1.e6f;
				for ( const V3 v : tip ) {
					float far = -1.e6f;
					for ( unsigned k = 0; k < q.size(); k += 3 ) {
						V3 a = q[k], n = simd_normalize( simd_cross( q[k + 1] - a, q[k + 2] - a ) );
						const float d = simd_dot( center - a, n ) > 0 ? -1.f : 1.f;
						float dist = 10.f * d * simd_dot( v - a, n );
						require( std::isfinite( dist ), "Collapsed finial" );
						far = std::max( far, dist );
					}
					best = std::min( best, far );
				}
				++joins;
				open = std::max( open, best );
			}
			tips.clear();
		};
		nellGilt::trace( pattern, yarn, head );
		if ( !frames )
			require( peakGap < .25f && shown > .25f && open < -.10f, "Unseated raised pattern at bind" );
		++frames;
	}
	void finish( unsigned histories ) const {
		std::printf( "Raised silk %u poses, %u sections, %u outside. Peak gap %.5f, min shown %.5f, "
					 "%u petal tips, max distance to inside %.5f mm\n",
					 frames, sections, missing, peakGap, shown, joins, open );
		require( frames == histories && sections == frames * 6458 && joins == frames * 48,
				 "Missing raised histories" );
		require( !missing && open < .50f, "Loose or buried silk ornament" );
	}
};
} // namespace orra::giltCheck
