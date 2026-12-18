#pragma once
#include "Game/Physics/Depth.hpp"
#include "Game/City/DrainFace.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <stdexcept>
#include <type_traits>

namespace orra::physics::drainage {
// Work in cm relative to the casting centre. This keeps clipping and area
// differences independent of floating origin and of the observer.
namespace opening {
struct Point {
	double x, y;
	Point operator+( Point b ) const { return { x + b.x, y + b.y }; }
	Point operator-( Point b ) const { return { x - b.x, y - b.y }; }
	Point operator*( double k ) const { return { x * k, y * k }; }
};
inline double cross( Point a, Point b ) {
	return a.x * b.y - a.y * b.x;
}
inline double length( Point a ) {
	return std::hypot( a.x, a.y );
}
struct Line {
	Point d;
	double k;
	double distance( Point p ) const { return d.x * p.x + d.y * p.y - k; }
	Line flip() const { return { { -d.x, -d.y }, -k }; }
};
struct Pane {
	std::array<Line, 10> side{};
	unsigned n{};
	double opacity{};
	static Pane cell( Point origin, double half ) {
		Pane q;
		q.side[0] = { { 1, 0 }, origin.x - half };
		q.side[1] = { { -1, 0 }, -origin.x - half };
		q.side[2] = { { 0, 1 }, origin.y - half };
		q.side[3] = { { 0, -1 }, -origin.y - half };
		q.n = 4;
		return q;
	}
	void boundary( Point a, Point b ) {
		const auto d = b - a;
		if ( d.x || d.y )
			side[n++] = { { -d.y, d.x }, cross( d, a ) };
	}
};
struct Piece {
	std::array<Point, 22> p{};
	unsigned n{};
	void add( Point x ) {
		if ( n == p.size() )
			throw std::length_error( "Grating polygon capacity" );
		p[n++] = x;
	}
	double area() const {
		double twice = 0.;
		for ( unsigned i = 2; i < n; ++i )
			twice += cross( p[i - 1] - p[0], p[i] - p[0] );
		return .5 * std::abs( twice );
	}
	Piece clip( Line wall ) const {
		Piece out;
		if ( n < 3 )
			return out;
		auto last = p[n - 1];
		double before = wall.distance( last );
		for ( unsigned i = 0; i < n; ++i ) {
			const auto next = p[i];
			const auto after = wall.distance( next );
			if ( ( before < 0. && after > 0. ) || ( before > 0. && after < 0. ) )
				out.add( last + ( next - last ) * ( before / ( before - after ) ) );
			if ( after >= 0. )
				out.add( next );
			last = next;
			before = after;
		}
		return out;
	}
};
struct Segment {
	Point a, b;
	double area() const { return length( b - a ); }
	Segment clip( Line wall ) const {
		const double x = wall.distance( a ), y = wall.distance( b );
		if ( x < 0 && y < 0 )
			return {};
		if ( x >= 0 && y >= 0 )
			return *this;
		auto cut = a + ( b - a ) * ( x / ( x - y ) );
		return x >= 0 ? Segment{ a, cut } : Segment{ cut, b };
	}
};
template <class Region> inline Region within( Region p, const Pane& box ) {
	for ( unsigned i = 0; i < box.n; ++i )
		p = p.clip( box.side[i] );
	return p;
}
// Split only at real cover changes, never during a hydraulic service.
// The first outside half-plane owns each disjoint remainder. Within the
// common band the transmitted fractions multiply exactly once. A segment
// exactly on the boundary belongs to the covered side.
template <class Region> double clear( Region p, std::span<const Pane> layers ) {
	while ( !layers.empty() ) {
		const auto& c = layers.front();
		layers = layers.subspan( 1 );
		if ( !c.opacity )
			continue;
		if constexpr ( std::is_same_v<Region, Piece> ) {
			if ( p.n > 12 ) {
				double total = 0.;
				for ( unsigned i = 2; i < p.n; ++i ) {
					Piece face;
					face.add( p.p[0] );
					face.add( p.p[i - 1] );
					face.add( p.p[i] );
					total += clear( face, std::span<const Pane>( &c, layers.size() + 1 ) );
				}
				return total;
			}
		}
		const auto inside = within( p, c );
		if ( !inside.area() )
			continue;
		double total = 0.;
		for ( unsigned j = 0; j < c.n; ++j ) {
			const auto w = c.side[j];
			auto part = p.clip( w.flip() );
			if constexpr ( std::is_same_v<Region, Segment> ) {
				if ( w.distance( p.a ) == 0. && w.distance( p.b ) == 0. )
					continue;
			}
			if ( part.area() > 0. )
				total += clear( part, layers );
			p = p.clip( w );
		}
		if ( c.opacity < 1. )
			total += ( 1. - c.opacity ) * clear( inside, layers );
		return total;
	}
	return p.area();
}
inline bool valid( const Cover& c ) {
	return c.id && c.portId && c.lengthCm > 0 && c.lengthCm <= 500 && c.widthCm > 0 && c.widthCm <= 500 &&
		   c.areaCm2 > 0 && c.areaCm2 <= 1.00001f * c.lengthCm * c.widthCm && c.occlusion >= 0 &&
		   c.occlusion <= 1 && c.dryMassG > 0 && std::isfinite( c.dryMassG ) &&
		   simd_length_squared( c.worldCm ) < 1.e14f &&
		   std::abs( simd_length_squared( c.major ) - 1.f ) < .001f &&
		   std::abs( simd_length_squared( c.normal ) - 1.f ) < .001f &&
		   std::abs( simd_dot( c.major, c.normal ) ) < .001f;
}
// An octagon with authored tip-to-tip extents and occupied area. A leaf
// narrower than a diamond transmits the unresolved fraction. Project in
// the supplied surface frame. Upright or edge-on material casts no screen.
inline Pane shadow( const Cover& c, V3 centre, double skinCm ) {
	Pane p;
	if ( c.normal.z == 0 )
		return p;
	const auto n = simd_normalize( simd_cross( c.normal, c.major ) );
	const auto m = simd_normalize( simd_cross( n, c.normal ) );
	const double f = std::min( 1., double( c.areaCm2 ) / ( double( c.lengthCm ) * c.widthCm ) );
	const double a = .5 - std::sqrt( .5 * ( 1. - std::max( .5, f ) ) );
	p.opacity = double( c.occlusion ) * std::min( 1., 2. * f );
	const Point d{ double( c.worldCm.x ) - centre.x, double( c.worldCm.y ) - centre.y };
	const Point u{ double( m.x ) * c.lengthCm, double( m.y ) * c.lengthCm };
	const double sign = c.normal.z < 0 ? -1. : 1.;
	const Point v{ double( n.x ) * c.widthCm * sign, double( n.y ) * c.widthCm * sign };
	const std::array<Point, 8> corners{
		{ { a, -.5 }, { .5, -a }, { .5, a }, { a, .5 }, { -a, .5 }, { -.5, a }, { -.5, -a }, { -a, -.5 } } };
	auto at = [&]( Point q ) { return d + u * q.x + v * q.y; };
	for ( unsigned i = 0; i < corners.size(); ++i )
		p.boundary( at( corners[i] ), at( corners[( i + 1 ) % 8] ) );
	// Keep the part of the physical blade inside the vertical contact
	// band. In XY this is one strip. Multiply by |normal.z| rather than
	// dividing by a vanishing vertical component on near-edge impacts.
	if ( p.n ) {
		const Point xy{ c.normal.x, c.normal.y };
		const double s = xy.x * d.x + xy.y * d.y + double( c.normal.z ) * ( double( c.worldCm.z ) - centre.z );
		const double band = skinCm * std::abs( double( c.normal.z ) );
		if ( xy.x || xy.y ) {
			p.side[p.n++] = { xy, s - band };
			p.side[p.n++] = { xy * -1., -s - band };
		} else if ( std::abs( s ) > band ) {
			return {};
		}
	} else
		p.opacity = 0.;
	return p;
}
struct Measure {
	double areaM2{}, edgeM{}, clearM2{}, clearEdgeM{};
};
using Data = resources::StreetGrate::Data;
inline bool supported( const Data& d, V2 axis, const Pane& blade ) {
	if ( !blade.n )
		return false;
	const double k = .5 / std::hypot( double( axis.x ), double( axis.y ) );
	const Point u{ axis.x * k * d.spanCm, axis.y * k * d.spanCm };
	const Point v{ -axis.y * k * d.depthCm, axis.x * k * d.depthCm };
	// Admission concerns the whole casting, including the spine and
	// ribs. Pressure independently clips only actual hydraulic openings.
	const Piece face{ { u + v, v - u, ( u + v ) * -1., u - v }, 4 };
	return within( face, blade ).area() > 0.;
}
inline bool valid( const street_grate::Face& g ) {
	if ( !g || resources::StreetGrate::find( g.base->uuid ) != g.base ||
		 !( std::abs( simd_length_squared( g.axis ) - 1.f ) < .0001f ) ||
		 !( simd_length_squared( g.centreOffsetCm ) < 1.e6f ) )
		return false;
	const auto& d = g.base->data;
	return d.spanCm > 0 && d.spanCm <= 100 && d.depthCm > d.spineCm && d.depthCm <= 100 && d.spineCm >= 0 &&
		   d.lipCm >= 0 && d.lipCm < 100 && d.footCm >= d.crownCm && d.crownCm > 0 && d.ribsPerBank > 0 &&
		   d.ribsPerBank <= 64 && d.footCm + std::abs( d.sweepCm ) < d.spanCm / d.ribsPerBank;
}
// The pressure integral and individual drop tests share the minimum
// cross section at the foot of each rib, including both end slots.
inline Piece throat( const Data& d, V2 axis, int bank, unsigned k ) {
	const double magnitude = std::hypot( double( axis.x ), double( axis.y ) );
	const Point u{ axis.x / magnitude, axis.y / magnitude }, v{ -u.y, u.x };
	const double pitch = double( d.spanCm ) / d.ribsPerBank;
	const double half = .5 * d.spanCm;

	const auto point = [&]( bool upper, bool right ) {
		const double lateral = bank * .5 * ( upper ? d.depthCm : d.spineCm );
		const double centre = -half + ( double( k ) + ( right ? .5 : -.5 ) ) * pitch;
		const double drift = ( upper ? .5 : -.5 ) * d.sweepCm;
		const double x = ( !right && !k )				   ? -half
						 : ( right && k == d.ribsPerBank ) ? half
														   : centre + drift + ( right ? -.5 : .5 ) * d.footCm;
		return u * x + v * lateral;
	};
	const Point a = point( false, false ), b = point( false, true ), c = point( true, true ),
				e = point( true, false );
	Piece slot;
	slot.add( a );
	slot.add( b );
	slot.add( c );
	slot.add( e );

	return slot;
}
struct Sweep {
	Point first{}, last{}, slope{};
	double radius{};
	// A sphere swept obliquely across a horizontal plane cuts an ellipse.
	// Its support in an unnormalised direction n is r sqrt(|n|² + (n·s)²).
	double support( Point n ) const {
		return radius * std::hypot( length( n ), n.x * slope.x + n.y * slope.y );
	}
	bool clears( const Piece& slot, int winding ) const {
		if ( slot.n != 4 )
			return false;
		for ( unsigned i = 0; i < 4; ++i ) {
			const auto a = slot.p[i], v = slot.p[( i + 1u ) % 4] - a;
			const auto lo = double( winding ) * cross( v, first - a ),
					   hi = double( winding ) * cross( v, last - a );
			if ( !( std::min( lo, hi ) > support( { -v.y, v.x } ) ) )
				return false;
		}
		return true;
	}
	bool clearOf( const Pane& p ) const {
		if ( !p.n || !p.opacity )
			return true;
		// A grazing projected edge is conservatively retained. A wholly
		// separated screen has no effect on the path through this slot.
		for ( unsigned i = 0; i < p.n; ++i ) {
			const auto& side = p.side[i];
			if ( std::max( side.distance( first ), side.distance( last ) ) <= -support( side.d ) )
				return true;
		}
		return false;
	}
};
inline bool clears( const Data& d, V2 axis, const Sweep& path ) {
	if ( !( std::isfinite( path.radius ) && path.radius > 0. ) )
		return false;
	for ( int bank : { -1, 1 } )
		for ( unsigned k = 0; k <= d.ribsPerBank; ++k )
			if ( path.clears( throat( d, axis, bank, k ), bank ) )
				return true;
	return false;
}
inline Measure measure( const Data& d, V2 axis, const Pane& patch, std::span<const Pane> layers ) {
	Measure total;
	auto area = [&]( const Piece& region ) {
		const auto open = within( region, patch );
		const double a = open.area();
		if ( !( a > 0. ) )
			return false;
		total.areaM2 += .0001 * a;
		total.clearM2 += .0001 * std::min( a, clear( open, layers ) );
		return true;
	};
	auto edge = [&]( Segment line ) {
		const auto open = within( line, patch );
		const double a = open.area();
		if ( !( a > 0. ) )
			return;
		total.edgeM += .01 * a;
		total.clearEdgeM += .01 * std::min( a, clear( open, layers ) );
	};
	for ( int bank : { -1, 1 } ) {
		for ( unsigned k = 0; k <= d.ribsPerBank; ++k ) {
			const auto slot = throat( d, axis, bank, k );
			const auto a = slot.p[0], b = slot.p[1], c = slot.p[2], e = slot.p[3];
			// A touching adjacent patch owns no part of this edge.
			if ( !area( slot ) )
				continue;
			edge( { c, e } );
			if ( !k )
				edge( { a, e } );
			if ( k == d.ribsPerBank )
				edge( { b, c } );
		}
	}
	return total;
}
} // namespace opening
} // namespace orra::physics::drainage
