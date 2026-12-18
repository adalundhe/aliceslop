#pragma once
#include "Game/Characters/Garments/FacingBacking.hpp"
#include "Resources/Generated/FacingAllowance.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

namespace orra::tailoring {
// A closed facing uses two sparse rings to follow a finer surface.
// Work in the maker's original drop coordinate. Each column has its own
// hem height, outward direction and facing depth. No radial assumption.
struct FacingColumn {
	std::array<V3, 3> inside;
	std::array<V3, 2> fitted;
	bool changed = false;
};

struct FacingPattern {
	float freeEdge, seam;
	std::span<const float> rows; // outside, descending from hem towards waist
	const resources::FacingAllowance::Data& allowance;
};

template <typename Point>
unsigned conformFacing( std::span<FacingColumn> columns, const FacingPattern& pattern, const Point& outside,
						const FacingBacking& backing ) {
	const auto& [freeEdge, seam, rows, a] = pattern;
	const auto count = unsigned( columns.size() );
	if ( !a.spread || count < 3 || a.spread >= count / 2 || rows.size() < 3 ||
		 !( rows.back() <= freeEdge && freeEdge < a.freeStation && a.freeStation < a.sewnStation &&
			a.sewnStation < seam && seam <= rows.front() && a.triggerMm >= 0.f && a.underMm >= 0.f &&
			a.blendMm > 0.f && a.foldEase >= 1.f && a.foldEase <= 2.f && a.minShare > 0.f &&
			a.minShare < 1.f ) )
		throw std::invalid_argument( "Invalid facing pattern" );
	for ( size_t j = 1; j < rows.size(); ++j )
		if ( !( rows[j - 1] > rows[j] ) )
			throw std::invalid_argument( "Reversed facing row" );
	const auto lerp = []( V3 x, V3 y, float t ) { return x + ( y - x ) * t; };
	const auto at = [&]( unsigned i, float t ) {
		unsigned j = 1;
		while ( j + 1 < rows.size() && rows[j] > t )
			++j;
		return lerp( outside( i, j - 1 ), outside( i, j ), ( t - rows[j - 1] ) / ( rows[j] - rows[j - 1] ) );
	};
	const auto fraction = [&]( float t ) { return ( t - freeEdge ) / ( seam - freeEdge ); };
	// x measures the fold entering the visible skin, y the facing entering its foundation.
	std::vector<V2> amount( count );
	std::vector<std::array<V3, 2>> gaps( count );
	for ( unsigned i = 0; i < count; ++i ) {
		auto& c = columns[i];
		auto& g = gaps[i];
		for ( unsigned k = 0; k < 2; ++k ) {
			c.fitted[k] = c.inside[k];
			g[k] = c.inside[k] - at( i, k ? seam : freeEdge );
		}
		c.changed = false;
		if ( !( simd_dot( g[0], g[1] ) > 1.e-8f ) )
			throw std::invalid_argument( "Unseated facing" );
		const auto inward = simd_normalize( g[0] + g[1] );
		float excess = -std::numeric_limits<float>::max();
		for ( unsigned j = 1; j + 1 < rows.size(); ++j ) {
			if ( rows[j] <= freeEdge || rows[j] >= seam )
				continue;
			V3 chord = lerp( c.inside[0], c.inside[1], fraction( rows[j] ) );
			excess = std::max( excess, simd_dot( outside( i, j ) - chord, inward ) );
		}
		const float under = backing.clearance( c.inside[0], c.inside[1], g[0], g[1] );
		amount[i].x = std::clamp( ( 10.f * excess + a.triggerMm ) / a.blendMm, 0.f, 1.f );
		amount[i].y =
			under >= .1f * a.underMm ? 0.f : std::min( ( a.underMm - 10.f * under ) / a.blendMm, 1.f );
	}
	// Ease across neighbouring columns, including the angular wrap.
	std::vector<V2> ease( count, V2{} );
	for ( unsigned j = 0; j < a.spread; ++j ) {
		float t = float( j ) / float( a.spread );
		float fall = 1.f - t * t * ( 3.f - 2.f * t );
		for ( unsigned i = 0; i < count; ++i )
			ease[i] = simd_max(
				ease[i], fall * simd_max( amount[( i + j ) % count], amount[( i + count - j ) % count] ) );
	}
	unsigned changed = 0;
	for ( unsigned i = 0; i < count; ++i ) {
		V2 load = .25f * ( ease[( i + count - 1 ) % count] + 2.f * ease[i] + ease[( i + 1 ) % count] );
		const float w = std::max( float( load.x ), float( load.y ) );
		if ( w < a.minShare )
			continue;
		auto& c = columns[i];
		c.changed = true;
		++changed;
		for ( unsigned k = 0; k < 2; ++k ) {
			const float t =
				k ? seam + ( a.sewnStation - seam ) * w : freeEdge + ( a.freeStation - freeEdge ) * w;
			V3 offset = lerp( gaps[i][0], gaps[i][1], fraction( t ) );
			float depth = 1.f;
			if ( k && load.x >= a.minShare )
				depth += ( a.foldEase - 1.f ) * load.x * ( 1.f - load.y );
			if ( load.y >= a.minShare )
				depth += ( 1.f / a.foldEase - 1.f ) * load.y;
			offset *= depth;
			c.fitted[k] = at( i, t ) + offset;
			if ( !std::isfinite( simd_length_squared( c.fitted[k] ) ) )
				throw std::invalid_argument( "Invalid fitted facing" );
		}
	}
	return changed;
}
} // namespace orra::tailoring
