#pragma once
#include "Engine/Physics/Rigid/Types.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/City/StaticTile.hpp"
#include "Game/Physics/RigidQuery.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

namespace orra::physics {
// A roof is a one-sided screen. Occupancy below it rejects births.
// Later motion must cross its upper face, so wind may carry precipitation
// under the edge of an open awning. Closed walls belong to rigid geometry.
class Shelter {
	struct Screen {
		V3 centre{};
		V2 u{}, v{}, rise{}, low{}, high{}, remainder{};
		float radius = 0, lowZ = 0, highZ = 0;
		bool pitched = false, triangle = false, receives = false;
		float gap( V3 p ) const {
			if ( !pitched )
				return p.z - centre.z;
			const V3 d = p - centre;
			return d.z - simd_dot( V2{ simd_dot( d.xy, u ), simd_dot( d.xy, v ) }, rise );
		}
		bool inside( V2 p ) const {
			if ( !pitched ) {
				const float d = simd_length_squared( p - simd_clamp( p, low, high ) );
				return d == 0 || d < radius * radius;
			}
			const auto d = p - centre.xy;
			const V2 st{ simd_dot( d, u ), simd_dot( d, v ) };
			return simd_all( st >= 0.f ) && simd_all( st <= 1.f ) && ( !triangle || st.x + st.y <= 1.f );
		}
	};
	// Two compact passes on a streaming event. A query only touches the
	// overlapped columns. Oversized panels also cover the outermost bins.
	static constexpr unsigned side = 96, cells = side * side;
	static constexpr float pitchCm = StaticTile::centimetres;
	std::vector<Screen> panels;
	std::array<unsigned, cells + 1> starts{};
	std::vector<unsigned> links;
	float floorCm = -1.e20f;
	static unsigned bin( float x ) {
		return unsigned( std::clamp( x / pitchCm + side * .5f, 0.f, float( side - 1 ) ) );
	}
	template <class F> static bool any( V2 low, V2 high, F test ) {
		const unsigned x0 = bin( low.x ), x1 = bin( high.x ), y0 = bin( low.y ), y1 = bin( high.y );
		for ( unsigned y = y0; y <= y1; ++y )
			for ( unsigned x = x0; x <= x1; ++x )
				if ( test( y * side + x ) )
					return true;
		return false;
	}

public:
	// A finite drop sees an upper surface during approach. Optical
	// thresholds such as the weather cut under a bridge have no such
	// surface. All coordinates are physics-local centimetres.
	struct UpperHit {
		V3 pointCm{}, normal{};
		float fraction = 1.f;
		explicit operator bool() const { return normal.z > 0; }
	};

private:
	static UpperHit sweepPanel( const Screen& s, V3 from, V3 to, float radiusCm, float horizon ) {
		using D = simd_double3;
		const auto wide = []( V3 p ) -> D { return { p.x, p.y, p.z }; };
		const auto small = []( D p ) -> V3 { return { float( p.x ), float( p.y ), float( p.z ) }; };
		const D origin = wide( s.centre ) + D{ s.remainder.x, s.remainder.y, 0. }, a = wide( from ) - origin,
				delta = wide( to ) - wide( from );
		const D u{ s.u.x, s.u.y, 0. }, v{ s.v.x, s.v.y, 0. };
		const auto n = s.pitched
						   ? simd_normalize( D{ 0., 0., 1. } - u * double( s.rise.x ) - v * double( s.rise.y ) )
						   : D{ 0., 0., 1. };
		// The centre may approach an eave parallel to the surface but a
		// trajectory underneath or separating from the plane cannot soak it.
		const auto height = simd_dot( a, n ), rate = simd_dot( delta, n );
		const double r = radiusCm, r2 = r * r;
		if ( height < 0. || rate > 0. || height + rate * double( horizon ) > r )
			return {};
		double lo = rate < 0. ? std::max( 0., ( r - height ) / rate ) : 0.;
		double hi = rate < 0. ? std::min( double( horizon ), -height / rate ) : horizon;
		if ( lo > hi )
			return {};
		struct Witness {
			D point;
			double distance2, derivative;
			bool inside;
		};
		const auto closest = [&]( double time ) -> Witness {
			const D p = a + time * delta;
			D q = p - n * simd_dot( n, p );
			bool inside;
			if ( s.pitched ) {
				const double x = simd_dot( q, u ), y = simd_dot( q, v );
				inside = x >= 0. && y >= 0. && x <= 1. && y <= 1. && ( !s.triangle || x + y <= 1. );
				if ( !inside ) {
					// The dual XY basis maps back to two actual sloped edges.
					// Clamping its two coordinates independently fails on a skew face.
					const double inv = 1. / ( u.x * v.y - u.y * v.x );
					const D edgeU{ inv * v.y, -inv * v.x, s.rise.x }, edgeV{ -inv * u.y, inv * u.x, s.rise.y };
					double best = std::numeric_limits<double>::infinity();
					const auto test = [&]( D o, D edge ) {
						const double t = std::clamp( simd_dot( p - o, edge ) / simd_dot( edge, edge ), 0., 1. );
						const auto c = o + t * edge;
						const auto d2 = simd_length_squared( c - p );
						if ( d2 < best ) {
							best = d2;
							q = c;
						}
					};
					test( D{}, edgeU );
					test( D{}, edgeV );
					if ( s.triangle )
						test( edgeU, edgeV - edgeU );
					else {
						test( edgeU, edgeV );
						test( edgeV, edgeU );
					}
				}
			} else {
				const double x = std::clamp( p.x, double( s.low.x ), double( s.high.x ) ),
							 y = std::clamp( p.y, double( s.low.y ), double( s.high.y ) );
				const D centre{ x, y, 0. };
				const D outward = q - centre;
				const auto d2 = simd_length_squared( outward );
				inside = d2 <= double( s.radius ) * s.radius;
				if ( !inside )
					q = centre + outward * ( double( s.radius ) / std::sqrt( d2 ) );
			}
			const D offset = p - q;
			return { q, simd_dot( offset, offset ), simd_dot( offset, delta ), inside };
		};
		const auto hit = [&]( double t, const Witness& w ) -> UpperHit {
			return { small( w.point + origin ), small( n ), float( t ) };
		};
		auto lower = closest( lo );
		if ( lower.inside && rate < 0. )
			return hit( lo, lower );
		if ( lower.derivative >= 0. )
			return {};
		if ( lower.distance2 <= r2 )
			return hit( lo, lower );
		if ( !( hi > lo ) )
			return {};
		// The interior face may be entered after leaving the nearest
		// edge, but a sweep starting outside must first pass that edge
		// or a corner. Test the finite cylinder and each vertex exactly
		// once. If an infinite cylinder is entered outside the segment,
		// entry through an end disc is covered by its vertex sphere.
		if ( s.pitched ) {
			double earliest = 2.;
			const double inv = 1. / ( u.x * v.y - u.y * v.x );
			const D first{ inv * v.y, -inv * v.x, s.rise.x };
			const D second{ -inv * u.y, inv * u.x, s.rise.y };
			const auto edgeHit = [&]( D start, D edge ) {
				const D x = a - start;
				earliest = std::min( earliest, rigid::root( x, delta, r, lo, std::min( earliest, hi ) ) );
				const double scale = 1. / simd_dot( edge, edge );
				const double offset = simd_dot( x, edge ) * scale;
				const double speed = simd_dot( delta, edge ) * scale;
				const double t =
					rigid::root( x - offset * edge, delta - speed * edge, r, lo, std::min( earliest, hi ) );
				if ( t >= earliest )
					return;
				const double along = offset + t * speed;
				if ( along >= 0. && along <= 1. )
					earliest = t;
			};
			edgeHit( D{}, first );
			if ( s.triangle )
				edgeHit( first, second - first );
			else {
				edgeHit( first, second );
				edgeHit( first + second, -first );
			}
			edgeHit( second, -second );
			if ( earliest > hi )
				return {};
			return hit( earliest, closest( earliest ) );
		}
		// A sphere sweeping past the curved rim of a round cap need
		// not have a quadratic time of impact. Keep a closed bracket.
		// Half the squared Euclidean distance to a closed convex panel
		// has derivative dot(p-project(p),delta) along the trajectory.
		// A trough between two clear endpoints is a real possible strike.
		auto upper = closest( hi );
		if ( upper.distance2 > r2 ) {
			if ( upper.derivative <= 0. )
				return {};
			double turn = hi;
			for ( int i = 0; i < 48; ++i ) {
				const double t = .5 * ( lo + turn );
				upper = closest( t );
				if ( upper.distance2 <= r2 ) {
					hi = t;
					break;
				}
				if ( upper.derivative < 0. )
					lo = t;
				else
					turn = t;
			}
			if ( upper.distance2 > r2 )
				return {};
		}
		// A known outside / inside bracket isolates the first root.
		for ( int i = 0; i < 48 && float( lo ) != float( hi ); ++i ) {
			const double t = .5 * ( lo + hi );
			auto w = closest( t );
			if ( w.distance2 <= r2 ) {
				upper = w;
				hi = t;
			} else
				lo = t;
		}
		return hit( hi, upper );
	}

public:
	UpperHit sweepUpper( V3 from, V3 to, float radiusCm ) const {
		UpperHit first;
		if ( !( radiusCm > 0 ) || links.empty() )
			return first;
		const V2 low = simd_min( from.xy, to.xy ) - radiusCm, high = simd_max( from.xy, to.xy ) + radiusCm;
		const float floor = std::min( from.z, to.z ) - radiusCm, ceiling = std::max( from.z, to.z ) + radiusCm;
		uint32_t index = std::numeric_limits<uint32_t>::max();
		any( low, high, [&]( unsigned bucket ) {
			for ( unsigned j = starts[bucket]; j < starts[bucket + 1]; ++j ) {
				const auto id = links[j];
				const auto& panel = panels[id];
				if ( !panel.receives || floor > panel.highZ || ceiling < panel.lowZ ||
					 simd_any( low > panel.high + panel.radius ) ||
					 simd_any( high < panel.low - panel.radius ) )
					continue;
				const auto candidate = sweepPanel( panel, from, to, radiusCm, first.fraction );
				if ( candidate && ( candidate.fraction < first.fraction ||
									( candidate.fraction == first.fraction && id < index ) ) ) {
					first = candidate;
					index = id;
				}
			}
			return false;
		} );
		return first;
	}
	template <class Site> void load( const Site& site, V3 origin ) {
		floorCm = Site::shelterFloorCm - origin.z;
		panels.clear();
		starts.fill( 0 );
		auto add = [&]( Screen& p ) {
			if ( !std::isfinite( simd_length_squared( p.low ) + simd_length_squared( p.high ) ) ||
				 simd_any( p.low > p.high ) || !( p.radius >= 0 ) )
				throw std::invalid_argument( "Invalid weather screen" );
			// Round outward once on publication. A translated horizontal
			// panel has zero thickness but still catches a finite drop.
			const double u = p.rise.x, v = p.rise.y, top = p.centre.z, far = p.triangle ? 0. : u + v;
			p.lowZ = std::nextafter( float( top + std::min( { 0., u, v, far } ) ),
									 -std::numeric_limits<float>::infinity() );
			p.highZ = std::nextafter( float( top + std::max( { 0., u, v, far } ) ),
									  std::numeric_limits<float>::infinity() );
			panels.push_back( p );
		};
		site.forEachShelter(
			[&]( V2 low, V2 high, float z, float radius, bool receives = false ) {
				Screen p;
				p.low = low - origin.xy;
				p.high = high - origin.xy;
				p.centre.z = z - origin.z;
				p.radius = radius;
				p.receives = receives;
				add( p );
			},
			[&]( V3 at, V2 u, V2 v, V2 rise, bool tri, V2 remainder = {} ) {
				const double det = double( u.x ) * v.y - double( u.y ) * v.x;
				if ( !( std::abs( det ) > 1.e-20 ) )
					throw std::invalid_argument( "Degenerate roof projection" );
				const V2 a{ float( v.y / det ), float( -v.x / det ) },
					b{ float( -u.y / det ), float( u.x / det ) };
				Screen p;
				p.centre = at - origin;
				p.remainder = remainder;
				p.u = u;
				p.v = v;
				p.rise = rise;
				p.triangle = tri;
				p.pitched = true;
				p.receives = true;
				p.low = p.centre.xy + simd_min( a, V2{} ) + simd_min( b, V2{} );
				p.high = p.centre.xy + simd_max( a, V2{} ) + simd_max( b, V2{} );
				// Publish a conservative union for optical and finite-sphere queries.
				p.low += simd_min( V2{}, remainder );
				p.high += simd_max( V2{}, remainder );
				add( p );
			} );
		auto each = [&]( auto put ) {
			for ( unsigned i = 0; i < panels.size(); ++i ) {
				auto& p = panels[i];
				// Pad only the bin selection, never the exact footprint.
				const float pad = p.radius + .05f;
				any( p.low - pad, p.high + pad, [&]( unsigned cell ) {
					put( cell, i );
					return false;
				} );
			}
		};
		each( [&]( unsigned c, unsigned ) { ++starts[c + 1]; } );
		for ( unsigned c = 1; c <= cells; ++c )
			starts[c] += starts[c - 1];
		links.resize( starts[cells] );
		auto cursor = starts;
		each( [&]( unsigned c, unsigned i ) { links[cursor[c]++] = i; } );
	}
	bool blocked( V3 p ) const {
		if ( p.z < floorCm )
			return true;
		const unsigned c = bin( p.y ) * side + bin( p.x );
		for ( unsigned j = starts[c]; j < starts[c + 1]; ++j ) {
			const auto& s = panels[links[j]];
			if ( s.gap( p ) < 0.f && s.inside( p.xy ) )
				return true;
		}
		return false;
	}
	bool crosses( V3 a, V3 b ) const {
		if ( a.z >= floorCm && b.z < floorCm )
			return true;
		return any( simd_min( a.xy, b.xy ), simd_max( a.xy, b.xy ), [&]( unsigned c ) {
			for ( unsigned j = starts[c]; j < starts[c + 1]; ++j ) {
				const auto& s = panels[links[j]];
				const float z1 = s.gap( b );
				if ( z1 >= 0.f )
					continue;
				const float z0 = s.gap( a );
				if ( z0 >= 0.f && s.inside( a.xy + ( b.xy - a.xy ) * ( z0 / ( z0 - z1 ) ) ) )
					return true;
			}
			return false;
		} );
	}
	size_t size() const { return panels.size(); }
	float base() const { return floorCm; }
	void forEach( const auto& visit ) const {
		for ( const auto& p : panels )
			visit( p );
	}
};
} // namespace orra::physics
