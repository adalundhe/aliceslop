#pragma once
#include "Game/Environment/Paviors.hpp"
#include <array>
#include <optional>
#include <bit>
#include <cstdint>
#include <vector>

// Rain tests the actual face under a sample. Re-solving the procedural
// courses at every contact can be costly. Retain the survey's coordinates
// without quantisation or a second height field, indexed by cut footprint.
namespace orra::physics::pavement {
struct RainBed {
	struct Corner {
		float x, y, z;
	};
	std::vector<Corner> vertices;
	// The first n*n+1 words give offsets into a triangle index stream.
	std::vector<uint32_t> stream;
	unsigned side{};
	struct Draft {
		std::vector<std::vector<uint32_t>> bins;
		std::vector<Corner> vertices;
		// A hash hit is only a candidate. Two nearby corners may share
		// the same hash, or even share XY on different elevations.
		std::array<uint32_t, 256> recent{};
		unsigned side{};
		void clear( unsigned n ) {
			side = n;
			bins.resize( n * n );
			for ( auto& b : bins )
				b.clear();
			vertices.clear();
			recent.fill( 0u );
		}
		uint32_t add( V3 p ) {
			uint32_t a = std::bit_cast<uint32_t>( float( p.x ) ), b = std::bit_cast<uint32_t>( float( p.y ) );
			auto& last = recent[( a * 0xb4dc91u + b * 0x9e3779b1u ) >> 24];
			if ( last ) {
				const auto q = vertices[last - 1];
				if ( q.x == p.x && q.y == p.y && q.z == p.z )
					return last - 1;
			}
			vertices.push_back( { p.x, p.y, p.z } );
			last = uint32_t( vertices.size() );
			return last - 1;
		}
		void include( int k, const std::array<uint32_t, 3>& f ) {
			auto& b = bins[k];
			// Most pages use fewer than 1024 shared corners. Keep the
			// index triple in one word in that case. An exceptionally
			// detailed face is retained with full indices.
			if ( ( f[0] | f[1] | f[2] ) < 1024u )
				b.push_back( f[0] | ( f[1] << 10 ) | ( f[2] << 20 ) );
			else {
				b.push_back( ~0u );
				b.insert( b.end(), f.begin(), f.end() );
			}
		}
	};
	void bind( const Draft& d ) {
		side = d.side;
		vertices = d.vertices;
		size_t count = d.bins.size() + 1;
		for ( const auto& b : d.bins )
			count += b.size();
		stream.resize( count );
		unsigned j = 0, offset = unsigned( d.bins.size() + 1 );
		for ( const auto& b : d.bins ) {
			stream[j++] = offset;
			std::copy( b.begin(), b.end(), stream.begin() + offset );
			offset += unsigned( b.size() );
		}
		stream[j] = offset;
	}
	std::optional<float> find( int site, V2 uv ) const {
		if ( site < 0 || unsigned( site ) >= side * side ||
			 !( uv.x >= 0 && uv.x < 50 && uv.y >= 0 && uv.y < 50 ) )
			return {};
		// A long triangle can be present in many bins. It only owns
		// the part of the requested site inside its clipped footprint.
		const auto xSite = unsigned( double( uv.x ) * side / 50. );
		const auto ySite = unsigned( double( uv.y ) * side / 50. );
		if ( unsigned( site ) != xSite + ySite * side )
			return {};
		if ( !stream.empty() ) {
			const auto edge = [&]( const Corner& p, const Corner& q ) {
				return double( q.x - p.x ) * ( double( uv.y ) - p.y ) -
					   double( q.y - p.y ) * ( double( uv.x ) - p.x );
			};
			const auto last = stream[site + 1];
			for ( auto t = stream[site]; t < last; ) {
				const auto triple = stream[t++];
				auto i = triple & 1023u, j = ( triple >> 10 ) & 1023u, k = triple >> 20;
				if ( triple == ~0u ) {
					i = stream[t++];
					j = stream[t++];
					k = stream[t++];
				}
				const auto& a = vertices[i];
				const auto& b = vertices[j];
				const auto x = edge( a, b );
				if ( x < 0 )
					continue;
				const auto& c = vertices[k];
				const auto y = edge( b, c );
				if ( y < 0 )
					continue;
				const auto w = edge( c, a );
				if ( w < 0 )
					continue;
				return float( ( c.z * x + a.z * y + b.z * w ) / ( x + y + w ) );
			}
		}
		return {};
	}
	float sample( int site, V2 low, V2 world ) const {
		if ( auto z = find( site, world - low ) )
			return *z;
		// A misaddressed query cannot move a drop into another bin.
		// Standalone procedural readers without a survey use the same
		// registered triangle equation as before.
		return side ? std::numeric_limits<float>::quiet_NaN() : street::paviors::bed( world );
	}
};
} // namespace orra::physics::pavement
