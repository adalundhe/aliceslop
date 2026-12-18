#pragma once
#include "Game/Physics/RigidTravel.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Engine/Physics/Collision/StaticQBVH4.hpp"
#include <array>
#include <memory>

namespace orra::physics {
namespace rigid {
// Solve |x + t v| = r in one interval containing a single closest
// feature. Double accumulation avoids cancellation on fast, small casts.
template <class Coordinates>
inline double root( const Coordinates& x, const auto& v, double radius, double start, double end ) {
	double a = 0, b = 0, c = -radius * radius;
	for ( int i = 0; i < 3; ++i ) {
		const double initial = x[i] + start * v[i];
		a += double( v[i] ) * v[i];
		b += initial * v[i];
		c += initial * initial;
	}
	if ( c <= 0 )
		return start;
	if ( b >= 0 )
		return 2.;
	const double d = b * b - a * c;
	if ( d < 0 )
		return 2.;
	const double t = start + c / ( sqrt( d ) - b );
	return t <= end ? t : 2.;
}

// Intersect the rounded box, including edge cylinders and corner spheres.
// The expanded box alone creates false impacts on all twelve edges.
inline simd_double3 wideCoordinates( V3 p ) {
	return { p.x, p.y, p.z };
}
// The time polynomial is already double. Preserve that precision from
// the input samples, including the normalization of the target quaternion.
inline float castBall( const Path& ball, const Path& other, float limit, Gap& result,
					   const simd_double3* exactMotion = nullptr ) {
	const Frame& target = other.initial;
	const auto offset = wideCoordinates( ball.initial.centre ) - wideCoordinates( target.centre );
	const auto move =
		( exactMotion ? *exactMotion : wideCoordinates( ball.travel ) ) - wideCoordinates( other.travel );
	// An axial segment is a box with two zero half-extents.
	// Include the rounding in the probe so a grazing cap and cylindrical
	// flank share the same exact interval cuts and entry polynomial.
	const double radius = double( ball.initial.half.x ) + ( target.halfSpineCm ? target.half.x : 0.f );
	float t = 2.f;
	if ( target.sphere ) {
		t = float( root( offset, move, double( radius ) + target.half.x, 0., limit ) );
	} else {
		const V3 h = target.halfSpineCm ? V3{ 0, 0, target.halfSpineCm } : target.half;
		const V4 q = other.sourceRotation;
		auto p = offset, step = move;
		if ( !simd_all( q.xyz == 0.f ) ) {
			const auto axis = wideCoordinates( q.xyz );
			const double factor = 2. / ( simd_dot( axis, axis ) + double( q.w ) * q.w );
			const auto local = [&]( simd_double3 v ) {
				const auto cross = simd_cross( axis, v );
				return v + factor * ( simd_cross( axis, cross ) - double( q.w ) * cross );
			};
			p = local( offset );
			step = local( move );
		} else if ( q.w == 0.f ) {
			for ( int i = 0; i < 3; ++i ) {
				const auto axis = wideCoordinates( target.axis( i ) );
				p[i] = simd_dot( axis, offset );
				step[i] = simd_dot( axis, move );
			}
		}
		double lo = 0., hi = limit;
		for ( int i = 0; i < 3; ++i ) {
			const double size = double( h[i] ) + radius;
			if ( step[i] == 0.f ) {
				if ( std::abs( p[i] ) > size )
					return 2.f;
				continue;
			}
			const double t1 = ( -size - p[i] ) / step[i], t2 = ( size - p[i] ) / step[i];
			lo = std::max( lo, std::min( t1, t2 ) );
			hi = std::min( hi, std::max( t1, t2 ) );
			if ( lo > hi )
				return 2.f;
		}
		// Each time a coordinate crosses a face, one term in squared
		// distance changes between zero and a quadratic.
		double cuts[8] = { lo, hi };
		unsigned count = 2;
		for ( int i = 0; i < 3; ++i ) {
			if ( !step[i] )
				continue;
			for ( double side : { -double( h[i] ), double( h[i] ) } ) {
				const double f = ( side - p[i] ) / step[i];
				if ( f <= lo || f >= hi )
					continue;
				unsigned j = count++;
				while ( cuts[j - 1] > f ) {
					cuts[j] = cuts[j - 1];
					--j;
				}
				cuts[j] = f;
			}
		}
		for ( unsigned j = 1; j < count; ++j ) {
			const double mid = .5 * ( cuts[j - 1] + cuts[j] );
			double residual[3]{}, delta[3]{};
			for ( int i = 0; i < 3; ++i ) {
				const double coordinate = p[i] + mid * step[i];
				if ( std::abs( coordinate ) > h[i] ) {
					residual[i] = double( p[i] ) - ( coordinate < 0 ? -h[i] : h[i] );
					delta[i] = step[i];
				}
			}
			t = float( root( residual, delta, radius, cuts[j - 1], cuts[j] ) );
			if ( t <= limit )
				break;
		}
	}
	if ( t <= limit )
		result = ballGap( ball.at( t ), other.at( t ) );
	return t;
}

inline float sphereArrival( const Path& ball, const auto& other, float limit, Gap& gap,
							const simd_double3& movement ) {
	if ( !other.arcCm )
		return castBall( ball, other, limit, gap, &movement );
	const float t = arrival( ball, other, limit, gap );
	if ( t == 0.f ) {
		const V3 p = ball.initial.centre - ( ball.initial.half.x + gap.cm ) * gap.n;
		if ( simd_dot( ball.travel - pointTravel( other, p ), gap.n ) > 0.f )
			return reentry( ball, other, limit, gap, toleranceCm );
	}
	return t;
}

struct Target {
	Bounds box;
	Path motion;
	uint64_t id;
	uint32_t group, mask;
	V3 v, spin;
	Material material;
	Axes surfaceAxes( float fraction ) const {
		const Frame& f = motion.initial;
		if ( !f.sphere )
			return motion.at( fraction ).axes;
		// Geometric sphere casts can ignore spin. A coating has an
		// orientation, so carry the starting axes and rotate on demand.
		if ( fraction == 0.f || simd_all( motion.turn == V3{} ) )
			return f.axes;
		return simd_mul( simd_matrix3x3( simd_quaternion( rotate( identity, motion.turn * fraction ) ) ),
						 f.axes );
	}
	float friction, restitution;
	template <class T> void set( const T& o ) {
		ORRA_MARK_MODULE_RAN( "Physics/Collision/RigidGeometry" );
		check( o );
		motion = path( o );
		if ( motion.initial.halfSpineCm != 0.f )
			ORRA_MARK_MODULE_RAN( "Physics/Collision/SpineContact" );
		box = motion.bounds();
		id = o.id;
		group = o.group;
		mask = o.mask;
		v = o.velocityMps;
		spin = o.angularRadS;
		if ( motion.initial.sphere )
			motion.initial.axes = simd_matrix3x3( simd_quaternion( o.rotation ) );
		material = o.material;
		friction = o.friction;
		restitution = o.restitution;
	}
};
struct Cast {
	Path probe;
	simd_double3 movement;
	Bounds extent;
	float start, span, limit;
	uint32_t mask;
	uint64_t skip;
	Collision hit{};
	Cast( V3 from, V3 to, float r, uint32_t groups, uint64_t ignore, float lo, float hi )
		: start( lo ), span( hi - lo ), limit( 1.f ), mask( groups ), skip( ignore ) {
		if ( !( r >= 0.f && r <= 2.e5f && lo >= 0.f && hi <= 1.f && hi > lo ) || !bounded( from, 1.e7f ) ||
			 !bounded( to, 1.e7f ) )
			throw std::invalid_argument( "Invalid rigid cast" );
		probe = { frame( from, { Geometry::Sphere, V3{ r, r, r } }, identity ), to - from, {}, 0.f };
		movement = wideCoordinates( to ) - wideCoordinates( from );
		extent = probe.bounds();
	}
	void object( const auto& shape ) {
		Target target;
		target.set( shape );
		consider( target );
	}
	void consider( const Target& target ) {
		ORRA_MARK_MODULE_RAN( "Physics/Rigid/CollisionFilter" );
		if ( !CollisionQuery{ mask, skip }.sees( target ) || !extent.meets( target.box ) )
			return;
		const Path m = target.motion.slice( start, span );
		Gap gap;
		// The previous root rounded to float can fall just below the true
		// contact. Include the next representable value for equal-time ties.
		const float horizon = hit.b ? std::nextafter( limit, 1.f ) : limit;
		const float t = sphereArrival( probe, m, horizon, gap, movement );
		if ( t > limit || ( t == limit && hit.b && hit.b < target.id ) )
			return;
		const V3 point = probe.at( t ).centre - ( probe.initial.half.x + gap.cm ) * gap.n;
		const V3 arm = .01f * ( point - m.at( t ).centre + m.lever( t ) );
		const V3 speed =
			probe.travel * ( .01f / ( span * SimulationTick ) ) - target.v - simd_cross( target.spin, arm );
		if ( t == 0.f && simd_dot( speed, gap.n ) > 0.f )
			return;
		const auto axes = target.surfaceAxes( std::min( 1.f, start + span * t ) );
		commit( target, t, point, gap.n, speed, m.at( t ).centre, axes );
	}
	void commit( const Target& target, float t, V3 point, V3 normal, V3 speed, V3 centre, const Axes& axes ) {
		limit = t;
		hit = { 0, target.id, point, normal, speed, {}, std::min( 1.f, start + span * t ) };
		hit.materialB = target.material;
		hit.frictionB = target.friction;
		hit.restitutionB = target.restitution;
		hit.localPointBCm = simd_mul( point - centre, axes );
	}

	// Intersect a cast sub-window with an accepted stage. The phase
	// may end at a solver contact before its nominal full duration.
	void segment( const Target& target, const OrbitPath& path, float begin, float duration, float stop ) {
		const float lo = std::max( begin, start );
		const float hi = std::min( std::min( begin + duration, stop ), start + span );
		if ( !( hi > lo ) )
			return;
		const float a = ( lo - start ) / span, width = ( hi - lo ) / span;
		if ( a > limit )
			return;
		const float u = ( lo - begin ) / duration, length = ( hi - lo ) / duration;
		const Path ball = probe.slice( a, width );
		const auto other = path.interval( u, length );
		const float limitHere = std::min( 1.f, std::nextafter( ( limit - a ) / width, 1.f ) );
		Gap gap;
		const auto step = movement * double( width );
		const float hitTime = sphereArrival( ball, other, limitHere, gap, step );
		if ( hitTime > limitHere )
			return;
		const float t = std::min( 1.f, a + width * hitTime );
		if ( t > limit || ( t == limit && hit.b && hit.b <= target.id ) )
			return;
		const V3 point = ball.at( hitTime ).centre - ( ball.initial.half.x + gap.cm ) * gap.n;
		const auto phase = u + length * hitTime;
		const auto q = simd_quaternion( rotate( identity, path.turn * phase ) );
		const V3 arm = point - other.at( hitTime ).centre + simd_act( q, path.orbitCm );
		const V3 surface =
			( path.travel + simd_cross( path.turn, arm ) ) * ( .01f / ( duration * SimulationTick ) );
		const auto speed = probe.travel * ( .01f / ( span * SimulationTick ) ) - surface;
		if ( hitTime == 0.f && simd_dot( speed, gap.n ) > 0.f )
			return;
		const auto axes = simd_mul( simd_matrix3x3( q ), path.initial.axes );
		commit( target, t, point, gap.n, speed, other.at( hitTime ).centre, axes );
	}
};

// Build once for a frozen interval. Engine leaves carry the source index,
// including the full travel envelope recorded after the solve. Contact
// masks, tie breaks and time-of-impact tests remain in the narrow phase.
struct Tree {
	static constexpr unsigned capacity = 2048 + maxBodies;
	Target objects[capacity];
	// Resident scenery is read-only between stream changes. Mobile casts and
	// the constraint cache use a single writer and joined readers. Refit
	// only when every slot still maps to the same persistent body.
	struct Resident {};
	StaticQBVH4 index;
	std::unique_ptr<QuadTree4> moving;
	uint64_t ids[8192]{};
	unsigned count = 0;
	bool ready = false;
	Tree() : moving( std::make_unique<QuadTree4>( true ) ) {}
	explicit Tree( Resident ) {}
	Tree( const Tree& other ) { *this = other; }
	Tree& operator=( const Tree& other ) {
		if ( this == &other )
			return *this;
		clear();
		if ( other.moving && !moving ) {
			moving = std::make_unique<QuadTree4>( true );
		}
		if ( !other.moving )
			moving.reset();
		std::copy_n( other.ids, std::size( ids ), ids );
		if ( other.ready ) {
			count = other.count;
			std::copy_n( other.objects, count, objects );
			finish();
		}
		return *this;
	}
	void clear() {
		// Retire the preceding interval immediately, including while a new
		// observer is recording. Retain engine storage for its next refit.
		ready = false;
		count = 0;
	}
	unsigned slot( uint64_t id ) const {
		unsigned n = unsigned( ( id * 0x9e3779b97f4a7c15ULL ) >> 51 );
		while ( ids[n] && ids[n] != id )
			n = ( n + 1 ) & 8191;
		return n;
	}
	void reserveId( uint64_t id ) {
		auto& key = ids[slot( id )];
		if ( key )
			throw std::invalid_argument( "Duplicate collision id" );
		key = id;
	}
	void finish() {
		const auto leaf = [&]( unsigned i ) noexcept {
			const auto& object = objects[i];
			return BroadphaseBody{ object.id, object.box.low, object.box.high, ~0u, i };
		};
		if ( moving ) {
			ORRA_MARK_MODULE_RAN( "Physics/Collision/QBVH4" );
			moving->publishDense( count, leaf );
		} else {
			ORRA_MARK_MODULE_RAN( "Physics/Collision/StaticQBVH4" );
			index.buildGenerated( count, leaf );
		}
		ready = true;
	}
	void build( std::span<const Collider> colliders, std::span<const Body> bodies,
				std::span<const Bounds> travel = {} ) {
		clear();
		if ( !travel.empty() && travel.size() != bodies.size() )
			throw std::invalid_argument( "Incomplete travel bounds" );
		if ( colliders.size() > 2048 || bodies.size() > maxBodies )
			throw std::length_error( "Rigid index capacity" );
		std::fill_n( ids, std::size( ids ), 0 );
		if ( colliders.empty() && bodies.empty() )
			return;
		auto append = [&]( const auto& object ) {
			objects[count].set( object );
			reserveId( object.id );
			++count;
		};
		for ( const auto& x : colliders )
			append( x );
		for ( const auto& x : bodies )
			append( x );
		for ( unsigned i = 0; i < travel.size(); ++i )
			objects[colliders.size() + i].box = travel[i];
		finish();
	}
	template <class Visit> void visit( const Bounds& box, Visit&& process ) const {
		if ( !ready )
			return;
		const auto accept = [&]( const BroadphaseBody& leaf ) { process( objects[leaf.userIndex] ); };
		if ( moving ) {
			ORRA_MARK_MODULE_RAN( "Physics/Collision/QBVH4" );
			moving->queryBox( box.low, box.high, ~0u, accept );
		} else {
			ORRA_MARK_MODULE_RAN( "Physics/Collision/StaticQBVH4" );
			index.queryBox( box.low, box.high, ~0u, accept );
		}
	}
};
} // namespace rigid

// Return the earliest obstacle in the requested tick interval. Fraction
// is absolute in [start,end], b == 0 means clear. Radius 0 casts a point.
inline Collision sweepSphere( V3 fromCm, V3 toCm, float radiusCm, std::span<const Collider> colliders,
							  std::span<const Body> bodies = {}, uint32_t mask = ~0u, uint64_t skip = 0,
							  float start = 0.f, float end = 1.f ) {
	rigid::Cast cast( fromCm, toCm, radiusCm, mask, skip, start, end );
	for ( const auto& x : colliders )
		cast.object( x );
	for ( const auto& x : bodies )
		cast.object( x );
	return cast.hit;
}

class RigidIndex {
public:
	// Conservative swept candidates only. The visitor owns the precise test.
	template <class Visit> void visit( const rigid::Bounds& bounds, Visit&& process ) const {
		tree->visit( bounds, process );
	}
	RigidIndex() = default;
	using Resident = rigid::Tree::Resident;
	explicit RigidIndex( Resident tag ) : tree( std::make_unique<rigid::Tree>( tag ) ) {}
	// Only an observer that consumes solved motion reserves a log. A copy owns
	// its own immutable paths, independent of a later step or a roster edit.
	struct Capture {};
	explicit RigidIndex( Capture ) : travel( std::make_unique<rigid::Travel>() ) {}
	RigidIndex( const RigidIndex& other )
		: tree( std::make_unique<rigid::Tree>( *other.tree ) ),
		  travel( other.travel ? std::make_unique<rigid::Travel>( *other.travel ) : nullptr ),
		  firstTrack( other.firstTrack ) {}
	RigidIndex& operator=( const RigidIndex& other ) {
		if ( this == &other )
			return *this;
		*tree = *other.tree;
		if ( other.travel ) {
			if ( !travel )
				travel = std::make_unique<rigid::Travel>();
			*travel = *other.travel;
		} else
			travel.reset();
		firstTrack = other.firstTrack;
		return *this;
	}
	void build( std::span<const Collider> colliders, std::span<const Body> bodies = {} ) {
		if ( travel )
			travel->clear();
		firstTrack = rigid::Tree::capacity;
		tree->build( colliders, bodies );
	}
	rigid::Travel& recording() {
		if ( !travel )
			throw std::logic_error( "Index was not created for solved motion" );
		// Retire the preceding interval before the solver may change the paths.
		travel->clear();
		tree->clear();
		firstTrack = rigid::Tree::capacity;
		return *travel;
	}
	void buildSolved( std::span<const Collider> colliders, std::span<const Body> bodies ) {
		if ( !travel )
			throw std::logic_error( "Index has no rigid observer" );
		const auto bounds = travel->bounds( bodies );
		tree->build( colliders, bodies, bounds );
		firstTrack = unsigned( colliders.size() );
	}
	void consider( rigid::Cast& cast ) const {
		if ( firstTrack == rigid::Tree::capacity ) {
			tree->visit( cast.extent, [&]( const rigid::Target& target ) { cast.consider( target ); } );
			return;
		}
		tree->visit( cast.extent, [&]( const rigid::Target& target ) {
			const unsigned index = unsigned( &target - tree->objects );
			if ( index < firstTrack )
				cast.consider( target );
			else
				travel->consider( index - firstTrack, target, cast );
		} );
	}
	Collision sweepSphere( V3 fromCm, V3 toCm, float radiusCm, uint32_t mask = ~0u, uint64_t skip = 0,
						   float start = 0.f, float end = 1.f ) const {
		rigid::Cast cast( fromCm, toCm, radiusCm, mask, skip, start, end );
		consider( cast );
		return cast.hit;
	}

private:
	std::unique_ptr<rigid::Tree> tree = std::make_unique<rigid::Tree>();
	std::unique_ptr<rigid::Travel> travel;
	unsigned firstTrack = rigid::Tree::capacity;
};
} // namespace orra::physics
