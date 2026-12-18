#pragma once
#include "Game/Runtime/Shared.h"
#include <algorithm>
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
	// Zero denotes an ordinary tie. Additional supports are stored
	// once and numbered in ascending station order, starting at one.
	std::vector<uint16_t> bridgeIndex;
	std::vector<StitchBridge> bridges;
	const StitchBridge* span( unsigned i ) const {
		auto key = bridgeIndex.at( i );
		return key ? &bridges.at( key - 1u ) : nullptr;
	}
	static V3 target( const auto& row, const auto& at ) {
		const V3 a = at( row.a ), x = at( row.b ) - a, y = at( row.c ) - a;
		return a + row.s * x + row.t * y + row.heightCm * simd_normalize( simd_cross( x, y ) );
	}
	// Only a chord lifting off its material asks for a pull.
	// Its partner is an independent, uncorrected material seat.
	static V3 draw( V3 root, const StitchBridge& b, const StitchTie& other, const auto& at ) {
		const V3 a = at( b.a ), u = at( b.b ) - a, v = at( b.c ) - a;
		const V3 normal = simd_normalize( simd_cross( u, v ) );
		const V3 point = a + b.s * u + b.t * v + b.heightCm * normal;
		const V3 chord = root + ( target( other, at ) - root ) / 3.f;
		return root + normal * std::clamp( simd_dot( normal, point - chord ), 0.f, b.travelCm );
	}
	V3 center( const StitchTie& row, const auto& at ) const {
		V3 p{};
		for ( unsigned k = 0; k < 4; ++k )
			p += at( copies[row.first + k] );
		return .25f * p;
	}
	void validate( const Mesh& mesh ) const {
		if ( rows.empty() || copies.empty() || bridgeIndex.size() != rows.size() || bridges.empty() )
			throw std::invalid_argument( "Missing trim" );
		std::vector<bool> bound( mesh.vertices.size() );
		for ( unsigned id : copies ) {
			if ( id >= bound.size() || bound[id] )
				throw std::invalid_argument( "Invalid or duplicate trim copy" );
			bound[id] = true;
		}
		auto p = [&]( unsigned id ) -> V3 { return mesh.vertices[id].p.xyz; };
		size_t count = 0;
		size_t linked = 0;
		for ( const auto& r : rows )
			for ( auto v : { r.a, r.b, r.c } )
				if ( v >= bound.size() || bound[v] )
					throw std::invalid_argument( "Broken trim support" );
		for ( unsigned i = 0; i < rows.size(); ++i ) {
			const auto& row = rows[i];
			if ( bridgeIndex[i] ) {
				if ( bridgeIndex[i] != linked + 1 || linked >= bridges.size() )
					throw std::invalid_argument( "Out-of-order span" );
				const auto& bridge = bridges[linked++];
				if ( !( bridge.travelCm > 0.f && bridge.travelCm <= .1f && bridge.other < rows.size() &&
						( bridge.other + 1 == i || i + 1 == bridge.other ) && row.profile == RolledPiping &&
						rows[bridge.other].profile == RolledPiping ) )
					throw std::invalid_argument( "Invalid stitch reach" );
				for ( auto v : { bridge.a, bridge.b, bridge.c } )
					if ( v >= bound.size() || bound[v] )
						throw std::invalid_argument( "Broken stitch backing" );
				const V3 here = target( row, p );
				const V3 chord = here + ( target( rows[bridge.other], p ) - here ) / 3.f;
				if ( !( simd_distance( target( bridge, p ), chord ) < .00005f ) )
					throw std::invalid_argument( "Detached stitch span" );
			}
			if ( row.profile != LaidThread && row.profile != RolledPiping )
				throw std::invalid_argument( "Unknown stitch profile" );
			if ( row.first != count || row.count < 4 || row.count > copies.size() - count )
				throw std::invalid_argument( "Incomplete trim station" );
			count += row.count;
			if ( !( simd_distance( target( row, p ), center( row, p ) ) < .00005f ) )
				throw std::invalid_argument( "Displaced trim station" );
		}
		if ( linked != bridges.size() || count != copies.size() )
			throw std::invalid_argument( "Missing trim station" );
	}
};
} // namespace orra::tailoring
