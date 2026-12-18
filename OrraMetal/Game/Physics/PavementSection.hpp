#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

namespace orra::physics::pavement {
// Geometry uses centimetres from the surveyed tile. Only Z carries a
// datum. Hydraulic heads and volume per projected area use metres.
struct Point {
	double x{}, y{}, z{};
};
struct Filled {
	double meanM{}, fraction{};
};
struct Surface {
	double levelM{}, coverage{};
};
struct Facet {
	double areaCm2{}, lowM{}, middleM{}, highM{};
	double meanM() const { return ( lowM + middleM + highM ) / 3.; }
	// On a linear triangle the flooded corner is similar to the whole.
	// Its area grows quadratically and the volume cubically. For the
	// upper interval subtract the dry corner from the signed prism.
	Filled at( double h, bool upper = true ) const {
		// The first ordinate is exactly zero even for a negative,
		// perfectly horizontal bed. Subtract each datum before taking
		// the mean. Rounding the mean first can invent a finite volume
		// at the very first knot and leave a smaller film unbracketed.
		if ( h <= lowM )
			return { 0., upper && h == highM ? 1. : 0. };
		if ( h >= highM )
			return { ( ( h - lowM ) + ( h - middleM ) + ( h - highM ) ) / 3., 1. };
		const double range = highM - lowM;
		if ( h < middleM ) {
			const double d = h - lowM, f = d * d / ( range * ( middleM - lowM ) );
			return { d * f / 3., f };
		}
		const double d = highM - h;
		const double f = ( h - lowM ) / range + d / range * ( ( h - middleM ) / ( highM - middleM ) );
		return { std::max( 0., ( ( h - lowM ) + ( h - middleM ) - d * f ) / 3. ), std::min( 1., f ) };
	}
};
struct Profile {
	// The capacity is cubic between consecutive vertex heights. Preserve
	// both one-sided slopes at a terrace, including a perfectly flat bed.
	struct Knot {
		float z, v, before, after;
	};
	uint32_t first{}, size{};
	static Filled section( const Knot& a, const Knot& b, double t ) {
		const double dz = double( b.z ) - a.z;
		const double dv = double( b.v ) - a.v;
		const double i = a.after * dz, j = b.before * dz;
		const double c = 3. * dv - 2. * i - j, d = i + j - 2. * dv;
		return { a.v + t * ( i + t * ( c + t * d ) ),
				 std::clamp( ( i + t * ( 2. * c + 3. * d * t ) ) / dz, 0., 1. ) };
	}
	struct Store {
		std::vector<Knot> knots;
		std::span<const Knot> operator[]( Profile p ) const { return { knots.data() + p.first, p.size }; }
	};
	Filled at( const Store& store, double h ) const {
		auto a = store[*this];
		if ( h < a.front().z )
			return {};
		if ( h >= a.back().z )
			return { a.back().v + ( h - a.back().z ), 1 };
		const auto b =
			std::upper_bound( a.begin(), a.end(), h, []( double z, const Knot& k ) { return z < k.z; } );
		const auto& l = b[-1];
		return section( l, *b, ( h - l.z ) / ( double( b->z ) - l.z ) );
	}
	Surface surface( const Store& store, double depth ) const {
		const auto a = store[*this];
		if ( a.empty() || a.front().v != 0 || !std::isfinite( depth ) )
			throw std::domain_error( "Unbracketed hydraulic storage" );
		if ( !( depth > 0 ) )
			return { a.front().z, 0 };
		if ( depth >= a.back().v )
			return { a.back().z + ( depth - a.back().v ), 1. };
		const auto b =
			std::upper_bound( a.begin(), a.end(), depth, []( double v, const Knot& k ) { return v < k.v; } );
		if ( b == a.begin() || b == a.end() )
			throw std::domain_error( "No interval for paving volume" );
		const auto& l = b[-1];
		const double dz = double( b->z ) - l.z;
		double lo = 0, hi = 1;
		double t = ( depth - l.v ) / ( double( b->v ) - l.v );
		// Convex volume curve. A dry pointed corner needs the cubic scale.
		if ( l.after <= 0 )
			t = std::cbrt( t );
		for ( int i = 0; i < 22; ++i ) {
			const auto s = section( l, *b, t );
			const double residual = s.meanM - depth;
			if ( std::abs( residual ) <= 1.e-12 + depth * 1.e-8 || hi - lo < 1.e-8 )
				return { l.z + t * dz, s.fraction };
			if ( residual < 0 )
				lo = t;
			else
				hi = t;
			const double next = s.fraction > 0 ? t - residual / ( s.fraction * dz ) : lo;
			t = ( next > lo && next < hi ) ? next : ( lo + hi ) * .5;
		}
		return { l.z + t * dz, section( l, *b, t ).fraction };
	}
	// Vertical work to bring a finite slice up to the original surface.
	// The integral of (V(z) - V(low)) dz is its first moment of depth,
	// per plan area. On each interval V is cubic in elevation, including
	// along a clipped joint. Simpson integration is exact on that piece.
	double liftMomentM2( const Store& store, double fillM, double sliceM ) const {
		if ( !( sliceM >= 0. ) || !( fillM >= sliceM ) || !std::isfinite( fillM ) )
			throw std::domain_error( "Invalid volume lifted from a surface" );
		if ( !( sliceM > 0. ) )
			return 0.;
		const auto curve = store[*this];
		if ( curve.empty() )
			throw std::domain_error( "Missing lift profile" );
		const double left = fillM - sliceM;
		if ( left >= curve.back().v )
			return .5 * sliceM * sliceM;
		const double high = surface( store, fillM ).levelM;
		double low = surface( store, left ).levelM;
		auto i = std::upper_bound( curve.begin(), curve.end(), low,
								   []( double z, const Knot& k ) { return z < k.z; } );
		double sum = 0.;
		while ( low < high ) {
			const double next = i == curve.end() ? high : std::min( high, double( i->z ) );
			const double mid = low + .5 * ( next - low );
			auto volume = [&]( double z ) { return std::clamp( at( store, z ).meanM - left, 0., sliceM ); };
			sum += ( next - low ) * ( volume( low ) + 4. * volume( mid ) + volume( next ) ) / 6.;
			if ( i != curve.end() )
				++i;
			low = next;
		}
		return sum;
	}
};
struct Cut {
	std::vector<Facet> pieces;
	double areaCm2{};
	void reset() {
		pieces.clear();
		areaCm2 = 0;
	}
	void insert( Point a, Point b, Point c ) {
		const double area = ( ( b.x - a.x ) * ( c.y - a.y ) - ( b.y - a.y ) * ( c.x - a.x ) ) * .5;
		if ( area < -1.e-9 )
			throw std::domain_error( "Reversed paving facet" );
		if ( area <= 1.e-11 )
			return;
		std::array<double, 3> z{ .01 * a.z, .01 * b.z, .01 * c.z };
		std::sort( z.begin(), z.end() );
		pieces.push_back( { area, z[0], z[1], z[2] } );
		areaCm2 += area;
	}
	Filled at( double h, bool upper = true ) const {
		double v = 0, f = 0;
		for ( const auto& piece : pieces ) {
			auto q = piece.at( h, upper );
			v += piece.areaCm2 * q.meanM;
			f += piece.areaCm2 * q.fraction;
		}
		return { v / areaCm2, f / areaCm2 };
	}
	Profile compile( Profile::Store& store, double targetCm2, std::vector<double>& heights ) const {
		if ( !( targetCm2 > 0 && std::abs( areaCm2 - targetCm2 ) <= targetCm2 * 1.e-5 ) )
			throw std::domain_error( "Gap or overlap in surveyed paving" );
		heights.clear();
		for ( const auto& p : pieces ) {
			heights.push_back( p.lowM );
			heights.push_back( p.middleM );
			heights.push_back( p.highM );
		}
		std::sort( heights.begin(), heights.end() );
		auto& k = store.knots;
		Profile p{ uint32_t( k.size() ), 0 };
		for ( double h : heights ) {
			if ( k.size() != p.first && k.back().z == float( h ) )
				continue;
			// A terrace is the only triangle whose wetted area jumps at
			// one height. Integrate both limits in the same visit. Keep
			// the sums in their original order even for very small cuts.
			double volume = 0., before = 0., after = 0.;
			for ( const auto& piece : pieces ) {
				if ( h < piece.lowM )
					continue;
				const auto column = piece.at( h );
				const double area = piece.areaCm2 * column.fraction;
				volume += piece.areaCm2 * column.meanM;
				if ( h > piece.lowM )
					before += area;
				after += area;
			}
			k.push_back( { float( h ), float( volume / areaCm2 ), float( before / areaCm2 ),
						   float( after / areaCm2 ) } );
		}
		p.size = uint32_t( k.size() ) - p.first;
		return p;
	}
};
// The two banks own their surveyed profiles independently. Trace the
// higher of the two interpolants over every overlapping run, including
// intersections inside a segment. A curb cannot borrow a lower crest.
struct Span {
	double low, high, start, end;
	double level( double u ) const { return start + ( end - start ) * ( ( u - low ) / ( high - low ) ); }
};
struct Gate {
	struct Segment {
		float part, lowM, highM;
	};
	struct Store {
		std::vector<Segment> lines;
	};
	struct Passage {
		double fraction{}, meanM{}, cubeM3{}, squareM2{};
	};
	uint32_t first{}, size{};
	float bottomM{};
	Passage at( const Store& store, double h ) const {
		Passage p{};
		if ( h <= bottomM )
			return p;
		for ( uint32_t i = first; i < first + size; i++ ) {
			const auto& e = store.lines[i];
			if ( h <= e.lowM )
				continue;
			const double left = h - e.lowM, right = std::max( 0., h - e.highM );
			const double width = h >= e.highM ? e.part : e.part * left / ( double( e.highM ) - e.lowM );
			p.fraction += width;
			p.meanM += width * .5 * ( left + right );
			p.squareM2 += width * ( left * left + right * right + left * right ) / 3.;
			p.cubeM3 += width * .25 * ( left + right ) * ( left * left + right * right );
		}
		return p;
	}
	static Gate stitch( Store& store, std::span<const Span> a, std::span<const Span> b, double width ) {
		Gate p{ uint32_t( store.lines.size() ), 0, std::numeric_limits<float>::max() };
		auto put = [&]( double l, double h, double z, double w ) {
			if ( h - l < 1.e-10 )
				return;
			const float lo = float( .01 * std::min( z, w ) );
			store.lines.push_back( { float( ( h - l ) / width ), lo, float( .01 * std::max( z, w ) ) } );
			p.bottomM = std::min( p.bottomM, lo );
			p.size++;
		};
		size_t i = 0, j = 0;
		double seen = 0;
		while ( i < a.size() && j < b.size() ) {
			const auto& l = a[i];
			const auto& r = b[j];
			const double lo = std::max( l.low, r.low ), hi = std::min( l.high, r.high );
			if ( hi > lo ) {
				const double ll = l.level( lo ), lh = l.level( hi ), rl = r.level( lo ), rh = r.level( hi );
				const double u = ll - rl, v = lh - rh;
				if ( ( u < 0 && v > 0 ) || ( u > 0 && v < 0 ) ) {
					const double mid = lo + ( hi - lo ) * ( u / ( u - v ) ), crest = l.level( mid );
					put( lo, mid, std::max( ll, rl ), crest );
					put( mid, hi, crest, std::max( lh, rh ) );
				} else
					put( lo, hi, std::max( ll, rl ), std::max( lh, rh ) );
				seen += hi - lo;
			}
			if ( l.high <= r.high )
				++i;
			if ( r.high <= l.high )
				++j;
		}
		if ( !( width > 0 && p.size > 0 && std::abs( seen - width ) <= 1.e-5 * width ) )
			throw std::domain_error( "Unmatched paving face" );
		return p;
	}
};
struct Polygon {
	Point v[10];
	int n{};
	void add( Point a ) {
		if ( n >= 10 )
			throw std::logic_error( "Too many clipped triangle corners" );
		v[n++] = a;
	}
	template <bool Y, bool low> void clip( const Polygon& src, double edge ) {
		n = 0;
		if ( !src.n )
			return;
		Point a = src.v[src.n - 1];
		const auto d = [&]( Point p ) { return ( Y ? p.y : p.x ) - edge; };
		double da = d( a );
		for ( int i = 0; i < src.n; ++i ) {
			const Point b = src.v[i];
			const double db = d( b );
			if ( ( da < 0 && db > 0 ) || ( db < 0 && da > 0 ) ) {
				const double t = da / ( da - db );
				add( { Y ? a.x + ( b.x - a.x ) * t : edge, Y ? edge : a.y + ( b.y - a.y ) * t,
					   a.z + ( b.z - a.z ) * t } );
			}
			if ( low ? db >= 0 : db <= 0 )
				add( b );
			a = b;
			da = db;
		}
	}
};
struct Patch {
	enum { West, East, South, North };
	Cut bed;
	std::array<std::vector<Span>, 4> edge;
	void reset() {
		bed.reset();
		for ( auto& x : edge )
			x.clear();
	}
	void take( const Polygon& q, double x, double y, double right, double top ) {
		if ( q.n < 3 )
			return;
		const auto n = bed.pieces.size();
		for ( int i = 2; i < q.n; i++ )
			bed.insert( q.v[0], q.v[i - 1], q.v[i] );
		if ( bed.pieces.size() == n )
			return;
		for ( int k = 0; k < q.n; k++ ) {
			const auto& a = q.v[k];
			const auto& b = q.v[( k + 1 ) % q.n];
			auto emit = [&]( int side, double l, double h ) {
				if ( h - l > 1.e-10 )
					edge[side].push_back( { l, h, a.z, b.z } );
				else if ( l - h > 1.e-10 )
					edge[side].push_back( { h, l, b.z, a.z } );
			};
			if ( a.x == b.x ) {
				if ( a.x == x )
					emit( West, a.y - y, b.y - y );
				if ( a.x == right )
					emit( East, a.y - y, b.y - y );
			}
			if ( a.y == b.y ) {
				if ( a.y == y )
					emit( South, a.x - x, b.x - x );
				if ( a.y == top )
					emit( North, a.x - x, b.x - x );
			}
		}
	}
	void seal( double dx ) {
		for ( auto& e : edge ) {
			std::sort( e.begin(), e.end(), []( const auto& a, const auto& b ) { return a.low < b.low; } );
			double last = 0;
			for ( const auto& s : e ) {
				if ( std::abs( s.low - last ) > 1.e-5 * dx )
					throw std::domain_error( "Unpaired paving edge interval" );
				last = s.high;
			}
			if ( std::abs( last - dx ) > 1.e-5 * dx )
				throw std::domain_error( "Incomplete paving edge" );
		}
	}
};
struct Grid {
	static constexpr double spanCm = 50;
	int n;
	double pitch;
	std::vector<Patch> part;
	static int checked( int side ) {
		if ( !( side >= 1 && side <= 128 ) )
			throw std::domain_error( "Invalid paving subdivision" );
		return side;
	}
	explicit Grid( int side ) : n( checked( side ) ), pitch( spanCm / n ), part( n * n ) {}
	void reset() {
		for ( auto& p : part )
			p.reset();
	}
	Patch& operator()( int x, int y ) { return part[x + y * n]; }
	void emit( V3 a, V3 b, V3 c ) {
		raster( a, b, c, []( int, const Polygon&, double ) {} );
	}
	// A material registration receives exactly the same projected footprint
	// as the storage integral, including partially clipped parent triangles.
	template <class Visit> void raster( V3 a, V3 b, V3 c, Visit&& visit ) {
		const auto point = []( V3 p ) -> Point {
			if ( !( p.x >= 0 && p.y >= 0 && p.x <= spanCm && p.y <= spanCm && std::abs( p.z ) <= 500 ) )
				throw std::domain_error( "Paving facet outside the surveyed block" );
			return { p.x, p.y, p.z };
		};
		const Polygon t{ { point( a ), point( b ), point( c ) }, 3 };
		const V3 lo = simd_min( a, simd_min( b, c ) ), hi = simd_max( a, simd_max( b, c ) );
		// Name an edge by its lattice coordinate on both sides. Adding one
		// rounded pitch to the last origin can miss a boundary even on a
		// flat slab (e.g. 50/6 cm). The clipped ordinate is authoritative.
		auto index = [this]( double x ) { return x * n / spanCm; };
		auto line = [this]( int k ) { return spanCm * k / n; };
		const int x0 = int( index( lo.x ) ), x1 = int( std::ceil( index( hi.x ) ) );
		const int y0 = int( index( lo.y ) ), y1 = int( std::ceil( index( hi.y ) ) );
		Polygon p, q, r;
		for ( int y = y0; y < y1; ++y ) {
			const double bottom = line( y ), top = line( y + 1 );
			p.clip<true, true>( t, bottom );
			r.clip<true, false>( p, top );
			for ( int x = x0; x < x1; ++x ) {
				const double left = line( x ), right = line( x + 1 );
				p.clip<false, true>( r, left );
				q.clip<false, false>( p, right );
				auto& part = ( *this )( x, y );
				const double prior = part.bed.areaCm2;
				part.take( q, left, bottom, right, top );
				if ( part.bed.areaCm2 > prior )
					visit( x + n * y, q, part.bed.areaCm2 - prior );
			}
		}
	}
	void seal() {
		for ( auto& p : part )
			p.seal( pitch );
	}
};
} // namespace orra::physics::pavement
