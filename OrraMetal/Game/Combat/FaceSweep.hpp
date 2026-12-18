#pragma once
#include "Game/Combat/MaterialCrossing.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace orra::combat {
struct FaceMotion {
	V3 from[3]{}, to[3]{};
};
struct FaceHit {
	float fraction = 2.f;
	V3 source{}, target{}, normal{};
};
inline V3 combine( const V3* p, V3 b ) {
	return p[0] + b.y * ( p[1] - p[0] ) + b.z * ( p[2] - p[0] );
}
inline VertexMotion weighted( const FaceMotion& pose, V3 b ) {
	return { combine( pose.from, b ), combine( pose.to, b ) };
}

namespace face_sweep {
using D = simd_double3;
inline constexpr double eps = std::numeric_limits<double>::epsilon();

inline double magnitude( D p ) {
	return std::max( { std::abs( p.x ), std::abs( p.y ), std::abs( p.z ) } );
}
inline int major( D p ) {
	const int i = std::abs( p.x ) > std::abs( p.y ) ? 0 : 1;
	return std::abs( p[i] ) > std::abs( p.z ) ? i : 2;
}
inline double det( double a, double b, double c, double d ) {
	const double cd = c * d;
	return std::fma( a, b, -cd ) + std::fma( -c, d, cd );
}
inline D cross( D a, D b ) {
	return { det( a.y, b.z, a.z, b.y ), det( a.z, b.x, a.x, b.z ), det( a.x, b.y, a.y, b.x ) };
}

struct Path {
	D lo, hi;
	D at( double t ) const { return ( 1. - t ) * lo + t * hi; }
	D delta() const { return hi - lo; }
	D scale() const { return simd_max( simd_abs( lo ), simd_abs( hi ) ); }
	Path operator-( const Path& v ) const { return { lo - v.lo, hi - v.hi }; }
};
struct Face {
	Path v[3];
	explicit Face( const FaceMotion& f ) {
		for ( int i = 0; i < 3; ++i )
			v[i] = { __builtin_convertvector( f.from[i], D ), __builtin_convertvector( f.to[i], D ) };
	}
	Path edge( int i ) const { return v[( i + 1 ) % 3] - v[i]; }
};

inline bool boxes( const FaceMotion& a, const FaceMotion& b ) {
	V3 al = a.from[0], ah = al, bl = b.from[0], bh = bl;
	for ( int i = 0; i < 3; ++i ) {
		const auto p = a.from[i], q = a.to[i], r = b.from[i], s = b.to[i];
		for ( int k = 0; k < 3; ++k )
			if ( !std::isfinite( p[k] ) || !std::isfinite( q[k] ) || !std::isfinite( r[k] ) ||
				 !std::isfinite( s[k] ) )
				return false;
		al = simd_min( al, simd_min( p, q ) );
		ah = simd_max( ah, simd_max( p, q ) );
		bl = simd_min( bl, simd_min( r, s ) );
		bh = simd_max( bh, simd_max( r, s ) );
	}
	return simd_all( ah >= bl ) && simd_all( bh >= al );
}

// Every pairwise difference is linear. A fixed direction separating both
// ends in the same order separates the entire sweep, even for rotating faces.
inline bool clearPlane( const Face& a, const Face& b ) {
	const D n = simd_cross( a.edge( 0 ).lo, a.edge( 1 ).lo );
	const double sign = simd_dot( n, a.v[0].lo - b.v[0].lo ) > 0. ? 1. : -1.;
	const D axis = sign * n, error = simd_abs( n ) * ( 16. * eps );
	for ( auto& p : a.v )
		for ( auto& q : b.v ) {
			const Path r = p - q;
			if ( simd_dot( axis, r.lo ) <= simd_dot( error, simd_abs( r.lo ) ) ||
				 simd_dot( axis, r.hi ) <= simd_dot( error, simd_abs( r.hi ) ) )
				return false;
		}
	return true;
}

// A new entry must follow a separated open interval. Include in-plane
// axes for coplanar faces and a longitudinal axis for collinear segments.
inline bool separated( const Face& a, const Face& b, double t ) {
	D r[3][3], u[3], v[3], scale[3][3];
	for ( int i = 0; i < 3; ++i ) {
		u[i] = a.edge( i ).at( t );
		v[i] = b.edge( i ).at( t );
		for ( int j = 0; j < 3; ++j ) {
			const Path d = a.v[i] - b.v[j];
			r[i][j] = d.at( t );
			scale[i][j] = ( 1. - t ) * simd_abs( d.lo ) + t * simd_abs( d.hi );
		}
	}
	auto gap = [&]( D axis ) {
		const D error = 32. * eps * simd_abs( axis );
		const double first = simd_dot( axis, r[0][0] );
		if ( std::abs( first ) <= simd_dot( error, scale[0][0] ) )
			return false;
		if ( first < 0. )
			axis = -axis;
		for ( int i = 0; i < 3; ++i )
			for ( int j = 0; j < 3; ++j )
				if ( simd_dot( axis, r[i][j] ) <= simd_dot( error, scale[i][j] ) )
					return false;
		return true;
	};
	if ( gap( D{ 1, 0, 0 } ) || gap( D{ 0, 1, 0 } ) || gap( D{ 0, 0, 1 } ) )
		return true;
	D plane{};
	auto check = [&]( D n ) {
		if ( magnitude( n ) > magnitude( plane ) )
			plane = n;
		return gap( n );
	};
	if ( check( cross( u[0], u[1] ) ) || check( cross( v[0], v[1] ) ) )
		return true;
	for ( auto x : u )
		for ( auto y : v )
			if ( check( cross( x, y ) ) )
				return true;
	for ( int i = 0; i < 3; ++i )
		if ( gap( cross( plane, u[i] ) ) || gap( cross( plane, v[i] ) ) || gap( u[i] ) || gap( v[i] ) )
			return true;
	// Both faces can collapse onto different parallel lines.
	for ( int i = 0; i < 3; ++i )
		for ( auto edge : { u[i], v[i] } )
			if ( gap( cross( edge, cross( r[0][0], edge ) ) ) )
				return true;
	return false;
}

// Stable root formula including linear polynomials and repeated roots.
inline int quadratic( double a, double b, double c, double* roots ) {
	if ( a == 0. ) {
		if ( b == 0. )
			return 0;
		roots[0] = -c / b;
		return 1;
	}
	const double disc = det( b, b, 4. * a, c );
	if ( disc < 0. )
		return 0;
	if ( disc == 0. ) {
		roots[0] = -.5 * b / a;
		return 1;
	}
	const double q = -.5 * ( b + std::copysign( std::sqrt( disc ), b ) );
	roots[0] = q / a;
	roots[1] = c / q;
	if ( roots[1] < roots[0] )
		std::swap( roots[0], roots[1] );
	return 2;
}

enum class Kind : uint8_t { VertexFace, EdgeEdge, VertexEdge, VertexVertex };
struct Feature {
	Kind kind;
	int8_t i, j;
	bool reverse;
};
struct Event {
	double time, x, y;
	Feature f;
};

// At contact p = x u + y v. For two edges u runs backwards on the
// first edge. For a point against a face both columns start at corner 0.
struct Columns {
	Path p, u, v;
};
struct Sweep {
	const Face& a;
	const Face& b;
	double end;
	bool collinear = false, coplanar = false;
	// At most three monotone brackets and three breakpoints per cubic,
	// two roots per projected point-edge equation and one per point pair.
	Event entries[15 * 6 + 18 * 2 + 9];
	int count = 0;

	Columns columns( Feature f ) const {
		const Face& first = f.reverse ? b : a;
		const Face& second = f.reverse ? a : b;
		const auto p = first.v[f.i] - second.v[f.j];
		switch ( f.kind ) {
			case Kind::VertexFace:
				return { p, second.edge( 0 ), second.v[2] - second.v[0] };
			case Kind::EdgeEdge:
				return { p, first.v[f.i] - first.v[( f.i + 1 ) % 3], second.edge( f.j ) };
			case Kind::VertexEdge:
				return { p, second.edge( f.j ), {} };
			case Kind::VertexVertex:
				return { p, {}, {} };
		}
	}

	void offer( Feature f, const Columns& c, double t ) {
		if ( !( t > 0. && t <= end ) )
			return;
		const D p = c.p.at( t ), u = c.u.at( t ), v = c.v.at( t );
		double x = 0., y = 0.;
		if ( f.kind == Kind::VertexEdge ) {
			const int k = major( u );
			if ( u[k] == 0. ) {
				collinear = true;
				return;
			}
			x = p[k] / u[k];
		} else if ( f.kind != Kind::VertexVertex ) {
			const D n = cross( u, v );
			const int k = major( n );
			if ( std::abs( n[k] ) <= 64. * eps * magnitude( c.u.scale() ) * magnitude( c.v.scale() ) )
				coplanar = true;
			if ( n[k] == 0. )
				return;
			x = cross( p, v )[k] / n[k];
			y = cross( u, p )[k] / n[k];
		}
		x = std::clamp( x, 0., 1. );
		y = std::clamp( y, 0., f.kind == Kind::VertexFace ? 1. - x : 1. );
		// Test the constrained solution in all three coordinates. The bound
		// scales separately with each component of the relative chords.
		const D residual = p - x * u - y * v;
		const D bound = ( c.p.scale() + x * c.u.scale() + y * c.v.scale() ) * ( 128. * eps );
		if ( !simd_all( simd_abs( residual ) <= bound ) )
			return;
		int index = count++;
		while ( index > 0 && t < entries[index - 1].time ) {
			entries[index] = entries[index - 1];
			--index;
		}
		entries[index] = { t, x, y, f };
	}

	Sweep( const Face& source, const Face& target, double limit ) : a( source ), b( target ), end( limit ) {}

	void surface( Feature f ) {
		const Columns c = columns( f );
		const D du = c.u.delta(), dv = c.v.delta(), dp = c.p.delta();
		const D q0 = simd_cross( c.u.lo, c.v.lo ), q2 = simd_cross( du, dv );
		const D q1 = simd_cross( du, c.v.lo ) + simd_cross( c.u.lo, dv );
		const double d0 = simd_dot( q0, c.p.lo );
		const double d1 = simd_dot( q0, dp ) + simd_dot( q1, c.p.lo );
		const double d2 = simd_dot( q1, dp ) + simd_dot( q2, c.p.lo );
		const double d3 = simd_dot( q2, dp );
		const double noise =
			512. * eps * magnitude( c.u.scale() ) * magnitude( c.v.scale() ) * magnitude( c.p.scale() );
		// Same strict sign on all four Bernstein controls over [0,end]
		// excludes a zero. Preserve uncertain signs for the root solver.
		if ( std::abs( d0 ) > noise ) {
			const double b1 = d0 + end * d1 / 3.;
			const double b2 = d0 + end * ( 2. * d1 + end * d2 ) / 3.;
			const double b3 = d0 + end * ( d1 + end * ( d2 + end * d3 ) );
			if ( ( d0 > 0. && std::min( { b1, b2, b3 } ) > noise ) ||
				 ( d0 < 0. && std::max( { b1, b2, b3 } ) < -noise ) )
				return;
		}
		if ( std::max( { std::abs( d0 ), std::abs( d1 ), std::abs( d2 ), std::abs( d3 ) } ) <= noise )
			coplanar = true;

		double roots[2];
		if ( d3 == 0. ) {
			const int n = quadratic( d2, d1, d0, roots );
			for ( int k = 0; k < n; ++k )
				offer( f, c, roots[k] );
			return;
		}
		// Split the cubic at both stationary points. Reconstruct the
		// determinant directly on the moving chords inside each bracket.
		const int n = quadratic( 3. * d3, 2. * d2, d1, roots );
		auto volume = [&]( double t ) { return simd_dot( cross( c.u.at( t ), c.v.at( t ) ), c.p.at( t ) ); };
		double left = 0., fl = volume( 0. );
		for ( int k = 0; k <= n; ++k ) {
			const double right = k < n ? roots[k] : end;
			if ( !( right > left && right <= end ) )
				continue;
			const double fr = volume( right );
			if ( std::abs( fr ) <= noise )
				offer( f, c, right );
			if ( fl != 0. && fr != 0. && ( fl < 0. ) != ( fr < 0. ) ) {
				double low = left, high = right;
				// 149 binary places cover a float subnormal. Continue to
				// double resolution for the barycentric reconstruction.
				for ( int iteration = 0; iteration < 204; ++iteration ) {
					const double t = .5 * ( low + high );
					if ( t == low || t == high )
						break;
					const double value = volume( t );
					if ( value == 0. ) {
						low = high = t;
						break;
					}
					if ( ( value < 0. ) == ( fl < 0. ) )
						low = t;
					else
						high = t;
				}
				offer( f, c, .5 * ( low + high ) );
			}
			left = right;
			fl = fr;
		}
	}

	void boundary( Feature f ) {
		const Columns c = columns( f );
		const D a0 = cross( c.u.lo, c.p.lo ), a2 = cross( c.u.delta(), c.p.delta() );
		const D a1 = cross( c.u.lo, c.p.delta() ) + cross( c.u.delta(), c.p.lo );
		const D size = simd_max( simd_abs( a0 ), simd_max( simd_abs( a1 ), simd_abs( a2 ) ) );
		const int k = major( size );
		if ( size[k] <= 64. * eps * magnitude( c.u.scale() ) * magnitude( c.p.scale() ) )
			collinear = true;
		double roots[2];
		const int n = quadratic( a2[k], a1[k], a0[k], roots );
		for ( int i = 0; i < n; ++i )
			offer( f, c, roots[i] );
	}

	FaceHit hit( const Event& e, const auto& accept ) const {
		const auto f = e.f;
		const Columns c = columns( f );
		V3 s{}, t{};
		if ( f.kind == Kind::EdgeEdge ) {
			s[f.i] = float( 1. - e.x );
			s[( f.i + 1 ) % 3] = float( e.x );
			t[f.j] = float( 1. - e.y );
			t[( f.j + 1 ) % 3] = float( e.y );
		} else {
			s[f.i] = 1.f;
			t = { float( 1. - e.x - e.y ), float( e.x ), float( e.y ) };
			if ( f.kind != Kind::VertexFace ) {
				t = {};
				t[f.j] = float( 1. - e.x );
				t[( f.j + 1 ) % 3] = float( e.x );
			}
		}
		const D u = c.u.at( e.time );
		D speed = c.p.delta() - e.x * c.u.delta() - e.y * c.v.delta();
		if ( f.reverse ) {
			std::swap( s, t );
			speed = -speed;
		}
		D n = cross( u, c.v.at( e.time ) );
		if ( f.kind == Kind::VertexEdge )
			n = cross( u, cross( speed, u ) );
		if ( magnitude( n ) == 0. )
			n = speed;
		if ( magnitude( n ) == 0. )
			return {};
		n /= magnitude( n );
		const double approach = simd_dot( speed, n );
		if ( approach < 0. )
			n = -n;
		const FaceHit h{ float( e.time ), s, t, __builtin_convertvector( simd_normalize( n ), V3 ) };
		return accept( h, std::abs( approach ) ) ? h : FaceHit{};
	}

	FaceHit search( const auto& accept ) {
		for ( int8_t i = 0; i < 3; ++i ) {
			surface( { Kind::VertexFace, i, 0, false } );
			surface( { Kind::VertexFace, i, 0, true } );
			for ( int8_t j = 0; j < 3; ++j )
				surface( { Kind::EdgeEdge, i, j, false } );
		}
		if ( coplanar )
			for ( int8_t i = 0; i < 3; ++i )
				for ( int8_t j = 0; j < 3; ++j ) {
					boundary( { Kind::VertexEdge, i, j, false } );
					boundary( { Kind::VertexEdge, i, j, true } );
				}
		if ( collinear )
			for ( int8_t i = 0; i < 3; ++i )
				for ( int8_t j = 0; j < 3; ++j ) {
					const Feature f{ Kind::VertexVertex, i, j, false };
					const Columns c = columns( f );
					const D dp = c.p.delta();
					const int k = major( dp );
					if ( dp[k] != 0. )
						offer( f, c, -c.p.lo[k] / dp[k] );
				}

		// Preserve feature order on ties. A tangent can precede a closing
		// event, so apply the caller's policy before retiring this pair.
		double prior = 0.;
		for ( int i = 0; i < count; ++i ) {
			const Event& e = entries[i];
			if ( e.time <= prior || !( float( e.time ) > 0.f ) )
				continue;
			const double probe = .5 * ( prior + e.time );
			prior = e.time;
			if ( separated( a, b, probe ) )
				for ( int j = i; j < count && entries[j].time == prior; ++j ) {
					const auto h = hit( entries[j], accept );
					if ( h.fraction <= 1.f )
						return h;
				}
		}
		return {};
	}
};
inline FaceHit entry( const FaceMotion& source, const FaceMotion& target, float through, const auto& accept ) {
	if ( !( through > 0.f ) || !std::isfinite( through ) || !boxes( source, target ) )
		return {};
	const Face a( source ), b( target );
	if ( clearPlane( a, b ) || clearPlane( b, a ) )
		return {};
	return Sweep( a, b, std::min( 1.f, through ) ).search( accept );
}

// A winning double root may round down. Leave the rest of its float
// bucket searchable for stable corner ordering, within the outer limit.
inline float tiedThrough( float winner, float limit ) {
	return std::min( limit, std::nextafter( winner, 1.f ) );
}
} // namespace face_sweep

inline FaceHit faceEntry( const FaceMotion& source, const FaceMotion& target, float through = 1.f ) {
	return face_sweep::entry( source, target, through, []( const FaceHit&, double ) { return true; } );
}
inline FaceHit closingFaceEntry( const FaceMotion& source, const FaceMotion& target, float through = 1.f ) {
	return face_sweep::entry( source, target, through, [&]( const FaceHit& h, double approach ) {
		// Reject an exact tangent before normal quantization. Check the
		// same float material motion that will be delivered downstream.
		const auto u = weighted( source, h.source ), v = weighted( target, h.target );
		return approach > 0. && simd_dot( h.normal, ( u.to - u.from ) - ( v.to - v.from ) ) > 0.f;
	} );
}
} // namespace orra::combat
