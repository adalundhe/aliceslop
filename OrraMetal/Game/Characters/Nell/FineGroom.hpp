#pragma once
#include "Game/Characters/Nell/FineFibre.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace orra::grooming {

// The sample key belongs to the rest surface. Neither the time nor the
// direction of view ever changes a root, a curve or its dye.
class Seeds {
	uint32_t key;

public:
	explicit Seeds( uint32_t seed ) : key( seed ) {}
	float operator()() {
		uint32_t u = ( key += 0x9e3779b9u );
		u = ( u ^ ( u >> 16 ) ) * 0x7feb352du;
		u = ( u ^ ( u >> 15 ) ) * 0x846ca68bu;
		return float( ( u ^ ( u >> 16 ) ) >> 8 ) * ( 1.f / 16777216.f );
	}
	float triangular() {
		float r = ( *this )();
		return r - ( *this )();
	}
};
inline float ease( float lo, float hi, float x ) {
	const float t = std::clamp( ( x - lo ) / ( hi - lo ), 0.f, 1.f );
	return t * t * ( 3.f - 2.f * t );
}

// In nell_face the brow is a group of closed four-sided tubes. Material
// splits duplicate some vertices, so identify sections by topology and
// signed outboard distance, never by closeness to the painted brow.
inline std::vector<BrowThread> eyebrows( const Mesh& m ) {
	using Point = std::array<float, 3>;
	std::map<Point, unsigned> keys;
	std::vector<unsigned> parent, refs;
	auto rep = [&]( unsigned i ) {
		while ( parent.at( i ) != i ) {
			parent[i] = parent.at( parent[i] );
			i = parent[i];
		}
		return i;
	};
	auto owns = []( const Vertex& v ) { return v.p.w == 14 && v.c.w >= 0; };
	for ( size_t f = 0; f < m.indices.size(); f += 3 ) {
		if ( !owns( m.vertices.at( m.indices[f] ) ) )
			continue;
		unsigned anchor = 0;
		for ( unsigned i = 0; i < 3; ++i ) {
			const auto src = m.indices.at( f + i );
			const auto& v = m.vertices.at( src );
			if ( !owns( v ) )
				throw std::runtime_error( "Brow crossed a margin" );
			auto [it, inserted] = keys.try_emplace( { v.p.x, v.p.y, v.p.z }, unsigned( refs.size() ) );
			if ( inserted ) {
				refs.push_back( src );
				parent.push_back( it->second );
			}
			if ( i )
				parent[rep( it->second )] = anchor;
			else
				anchor = rep( it->second );
		}
	}
	std::map<unsigned, std::vector<unsigned>> groups;
	for ( unsigned i = 0; i < refs.size(); ++i )
		groups[rep( i )].push_back( refs[i] );
	auto point = [&]( unsigned i ) -> V3 { return m.vertices.at( i ).p.xyz; };
	std::vector<BrowThread> result;
	unsigned count[2]{};
	for ( auto& [id, g] : groups ) {
		if ( g.size() != 16 )
			throw std::runtime_error( "Incomplete eyebrow section" );
		std::sort( g.begin(), g.end(), [&]( unsigned a, unsigned b ) {
			const auto l = std::abs( point( a ).y ), r = std::abs( point( b ).y );
			return l == r ? a < b : l < r;
		} );
		BrowThread hair{};
		V3 section[4]{};
		const bool negative = point( g.front() ).y < 0;
		for ( unsigned k = 0; k < 4; ++k ) {
			for ( unsigned j = 0; j < 4; ++j ) {
				const auto v = g[4 * k + j];
				if ( ( point( v ).y < 0 ) != negative )
					throw std::runtime_error( "Brow straddles bridge" );
				hair.cut[k][j] = v;
				section[k] += .25f * point( v );
			}
			for ( unsigned v : hair.cut[k] ) {
				const float r = simd_distance( point( v ), section[k] );
				if ( !( r >= .00075f && r < .014f ) )
					throw std::runtime_error( "Broken brow cross-section" );
			}
			if ( k && !( simd_distance( section[k], section[k - 1] ) > .035f ) )
				throw std::runtime_error( "Folded brow guide" );
		}
		const auto p = section[0];
		++count[negative];
		const V3 tint = m.vertices.at( g.front() ).c.xyz;
		const float y = std::abs( p.y );
		const float inside = 1.f - ease( .89f, 1.93f, y );
		const float end = ease( 3.7f, 4.93f, y );
		Seeds sample( id + 0xe94419au );
		const float lone = sample();
		const bool breakaway = lone < .115f;
		// Underlying ellipse measures each station. Preserve a substantial
		// central shaft at the arch as the follicle band narrows. The
		// tail tapers by shortening the distal arc, not by disappearing.
		const float width = ( .508f + .21f * sample() ) * ( 1.f - .105f * end - .12f * inside );
		const float tone = ( .81f + sample() * .74f ) * ( breakaway ? 1.23f : 1.f );
		const float span = simd_distance( section[0], section[3] );
		const float rise = ( .016f + .038f * sample() ) * ( breakaway ? 1.53f : 1.f );
		const float contrary = sample.triangular();
		// High and low follicles rake towards each other, with upright
		// inner strokes and a directional change at the arch. Preserve
		// the authored displacement of every existing brow site.
		const float drift = span * ( inside * .21f - end * .054f + contrary * ( breakaway ? .36f : .152f ) );
		const float turn = span * ( .024f + sample() * .048f + ( breakaway ? .089f : 0.f ) );
		const float length = breakaway ? .77f + .38f * sample() : .89f + .19f * sample();
		const float reach = length * ( 1.f - .35f * end - .08f * inside );
		const V3 normal = simd_normalize( V3{ p.x, p.y, .46f * ( p.z - 154.6f ) } );
		hair.dye = { tint.x * tone, tint.y * tone, tint.z * tone, width };
		hair.wave = { rise * ( 1.f - .23f * end ), drift * ( 1.f - .41f * end ), turn * ( 1.f - .54f * end ),
					  reach };
		hair.root = { normal.x, normal.y, normal.z, sample.triangular() * .36f };
		result.push_back( hair );
	}
	if ( count[0] != 285 || count[1] != 285 )
		throw std::runtime_error( "Incomplete Nell eyebrow binding" );
	return result;
}

// Eight vertices on each of thirteen rings. The open ends are tapered
// at the tip and buried in the skin at the root.
inline std::vector<uint16_t> browRings() {
	std::vector<uint16_t> triangles;
	for ( unsigned row = 0; row < 12; row++ )
		for ( unsigned j = 0; j < 8; j++ ) {
			const unsigned i = 8 * row + j, adjacent = row * 8 + ( j + 1 ) % 8;
			for ( unsigned vertex : { i, adjacent, i + 8, adjacent, adjacent + 8, i + 8 } )
				triangles.push_back( uint16_t( vertex ) );
		}
	return triangles;
}

// Sample the actual face triangles once, by their area, independently on
// each side. The masks below express Nell's cheek and mandibular hair
// growth regions in her bind frame. They deliberately spare the orbit,
// lip vermilion, ear recess and brow. No colour is applied to the skin.
struct CheekDown {
	static float distribution( V3 p ) {
		const float y = std::abs( p.y );
		const float crop = ease( 1.1f, 2.25f, p.x ) * ease( 145.0f, 146.3f, p.z ) *
						   ( 1.f - ease( 153.0f, 154.35f, p.z ) ) * ( 1.f - ease( 6.3f, 6.92f, y ) );
		const float orbit = std::hypot( ( y - 3.12f ) / 1.82f, ( p.z - 154.8f ) / 1.02f );
		const float mouth = std::hypot( y / 2.56f, ( p.z - 149.13f ) / 1.39f );
		const float cheek = ease( 1.36f, 2.36f, y );
		const float jaw = 1.f - ease( 146.54f, 148.5f, p.z );
		return crop * ease( 1.04f, 1.37f, orbit ) * ease( 1.06f, 1.34f, mouth ) * std::max( cheek, jaw * .69f );
	}
	static bool patch( const Vertex& v ) { return v.p.w == 11.f && ( v.uv.w == 4.f || v.uv.w < 0.f ); }
	static std::vector<DownThread> sample( const Mesh& m, float density = 86.f ) {
		if ( !( density > 0.f && density <= 140.f ) )
			throw std::invalid_argument( "Invalid vellus population" );
		std::vector<DownThread> out;
		size_t sides[2]{};
		for ( size_t f = 0; f < m.indices.size(); f += 3 ) {
			const auto ia = m.indices.at( f );
			const auto& va = m.vertices.at( ia );
			if ( !patch( va ) || va.p.z < 143.f || va.p.z > 156.f )
				continue;
			const auto ib = m.indices.at( f + 1 ), ic = m.indices.at( f + 2 );
			const auto& vb = m.vertices.at( ib );
			const auto& vc = m.vertices.at( ic );
			if ( !patch( vb ) || !patch( vc ) )
				continue;
			const V3 a = va.p.xyz, b = vb.p.xyz, c = vc.p.xyz;
			if ( std::max( { a.x, b.x, c.x } ) < 1.1f )
				continue;
			const V3 ab = b - a, ac = c - a;
			const float area = .5f * simd_length( simd_cross( ab, ac ) );
			if ( !( area >= 0.f && area < 8.f ) )
				throw std::runtime_error( "Invalid facial triangle" );
			if ( area < 1.e-9f )
				continue;
			Seeds seed( ( ia * 0x13331113u ) ^ ( ib * 0xb7278175u ) ^ ( ic * 0x1337ea1fu ) );
			const unsigned count = unsigned( area * density + seed() );
			for ( unsigned j = 0; j < count; ++j ) {
				float u = seed(), v = seed();
				if ( u + v > 1.f ) {
					u = 1.f - u;
					v = 1.f - v;
				}
				const V3 p = a + u * ab + v * ac;
				if ( seed() >= distribution( p ) )
					continue;
				const float side = p.y < 0.f ? -1.f : 1.f;
				const float jaw = 1.f - ease( 146.7f, 149.7f, p.z );
				const float width = .00075f * ( 1.f + .21f * seed.triangular() );
				const float length = ( .016f + .006f * jaw ) * ( 1.f + .70f * seed.triangular() );
				const float tilt = .61f + .39f * seed();
				const float spread = seed.triangular();
				const V3 d =
					simd_normalize( V3{ -.32f + .42f * spread, side * ( .36f + .55f * spread ), -1.f } );
				const float hue = .62f + .59f * seed();
				const V3 baseNormal = simd_normalize( simd_cross( ab, ac ) );
				const V3 along = simd_normalize( ab ), across = simd_cross( baseNormal, along );
				const V3 smooth =
					simd_normalize( va.n.xyz + u * ( vb.n.xyz - va.n.xyz ) + v * ( vc.n.xyz - va.n.xyz ) );
				const V4 basis = { simd_dot( smooth, along ), simd_dot( smooth, across ),
								   simd_dot( smooth, baseNormal ), 0.f };
				if ( !std::isfinite( simd_length( basis ) ) )
					throw std::runtime_error( "Undefined follicle basis" );
				out.push_back( { ia, ib, ic, width, { u, v, length, tilt }, basis, { d.x, d.y, d.z, hue } } );
				++sides[p.y < 0.f];
			}
		}
		if ( sides[0] < density * 4.f || sides[1] < density * 4.f || out.size() > 50000 )
			throw std::runtime_error( "Cheek or jaw missing from the fitted face" );
		return out;
	}
};
} // namespace orra::grooming
