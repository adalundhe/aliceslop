#pragma once
#include "Game/Characters/Garments/Dress.hpp"
#include <cstdio>

namespace orra::ruffleChecks {
// Independent of the strip fitter. Follow the evaluated first and last
// corner of each original cell, then decode the live simulation pins.
inline void check( const Mesh& mesh, const DressStudy& study, const std::vector<unsigned>& cloth ) {
	auto require = []( bool test, const char* why ) {
		if ( !test )
			throw std::runtime_error( why );
	};
	auto pin = [&]( unsigned id ) -> const DressPin& {
		auto it = std::lower_bound( study.pins.begin(), study.pins.end(), id,
									[]( const DressPin& p, unsigned i ) { return p.site < i; } );
		require( it != study.pins.end() && it->site == id, "Dropped lower garment point" );
		return *it;
	};
	const auto& lane = study.cut[DressStudy::Under];
	auto sheet = [&]( unsigned i, unsigned j ) {
		return cloth.at( 6 * ( 456 * std::min( j, 8u ) + i % 456 ) + ( j == 9 ? 5 : 0 ) );
	};
	auto level = [&]( unsigned id ) { return float( mesh.vertices.at( id ).p.z ); };
	float residual = 0, oldError = 0;
	unsigned compressed = 0;
	for ( unsigned i = 0; i < 456; ++i ) {
		float a = level( sheet( i, 0 ) ), b = level( sheet( i, 9 ) );
		require( b > a, "Missing cotton span" );
		const float u = float( ( 456 - i ) % 456 ) / 456;
		for ( unsigned j = 0; j <= 9; ++j ) {
			const auto id = sheet( i, j );
			const auto& p = pin( id );
			const unsigned loc = p.tap( 0 ) - lane.base;
			require( loc < lane.rows * lane.columns, "Cotton is bound to another panel" );
			const float x = float( loc % lane.columns ) + float( p.st & 65535 ) / 65535.f;
			const float y = float( loc / lane.columns ) + float( p.st >> 16 ) / 65535.f;
			const float v = ( level( id ) - a ) / ( b - a );
			residual = std::max(
				{ residual, std::abs( x - u * lane.columns ), std::abs( y - v * ( lane.rows - 1 ) ) } );
			if ( !j )
				compressed += unsigned( y > .00002f );
			const float flat =
				std::clamp( ( level( id ) - lane.bottom ) / ( lane.top - lane.bottom ), 0.f, 1.f );
			oldError = std::max( oldError, std::abs( flat - v ) * ( lane.rows - 1 ) );
		}
	}
	auto same = [&]( unsigned i, unsigned j ) {
		const auto& a = pin( i );
		const auto& b = pin( j );
		require( a.ab == b.ab && a.cd == b.cd && a.st == b.st, "Split scallop binding" );
	};
	unsigned checks = 0;
	for ( unsigned g = 0; g < 38; ++g ) {
		auto ring = [&]( unsigned offset, unsigned segments, unsigned k ) {
			unsigned pos =
				6 * 456 * 9 + 468 * g + offset + 24 * std::min( k, segments - 1 ) + ( k == segments ? 5 : 0 );
			unsigned a = cloth.at( pos );
			for ( unsigned j = 1; j < 4; ++j )
				same( a, cloth.at( pos + 6 * j ) );
			++checks;
			return a;
		};
		unsigned span[11];
		for ( unsigned k = 0; k <= 10; ++k )
			span[k] = ring( 0, 10, k );
		same( span[0], sheet( 12 * g, 0 ) );
		same( span[10], sheet( 12 * ( g + 1 ), 0 ) );
		for ( unsigned j = 0; j < 2; ++j ) {
			unsigned pieces[5];
			for ( unsigned k = 0; k <= 4; ++k )
				pieces[k] = ring( 252 + 108 * j, 4, k );
			same( pieces[0], span[3 + 4 * j] );
			same( pieces[4], sheet( 12 * g + 4 + 4 * j, 1 ) );
		}
	}
	bool missing = false;
	try {
		(void)study.pin( DressStudy::Under, V3{}, 0 );
	} catch ( const std::invalid_argument& ) {
		missing = true;
	}
	require( missing, "Missing course failed to reject arbitrary bind" );
	std::printf( "Cotton %u rings, max %.7f lane, old chart %.5f, raised free-edge %u\n", checks, residual,
				 oldError, compressed );
	require( !compressed && residual < .00002f && oldError > 2.f, "Lost shaped cotton registration" );
}
} // namespace orra::ruffleChecks
