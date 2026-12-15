#pragma once
// Offline metrology on the exact deployed stock, +X major, +Z normal.
// Lengths in cm. Number densities in g/cc. No hidden trapped-air allowance.
#include "Environment/Lamina.hpp"
#include <cstdio>
#include <cassert>
#include <limits>
#include <map>
#include <cmath>

using namespace orra;
using D = simd_double3;
struct Triangle {
	D a, b, c;
};
using Skin = std::vector<Triangle>;
struct Line {
	double u, v, y, dy;
	int winding;
	double at( double x ) const { return y + ( x - u ) * dy; }
};
struct Outline {
	std::vector<Line> edges;
	double projected{}, area{};
};
// The sum of the projected upper faces overstates the silhouette where
// the edge curls back over a lobe. Cancel coincident interior edges,
// integrate each span at its midpoint, and split it at every crossing.
static Outline silhouette( const Skin& mesh ) {
	std::map<std::array<double, 4>, int> arcs;
	double projected = 0.;
	auto side = [&]( D a, D b ) {
		if ( a.x == b.x )
			return;
		int w = 1;
		if ( a.x > b.x ) {
			std::swap( a, b );
			w = -1;
		}
		arcs[{ a.x, b.x, a.y, b.y }] += w;
	};
	for ( auto [a, b, c] : mesh ) {
		auto z = simd_cross( b - a, c - a ).z;
		if ( z > 0 ) {
			side( a, b );
			side( b, c );
			side( c, a );
			projected += z * .5;
		}
	}
	std::vector<Line> edges;
	std::vector<double> events;
	for ( auto& [p, w] : arcs )
		if ( w ) {
			auto [u, v, a, b] = p;
			events.push_back( u );
			events.push_back( v );
			edges.push_back( { u, v, a, ( b - a ) / ( v - u ), w } );
		}
	for ( size_t j = 0; j < edges.size(); j++ )
		for ( size_t i = 0; i < j; i++ ) {
			const auto &a = edges[i], &b = edges[j];
			const auto u = std::max( a.u, b.u ), v = std::min( a.v, b.v );
			if ( u >= v || a.dy == b.dy )
				continue;
			const double cross = u + ( b.at( u ) - a.at( u ) ) / ( a.dy - b.dy );
			if ( cross > u && cross < v )
				events.push_back( cross );
		}
	std::sort( events.begin(), events.end() );
	double area = 0;
	std::vector<std::pair<double, int>> row;
	for ( size_t i = 1; i < events.size(); i++ ) {
		const double u = events[i - 1], v = events[i], x = u + ( v - u ) * .5;
		if ( x <= u || x >= v )
			continue;
		row.clear();
		for ( const auto& arc : edges )
			if ( x > arc.u && x < arc.v )
				row.emplace_back( arc.at( x ), arc.winding );
		std::sort( row.begin(), row.end() );
		int count = 0;
		double y0{};
		for ( auto [y, w] : row ) {
			if ( count > 0 )
				area += ( v - u ) * ( y - y0 );
			count += w;
			y0 = y;
		}
		assert( count == 0 );
	}
	assert( area > 0 && area <= projected + 1e-8 );
	return { std::move( edges ), projected, area };
}

static double integrate( D a, D b, D c, double v ) {
	return simd_cross( b - a, c - a ).z * ( ( a.z - v ) + ( b.z - v ) + ( c.z - v ) ) / 6.;
}
// The potential has zero flux through a cap on the water plane. No
// tessellation or pairing of the narrow disconnected water loops needed.
static double immersed( const Skin& mesh, double level ) {
	double q = 0;
	for ( auto [a, b, c] : mesh ) {
		const D in[3] = { a, b, c };
		D edge[4];
		unsigned n = 0;
		D prev = c;
		for ( D p : in ) {
			if ( ( p.z < level ) != ( prev.z < level ) )
				edge[n++] = prev + ( p - prev ) * ( ( level - prev.z ) / ( p.z - prev.z ) );
			if ( p.z < level )
				edge[n++] = p;
			prev = p;
		}
		if ( n >= 3 )
			q += integrate( edge[0], edge[1], edge[2], level );
		if ( n == 4 )
			q += integrate( edge[0], edge[2], edge[3], level );
	}
	return q;
}
static void calibrate() {
	Skin data;
	for ( int i = 0; i < 2; ++i ) {
		// The x-y projections of the two slabs overlap by a quarter.
		double shift = .5 * i, l = double( i ) * 2., h = l + 1.;
		D a = { shift, shift, h }, b = { 1 + shift, shift, h }, c = { 1 + shift, 1 + shift, h },
		  d = { shift, 1 + shift, h };
		data.push_back( { a, b, c } );
		data.push_back( { a, c, d } );
		a.z = b.z = c.z = d.z = l;
		data.push_back( { a, c, b } );
		data.push_back( { a, d, c } );
	}
	const auto [edges, p, u] = silhouette( data );
	assert( p == 2. && u == 1.75 );
	for ( double z = -.5; z < 3.5; z += 1. / 128. )
		assert( std::abs( immersed( data, z ) - std::clamp( z, 0., 1. ) - std::clamp( z - 2., 0., 1. ) ) <
				1e-10 );
}

struct PoseSkin {
	D lo, hi;
	double area, volume;
	Skin skin;
};
static PoseSkin load( const environment::Lamina::Sheet& sheet, float s ) {
	const auto sample = sheet.at( s );
	Skin skin;
	D lo = { 1e9, 1e9, 1e9 }, hi = -lo;
	std::vector<D> points;
	for ( size_t j = 0; j < sheet.corners.size(); ++j ) {
		auto p = sample[j].p;
		D a = { p.x, p.y, p.z };
		lo = simd_min( lo, a );
		hi = simd_max( hi, a );
		points.push_back( a );
	}
	double sum = 0.;
	for ( size_t ix = 0; ix < sheet.indices.size(); ix += 3 ) {
		auto a = points.at( sheet.indices[ix] ), b = points.at( sheet.indices[ix + 1] ),
			 c = points.at( sheet.indices[ix + 2] );
		skin.push_back( { a, b, c } );
		sum += simd_dot( a, simd_cross( b, c ) ) / 6.;
	}
	const auto [edges, p, u] = silhouette( skin );
	const auto volume = immersed( skin, hi.z + .25 );
	assert( volume > 0 && std::abs( volume - sum ) < .000001 );
	return { lo, hi, u, volume, std::move( skin ) };
}
