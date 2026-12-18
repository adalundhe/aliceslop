#pragma once
#include "Game/Characters/Garments/FoldedStitch.hpp"

namespace orra::nellGilt {
using Span = tailoring::couching::Corners;
namespace cord = tailoring::couching;
constexpr size_t faceCount = 2 * 348 * 48, returnCount = 2 * 348 * 4;
constexpr size_t patternCount = 2 * 3486 + 12 * 364 + 24 * ( 100 + 4 * 52 + 36 );
constexpr unsigned stations = 2 * 349 + 12 * 46 + 24 * ( 13 + 4 * 7 + 1 );
enum class Work { Turn, Rib, Arch, Petal, Scroll };
inline void trace( Span piece, const auto& cordPath, const auto& bead ) {
	auto take = [&]( unsigned faces ) {
		if ( piece.size() < 3 * faces )
			throw std::invalid_argument( "Missing laid gold" );
		auto cut = piece.first( 3 * faces );
		piece = piece.subspan( 3 * faces );
		return cut;
	};
	auto strand = [&]( Work kind, unsigned steps, unsigned sides ) {
		cordPath( kind, take( 2 * ( steps + 1 ) * sides - 4 ), sides );
	};
	for ( unsigned j = 0; j < 2; ++j )
		strand( Work::Turn, 348, 5 );
	for ( unsigned j = 0; j < 12; ++j )
		strand( Work::Rib, 45, 4 );
	for ( unsigned j = 0; j < 24; ++j ) {
		strand( Work::Arch, 12, 4 );
		for ( unsigned i = 0; i < 2; ++i ) {
			strand( Work::Petal, 6, 4 );
			strand( Work::Scroll, 6, 4 );
		}
		bead( take( 36 ) );
	}
	if ( !piece.empty() )
		throw std::invalid_argument( "Unregistered raised work" );
}
// Skip the 515 hem and stop before the separate back gores. NCT and
// the UV-split runtime mesh deliberately differ in their vertex counts.
inline void visit( const Mesh& mesh, const auto& accept, std::span<const uint16_t> tags = {} ) {
	constexpr size_t skip = 3 * 42808, size = 3 * ( faceCount + returnCount + patternCount );
	std::vector<unsigned> ids;
	ids.reserve( size );
	size_t offset = 0;
	for ( unsigned id : mesh.indices ) {
		const auto& v = mesh.vertices.at( id );
		if ( v.uv.w != 7.f || v.p.w != 3.f || offset++ < skip )
			continue;
		if ( !tags.empty() && ( id >= tags.size() || tags[id] != 771 ) )
			throw std::invalid_argument( "Wrong silk host" );
		ids.push_back( id );
		if ( ids.size() == size )
			break;
	}
	if ( ids.size() != size )
		throw std::invalid_argument( "Missing silk pattern" );
	const Span section = ids;
	accept( section.first( 3 * faceCount ), section.last( 3 * patternCount ) );
}

inline void apply( Mesh& mesh, std::span<const uint16_t> tags, const cord::Pattern& p,
				   tailoring::TrimTies& ties, std::vector<unsigned>& changed ) {
	const auto rest = [&]( unsigned id ) -> V3 { return mesh.vertices[id].p.xyz; };
	visit(
		mesh,
		[&]( Span panel, Span trim ) {
			const tailoring::FacingBacking backing( mesh, panel );
			std::vector<cord::Ring> petals;
			auto yarn = [&]( Work work, Span sites, unsigned sides ) {
				auto path = cord::rings( sites, sides, rest );
				const auto piece = cord::patch( path, backing );
				const tailoring::FacingBacking shell( mesh, piece );
				// The broad arches span folded silk. Bed each by its overlap
				// share of the local rise before the length, winding and
				// exposure constraints. Leave the attached petals independent.
				auto seat = p;
				if ( work == Work::Arch )
					seat.rise *= 1.f - p.overlap;
				cord::stitch( path, shell, seat, work == Work::Turn, false, p.reserveMm );
				if ( work == Work::Petal )
					petals.push_back( path.back() );
				cord::bind( mesh, sites, path, changed );
				const unsigned first = unsigned( ties.rows.size() );
				cord::anchor( ties, shell, sites, false, sides, RolledPiping );
				if ( work == Work::Arch )
					cord::supportSpans( ties, shell, first, p.reserveMm );
			};
			auto bead = [&]( Span sites ) {
				std::vector<unsigned> copies;
				V3 lo = rest( sites[0] ), hi = lo;
				for ( auto id : sites ) {
					auto q = rest( id );
					lo = simd_min( lo, q );
					hi = simd_max( hi, q );
					if ( std::find( copies.begin(), copies.end(), id ) == copies.end() )
						copies.push_back( id );
				}
				const auto center = .5f * ( lo + hi );
				tailoring::ClosestLayer nearest( backing, center, .65f, -1.f );
				if ( !nearest.found )
					throw std::invalid_argument( "Missing silk under clove" );
				float radius = 0;
				for ( auto id : copies )
					radius = std::max( radius, -simd_dot( rest( id ) - center, nearest.normal ) );
				const auto height = simd_dot( nearest.normal, center - nearest.point );
				auto shift = ( p.rise * radius - height ) * nearest.normal;
				// Seat the two petal tips under the faceted head. Move
				// the undistorted head along the silk, never off its seat.
				if ( petals.size() != 2 )
					throw std::invalid_argument( "Open clove" );
				for ( unsigned pass = 0; pass < p.passes; ++pass ) {
					for ( const auto& flower : petals ) {
						float best = 1.e6f;
						V3 axis{};
						for ( unsigned j = 0; j < flower.count; ++j ) {
							const auto tip = flower.points[j] + flower.shift - shift;
							float outer = -1.e6f;
							V3 normal{};
							for ( unsigned i = 0; i < sites.size(); i += 3 ) {
								const V3 a = rest( sites[i] );
								V3 n = simd_normalize(
									simd_cross( rest( sites[i + 1] ) - a, rest( sites[i + 2] ) - a ) );
								if ( simd_dot( n, center - a ) > 0 )
									n = -n;
								const float d = simd_dot( n, tip - a );
								if ( d > outer ) {
									outer = d;
									normal = n;
								}
							}
							if ( outer < best ) {
								best = outer;
								axis = normal;
							}
						}
						V3 tangent = axis - nearest.normal * simd_dot( axis, nearest.normal );
						if ( best > -.05f * p.guardMm )
							shift += tangent * ( ( best + .05f * p.guardMm ) /
												 std::max( .25f, simd_length_squared( tangent ) ) );
					}
				}
				petals.clear();
				for ( auto id : copies ) {
					mesh.vertices[id].p.xyz += shift;
					changed.push_back( id );
				}
				// Two opposite pairs provide the same gauge in the raw
				// corner stream and in the split or welded draw mesh.
				V3 sum{};
				for ( unsigned k = 0; k < 4; ++k ) {
					auto select = copies.end();
					float best = 1.e6f;
					for ( auto it = copies.begin() + k; it != copies.end(); ++it ) {
						const auto q = rest( *it );
						if ( std::any_of( copies.begin(), copies.begin() + k, [&]( unsigned id ) {
								 return simd_distance_squared( q, rest( id ) ) < 1.e-10f;
							 } ) )
							continue;
						const auto d = simd_length_squared( sum + q - float( k + 1 ) * ( center + shift ) );
						if ( d < best ) {
							select = it;
							best = d;
						}
					}
					if ( select == copies.end() )
						throw std::invalid_argument( "Incomplete raised knot" );
					std::rotate( copies.begin() + k, select, select + 1 );
					sum += rest( copies[k] );
				}
				cord::anchorGroup( ties, backing, copies, .25f * sum, RolledPiping );
			};
			trace( trim, yarn, bead );
			ties.bridgeIndex.resize( ties.rows.size() );
		},
		tags );
}
} // namespace orra::nellGilt
