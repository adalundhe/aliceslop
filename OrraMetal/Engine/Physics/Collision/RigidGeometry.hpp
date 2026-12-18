#pragma once
#include "Engine/Physics/Rigid/Types.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <limits>
#include <stdexcept>

namespace engine::physics::collision {
using engine::core::SimulationHz;
using engine::core::SimulationTick;
using engine::core::V3;
using engine::core::V4;
using Axes = simd_float3x3;
inline constexpr float skinCm = .012f;
inline constexpr float toleranceCm = .0005f;

inline bool bounded( V3 v, float limit ) {
	return simd_length_squared( v ) <= limit * limit;
}
inline void validate( const rigid::Shape& shape ) {
	if ( !( simd_reduce_min( shape.halfCm ) >= .005f && bounded( shape.halfCm, 2.e5f ) ) ||
		 !( shape.kind == rigid::Geometry::Box ||
			( shape.kind == rigid::Geometry::Sphere && simd_all( shape.halfCm == shape.halfCm.x ) ) ) )
		throw std::invalid_argument( "Invalid rigid shape" );
}
template <class T> inline void check( const T& o ) {
	validate( o.shape );
	if constexpr ( requires { o.pivotArmCm; } )
		if ( !bounded( o.pivotArmCm, 1.e5f ) ||
			 ( simd_any( o.pivotArmCm != V3{} ) && o.shape.kind != rigid::Geometry::Box ) )
			throw std::invalid_argument( "Invalid prescribed pivot" );
	if constexpr ( requires { o.halfSpineCm; } )
		if ( !( o.halfSpineCm >= 0.f && o.halfSpineCm <= 1.e5f ) ||
			 ( o.halfSpineCm && o.shape.kind != rigid::Geometry::Sphere ) )
			throw std::invalid_argument( "Invalid rounded support" );
	if ( !o.id || !bounded( o.positionCm, 1.e7f ) || !bounded( o.velocityMps, 1.e4f ) ||
		 !bounded( o.angularRadS, 1.e4f ) ||
		 !( std::abs( simd_length_squared( o.rotation ) - 1.f ) < .0002f ) ||
		 !( o.friction >= 0 && o.friction <= 4 && o.restitution >= 0 && o.restitution <= 1 ) ||
		 o.material >= rigid::Material::Count )
		throw std::invalid_argument( "Invalid rigid object" );
}

// Convert solved endpoints to a single swept proxy. The relative
// orientation premultiplies the start pose, so its logarithm is a
// world-space rotation vector. Endpoint rates disambiguate whole turns
// when their mean implies more than half a revolution in the interval.
inline rigid::Body motionBetween( const rigid::Body& start, const rigid::Body& end ) {
	check( start );
	check( end );
	if ( start.id != end.id || start.shape.kind != end.shape.kind ||
		 simd_any( start.shape.halfCm != end.shape.halfCm ) )
		throw std::invalid_argument( "Rigid motion changed identity or shape" );
	rigid::Body result = start;
	result.velocityMps = ( end.positionCm - start.positionCm ) * ( .01f * SimulationHz );
	const auto q0 = simd_quaternion( start.rotation );
	const auto q1 = simd_quaternion( end.rotation );
	V4 relative = simd_normalize( simd_mul( q1, simd_conjugate( q0 ) ).vector );
	if ( relative.w < 0.f )
		relative = -relative;
	const V3 estimate = ( .5f * SimulationTick ) * ( start.angularRadS + end.angularRadS );
	constexpr float pi = std::numbers::pi_v<float>, turn = 2.f * pi;
	const float sine = simd_length( relative.xyz );
	V3 radians{};
	if ( sine < 1.e-6f ) {
		if ( !simd_all( start.rotation == end.rotation ) && !simd_all( start.rotation == -end.rotation ) )
			radians = 2.f * relative.xyz;
		const float angle = simd_length( estimate );
		if ( angle > pi )
			radians += estimate * ( roundf( angle / turn ) * turn / angle );
	} else {
		const V3 axis = relative.xyz / sine;
		float angle = 2.f * atan2f( sine, relative.w );
		const float projected = simd_dot( estimate, axis );
		if ( std::abs( projected ) > pi )
			angle += turn * roundf( ( projected - angle ) / turn );
		else if ( std::abs( relative.w ) < 1.e-6f && projected < 0.f )
			// Rounding the cosine of a half turn can flip the recovered
			// axis. Pick its equivalent winding from the angular rates.
			angle -= turn;
		else if ( relative.w == 0.f && projected == 0.f ) {
			// Without a velocity hint an exact half turn is ambiguous.
			// Canonicalize the sign so q and -q select the same sweep.
			V3 v = simd_abs( axis );
			const int k = v.x >= v.y && v.x >= v.z ? 0 : v.y >= v.z ? 1 : 2;
			if ( axis[k] < 0.f )
				angle = -pi;
		}
		radians = angle * axis;
	}
	result.angularRadS = SimulationHz * radians;
	check( result );
	return result;
}

inline V4 rotate( V4 q, V3 radians ) {
	const float square = simd_length_squared( radians );
	if ( square == 0.f )
		return q;
	const float angle = sqrtf( square );
	const auto delta =
		square < .0001f
			? simd_quaternion( simd_make_float4( radians * ( .5f - square / 48.f ), 1.f - square / 8.f ) )
			: simd_quaternion( angle, radians / angle );
	return simd_normalize( simd_mul( delta, simd_quaternion( q ) ).vector );
}

struct Frame {
	V3 centre, half;
	Axes axes;
	bool sphere;
	float halfSpineCm{};
	V3 axis( int n ) const { return axes.columns[n]; }
	V3 local( V3 p ) const { return simd_mul( p, axes ); }
	V3 extent() const {
		if ( halfSpineCm )
			return half.x + halfSpineCm * simd_abs( axis( 2 ) );
		if ( sphere )
			return half;
		return half.x * simd_abs( axis( 0 ) ) + half.y * simd_abs( axis( 1 ) ) + half.z * simd_abs( axis( 2 ) );
	}
	float radius( V3 axis ) const {
		if ( halfSpineCm )
			return half.x + halfSpineCm * std::abs( simd_dot( this->axis( 2 ), axis ) );
		return simd_dot( simd_abs( local( axis ) ), half );
	}
};
inline Frame frame( V3 centre, rigid::Shape shape, V4 orientation, float halfSpineCm = 0.f ) {
	if ( halfSpineCm )
		return { centre,
				 { shape.halfCm.x, shape.halfCm.x, shape.halfCm.x + halfSpineCm },
				 simd_matrix3x3( simd_quaternion( orientation ) ),
				 false,
				 halfSpineCm };
	const bool sphere = shape.kind == rigid::Geometry::Sphere;
	return { centre, shape.halfCm,
			 sphere ? matrix_identity_float3x3 : simd_matrix3x3( simd_quaternion( orientation ) ), sphere };
}

struct Bounds {
	V3 low, high;
	bool meets( const Bounds& b ) const { return !simd_any( ( low > b.high ) | ( high < b.low ) ); }
	void include( const Bounds& b ) {
		low = simd_min( low, b.low );
		high = simd_max( high, b.high );
	}
};
inline Bounds swept( V3 start, V3 end, V3 extent ) {
	return { simd_min( start, end ) - extent, simd_max( start, end ) + extent };
}

// Travel in cm and rotation in world radians for this interval. Bounds
// include the swept arc even when the two endpoint boxes are identical.
struct Path {
	Frame initial;
	V3 travel, turn;
	float arcCm;
	// Preserve authored orientation for a stationary target. Rounded
	// columns cannot recover a sub-micron corner after inverse rotation.
	// A frame-only path has zero here and uses its matrix directly.
	V4 sourceRotation{};
	V3 orbitCm{};
	V3 lever( float t ) const {
		if ( t == 0.f || simd_all( orbitCm == V3{} ) || ( !arcCm && simd_all( turn == V3{} ) ) )
			return orbitCm;
		return simd_act( simd_quaternion( rotate( rigid::identity, turn * t ) ), orbitCm );
	}
	Frame at( float t ) const {
		auto f = initial;
		f.centre += t * travel;
		const bool hasOrbit = simd_any( orbitCm != V3{} );
		if ( t != 0.f && ( arcCm != 0.f || ( hasOrbit && simd_any( turn != V3{} ) ) ) ) {
			const auto q = simd_quaternion( rotate( rigid::identity, turn * t ) );
			f.axes = simd_mul( simd_matrix3x3( q ), f.axes );
			if ( hasOrbit )
				f.centre += simd_act( q, orbitCm ) - orbitCm;
		}
		return f;
	}
	Path slice( float start, float span ) const {
		if ( start == 0.f && span == 1.f )
			return *this;
		return { at( start ),	travel * span, turn * span, arcCm * span, arcCm == 0.f ? sourceRotation : V4{},
				 lever( start ) };
	}
	Bounds bounds( float margin = skinCm ) const {
		const V3 range = initial.extent() + ( arcCm + margin );
		return swept( initial.centre, initial.centre + travel, range );
	}
};
// Connected free components retain their existing rotating centre
// across every solver subinterval. Driven fittings share that path.
struct OrbitPath : Path {
	OrbitPath() = default;
	OrbitPath( const Path& p, V3 arm ) : Path( p ) {
		if ( simd_any( arm != V3{} ) ) {
			orbitCm += arm;
			const float requiredArc =
				simd_length( turn ) *
				( ( initial.sphere ? 0.f : simd_length( initial.half ) ) + simd_length( orbitCm ) );
			if ( arcCm < requiredArc )
				arcCm = requiredArc;
			if ( arcCm != 0.f )
				sourceRotation = {};
		}
	}
	OrbitPath interval( float start, float span ) const {
		auto segment = slice( start, span );
		if ( segment.initial.sphere && !arcCm && start ) {
			const auto q = simd_quaternion( rotate( rigid::identity, turn * start ) );
			segment.initial.axes = simd_mul( simd_matrix3x3( q ), initial.axes );
		}
		return { segment, {} };
	}
};
inline Path path( Frame f, V3 v, V3 spin, float seconds ) {
	const V3 turn = spin * seconds;
	const float arc = f.sphere ? 0.f : simd_length( turn ) * simd_length( f.half );
	return { f, v * ( 100.f * seconds ), turn, arc };
}
template <class T> inline Path path( const T& o, float seconds = SimulationTick ) {
	float halfSpineCm = 0.f;
	if constexpr ( requires { o.halfSpineCm; } )
		halfSpineCm = o.halfSpineCm;
	auto p =
		path( frame( o.positionCm, o.shape, o.rotation, halfSpineCm ), o.velocityMps, o.angularRadS, seconds );
	if constexpr ( requires { o.pivotArmCm; } ) {
		if ( simd_any( o.pivotArmCm != V3{} ) ) {
			p.orbitCm = o.pivotArmCm;
			p.arcCm += simd_length( p.turn ) * simd_length( p.orbitCm );
		}
	}
	if ( p.arcCm == 0.f && !p.initial.sphere )
		p.sourceRotation = o.rotation;
	return p;
}

// Positive distance separates. The normal always points from B into A.
// Face indices 0..2 belong to A, 3..5 to B. Higher indices are edge pairs.
struct Gap {
	V3 n;
	float cm;
	int feature;
};
#include "Engine/Physics/Collision/SpineContact.inl"
inline Gap ballGap( const Frame& a, const Frame& b ) {
	const V3 d = a.centre - b.centre;
	if ( b.halfSpineCm ) {
		const V3 z = b.axis( 2 );
		const V3 delta = d - std::clamp( simd_dot( z, d ), -b.halfSpineCm, b.halfSpineCm ) * z;
		const float length = simd_length( delta );
		return { length > 0.f ? delta / length : b.axis( 0 ), length - ( a.half.x + b.half.x ), -1 };
	}
	if ( b.sphere ) {
		const float distance = simd_length( d );
		return { distance > 0.f ? d / distance : V3{ 1, 0, 0 }, distance - ( a.half.x + b.half.x ), -1 };
	}
	const V3 q = b.local( d );
	const V3 fromBox = q - simd_clamp( q, -b.half, b.half );
	const float distance = simd_length( fromBox );
	if ( distance > 0.f )
		return { simd_mul( b.axes, fromBox / distance ), distance - a.half.x, -1 };
	// A centre inside a box still has a unique exit direction up to
	// symmetric ties. Break ties in local axis order.
	const V3 inside = simd_abs( q ) - b.half;
	const int n = inside.x >= inside.y && inside.x >= inside.z ? 0 : inside.y >= inside.z ? 1 : 2;
	return { q[n] >= 0.f ? b.axis( n ) : -b.axis( n ), inside[n] - a.half.x, -1 };
}
inline Gap distance( const Frame& a, const Frame& b, float margin = 0.f ) {
	if ( a.sphere )
		return ballGap( a, b );
	if ( b.sphere ) {
		Gap g = ballGap( b, a );
		g.n = -g.n;
		return g;
	}
	if ( a.halfSpineCm )
		return spineContact( a, b ).gap;
	if ( b.halfSpineCm ) {
		auto gap = spineContact( b, a ).gap;
		gap.n = -gap.n;
		return gap;
	}
	const V3 offset = a.centre - b.centre;
	Gap best{ {}, -1.e8f, 0 };
	auto consider = [&]( V3 axis, float radius, int key ) {
		const float d = simd_dot( axis, offset );
		const float gap = std::abs( d ) - radius;
		if ( gap > best.cm )
			best = { d >= 0 ? axis : -axis, gap, key };
	};
	for ( int i = 0; i < 3; ++i ) {
		consider( a.axis( i ), a.half[i] + b.radius( a.axis( i ) ), i );
		consider( b.axis( i ), b.half[i] + a.radius( b.axis( i ) ), i + 3 );
	}
	const Gap face = best;
	for ( int i = 0; i < 3; ++i )
		for ( int j = 0; j < 3; ++j ) {
			V3 cross = simd_cross( a.axis( i ), b.axis( j ) );
			const float sq = simd_length_squared( cross );
			if ( sq > 1.e-10f ) {
				const V3 axis = cross / sqrtf( sq );
				consider( axis, a.radius( axis ) + b.radius( axis ), 6 + 3 * i + j );
			}
		}
	// Near coplanarity prefer the larger clipped face over an arbitrary
	// edge. Never hide a separating direction.
	return best.cm <= margin && best.cm - face.cm < .002f ? face : best;
}

// Conservative advancement along the current separating plane. The
// angular bound covers intermediate poses of long, rapidly turning boxes.
inline float arrival( const auto& a, const auto& b, float limit, Gap& result, float first = 0.f ) {
	const V3 move = a.travel - b.travel;
	const float angular = a.arcCm + b.arcCm;
	// A thin panel rotating close to its pivot has a large corner
	// speed but a much slower nearest feature. In either object's
	// frame, bound the other centre's speed and relative angular sweep.
	float localBound = 1.e30f;
	const auto orbitalRadius = []( const auto& p ) {
		if constexpr ( requires { p.orbitCm; } )
			return simd_length( p.orbitCm );
		else
			return 0.f;
	};
	const float la = orbitalRadius( a ), lb = orbitalRadius( b );
	const float leftRadius = a.arcCm ? ( a.initial.sphere ? 0.f : simd_length( a.initial.half ) ) + la : 0.f;
	const float rightRadius = b.arcCm ? ( b.initial.sphere ? 0.f : simd_length( b.initial.half ) ) + lb : 0.f;
	// The rotating-frame shortcut assumes linearly moving centres.
	// An orbit uses the swept radius about its assembly centre instead.
	if ( angular > 0.f && la == 0.f && lb == 0.f ) {
		const auto offset = a.initial.centre - b.initial.centre;
		const float radius = std::max( simd_length( offset ), simd_length( offset + move ) );
		const V3 wa = a.initial.sphere ? V3{} : a.turn;
		const V3 wb = b.initial.sphere ? V3{} : b.turn;
		const float relative = simd_length( wa - wb );
		const float aroundA =
			simd_length( wa ) * radius + relative * ( b.initial.sphere ? 0.f : simd_length( b.initial.half ) );
		const float aroundB =
			simd_length( wb ) * radius + relative * ( a.initial.sphere ? 0.f : simd_length( a.initial.half ) );
		localBound = simd_length( move ) + std::min( aroundA, aroundB );
	}
	float t = first;
	for ( int k = 0; k < 32; ++k ) {
		result = distance( a.at( t ), b.at( t ) );
		if ( result.cm <= toleranceCm )
			return t;
		// n dot (omega cross r) = (n cross omega) dot r. Spin
		// around the current separating normal cannot close that gap.
		float approach = -simd_dot( move, result.n );
		if ( leftRadius )
			approach += leftRadius * simd_length( simd_cross( result.n, a.turn ) );
		if ( rightRadius )
			approach += rightRadius * simd_length( simd_cross( result.n, b.turn ) );
		approach = std::min( approach, localBound );
		if ( approach <= 0.f )
			break;
		const float next = t + result.cm / approach;
		if ( next > limit )
			break;
		if ( next <= t )
			return t;
		t = next;
	}
	return 2.f;
}

// Instantaneous displacement per unit interval at the first station.
// Orbital members share the angular velocity of their component.
inline V3 pointTravel( const auto& p, V3 point ) {
	V3 arm = point - p.initial.centre;
	if constexpr ( requires { p.orbitCm; } )
		arm += p.orbitCm;
	return p.travel + simd_cross( p.turn, arm );
}

// Separating at the start rules out another hit along a straight
// translation. A rotating feature can open a gap, then return before
// the end of this very same stage. Require a resolved opening first.
inline float reentry( const auto& a, const auto& b, float limit, Gap& gap, float clearance ) {
	const float travel = simd_length( a.travel - b.travel ) + a.arcCm + b.arcCm;
	float t = 0.f;
	for ( unsigned i = 0; i < 24; ++i ) {
		const float next = t + ( clearance + toleranceCm - gap.cm ) / travel;
		if ( next <= t || next >= limit )
			break;
		t = next;
		gap = distance( a.at( t ), b.at( t ) );
		if ( gap.cm > clearance )
			return arrival( a, b, limit, gap, t );
	}
	return 2.f;
}

struct Spot {
	V3 point;
	float depth;
};
struct Patch {
	Spot spots[4];
	unsigned count = 0;
};

// Closest points on two finite edges. Clamp again after moving onto an
// endpoint, since this can change which point is nearest on the other edge.
inline V3 edge( const Frame& a, V3 outward, int freeAxis ) {
	V3 p = a.centre;
	for ( int i = 0; i < 3; ++i )
		if ( i != freeAxis )
			p += a.axis( i ) * ( simd_dot( outward, a.axis( i ) ) >= 0 ? a.half[i] : -a.half[i] );
	return p;
}
inline V3 edgeContact( const Frame& a, const Frame& b, Gap gap ) {
	const int i = ( gap.feature - 6 ) / 3, j = ( gap.feature - 6 ) % 3;
	const V3 start = edge( a, -gap.n, i ), end = edge( b, gap.n, j );
	const V3 x = a.axis( i ), y = b.axis( j ), delta = end - start;
	const float c = simd_dot( x, y ), dx = simd_dot( x, delta ), dy = simd_dot( y, delta );
	const float r = a.half[i], s = b.half[j];
	float u = std::clamp( ( dx - c * dy ) / simd_length_squared( simd_cross( x, y ) ), -r, r );
	const float v = std::clamp( c * u - dy, -s, s );
	u = std::clamp( dx + c * v, -r, r );
	return .5f * ( start + u * x + end + v * y );
}

// Clip the incident quad against four side planes of the reference face.
// A convex polygon gains at most one vertex per clip.
inline unsigned clip( V3* in, unsigned count, V3* out, V3 normal, float extent ) {
	if ( !count )
		return 0;
	unsigned n = 0;
	V3 a = in[count - 1];
	float prev = simd_dot( a, normal ) - extent;
	for ( unsigned i = 0; i < count; ++i ) {
		const V3 b = in[i];
		const float d = simd_dot( b, normal ) - extent;
		if ( ( prev > 0 && d < 0 ) || ( prev < 0 && d > 0 ) )
			out[n++] = a + ( b - a ) * ( prev / ( prev - d ) );
		if ( d <= 0.f )
			out[n++] = b;
		prev = d;
		a = b;
	}
	return n;
}

inline Patch manifold( const Frame& a, const Frame& b, const Gap& gap ) {
	if ( a.sphere || b.sphere ) {
		const V3 p = a.sphere ? a.centre - gap.n * ( a.half.x + .5f * gap.cm )
							  : b.centre + gap.n * ( b.half.x + .5f * gap.cm );
		return { { { p, -gap.cm } }, 1 };
	}
	if ( a.halfSpineCm || b.halfSpineCm ) {
		const Frame& rod = a.halfSpineCm ? a : b;
		const Frame& other = a.halfSpineCm ? b : a;
		const auto hit = spineContact( rod, other );
		const V3 toward = a.halfSpineCm ? -gap.n : gap.n;
		const V3 start = rod.centre + toward * ( rod.half.x + .5f * gap.cm );
		Patch pair{};
		pair.spots[pair.count++] = { start + rod.axis( 2 ) * hit.lo, -gap.cm };
		if ( hit.hi - hit.lo > 1.e-4f )
			pair.spots[pair.count++] = { start + rod.axis( 2 ) * hit.hi, -gap.cm };
		return pair;
	}
	if ( gap.feature >= 6 )
		return { { { edgeContact( a, b, gap ), -gap.cm } }, 1 };
	const bool onA = gap.feature < 3;
	const Frame& ref = onA ? a : b;
	const Frame& inc = onA ? b : a;
	const V3 outward = onA ? -gap.n : gap.n;
	const int face = gap.feature % 3;
	const V3 probe = inc.local( outward );
	const V3 align = simd_abs( probe );
	const int side = align.x >= align.y && align.x >= align.z ? 0 : align.y >= align.z ? 1 : 2;
	auto rim = [&]( int offset ) {
		const int i = ( side + offset ) % 3;
		return inc.half[i] * inc.axis( i );
	};
	const V3 centre = inc.centre - ref.centre + ( probe[side] > 0.f ? -rim( 0 ) : rim( 0 ) );
	const V3 x = rim( 1 ), y = rim( 2 );
	V3 p[8] = { centre - x - y, centre + x - y, centre + x + y, centre - x + y }, q[8];
	unsigned count = 4;
	for ( int i = 0; i < 3; ++i ) {
		if ( i == face )
			continue;
		count = clip( p, count, q, ref.axis( i ), ref.half[i] );
		count = clip( q, count, p, -ref.axis( i ), ref.half[i] );
	}
	Spot points[8];
	unsigned n = 0;
	for ( unsigned i = 0; i < count; ++i ) {
		const float depth = ref.half[face] - simd_dot( p[i], outward );
		if ( depth >= -skinCm )
			points[n++] = { ref.centre + ( p[i] + .5f * depth * outward ), depth };
	}
	// Select deepest, furthest, then points with the largest distance
	// to the existing support points. Drop redundant coincident vertices.
	Patch result;
	while ( n && result.count < 4 ) {
		float best = -1.e9f;
		unsigned pick = 0;
		for ( unsigned k = 0; k < n; ++k ) {
			float score = result.count ? 1.e20f : points[k].depth;
			for ( unsigned j = 0; j < result.count; ++j )
				score = std::min( score, simd_length_squared( points[k].point - result.spots[j].point ) );
			if ( score > best ) {
				best = score;
				pick = k;
			}
		}
		if ( result.count && best < 1.e-8f )
			break;
		result.spots[result.count++] = points[pick];
		points[pick] = points[--n];
	}
	return result;
}
} // namespace engine::physics::collision
