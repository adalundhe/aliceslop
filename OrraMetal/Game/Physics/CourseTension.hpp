#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace orra::physics::cloth {
// A closed course across a pleated cut. Sum the actual stitched lengths,
// including folds that reverse angular direction. A chord between two
// radial guides is only a lower bound for the cloth connecting them.
template <unsigned Columns> class CourseTension {
	static_assert( Columns >= 6 );
	static constexpr unsigned guides = 3 * Columns;
	struct Knot {
		V3 p, rise;
		V4 turn;
		unsigned first, lane;
		template <class F> void weights( F&& apply ) const {
			for ( unsigned j = 0; j < 4; ++j ) {
				const unsigned c = ( first + j ) % Columns;
				for ( unsigned k = 0; k < 3; ++k )
					apply( k * Columns + c, float( turn[j] * rise[k] ) );
			}
		}
		V3 at( const V3* offset ) const {
			auto x = p;
			weights( [&]( unsigned i, float w ) { x += w * offset[i]; } );
			return x;
		}
	};
	struct Course {
		std::vector<Knot> knots;
		float paid[Columns]{};
	};
	Course band[3];
	static V4 cubic( float t ) {
		const float s = 1.f - t;
		return { -.5f * t * s * s, 1.f - .5f * t * t * ( 5.f - 3.f * t ), 1.f - .5f * s * s * ( 5.f - 3.f * s ),
				 -.5f * s * t * t };
	}
	static Knot sample( V3 p, float waist, float pitch ) {
		const float turn =
			std::atan2( p.y, p.x ) * ( float( Columns ) / float( 2. * M_PI ) ) + float( Columns );
		const unsigned i = unsigned( turn );
		const float v = std::clamp( ( waist - p.z ) / pitch, 0.f, 3.f );
		const unsigned row = std::min( 2u, unsigned( v ) );
		const auto w = cubic( v - float( row ) );
		const V3 z = row == 0	? V3{ w.x + w.z, w.w, 0.f }
					 : row == 1 ? V3{ w.y, w.z, w.w }
								: V3{ w.x, w.y + w.w, w.z };
		return { p, z, cubic( turn - float( i ) ), ( i + Columns - 1 ) % Columns,
				 unsigned( turn + .5f ) % Columns };
	}
	struct Arc {
		V3 gradient[guides]{};
		float length = 0;
		// The contact map is evaluated at a fixed material height.
		// Pull the endpoint derivative back through all active contacts.
		void end( const Knot& k, const auto& sample, V3 tangent ) {
			const V3 axis{ simd_dot( sample.dx, tangent ), simd_dot( sample.dy, tangent ),
						   simd_dot( sample.dz, tangent ) };
			k.weights( [&]( unsigned i, float w ) { gradient[i] += axis * w; } );
		}
	};
	static void check( bool ok, const char* why ) {
		if ( !ok )
			throw std::invalid_argument( why );
	}

public:
	// Geometry and construction belong to the garment. There is no
	// dependency on a mesh layout, a specific actor or a renderer.
	void fit( unsigned width, float waist, float pitch, const auto& read ) {
		check( width >= Columns && pitch > 0.f && std::isfinite( waist + pitch ),
			   "Missing cut for seam length" );
		for ( unsigned k = 0; k < 3; ++k ) {
			auto& row = band[k];
			row = Course{};
			row.knots.reserve( width );
			for ( unsigned j = 0; j < width; ++j ) {
				const V3 p = read( k, j );
				check( std::isfinite( simd_length_squared( p ) ) && simd_length_squared( p.xy ) > 1.e-6f,
					   "Invalid closed seam station" );
				row.knots.push_back( sample( p, waist, pitch ) );
			}
			for ( unsigned j = 0; j < width; ++j ) {
				const auto& a = row.knots[j];
				const auto& b = row.knots[( j + 1 ) % width];
				const float length = simd_distance( a.p, b.p );
				const unsigned gap = ( a.lane + Columns - b.lane ) % Columns;
				check( length > 1.e-6f && ( gap < 2 || gap == Columns - 1 ),
					   "Absent or crossed seam interval" );
				row.paid[a.lane] += length;
			}
			for ( float length : row.paid )
				check( length > 0.f, "Incomplete closed course" );
		}
	}
	bool fitted() const { return !band[2].knots.empty(); }
	float length( unsigned k, unsigned c ) const { return band[k].paid[c]; }
	V3 sampleCm( unsigned k, unsigned j, const V3* offset ) const { return band[k].knots.at( j ).at( offset ); }
	// Use a simultaneous first-order correction on each overlong arc.
	// Shear and compression stay free. Never turn a slack fold into a rod.
	void pull( const V3* p, V3* change, float slack, const auto& place ) const {
		check( fitted() && slack >= 1.f, "Missing course tension profile" );
		for ( const auto& row : band ) {
			std::array<Arc, Columns> arcs{};
			const auto current = [&]( const Knot& k ) { return place( k.at( p ), float( k.p.z ) ); };
			auto prior = current( row.knots.back() );
			auto* from = &row.knots.back();
			for ( const auto& to : row.knots ) {
				const auto next = current( to );
				const auto d = next.cm - prior.cm;
				const float dist = simd_length( d );
				if ( dist > 1.e-6f ) {
					auto& arc = arcs[from->lane];
					arc.length += dist;
					const auto dir = d / dist;
					arc.end( *from, prior, -dir );
					arc.end( to, next, dir );
				}
				prior = next;
				from = &to;
			}
			for ( unsigned c = 0; c < Columns; ++c ) {
				const auto& a = arcs[c];
				const float excess = a.length - slack * row.paid[c];
				if ( excess <= 0.f )
					continue;
				float w = 0.f;
				for ( auto v : a.gradient )
					w += simd_length_squared( v );
				if ( !( w > 1.e-7f ) )
					continue;
				const float force = excess / w;
				for ( unsigned i = 0; i < guides; ++i )
					change[i] -= force * a.gradient[i];
			}
		}
	}
};
} // namespace orra::physics::cloth
