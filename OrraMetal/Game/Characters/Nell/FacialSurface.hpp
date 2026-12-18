#pragma once
#include "Game/Runtime/Shared.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <stdexcept>
#include <vector>

namespace orra {
// Project short hair onto the fitted facial surface once at import. The
// triangle addresses survive expression, skin support and camera cuts.
// Each site keeps its signed relief in cm, including the buried portion
// of a follicle. Work on positions, never on a colour or coverage mask.
class FacialSurface {
	static constexpr int width = 48, height = 16;
	struct Triangle {
		unsigned a, b, c;
	};
	std::array<std::vector<Triangle>, width * height> cells;
	const Mesh& mesh;
	V3 at( unsigned i ) const { return mesh.vertices.at( i ).p.xyz; }
	static int column( float y ) { return std::clamp( int( ( y + 6.f ) * 4.f ), 0, width - 1 ); }
	static int row( float z ) { return std::clamp( int( ( z - 154.f ) * 4.f ), 0, height - 1 ); }
	static float area( V3 a, V3 b, V3 axis ) { return simd_dot( simd_cross( a, b ), axis ); }

public:
	explicit FacialSurface( const Mesh& m ) : mesh( m ) {
		auto& indices = m.indices;
		for ( size_t i = 0; i < indices.size(); i += 3 ) {
			if ( m.vertices.at( indices[i] ).p.w != 11 )
				continue;
			Triangle t{ indices[i], indices[i + 1], indices[i + 2] };
			auto a = at( t.a ), b = at( t.b ), c = at( t.c );
			if ( std::max( { a.x, b.x, c.x } ) < 4.f || std::max( { a.z, b.z, c.z } ) < 154.f ||
				 std::min( { a.z, b.z, c.z } ) > 158.f )
				continue;
			auto left = column( std::min( { a.y, b.y, c.y } ) ),
				 right = column( std::max( { a.y, b.y, c.y } ) );
			auto low = row( std::min( { a.z, b.z, c.z } ) ), high = row( std::max( { a.z, b.z, c.z } ) );
			for ( int y = low; y <= high; ++y )
				for ( int x = left; x <= right; ++x )
					cells[y * width + x].push_back( t );
		}
	}

	SurfacePin attachment( unsigned id ) const {
		auto p = at( id );
		SurfacePin out{};
		// Project away from the head axis. A purely frontal ray skims
		// the temple at the ends of the brows. Include both neighbouring
		// strips for the lateral component of the radial ray.
		V3 axis = simd_normalize( V3{ p.x, p.y, 0.f } );
		int y = row( p.z );
		float distance = 1.e6f;
		for ( int x = column( p.y - .25f ); x <= column( p.y + .25f ); ++x )
			for ( auto t : cells[y * width + x] ) {
				auto a = at( t.a ), b = at( t.b ) - a, c = at( t.c ) - a;
				float den = area( b, c, axis );
				if ( std::abs( den ) < 1.e-8f )
					continue;
				float u = area( p - a, c, axis ) / den, v = area( b, p - a, axis ) / den;
				if ( u < -.00002f || v < -.00002f || u + v > 1.00002f )
					continue;
				float gap = simd_dot( p - ( a + b * u + c * v ), axis );
				if ( std::abs( gap ) >= distance )
					continue;
				distance = std::abs( gap );
				out = { id, t.a, t.b, t.c, { u, v, gap, 0.f } };
			}
		if ( distance > .125f )
			throw std::runtime_error( "Missing facial surface at brow site " + std::to_string( id ) );
		return out;
	}
};

inline std::vector<SurfacePin> mountBrows( const Mesh& m ) {
	FacialSurface surface( m );
	std::vector<SurfacePin> pins;
	std::set<std::array<float, 3>> unique;
	for ( unsigned i = 0; i < m.vertices.size(); ++i ) {
		const auto& v = m.vertices[i];
		if ( v.p.w != 14 || v.c.w < 0.f )
			continue;
		auto pin = surface.attachment( i );
		// Keep tangential freedom toward the free ends. The buried root
		// remains attached even when a blink unfolds the upper socket.
		float f = std::clamp( ( pin.seat.z - .009f ) / .028f, 0.f, 1.f );
		pin.seat.w = .78f * f * f * ( 3.f - 2.f * f );
		unique.insert( { v.p.x, v.p.y, v.p.z } );
		pins.push_back( pin );
	}
	if ( unique.size() != 570 * 16 )
		throw std::runtime_error( "Incomplete brow shafts " + std::to_string( unique.size() ) );
	return pins;
}
} // namespace orra
