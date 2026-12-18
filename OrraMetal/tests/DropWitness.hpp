#pragma once
#include "tests/BootScreen.hpp"
#include <limits>

namespace orra::reachChecks {
// A vertical section through submitted triangles. Measure on the actor,
// independently of the gameplay camera and of the pressure field. Never
// treat an empty column, a lower skirt return or a hidden foot as a fit.
struct DropWitness {
	static constexpr int width = 144, rows = 112;
	static constexpr float pitch = .5f, square = pitch * pitch;
	struct Lip {
		float front = -1.e6f, height = 0;
		void touch( float x, float z ) {
			if ( x > front ) {
				front = x;
				height = z;
			}
		}
	};
	struct Cell {
		float body = -1.e6f, shell = -1.e6f, inside = 1.e6f;
		unsigned side = 2;
		void leg( float z, unsigned id ) {
			if ( z > body ) {
				body = z;
				side = id;
			}
		}
		void cloth( float z ) {
			shell = std::max( shell, z );
			if ( side < 2 && z >= body )
				inside = std::min( inside, z );
		}
	};
	struct Sum {
		unsigned rays = 0, open = 0, lower = 0, covered = 0;
		double drop = 0, rise = 0, space = 0, extra = 0, top = 0;
		float peak = 0;
		void add( const Cell& c, float waist ) {
			++rays;
			if ( c.shell < -1.e5f ) {
				++open;
				return;
			}
			drop += square * std::max( waist - c.shell, 0.f );
			rise += square * std::max( c.shell - waist, 0.f );
			if ( c.side == 2 )
				return;
			if ( c.inside > 1.e5f ) {
				++lower;
				return;
			}
			++covered;
			const float gap = c.inside - c.body;
			space += square * gap;
			extra += square * ( c.shell - c.inside );
			top += square * ( c.shell - c.body );
			peak = std::max( gap, peak );
		}
		void print( unsigned t, bool past, unsigned interval, unsigned s ) const {
			std::printf( "WaistVolume %u %u %u %u %u %u %u %u %.5f %.5f %.5f %.5f %.5f %.5f\n", t,
						 unsigned( past ), interval, s, rays, open, lower, covered, drop, rise, space, extra,
						 top, peak );
		}
	};
	struct Face {
		unsigned a, b, c, group;
	};
	std::vector<Face> leg, shell;
	std::vector<Cell> column;
	std::array<Lip, rows> seam{};
	static void require( bool good, const char* reason ) {
		if ( !good )
			throw std::runtime_error( reason );
	}
	void bind( const BootScreen& map, const Mesh& mesh ) {
		for ( const auto& f : map.faces ) {
			const auto source = [&]( unsigned i ) { return map.nodes[i].source; };
			const auto a = source( f.a ), b = source( f.b ), c = source( f.c );
			const auto m = mesh.vertices[a].p;
			if ( f.part < 2 ) {
				if ( std::max( { m.z, mesh.vertices[b].p.z, mesh.vertices[c].p.z } ) >= 39.f )
					leg.push_back( { a, b, c, f.part } );
			} else if ( m.w >= 2.f && m.w <= 4.f ) {
				const float low = std::min( { m.z, mesh.vertices[b].p.z, mesh.vertices[c].p.z } );
				const float high = std::max( { m.z, mesh.vertices[b].p.z, mesh.vertices[c].p.z } );
				if ( high >= 30.f && low <= 90.f )
					shell.push_back( { a, b, c, unsigned( m.w ) } );
			}
		}
		require( !leg.empty() && !shell.empty(), "Lost final garment or upper legs" );
		column.resize( width * rows );
		controls();
	}
	// Coordinates in half-centimetre cells, vertical axis still in cm.
	void section( V3 a, V3 b, V3 c, float za, float zb, float zc ) {
		V3 cut[3];
		unsigned n = 0;
		const auto cross = [&]( V3 p, V3 q, float h, float k ) {
			if ( ( h < 90.f ) == ( k < 90.f ) )
				return;
			cut[n++] = p + ( ( 90.f - h ) / ( k - h ) ) * ( q - p );
		};
		cross( a, b, za, zb );
		cross( b, c, zb, zc );
		cross( c, a, zc, za );
		if ( n != 2 || cut[0].y == cut[1].y )
			return;
		auto p = cut[0], q = cut[1];
		if ( p.y > q.y )
			std::swap( p, q );
		const int lo = std::max( 0, int( ceilf( p.y - .5f ) ) ),
				  hi = std::min( rows - 1, int( floorf( q.y - .5f ) ) );
		for ( int y = lo; y <= hi; y++ ) {
			const auto r = p + ( ( y + .5f - p.y ) / ( q.y - p.y ) ) * ( q - p );
			seam[y].touch( r.x, r.z );
		}
	}
	void paint( V3 a, V3 b, V3 c, unsigned id, float za, float zb, float zc ) {
		const auto lo = simd_min( a, simd_min( b, c ) ), hi = simd_max( a, simd_max( b, c ) );
		const int left = std::max( 0, int( ceilf( lo.x - .5f ) ) ),
				  right = std::min( width - 1, int( floorf( hi.x - .5f ) ) );
		const int first = std::max( 0, int( ceilf( lo.y - .5f ) ) ),
				  last = std::min( rows - 1, int( floorf( hi.y - .5f ) ) );
		if ( right < left || last < first )
			return;
		const V3 u = b - a, v = c - a;
		const float den = u.x * v.y - u.y * v.x;
		if ( fabsf( den ) < 1.e-8f )
			return;
		for ( int y = first; y <= last; ++y )
			for ( int x = left; x <= right; ++x ) {
				const float dx = x + .5f - a.x, dy = y + .5f - a.y;
				const float j = ( dx * v.y - dy * v.x ) / den, k = ( dy * u.x - dx * u.y ) / den,
							i = 1.f - j - k;
				if ( std::min( { i, j, k } ) < 0.f )
					continue;
				const float z = i * a.z + j * b.z + k * c.z, rest = i * za + j * zb + k * zc;
				auto& cell = column[y * width + x];
				if ( id < 2 ) {
					if ( rest >= 39.f )
						cell.leg( z, id );
				} else if ( rest >= 30.f && rest <= 90.f )
					cell.cloth( z );
			}
	}
	void controls() {
		const auto tri = [&]( float z, unsigned part ) {
			paint( { 0, 0, z }, { 2, 0, z }, { 0, 2, z }, part, 60, 60, 60 );
		};
		tri( 10, 0 );
		tri( 12, 1 );
		tri( 9, 2 );
		tri( 17, 2 );
		tri( 14, 3 );
		const auto& c = column.front();
		Sum s;
		s.add( c, 21 );
		require( c.side == 1 && s.covered == 1 && s.space == 2 * square && s.extra == 3 * square &&
					 s.drop == 4 * square && s.top == 5 * square && s.rise == 0,
				 "Lost nearest lining or projected waist depth" );
		tri( 23, 2 );
		Sum changed;
		changed.add( c, 21 );
		require( changed.space == s.space && changed.top > s.top && changed.rise == 2 * square &&
					 changed.drop == 0,
				 "Raised outer cloth went unnoticed" );
		column.front() = {};
		tri( 9, 2 );
		Sum bare;
		bare.add( column.front(), 21 );
		require( !bare.covered && bare.space == 0 && bare.drop > 0,
				 "Missing leg masqueraded as supported cloth" );
		column.front() = {};
		tri( 12, 0 );
		tri( 9, 2 );
		Sum below;
		below.add( column.front(), 21 );
		require( below.lower == 1 && !below.covered && !below.open, "Lower return counted above knee" );
		section( { 2, 0, 1 }, { 4, 0, 3 }, { 2, 2, 1 }, 89, 91, 89 );
		require( seam[0].front == 3.f && seam[0].height == 2.f, "Lost z90 seam slice" );
	}
	void observe( unsigned t, bool previous, const Mesh& mesh, const auto* live, const auto& frame ) {
		std::fill( column.begin(), column.end(), Cell{} );
		seam.fill( {} );
		// Gravity is parallel to actor Z. Turn only in the horizontal plane
		// so a pelvic curl cannot be mistaken for hanging fabric.
		const auto& hip = frame.bones[0];
		const V3 origin = simd_mul( hip, V4{ 0, 0, 90, 1 } ).xyz;
		const V3 ahead = simd_normalize( V3{ hip.columns[0].x, hip.columns[0].y, 0 } );
		const V3 side = { -ahead.y, ahead.x, 0 };
		const auto point = [&]( unsigned id ) {
			const V3 p = ( previous ? live[id].prior.xyz : live[id].pos.xyz ) - origin;
			return V3{ simd_dot( p, ahead ) / pitch, simd_dot( p, side ) / pitch + rows * .5f, p.z };
		};
		const auto pass = [&]( const std::vector<Face>& faces ) {
			for ( const auto& f : faces ) {
				const V3 a = point( f.a ), b = point( f.b ), c = point( f.c );
				const float za = mesh.vertices[f.a].p.z, zb = mesh.vertices[f.b].p.z,
							zc = mesh.vertices[f.c].p.z;
				if ( f.group == 2 )
					section( a, b, c, za, zb, zc );
				paint( a, b, c, f.group, za, zb, zc );
			}
		};
		pass( leg );
		pass( shell );
		unsigned traces = 0, outside = 0;
		Sum totals[2][3]{};
		for ( int y = 0; y < rows; y++ ) {
			const auto lip = seam[y];
			if ( lip.front <= 0.f ) {
				for ( int x = 0; x < width; ++x )
					outside += unsigned( column[y * width + x].side < 2 );
				continue;
			}
			++traces;
			for ( int x = 0; x < width; ++x ) {
				const auto& cell = column[y * width + x];
				if ( cell.side == 2 && cell.shell < -1.e5f )
					continue;
				totals[unsigned( x + .5f > lip.front )][cell.side].add( cell, lip.height );
			}
		}
		require( traces > 0, "Missing projected waist section" );
		std::printf( "WaistSection %u %u %.3f %u %u\n", t, unsigned( previous ), pitch, traces, outside );
		for ( unsigned zone = 0; zone < 2; ++zone )
			for ( unsigned i = 0; i < 3; ++i )
				totals[zone][i].print( t, previous, zone, i );
	}
};
} // namespace orra::reachChecks
