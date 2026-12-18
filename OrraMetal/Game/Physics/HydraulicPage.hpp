#pragma once
#include "Game/Physics/WetBoundary.hpp"

namespace orra::physics::water {
// A static, chart-local hydraulic cross-section. All clipping is performed
// once at registration in cm. The solve uses dimensionless apertures.
// A baffle blocks transport even when its thickness and excluded area are
// both zero. A closed island also excludes its interior from storage.
struct HydraulicPage {
	static constexpr uint16_t none = 0xffff;
	struct Face {
		float open = 1, offset = .5f, blocked{};
		uint16_t facet = none;
		bool peer{}; // owner belongs to the receiving chart
		uint64_t owner{};
	};
	struct Site {
		Face east{}, north{};
		V2 anchorCm{};
		float open = 1;
		uint16_t sky = 0xffff;
		uint16_t partition = none;
		uint16_t next = none;
		uint16_t windowCount{};
		uint32_t windowFirst{};
		bool edge{};
	};
	struct Quarters {
		std::array<float, 16> area{};
	};
	struct Address {
		int16_t x, y;
		bool north;
	};
	struct Window {
		double low, high;
		int side;
	};
	std::vector<Window> windows;
	std::vector<Site> cells;
	std::vector<Address> walls;
	std::vector<uint16_t> poolFirst;
	std::vector<Face> west, south;
	std::vector<Quarters> partial;
	V2 pitchCm{}, extentCm{};
	int nx{}, ny{};
	double covered{};
	bool cuts{};
	struct Scratch {
		std::vector<unsigned> edges, other;
		struct Level {
			double mid, slope;
			bool wall;
		};
		struct Strip {
			double x0, x1, y00, y01, y10, y11;
			unsigned root;
		};
		std::vector<double> breaks;
		std::vector<Level> levels;
		std::vector<Strip> strips;
		unsigned root( unsigned j ) {
			while ( strips[j].root != j ) {
				strips[j].root = strips[strips[j].root].root;
				j = strips[j].root;
			}
			return j;
		}
		void merge( unsigned i, unsigned j ) {
			i = root( i );
			j = root( j );
			if ( i != j )
				strips[std::max( i, j )].root = std::min( i, j );
		}
		static void collect( const WetBoundary* body, V2 lo, V2 hi, std::vector<unsigned>& out ) {
			out.clear();
			if ( !body )
				return;
			for ( const auto& island : body->groups ) {
				if ( simd_any( hi < island.low ) || simd_any( lo > island.high ) )
					continue;
				for ( unsigned j = island.start; j < island.end; ++j ) {
					const auto& edge = body->lines[j];
					if ( simd_any( hi < simd_min( edge.a, edge.b ) ) ||
						 simd_any( lo > simd_max( edge.a, edge.b ) ) )
						continue;
					out.push_back( j );
				}
			}
		}
		static void sorted( std::vector<double>& cuts ) {
			std::sort( cuts.begin(), cuts.end() );
			cuts.erase( std::unique( cuts.begin(), cuts.end() ), cuts.end() );
		}
		static void add( std::vector<double>& cuts, double point, double lo, double hi ) {
			if ( point > lo && point < hi )
				cuts.push_back( point );
		}
	};
	V2 corner( int x, int y ) const {
		return V2{ x == nx ? extentCm.x : x * pitchCm.x, y == ny ? extentCm.y : y * pitchCm.y };
	}
	// Integrate the union of all closed cross-sections over the four by
	// four sky samples. Edge order is affine between consecutive events:
	// endpoints, crossings and intersections with the subcell boundaries.
	// The midpoint width of each such strip therefore integrates it exactly.
	void cut( Site& site, const WetBoundary* body, V2 lo, V2 hi, Scratch& scratch ) {
		const V2 centre = .5f * ( lo + hi );
		site.anchorCm = centre;
		if ( !body )
			return;
		auto& edges = scratch.edges;
		scratch.collect( body, lo, hi, edges );
		const bool occupied = body->solid( centre );
		site.edge = !edges.empty();
		if ( edges.empty() ) {
			if ( occupied ) {
				site.open = 0;
				site.sky = 0;
			}
			return;
		}
		const double dx = double( hi.x ) - lo.x, dy = double( hi.y ) - lo.y;
		auto& xs = scratch.breaks;
		auto& ys = scratch.levels;
		xs.clear();
		for ( int j = 0; j <= 4; ++j )
			xs.push_back( lo.x + j * dx * .25 );
		for ( size_t j = 0; j < edges.size(); ++j ) {
			const auto& l = body->lines[edges[j]];
			scratch.add( xs, l.a.x, lo.x, hi.x );
			scratch.add( xs, l.b.x, lo.x, hi.x );
			const double sx = double( l.b.x ) - l.a.x, sy = double( l.b.y ) - l.a.y;
			if ( sy != 0 )
				for ( int k = 0; k <= 4; ++k ) {
					double u = ( double( lo.y ) + k * dy * .25 - l.a.y ) / sy;
					if ( u > 0 && u < 1 )
						scratch.add( xs, l.a.x + u * sx, lo.x, hi.x );
				}
			for ( size_t k = 0; k < j; ++k ) {
				const auto& o = body->lines[edges[k]];
				const double tx = double( o.b.x ) - o.a.x, ty = double( o.b.y ) - o.a.y;
				const double den = sx * ty - sy * tx;
				if ( den == 0 )
					continue;
				const double ax = double( o.a.x ) - l.a.x, ay = double( o.a.y ) - l.a.y;
				const double u = ( ax * ty - ay * tx ) / den, v = ( ax * sy - ay * sx ) / den;
				if ( u > 0 && u < 1 && v > 0 && v < 1 )
					scratch.add( xs, l.a.x + u * sx, lo.x, hi.x );
			}
		}
		scratch.sorted( xs );
		std::array<double, 16> plan{};
		// Wet connectivity is a topological property. A right-angle
		// return can conduct around a corner where a straight visibility
		// ray would meet the wall. Join strips only over positive length.
		auto& strips = scratch.strips;
		strips.clear();
		const auto passage = [&]( double x, double bottom, double top ) {
			constexpr double eps = 1.e-10;
			while ( top - bottom > eps ) {
				double end = bottom;
				for ( unsigned j : edges ) {
					const auto& b = body->lines[j];
					if ( b.a.x != x || b.b.x != x )
						continue;
					if ( std::min( b.a.y, b.b.y ) <= bottom + eps )
						end = std::max( end, double( std::max( b.a.y, b.b.y ) ) );
				}
				if ( end <= bottom )
					return true;
				bottom = end;
			}
			return false;
		};
		unsigned previous = 0;
		unsigned centrePiece = 0;
		double area = 0, best = 0;
		for ( size_t j = 1; j < xs.size(); ++j ) {
			const double x0 = xs[j - 1], x1 = xs[j], x = .5 * ( x0 + x1 ), half = .5 * ( x1 - x0 );
			const int ix = std::clamp( int( ( x - lo.x ) * 4 / dx ), 0, 3 );
			ys.clear();
			for ( int k = 0; k <= 4; ++k )
				ys.push_back( { lo.y + k * dy * .25, 0, false } );
			for ( unsigned n : edges ) {
				const auto& l = body->lines[n];
				if ( x <= std::min( l.a.x, l.b.x ) || x >= std::max( l.a.x, l.b.x ) )
					continue;
				double slope = ( double( l.b.y ) - l.a.y ) / ( double( l.b.x ) - l.a.x );
				const double y = l.a.y + ( x - l.a.x ) * slope;
				if ( y > lo.y && y < hi.y )
					ys.push_back( { y, slope, true } );
			}
			std::sort( ys.begin(), ys.end(), []( const auto& a, const auto& b ) {
				if ( a.mid != b.mid )
					return a.mid < b.mid;
				return a.wall > b.wall;
			} );
			ys.erase( std::unique( ys.begin(), ys.end(),
								   []( const auto& a, const auto& b ) { return a.mid == b.mid; } ),
					  ys.end() );
			const unsigned start = unsigned( strips.size() );
			for ( size_t k = 1; k < ys.size(); ++k ) {
				const auto& lower = ys[k - 1];
				const auto& upper = ys[k];
				const double y = .5 * ( upper.mid + lower.mid );
				V2 sample{ float( x ), float( y ) };
				if ( body->solid( sample ) )
					continue;
				const double piece = ( x1 - x0 ) * ( upper.mid - lower.mid );
				const int iy = std::clamp( int( ( y - lo.y ) * 4 / dy ), 0, 3 );
				area += piece;
				plan[iy * 4 + ix] += piece;
				const unsigned index = unsigned( strips.size() );
				if ( ( occupied && piece > best ) ||
					 ( !occupied && x0 <= centre.x && x1 >= centre.x &&
					   lower.mid + ( centre.x - x ) * lower.slope <= centre.y &&
					   upper.mid + ( centre.x - x ) * upper.slope >= centre.y ) ) {
					best = piece;
					centrePiece = index;
					if ( occupied )
						site.anchorCm = sample;
				}
				const double a = lower.mid - half * lower.slope, b = upper.mid - half * upper.slope;
				const double c = lower.mid + half * lower.slope, d = upper.mid + half * upper.slope;
				strips.push_back( { x0, x1, a, b, c, d, index } );
				if ( index > start && !lower.wall && strips[index - 1].y01 == a )
					scratch.merge( index - 1, index );
				for ( unsigned n = previous; n < start; ++n ) {
					const auto& left = strips[n];
					if ( passage( x0, std::max( a, left.y10 ), std::min( b, left.y11 ) ) )
						scratch.merge( n, index );
				}
			}
			previous = start;
		}
		if ( !strips.empty() ) {
			const unsigned chosen = scratch.root( centrePiece );
			const auto first = windows.size();
			const auto add = [&]( double a, double b, int side, double origin, double length ) {
				if ( b - a > 1.e-10 )
					windows.push_back( { std::clamp( ( a - origin ) / length, 0., 1. ),
										 std::clamp( ( b - origin ) / length, 0., 1. ), side } );
			};
			for ( unsigned n = 0; n < strips.size(); ++n )
				if ( scratch.root( n ) == chosen ) {
					const auto& q = strips[n];
					if ( q.x0 == lo.x )
						add( q.y00, q.y01, 0, lo.y, dy );
					if ( q.x1 == hi.x )
						add( q.y10, q.y11, 1, lo.y, dy );
					if ( q.y00 == lo.y && q.y10 == lo.y )
						add( q.x0, q.x1, 2, lo.x, dx );
					if ( q.y01 == hi.y && q.y11 == hi.y )
						add( q.x0, q.x1, 3, lo.x, dx );
				}
			if ( windows.size() - first >= none )
				throw std::length_error( "Hydraulic opening count" );
			site.windowFirst = uint32_t( first );
			site.windowCount = uint16_t( windows.size() - first );
		}

		site.open = float( std::clamp( area / ( dx * dy ), 0., 1. ) );
		if ( site.open >= 1.f )
			return;
		site.sky = 0;
		if ( site.open <= 0.f )
			return;
		Quarters q;
		for ( unsigned i = 0; i < 16; ++i ) {
			if ( plan[i] > 0 )
				site.sky |= uint16_t( 1u << i );
			q.area[i] = float( plan[i] / area );
		}
		if ( partial.size() >= none )
			throw std::length_error( "Hydraulic wet partition capacity" );
		site.partition = uint16_t( partial.size() );
		partial.push_back( q );
	}
	float exposed( int index, uint16_t sky ) const {
		const auto& site = cells[index];
		if ( !sky || site.open <= 0 )
			return 0;
		if ( sky == site.sky )
			return 1;
		if ( site.partition == none )
			return float( std::popcount( sky ) ) * .0625f;
		const auto& panel = partial[site.partition];
		float visible = 0;
		for ( ; sky; sky &= sky - 1 )
			visible += panel.area[std::countr_zero( sky )];
		return std::min( 1.f, visible );
	}

	struct Half {
		const WetBoundary* bank{};
		const Site& site;
		V2 a, b;
		int axis, side;
		const std::vector<Window>& slots;
		// Identify all projects onto the common face at which a segment
		// enters or leaves the open fan from this liquid representative.
		void project( std::vector<unsigned>& nearby, std::vector<double>& events ) const {
			for ( unsigned j = 0; j < site.windowCount; ++j ) {
				const auto& window = slots[site.windowFirst + j];
				if ( window.side != side )
					continue;
				Scratch::add( events, window.low, 0, 1 );
				Scratch::add( events, window.high, 0, 1 );
			}
			const V2 p = site.anchorCm;
			Scratch::collect( bank, simd_min( a, p ), simd_max( b, p ), nearby );
			const int n = axis, t = 1 - n;
			const double run = double( a[n] ) - p[n], span = double( b[t] ) - a[t];
			if ( run == 0 || span <= 0 )
				return;
			for ( unsigned i : nearby ) {
				const auto& edge = bank->lines[i];
				for ( V2 v : { edge.a, edge.b } ) {
					const double u = ( double( v[n] ) - p[n] ) / run;
					if ( u > 0 && u <= 1 )
						Scratch::add( events, ( p[t] + ( double( v[t] ) - p[t] ) / u - a[t] ) / span, 0, 1 );
				}
				const double delta = double( edge.b[n] ) - edge.a[n];
				if ( delta == 0 )
					continue;
				const double u = ( double( a[n] ) - edge.a[n] ) / delta;
				if ( u > 0 && u < 1 )
					Scratch::add( events, ( edge.a[t] + ( double( edge.b[t] ) - edge.a[t] ) * u - a[t] ) / span,
								  0, 1 );
			}
		}
		uint16_t cover( double u, const std::vector<unsigned>& nearby ) const {
			if ( !bank )
				return none;
			const V2 p = site.anchorCm;
			V2 q = a + float( u ) * ( b - a );
			if ( site.edge && site.open > 0 ) {
				for ( unsigned j = 0; j < site.windowCount; ++j ) {
					const auto& window = slots[site.windowFirst + j];
					if ( window.side == side && u >= window.low && u <= window.high && !bank->solid( q ) )
						return none;
				}
			}
			const V2 lo = simd_min( p, q ), hi = simd_max( p, q );
			for ( unsigned n : nearby ) {
				const auto& e = bank->lines[n];
				if ( simd_any( hi < simd_min( e.a, e.b ) ) || simd_any( lo > simd_max( e.a, e.b ) ) )
					continue;
				if ( WetBoundary::orient( e.a, e.b, p ) * WetBoundary::orient( e.a, e.b, q ) <= 0. &&
					 WetBoundary::orient( p, q, e.a ) * WetBoundary::orient( p, q, e.b ) <= 0. )
					return uint16_t( n );
			}
			return none;
		}
		uint16_t containing() const {
			if ( !bank )
				return none;
			const V2 p = site.anchorCm;
			for ( const auto& island : bank->groups ) {
				if ( !island.closed || simd_any( p < island.low ) || simd_any( p > island.high ) )
					continue;
				int winding = 0;
				for ( unsigned i = island.start; i < island.end; ++i ) {
					const auto& e = bank->lines[i];
					double side = WetBoundary::orient( e.a, e.b, p );
					winding += int( e.a.y <= p.y && e.b.y > p.y && side > 0. ) -
							   int( e.b.y <= p.y && e.a.y > p.y && side < 0. );
				}
				if ( winding )
					return uint16_t( island.start );
			}
			return none;
		}
	};
	Half side( const WetBoundary* bank, int x, int y, int axis, int positive ) const {
		const int dx = axis == 0, dy = axis == 1;
		const auto a = corner( x + dx * positive, y + dy * positive );
		const auto b = corner( x + dx * positive + dy, y + dy * positive + dx );
		return { bank, cells[y * nx + x], a, b, axis, 2 * axis + positive, windows };
	}
	static Face gate( Half a, Half b, Scratch& scratch ) {
		Face out;
		auto blocked = [&]( const Half& h, uint16_t face, bool peer ) {
			if ( !h.bank || face == none )
				return;
			out.facet = face;
			out.peer = peer;
			out.owner = h.bank->facets[face].owner;
		};
		auto& events = scratch.breaks;
		events = { 0., 1. };
		a.project( scratch.edges, events );
		b.project( scratch.other, events );
		if ( a.site.open == 0 || b.site.open == 0 ) {
			out.open = 0;
			out.blocked = 1;
			auto left = a.cover( .5, scratch.edges ), right = b.cover( .5, scratch.other );
			if ( left != none )
				blocked( a, left, false );
			else if ( right != none )
				blocked( b, right, true );
			else if ( a.site.open == 0 )
				blocked( a, a.containing(), false );
			else
				blocked( b, b.containing(), true );
			return out;
		}
		if ( scratch.edges.empty() && scratch.other.empty() )
			return out;
		scratch.sorted( events );
		double area = 0, widest = 0;
		for ( size_t i = 1; i < events.size(); ++i ) {
			const double u = .5 * ( events[i - 1] + events[i] ), width = events[i] - events[i - 1];
			const auto left = a.cover( u, scratch.edges );
			const auto right = b.cover( u, scratch.other );
			if ( left == none && right == none ) {
				area += width;
				continue;
			}
			if ( width > widest ) {
				if ( left != none )
					blocked( a, left, false );
				else
					blocked( b, right, true );
				out.offset = float( u );
				widest = width;
			}
		}
		out.open = float( std::clamp( area, 0., 1. ) );
		out.blocked = 1.f - out.open;
		return out;
	}
	// Identify disconnected portions once when the chart changes. A
	// preserved head difference across a closed plate is an equilibrium.
	void pools( Scratch& scratch ) {
		if ( !cuts )
			return;
		auto& seen = scratch.edges;
		auto& todo = scratch.other;
		seen.assign( cells.size(), 0u );
		for ( unsigned start = 0; start < cells.size(); ++start ) {
			if ( seen[start] || cells[start].open == 0 )
				continue;
			poolFirst.push_back( uint16_t( start ) );
			todo.assign( 1, start );
			seen[start] = 1;
			for ( size_t head = 0; head < todo.size(); ++head ) {
				const unsigned n = todo[head];
				const int x = n % nx, y = n / nx;
				const auto link = [&]( unsigned j, float opening ) {
					if ( !seen[j] && opening > 0 && cells[j].open > 0 ) {
						cells[todo.back()].next = uint16_t( j );
						todo.push_back( j );
						seen[j] = 1;
					}
				};
				if ( x > 0 )
					link( n - 1, cells[n - 1].east.open );
				if ( x + 1 < nx )
					link( n + 1, cells[n].east.open );
				if ( y > 0 )
					link( n - nx, cells[n - nx].north.open );
				if ( y + 1 < ny )
					link( n + nx, cells[n].north.open );
			}
		}
	}
	void listWalls( const WetBoundary* bank, bool inlet, bool outlet, bool bottom, bool top,
					Scratch& scratch ) {
		const auto edge = [&]( int x, int y, int d, int positive ) {
			auto half = side( bank, x, y, d, positive );
			auto face = gate( half, half, scratch );
			face.open = 0.f; // Hydraulic limit, even on the unskinned part.
			face.peer = false;
			return face;
		};
		const auto append = [&]( int x, int y, bool north, const Face& f ) {
			if ( f.owner && f.blocked > 0 ) {
				walls.push_back( { int16_t( x ), int16_t( y ), north } );
				cuts = true;
			}
		};
		if ( bank && !bottom )
			for ( int x = 0; x < nx; ++x ) {
				south.push_back( edge( x, 0, 1, 0 ) );
				append( x, -1, true, south.back() );
			}
		for ( int y = 0; y < ny; ++y ) {
			if ( bank && !inlet ) {
				west.push_back( edge( 0, y, 0, 0 ) );
				append( -1, y, false, west.back() );
			}
			for ( int x = 0; x < nx; ++x ) {
				auto& q = cells[y * nx + x];
				if ( bank && x + 1 == nx && !outlet )
					q.east = edge( x, y, 0, 1 );
				if ( bank && y + 1 == ny && !top )
					q.north = edge( x, y, 1, 1 );
				if ( q.open == 0 ) {
					if ( x + 1 < nx && cells[y * nx + x + 1].open > 0 )
						append( x, y, false, q.east );
					if ( y + 1 < ny && cells[( y + 1 ) * nx + x].open > 0 )
						append( x, y, true, q.north );
					if ( x + 1 == nx && outlet )
						append( x, y, false, q.east );
					if ( y + 1 == ny && top )
						append( x, y, true, q.north );
				} else {
					append( x, y, false, q.east );
					append( x, y, true, q.north );
				}
			}
		}
	}

	// Only occupied cut geometry pays for reconstruction. The descriptor
	// directory and segments are immutable in this chart's local frame.
	// Each donor keeps its true fluid anchor and a conservative segment
	// range covering every point that can use its interpolation weight.
	std::vector<V4> stencil;
	void reconstruction( const WetBoundary* bank ) {
		if ( !bank || bank->lines.empty() )
			return;
		const unsigned base = unsigned( cells.size() );
		stencil.assign( cells.size(), V4{} );
		for ( unsigned j = 0; j < base; ++j ) {
			const auto& site = cells[j];
			if ( site.open > 0.f )
				stencil[j] = { site.anchorCm.x, site.anchorCm.y, site.edge ? 1.f : -1.f, 0.f };
		}
		for ( const auto& e : bank->lines ) {
			const unsigned i = unsigned( stencil.size() );
			stencil.push_back( simd_make_float4( e.a, e.b ) );
			// Include the neighbouring edge rows, also for queries
			// against a different-pitch chart across an open join.
			V2 lower = simd_min( e.a, e.b ) / pitchCm;
			V2 upper = simd_max( e.a, e.b ) / pitchCm;
			int x0 = std::max( 0, int( std::floor( lower.x ) ) - 2 ),
				x1 = std::min( nx - 1, int( std::floor( upper.x ) ) + 2 );
			int y0 = std::max( 0, int( std::floor( lower.y ) ) - 2 ),
				y1 = std::min( ny - 1, int( std::floor( upper.y ) ) + 2 );
			for ( int y = y0; y <= y1; ++y )
				for ( int x = x0; x <= x1; ++x ) {
					auto& m = stencil[y * nx + x];
					if ( m.z == 0.f )
						continue;
					if ( !m.w )
						m.z = std::copysign( float( i ), m.z );
					m.w = float( i + 1u );
				}
		}
	}

	HydraulicPage( const FluidBox& box, const WetBoundary* bank, int xCount, int yCount, Scratch& scratch )
		: cells( xCount * yCount ), extentCm( box.highCm.xy - box.lowCm.xy ), nx( xCount ), ny( yCount ) {
		pitchCm = extentCm / V2{ float( nx ), float( ny ) };
		for ( int y = 0; y < ny; ++y )
			for ( int x = 0; x < nx; ++x ) {
				auto& site = cells[y * nx + x];
				cut( site, bank, corner( x, y ), corner( x + 1, y + 1 ), scratch );
				covered += double( 1 ) - site.open;
			}
		reconstruction( bank );
		for ( int y = 0; y < ny; ++y )
			for ( int x = 0; x < nx; ++x ) {
				auto& site = cells[y * nx + x];
				if ( x + 1 < nx )
					site.east = gate( side( bank, x, y, 0, 1 ), side( bank, x + 1, y, 0, 0 ), scratch );
				if ( y + 1 < ny )
					site.north = gate( side( bank, x, y, 1, 1 ), side( bank, x, y + 1, 1, 0 ), scratch );
				cuts |= site.east.open < 1 || site.north.open < 1 || site.open < 1;
			}
	}
};
} // namespace orra::physics::water
