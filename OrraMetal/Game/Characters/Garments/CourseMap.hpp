#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <stdexcept>
#include <vector>

namespace orra::tailoring {
// A single closed sheet can double back in azimuth and have a shaped
// edge. Keep coordinates on the source fabric, including face splits.
// Only load and attachment queries touch this index. Simulation and
// rendering use the same compact four-tap pins as the other panels.
class CourseMap {
	using Point = std::array<float, 3>;
	struct Slot {
		Point cm;
		float u, v;
	};
	std::vector<Slot> lookup;
	static Point key( V3 p ) {
		if ( !std::isfinite( simd_length_squared( p ) ) )
			throw std::invalid_argument( "Invalid material sample" );
		return { p.x, p.y, p.z };
	}

public:
	bool empty() const { return lookup.empty(); }
	V2 at( V3 p ) const {
		const auto k = key( p );
		auto it = std::lower_bound( lookup.begin(), lookup.end(), k,
									[]( const Slot& s, const Point& q ) { return s.cm < q; } );
		if ( it == lookup.end() || it->cm != k )
			throw std::invalid_argument( "Missing registered fabric sample" );
		return V2{ it->u, it->v };
	}

	class Fit {
		friend class CourseMap;
		std::map<Point, V2> stations;

	public:
		V2 at( V3 p ) const { return stations.at( key( p ) ); }
		void add( V3 p, V2 uv ) {
			if ( !( uv.y >= 0 && uv.y <= 1 && std::isfinite( uv.x ) ) )
				throw std::invalid_argument( "Invalid course coordinates" );
			uv.x -= std::floor( uv.x );
			auto [it, inserted] = stations.emplace( key( p ), uv );
			if ( !inserted && !simd_equal( uv, it->second ) )
				throw std::invalid_argument( "Ambiguous fabric coordinates" );
		}
		static V2 between( V2 a, V2 b, float t ) {
			V2 span = b - a;
			span.x -= std::round( span.x );
			return a + t * span;
		}
		// A height-based course is valid only while the material runs
		// uphill in every pleat. Its two edges can vary independently.
		void rising( unsigned width, unsigned rows, bool clockwise, const auto& point ) {
			if ( width < 3 || !rows )
				throw std::invalid_argument( "Invalid closed course" );
			for ( unsigned y = 0; y <= rows; ++y )
				if ( !simd_equal( point( 0, y ), point( width, y ) ) )
					throw std::invalid_argument( "Unclosed fabric course" );
			for ( unsigned x = 0; x < width; ++x ) {
				const float u = float( clockwise && x ? width - x : x ) / float( width );
				const float base = point( x, 0 ).z, top = point( x, rows ).z;
				if ( !( top > base ) )
					throw std::invalid_argument( "Flat or inverted fabric course" );
				float prior = base;
				for ( unsigned y = 0; y <= rows; ++y ) {
					const V3 p = point( x, y );
					if ( y && !( p.z > prior ) )
						throw std::invalid_argument( "Material course runs backwards" );
					add( p, V2{ u, ( p.z - base ) / ( top - base ) } );
					prior = p.z;
				}
			}
		}
	};
	CourseMap() = default;
	explicit CourseMap( const Fit& fit ) {
		lookup.reserve( fit.stations.size() );
		for ( const auto& [p, uv] : fit.stations )
			lookup.push_back( { p, uv.x, uv.y } );
		if ( empty() )
			throw std::invalid_argument( "Missing fabric courses" );
	}
};
} // namespace orra::tailoring
