#pragma once
#include "Game/Characters/Garments/FacingFit.hpp"
#include "Game/Characters/Garments/LayerFit.hpp"
#include <utility>

namespace orra::nellFacing {
// Art/nell_atelier.py::overskirt. The silk panel starts with the dense
// outside, then the free return, the seam, and two rows of rolled edge.
// The first corner of each quad names a station, regardless of diagonal.
constexpr unsigned label = 771, sectors = 348, rows = 48, returns = 4, stride = sectors * 6;
constexpr float drop[] = { .9335f, .922f, .907f, .892f, .8765f, .861f, .8475f, .834f, .815f, .796f, .775f };
constexpr unsigned start = 7;
// Art/nell_atelier.py::foundation, before the guard and stitching.
constexpr unsigned wool = 514, woolRows = 77, woolColumns = 396, woolCorners = woolRows * woolColumns * 6;

inline std::vector<unsigned> seat( Mesh& mesh, std::span<const uint16_t> tags, size_t first, size_t lining ) {
	constexpr size_t length = ( rows + returns ) * stride;
	if ( first > mesh.indices.size() || mesh.indices.size() - first < length ||
		 tags.size() != mesh.vertices.size() )
		throw std::invalid_argument( "Missing ORR2 silk facing" );
	if ( lining > mesh.indices.size() || mesh.indices.size() - lining < woolCorners )
		throw std::invalid_argument( "Missing ORR2 wool foundation" );
	const auto under = std::span<const uint32_t>( mesh.indices ).subspan( lining, woolCorners );
	for ( auto id : under )
		if ( id >= tags.size() || tags[id] != wool || mesh.vertices[id].uv.w != 7.f )
			throw std::invalid_argument( "Mislabeled ORR2 wool foundation" );
	const tailoring::FacingBacking support( mesh, under );
	const auto panel = std::span<const uint32_t>( mesh.indices ).subspan( first, length );
	auto site = [&]( unsigned index ) {
		auto id = panel[index];
		if ( id >= tags.size() || tags[id] != label || mesh.vertices[id].p.w != 3.f ||
			 mesh.vertices[id].uv.w != 7.f )
			throw std::invalid_argument( "Mislabeled ORR2 silk facing" );
		return id;
	};
	auto point = [&]( unsigned row, unsigned i ) -> V3 {
		return mesh.vertices[site( row * stride + 6 * i )].p.xyz;
	};
	std::vector<tailoring::FacingColumn> columns( sectors );
	for ( unsigned i = 0; i < sectors; ++i )
		for ( unsigned j = 0; j < 3; ++j )
			columns[i].inside[j] = point( rows + j, i );
	const tailoring::FacingPattern pattern{ .795f, .924f, drop, resources::FacingAllowance::Pleat.data };
	const auto touched = tailoring::conformFacing(
		columns, pattern, [&]( unsigned i, unsigned j ) { return point( start + j, i ); }, support );
	// Resolve every chart, colour and split normal copy before writing.
	// Transport their individual normals with the original welded fan.
	std::vector<std::pair<unsigned, unsigned>> copies;
	copies.reserve( 12 * touched );
	struct Fan {
		V3 before{}, after{};
	};
	std::vector<Fan> fans( 2 * sectors );
	auto original = [&]( unsigned k ) { return columns[k % sectors].inside[k / sectors]; };
	auto fitted = [&]( unsigned k ) {
		return k >= fans.size() ? original( k ) : columns[k % sectors].fitted[k / sectors];
	};
	for ( unsigned j = 0; j < 2; ++j ) {
		for ( unsigned i = 0; i < sectors; ++i ) {
			const auto begin = ( rows + j ) * stride + i * 6;
			const auto a = j * sectors + i, b = j * sectors + ( i + 1 ) % sectors;
			const auto c = b + sectors, d = a + sectors;
			const bool flip = simd_equal( mesh.vertices[site( begin + 2 )].p.xyz, original( d ) );
			const unsigned key[] = { a, b, flip ? d : c, flip ? b : a, c, d };
			for ( unsigned t : { 0u, 3u } ) {
				auto area = [&]( auto read ) {
					V3 p = read( key[t] );
					return simd_cross( read( key[t + 1] ) - p, read( key[t + 2] ) - p );
				};
				V3 from = area( original ), to = area( fitted );
				if ( !( simd_dot( from, to ) > 0.f ) )
					throw std::invalid_argument( "Inverted ORR2 silk facing" );
				for ( unsigned k = t; k < t + 3; ++k ) {
					auto id = site( begin + k );
					unsigned station = key[k];
					if ( !simd_equal( mesh.vertices[id].p.xyz, original( station ) ) )
						throw std::invalid_argument( "Open ORR2 silk facing" );
					if ( station >= fans.size() || !columns[station % sectors].changed )
						continue;
					fans[station].before += from;
					fans[station].after += to;
					copies.emplace_back( id, station );
				}
			}
		}
	}
	std::sort( copies.begin(), copies.end() );
	copies.erase( std::unique( copies.begin(), copies.end() ), copies.end() );
	std::vector<unsigned> sites;
	sites.reserve( copies.size() );
	for ( auto [id, station] : copies ) {
		if ( !sites.empty() && id == sites.back() )
			throw std::invalid_argument( "Duplicate ORR2 facing tie" );
		auto& v = mesh.vertices[id];
		auto& fan = fans[station];
		auto a = simd_normalize( fan.before );
		auto b = simd_normalize( fan.after );
		if ( !( simd_dot( a, b ) > 0.f ) )
			throw std::invalid_argument( "Reversed ORR2 facing normal" );
		v.n.xyz = simd_act( simd_quaternion( a, b ), v.n.xyz );
		v.p.xyz = fitted( station );
		sites.push_back( id );
	}
	return sites;
}
template <class Dress> void bindLayers( const Mesh& mesh, Dress& dress ) {
	const auto& allowance = resources::FacingAllowance::Pleat.data;
	if ( allowance.subdivisions < 2 || allowance.subdivisions > 32 )
		throw std::invalid_argument( "Invalid seam sampling" );
	const auto under = std::span<const uint32_t>( mesh.indices ).subspan( dress.woolIndex, woolCorners );
	const tailoring::FacingBacking backing( mesh, under );
	auto& study = dress.layers;
	study.passes = allowance.passes;
	study.clearanceCm = .1f * allowance.clearanceMm;
	// ORR2 uses inward-wound triangles. Do not flip the sign on
	// individual folds according to their angle around the waist.
	tailoring::LayerFit fit( backing, dress.panel.guide, study, dress.cut[Dress::Skirt].excursionCm, -1.f );
	auto bind = [&]( bool under, V3 p ) { return dress.pin( under ? Dress::Skirt : Dress::Pleat, p, 0 ); };
	auto at = [&]( unsigned j, unsigned i ) {
		return V3( mesh.vertices[mesh.indices[dress.pleatIndex + j * stride + 6 * i]].p.xyz );
	};
	for ( unsigned j = 0; j < rows + returns; ++j )
		for ( unsigned i = 0; i < sectors; ++i ) {
			const auto p = at( j, i );
			fit.site( bind, p, p, 0.f );
			if ( j >= rows && j + 1 < rows + returns ) {
				const auto q = at( j + 1, i );
				for ( unsigned k = 1; k < allowance.subdivisions; ++k )
					fit.site( bind, p, q, float( k ) / float( allowance.subdivisions ) );
			}
		}
	study.validate( dress.panel.guide );
}
} // namespace orra::nellFacing
