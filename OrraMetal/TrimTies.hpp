#pragma once
#include "Shared.h"
#include <span>
#include <stdexcept>
#include <cmath>

namespace orra::tailoring {
// Bind-time data. Only the original simulated surfaces own motion.
// A tie reads the backing after both surfaces have moved, translating
// the decorated station without rescaling its radial cross-section.
struct TrimTies {
	std::vector<StitchTie> rows;
	std::vector<unsigned> copies;
	static V3 target( const StitchTie& row, const auto& at ) {
		const V3 a = at( row.a ), x = at( row.b ) - a, y = at( row.c ) - a;
		return a + row.s * x + row.t * y + row.heightCm * simd_normalize( simd_cross( x, y ) );
	}
	V3 center( const StitchTie& row, const auto& at ) const {
		V3 p{};
		for ( unsigned k = 0; k < 4; ++k )
			p += at( copies[row.first + k] );
		return .25f * p;
	}
	void validate( const Mesh& mesh ) const {
		if ( rows.empty() || copies.empty() )
			throw std::invalid_argument( "Missing trim" );
		std::vector<bool> bound( mesh.vertices.size() );
		for ( unsigned id : copies ) {
			if ( id >= bound.size() || bound[id] )
				throw std::invalid_argument( "Invalid or duplicate trim copy" );
			bound[id] = true;
		}
		auto p = [&]( unsigned id ) -> V3 { return mesh.vertices[id].p.xyz; };
		size_t count = 0;
		for ( auto& row : rows ) {
			if ( row.profile != LaidThread && row.profile != RolledPiping )
				throw std::invalid_argument( "Unknown stitch profile" );
			if ( row.first != count || row.count < 4 || row.count > copies.size() - count )
				throw std::invalid_argument( "Incomplete trim station" );
			count += row.count;
			for ( unsigned i : { row.a, row.b, row.c } )
				if ( i >= bound.size() || bound[i] )
					throw std::invalid_argument( "Broken trim support" );
			if ( !( simd_distance( target( row, p ), center( row, p ) ) < .00005f ) )
				throw std::invalid_argument( "Displaced trim station" );
		}
		if ( count != copies.size() )
			throw std::invalid_argument( "Missing trim station" );
	}
};
} // namespace orra::tailoring
