#pragma once
#include "RigidMass.hpp"
#include "RigidQuery.hpp"
#include "RigidWeld.hpp"
#include <limits>

namespace orra::physics {
// A zero length fixes both anchors together while allowing relative rotation.
// Otherwise enforce a fixed distance, or only resist extension for a tether.
// Anchors are body-local. With b == 0, anchorBCm is a fixed world point.
struct DistanceConstraint {
	uint64_t id = 0, a = 0, b = 0;
	V3 anchorACm{}, anchorBCm{};
	float distanceCm = 0, breakImpulseNs = 0;
	bool tensionOnly = false;
};

namespace rigid {
inline constexpr unsigned maxPairs = 6 * maxBodies;
inline constexpr unsigned maxEvents = 2 * maxPairs;
inline constexpr unsigned fixed = maxBodies;
inline constexpr unsigned quietTicks = 48;
inline constexpr unsigned velocityPasses = 10;
inline constexpr float positionSlopCm = .002f;
inline constexpr float bounceMps = .4f;

inline void checkBody( const Body& body ) {
	check( body );
	(void)massKg( body );
	if ( !( body.wetness >= 0.f && body.wetness <= 1.f ) )
		throw std::invalid_argument( "Invalid rigid body wetness" );
}
struct Support {
	uint64_t a, b;
	V3 normal;
	// Contact identity is in both material charts. Keep three scalars
	// per vector in the persistent cache. Arithmetic remains SIMD.
	struct Triplet {
		float x, y, z;
		Triplet() = default;
		Triplet( V3 value ) : x( value.x ), y( value.y ), z( value.z ) {}
		V3 vector() const { return V3{ x, y, z }; }
	};
	struct Sample {
		Triplet localAM, localBM, impulse;
	};
	static_assert( sizeof( Sample ) == 9 * sizeof( float ) );
	Sample samples[4];
	unsigned count;
};

// Only persistent state crosses a copied take. No broadphase references,
// pointers to external colliders or temporary velocities survive a step.
struct State {
	Body bodies[maxBodies];
	Weld welds[maxBodies];
	unsigned weldCount = 0;
	uint64_t supports[maxBodies], islands[maxBodies];
	DistanceConstraint joints[maxBodies];
	uint64_t broken[maxBodies], slept[maxBodies];
	Collision events[maxEvents];
	Support::Triplet reactions[maxEvents][4];
	bool materialLoads = false;
	Support warm[maxPairs];
	unsigned count = 0, jointCount = 0, brokenCount = 0, sleepCount = 0, eventCount = 0, warmCount = 0;
	V3 gravity{};
	unsigned index( uint64_t id ) const {
		for ( unsigned i = 0; i < count; ++i )
			if ( bodies[i].id == id )
				return i;
		return fixed;
	}
	void wake( unsigned i, bool review = false ) {
		if ( i != fixed ) {
			bodies[i].asleep = false;
			if ( !review )
				bodies[i].sleepTicks = 0;
			islands[i] = 0;
		}
	}
	void island( unsigned i, const auto& visit ) const {
		if ( i == fixed )
			return;
		const auto tag = islands[i];
		if ( tag ) {
			for ( unsigned j = 0; j < count; ++j )
				if ( islands[j] == tag )
					visit( j );
		} else
			visit( i );
	}
	void wakeIsland( unsigned i, bool review = false ) {
		island( i, [&]( unsigned j ) { wake( j, review ); } );
	}
	void forgetSupport( uint64_t id ) {
		unsigned keep = 0;
		for ( unsigned i = 0; i < warmCount; ++i ) {
			const auto& entry = warm[i];
			if ( entry.a != id && entry.b != id )
				warm[keep++] = entry;
		}
		warmCount = keep;
	}
};

template <unsigned N> struct Lookup {
	unsigned slots[N];
	void reset() { std::fill_n( slots, N, 0u ); }
	// Stored values are 1-based indices into the corresponding dense array.
	template <class T> unsigned& get( const T* entries, uint64_t a, uint64_t b ) {
		static_assert( std::has_single_bit( N ) );
		unsigned pos = unsigned( ( ( a * 0x9e3779b97f4a7c15ULL ) ^ ( b * 0x243f6a8885a308d3ULL ) ) >>
								 ( 64 - std::countr_zero( N ) ) );
		while ( slots[pos] ) {
			const auto& e = entries[slots[pos] - 1];
			if ( e.a == a && e.b == b )
				break;
			pos = ( pos + 1 ) & ( N - 1 );
		}
		return slots[pos];
	}
};

struct Velocity {
	V3 v, w;
	V3 at( V3 r ) const { return v + simd_cross( w, r ); }
};
struct Motion {
	Velocity speed, split;
	Axes inverse;
	float invKg;
	void set( const Body& body, const Frame& frame ) {
		speed = { body.velocityMps, body.angularRadS };
		split = {};
		const float mass = massKg( body );
		invKg = 1.f / mass;
		const V3 diagonal = 1.f / diagonalKgM2( body.shape, mass );
		Axes scaled = frame.axes;
		for ( int i = 0; i < 3; ++i )
			scaled.columns[i] *= diagonal[i];
		inverse = simd_mul( scaled, simd_transpose( frame.axes ) );
	}
	V3 response( V3 r, V3 direction ) const {
		return invKg * direction + simd_cross( simd_mul( inverse, simd_cross( r, direction ) ), r );
	}
	void apply( Velocity& v, V3 r, V3 impulse ) const {
		v.v += invKg * impulse;
		v.w += simd_mul( inverse, simd_cross( r, impulse ) );
	}
};
struct Ends {
	Motion& a;
	Motion& b;
	V3 armA{}, armB{};
	V3 velocity( V3 ra, V3 rb ) const { return a.speed.at( ra + armA ) - b.speed.at( rb + armB ); }
	V3 drift( V3 ra, V3 rb ) const { return a.split.at( ra + armA ) - b.split.at( rb + armB ); }
	V3 change( V3 ra, V3 rb, V3 direction ) const {
		return a.response( ra + armA, direction ) + b.response( rb + armB, direction );
	}
	void apply( V3 ra, V3 rb, V3 impulse ) const {
		a.apply( a.speed, ra + armA, impulse );
		if ( b.invKg )
			b.apply( b.speed, rb + armB, -impulse );
	}
	void project( V3 ra, V3 rb, V3 impulse ) const {
		a.apply( a.split, ra + armA, impulse );
		if ( b.invKg )
			b.apply( b.split, rb + armB, -impulse );
	}
};

inline V3 disc( V3 v, float limit ) {
	const float length = simd_length_squared( v );
	return length > limit * limit ? v * ( limit / sqrtf( length ) ) : v;
}

// One non-negative accumulated normal impulse and a coupled 2D
// tangent impulse per sample. Split impulses are displacements in m
// and radians, applied separately without adding kinetic energy.
struct Sample {
	V3 ra, rb, external, before;
	V4 inverseT;
	V3 tangent;
	float inverseN, target, load, friction;
	float penetration, projection;
	V3 relative( const Ends& e ) const { return e.velocity( ra, rb ) - external; }
	// Read the exact pre-kick velocities. Reversing a rounded force
	// increment can turn rest into a tiny false motion.
	V3 beforeForces( const Body& first, const Body* second ) const {
		const auto at = []( const Body& item, V3 r ) {
			return item.velocityMps + simd_cross( item.angularRadS, r );
		};
		auto v = at( first, ra ) - external;
		if ( second )
			v -= at( *second, rb );
		return v;
	}
	void set( const Ends& e, V3 n, V3 x, V3 y, float rebound, float depth ) {
		const V3 dx = e.change( ra, rb, x ), dy = e.change( ra, rb, y );
		const float xx = simd_dot( x, dx ), yy = simd_dot( y, dy ), xy = simd_dot( x, dy );
		const float scale = 1.f / std::max( xx, yy );
		const float a = xx * scale, b = yy * scale, c = xy * scale;
		const float det = a * b - c * c;
		const V3 inverse =
			det > 1.e-7f ? ( V3{ yy, xx, -xy } * scale ) * ( scale / det ) : V3{ scale, scale, 0 };
		// The inverse tangent block solves sticking. A sliding step
		// needs a scalar mass so its fixed point opposes velocity in
		// physical space. Use the reciprocal largest eigenvalue of the
		// positive response, independent of the two tangent axes.
		const float largest = .5f * ( a + b + sqrtf( ( a - b ) * ( a - b ) + 4.f * c * c ) );
		inverseT = simd_make_float4( inverse, scale / largest );
		inverseN = 1.f / simd_dot( n, e.change( ra, rb, n ) );
		target = rebound;
		tangent = {};
		load = projection = 0;
		penetration = .008f * std::max( 0.f, depth - positionSlopCm );
	}
	void solve( const Ends& e, V3 n, V3 x, V3 y ) {
		const float need = ( target - simd_dot( relative( e ), n ) ) * inverseN;
		const float next = std::max( 0.f, load + need );
		e.apply( ra, rb, n * ( next - load ) );
		load = next;
		if ( friction == 0.f )
			return;
		const auto slip = relative( e );
		const float u = simd_dot( slip, x ), v = simd_dot( slip, y );
		const V3 step = x * ( inverseT.x * u + inverseT.z * v ) + y * ( inverseT.z * u + inverseT.y * v );
		const float limit = friction * load;
		auto grip = tangent - step;
		if ( simd_length_squared( grip ) > limit * limit )
			grip = disc( tangent - inverseT.w * ( x * u + y * v ), limit );
		e.apply( ra, rb, grip - tangent );
		tangent = grip;
	}
	void separate( const Ends& e, V3 n ) {
		if ( penetration == 0.f && projection == 0.f )
			return;
		const float shift = simd_dot( n, e.drift( ra, rb ) );
		const float next = std::max( 0.f, projection + ( penetration - shift ) * inverseN );
		e.project( ra, rb, ( next - projection ) * n );
		projection = next;
	}
};

// References are valid for a single synchronous query. Both frames
// include rotation at the reported time, including spinning spheres.
struct CollisionSite {
	uint64_t a, b;
	V3 pointCm, normal;
	float fraction;
	const Frame& frameA;
	const Frame& frameB;
	Material materialA, materialB;
	float wetA, wetB;
};
struct DrySurface {
	constexpr float operator()( const CollisionSite& ) const { return 1.f; }
};
struct Contact {
	unsigned a, b, count;
	uint64_t other;
	const Target* surface;
	V3 n, x, y;
	float restitution;
	Sample samples[4];
	V3 incoming;
	V3 centreA, centreB, centreExternal;
	float meanTarget, meanDepth, centreInverse;
	template <class Surface>
	void set( unsigned first, unsigned second, const Body& body, const Body* bodies, Frame A, Frame B,
			  const Target* target, const Gap& gap, const Patch& patch, float fraction, const Surface& scale ) {
		surface = target;
		a = first;
		b = second;
		count = patch.count;
		other = target ? target->id : bodies[b].id;
		n = gap.n;
		const float dry = sqrtf( body.friction * ( target ? target->friction : bodies[b].friction ) );
		restitution = std::max( body.restitution, target ? target->restitution : bodies[b].restitution );
		if ( A.sphere )
			A.axes = simd_matrix3x3( simd_quaternion( body.rotation ) );
		if ( B.sphere )
			B.axes = target ? target->surfaceAxes( fraction )
							: simd_matrix3x3( simd_quaternion( bodies[b].rotation ) );
		for ( unsigned k = 0; k < count; ++k ) {
			const auto& hit = patch.spots[k];
			auto& p = samples[k];
			const CollisionSite site{ body.id,
									  other,
									  hit.point,
									  n,
									  fraction,
									  A,
									  B,
									  body.material,
									  target ? target->material : bodies[b].material,
									  body.wetness,
									  target ? 0.f : bodies[b].wetness };
			const float factor = scale( site );
			if ( !( factor >= 0.f && std::isfinite( factor ) ) )
				throw std::invalid_argument( "Invalid rigid surface friction scale" );
			p.friction = std::min( 4.f, dry * factor );
			p.ra = .01f * ( hit.point - A.centre );
			p.rb = .01f * ( hit.point - B.centre );
			p.external =
				target ? target->v + simd_cross( target->spin, p.rb + .01f * target->motion.lever( fraction ) )
					   : V3{};
			p.penetration = hit.depth;
		}
	}
	struct Charts {
		Axes first, second;
	};
	Charts charts( const Body* bodies, float fraction ) const {
		return { simd_matrix3x3( simd_quaternion( bodies[a].rotation ) ),
				 surface ? surface->surfaceAxes( fraction )
						 : simd_matrix3x3( simd_quaternion( bodies[b].rotation ) ) };
	}
	void prepare( const Ends& e, const Support* old, const Body* prior = nullptr, bool opening = false ) {
		const bool aligned = old && prior && simd_dot( old->normal, n ) >= .98f;
		const Charts anchors = aligned ? charts( prior, opening ? 0.f : 1.f ) : Charts{};
		x = simd_normalize( std::abs( n.z ) < .7f ? V3{ -n.y, n.x, 0 } : V3{ 0, -n.z, n.y } );
		y = simd_cross( n, x );
		unsigned used = 0;
		centreA = centreB = centreExternal = {};
		meanTarget = meanDepth = 0.f;
		for ( unsigned i = 0; i < count; ++i ) {
			auto& p = samples[i];
			p.before = p.relative( e );
			auto incomingPoint = p.before;
			float offset = 0;
			bool holding = false;
			// A touching body at t=0 collides at the incoming speed.
			// Its first acceleration half-step belongs to the outgoing
			// drift. At t=1 a sustained support must not bounce solely
			// because another force sample arrived.
			if ( prior && ( opening || aligned ) ) {
				const auto v = p.beforeForces( prior[a], b == fixed ? nullptr : &prior[b] );
				if ( opening ) {
					incomingPoint = v;
					offset = simd_dot( n, p.before - v );
				} else
					holding = simd_dot( n, v ) >= -bounceMps;
			}
			const float speed = -simd_dot( n, incomingPoint );
			const float rebound = !holding && restitution > 0.f && speed > bounceMps
									  ? std::max( 0.f, restitution * speed + offset )
									  : 0.f;
			p.set( e, n, x, y, rebound, p.penetration );
			centreA += p.ra;
			centreB += p.rb;
			centreExternal += p.external;
			meanTarget += p.target;
			meanDepth += p.penetration;
			if ( !i || simd_dot( incomingPoint, n ) < simd_dot( incoming, n ) )
				incoming = incomingPoint;
			if ( !aligned || p.target )
				continue;
			const V3 localA = simd_mul( p.ra, anchors.first );
			const V3 localB = simd_mul( p.rb, anchors.second );
			float best = .0001f;
			unsigned nearest = old->count;
			for ( unsigned j = 0; j < old->count; ++j ) {
				const auto& previous = old->samples[j];
				const float cost = std::max( simd_length_squared( previous.localAM.vector() - localA ),
											 simd_length_squared( previous.localBM.vector() - localB ) );
				if ( !( used & ( 1u << j ) ) && cost < best ) {
					nearest = j;
					best = cost;
				}
			}
			if ( nearest == old->count )
				continue;
			used |= 1u << nearest;
			const V3 guess = old->samples[nearest].impulse.vector();
			p.load = std::max( 0.f, simd_dot( n, guess ) );
			p.tangent = disc( guess - n * p.load, p.friction * p.load );
		}
		if ( count > 1 ) {
			centreA /= float( count );
			centreB /= float( count );
			centreExternal /= float( count );
			meanTarget /= float( count );
			meanDepth /= float( count );
			centreInverse = 1.f / simd_dot( n, e.change( centreA, centreB, n ) );
		}
	}
	// First update the common pressure mode of the manifold. Equal
	// increments have exactly the same wrench as a single impulse at the
	// centroid. Corner iterations still resolve tipping and edge loading.
	void balance( const Ends& e, bool split ) {
		if ( count < 2 )
			return;
		const float speed = split ? simd_dot( n, e.drift( centreA, centreB ) )
								  : simd_dot( n, e.velocity( centreA, centreB ) - centreExternal );
		float share = ( ( split ? meanDepth : meanTarget ) - speed ) * centreInverse / float( count );
		if ( share < 0.f )
			for ( unsigned i = 0; i < count; ++i )
				share = std::max( share, -( split ? samples[i].projection : samples[i].load ) );
		if ( !share )
			return;
		if ( split )
			e.project( centreA, centreB, n * ( float( count ) * share ) );
		else
			e.apply( centreA, centreB, n * ( float( count ) * share ) );
		for ( unsigned i = 0; i < count; ++i )
			( split ? samples[i].projection : samples[i].load ) += share;
	}
	void warm( const Ends& e ) const {
		for ( unsigned k = 0; k < count; ++k ) {
			const auto& p = samples[k];
			if ( p.load > 0.f )
				e.apply( p.ra, p.rb, n * p.load + p.tangent );
		}
	}
	void solve( const Ends& e ) {
		balance( e, false );
		for ( unsigned k = 0; k < count; ++k )
			samples[k].solve( e, n, x, y );
	}
	void separate( const Ends& e ) {
		balance( e, true );
		for ( unsigned k = 0; k < count; ++k )
			samples[k].separate( e, n );
	}
};

struct Joint {
	unsigned a, b;
	V3 ra, rb, axis[3], inverse, load, correction;
	float errorM;
	bool broken, internal;
	void prepare( const DistanceConstraint& link, const Body* bodies, const Ends& e ) {
		internal = &e.a == &e.b;
		if ( internal ) {
			load = correction = {};
			return;
		}
		ra = .01f * simd_act( simd_quaternion( bodies[a].rotation ), link.anchorACm );
		rb = b == fixed ? V3{} : .01f * simd_act( simd_quaternion( bodies[b].rotation ), link.anchorBCm );
		const V3 other = b == fixed ? link.anchorBCm : bodies[b].positionCm;
		const V3 d = .01f * ( bodies[a].positionCm - other ) + ra - rb;
		load = correction = {};
		if ( link.distanceCm == 0 ) {
			errorM = simd_length( d );
			axis[0] = { 1, 0, 0 };
			axis[1] = { 0, 1, 0 };
			axis[2] = { 0, 0, 1 };
		} else {
			const float length = simd_length( d );
			errorM = length - .01f * link.distanceCm;
			axis[0] = length > 0.f ? d / length : V3{ 1, 0, 0 };
		}
		for ( int i = 0; i < ( link.distanceCm == 0 ? 3 : 1 ); ++i )
			inverse[i] = 1.f / simd_dot( axis[i], e.change( ra, rb, axis[i] ) );
	}
	void solve( const DistanceConstraint& link, const Ends& e, float remaining ) {
		if ( internal )
			return;
		const int count = link.distanceCm == 0 ? 3 : 1;
		for ( int i = 0; i < count; ++i ) {
			const float speed = simd_dot( axis[i], e.velocity( ra, rb ) );
			const float slack = link.tensionOnly && errorM < 0 && remaining > 0 ? -errorM / remaining : 0.f;
			if ( link.tensionOnly && errorM < 0 && !remaining )
				continue;
			const float next = load[i] + ( slack - speed ) * inverse[i];
			const float force = link.tensionOnly ? std::min( 0.f, next ) : next;
			e.apply( ra, rb, ( force - load[i] ) * axis[i] );
			load[i] = force;
		}
	}
	bool overloaded( const DistanceConstraint& link ) const {
		return link.breakImpulseNs > 0.f && simd_length( load ) > link.breakImpulseNs;
	}
	void separate( const DistanceConstraint& link, const Body* bodies, const Ends& e ) {
		if ( internal )
			return;
		const V3 other = b == fixed ? link.anchorBCm : bodies[b].positionCm;
		const V3 d = .01f * ( bodies[a].positionCm - other ) + ra - rb;
		for ( int i = 0; i < ( link.distanceCm == 0 ? 3 : 1 ); ++i ) {
			const float error = link.distanceCm == 0 ? d[i] : errorM;
			const float shift = simd_dot( axis[i], e.drift( ra, rb ) );
			const float next = correction[i] - ( .9f * error + shift ) * inverse[i];
			const float solve = link.tensionOnly ? std::min( 0.f, next ) : next;
			e.project( ra, rb, ( solve - correction[i] ) * axis[i] );
			correction[i] = solve;
		}
	}
};

// Implicit midpoint in principal coordinates. Rotation and angular
// momentum share the same local stage. Fast asymmetric bodies get local
// dyadic intervals, so an unrelated spinner never subdivides the world.
struct RotationStage {
	V4 initial;
	V3 spin, turn, finalSpin;
	void set( V4 q0, V3 w0, V3 moment, float dt ) {
		initial = q0;
		spin = finalSpin = w0;
		turn = dt * spin;
		if ( simd_length_squared( turn ) < 1.e-8f )
			return;
		const auto q = simd_quaternion( initial );
		const V3 w = simd_act( simd_conjugate( q ), spin );
		const V3 scale = ( .5f * dt ) * ( moment.yzx - moment.zxy ) / moment;
		if ( simd_length_squared( scale * w.yzx * w.zxy ) < 1.e-14f * simd_length_squared( w ) )
			return; // Exact exponential for principal-axis rotation.
		V3 mid = w;
		for ( unsigned i = 0; i < 8; ++i ) {
			const V3 next = w + scale * mid.yzx * mid.zxy;
			if ( simd_all( next == mid ) )
				break;
			mid = next;
		}
		const V3 residual = ( w + scale * mid.yzx * mid.zxy ) - mid;
		const float speed = simd_length( mid );
		if ( speed > 0 && simd_length_squared( residual ) < 1.e-10f * speed * speed ) {
			turn = simd_act( q, mid ) * ( 2.f * atanf( .5f * speed * dt ) / speed );
			const auto end = simd_quaternion( rotate( initial, turn ) );
			finalSpin = simd_act( end, 2.f * mid - w );
		}
	}
	// A fixed component's angular momentum is generally not diagonal in
	// its authored frame. Use the same midpoint and Cayley increment
	// with its full symmetric inertia tensor.
	void set( V4 q0, V3 w0, const Axes& tensor, const Axes& inverse, float dt ) {
		initial = q0;
		spin = finalSpin = w0;
		turn = dt * spin;
		if ( simd_length_squared( turn ) < 1.e-8f )
			return;
		const auto q = simd_quaternion( initial );
		const V3 w = simd_act( simd_conjugate( q ), spin );
		const auto refine = [&]( V3 mid ) {
			return w + ( .5f * dt ) * simd_mul( inverse, simd_cross( simd_mul( tensor, mid ), mid ) );
		};
		if ( simd_length_squared( refine( w ) - w ) < 1.e-14f * simd_length_squared( w ) )
			return; // Preserve the exact principal-axis sweep, including orbital offsets.
		V3 mid = w;
		for ( int i = 0; i < 8; ++i ) {
			const auto next = refine( mid );
			if ( simd_all( next == mid ) )
				break;
			mid = next;
		}
		const float speed = simd_length( mid );
		if ( speed > 0 && simd_length_squared( refine( mid ) - mid ) < 1.e-10f * speed * speed ) {
			turn = simd_act( q, mid ) * ( 2.f * atanf( .5f * speed * dt ) / speed );
			finalSpin = simd_act( simd_quaternion( rotate( initial, turn ) ), 2.f * mid - w );
		}
	}
};
struct Drift {
	Path motion;
	V3 orbitCm;
	Bounds bounds;
	V3 finalSpin;
	float begin, stop;
	bool connected;
	unsigned stages;
	RotationStage rotation[maxRotationStages];
	void prepare( const Body& body, float dt ) {
		motion = path( body, dt );
		orbitCm = {};
		finalSpin = body.angularRadS;
		stages = 1;
		const float square = simd_length_squared( motion.turn );
		const V3 h = body.shape.halfCm;
		if ( square > 1.e-8f && !simd_all( h == h.x ) ) {
			while ( stages < std::size( rotation ) && square > .0625f * stages * stages )
				stages *= 2;
			V4 q = body.rotation;
			const V3 sizes = h * h;
			const V3 moment = sizes.yzx + sizes.zxy;
			float arc = 0.f;
			for ( unsigned i = 0; i < stages; ++i ) {
				auto& s = rotation[i];
				s.set( q, finalSpin, moment, dt / stages );
				arc += simd_length( s.turn );
				finalSpin = s.finalSpin;
				if ( i + 1 < stages )
					q = rotate( q, s.turn );
			}
			motion.turn = rotation[0].turn;
			motion.arcCm = arc * simd_length( h );
		}
		bounds = motion.bounds();
		begin = 0.f;
		stop = 1.f;
		connected = false;
	}
	void component( const Body& body, const Weld& weld, V3 armCm, V3 travel, const RotationStage* path,
					unsigned count, float arc ) {
		connected = true;
		orbitCm = armCm;
		stages = count;
		for ( unsigned i = 0; i < count; ++i ) {
			rotation[i] = path[i];
			rotation[i].initial = compose( path[i].initial, weld.rotation );
		}
		finalSpin = path[count - 1].finalSpin;
		motion.travel = travel;
		motion.turn = path[0].turn;
		motion.arcCm =
			arc * ( simd_length( armCm ) + ( motion.initial.sphere ? 0.f : simd_length( body.shape.halfCm ) ) );
		motion.sourceRotation = motion.arcCm == 0.f ? body.rotation : V4{};
		bounds = motion.bounds();
	}
	Path interval( unsigned index, unsigned count ) const {
		const float t = float( index ) / count;
		if ( stages == 1 )
			return motion.slice( t, 1.f / count );
		const unsigned i = index * stages / count;
		const auto& s = rotation[i];
		Frame f = motion.initial;
		f.centre += t * motion.travel;
		f.axes = simd_matrix3x3( simd_quaternion( rotate( s.initial, s.turn * ( t * stages - i ) ) ) );
		const V3 turn = s.turn * ( float( stages ) / count );
		return { f, motion.travel / float( count ), turn, simd_length( turn ) * simd_length( f.half ) };
	}
	OrbitPath orbit( unsigned index, unsigned count ) const {
		auto segment = interval( index, count );
		if ( !simd_any( orbitCm != V3{} ) )
			return { segment, {} };
		const float t = float( index ) / count;
		const unsigned i = index * stages / count;
		const auto& s = rotation[i];
		const auto q = simd_quaternion( rotate( s.initial, s.turn * ( t * stages - i ) ) );
		const auto start = simd_conjugate( simd_quaternion( rotation[0].initial ) );
		const V3 r = index ? simd_act( simd_mul( q, start ), orbitCm ) : orbitCm;
		segment.initial.centre += r - orbitCm;
		segment.arcCm =
			simd_length( segment.turn ) *
			( simd_length( r ) + ( segment.initial.sphere ? 0.f : simd_length( segment.initial.half ) ) );
		return { segment, r };
	}
	void advance( Body& body, float t ) const {
		if ( body.asleep || t <= 0.f )
			return;
		const auto start = body.rotation;
		const auto prior = body.angularRadS;
		body.positionCm += t * motion.travel;
		if ( stages == 1 ) {
			body.rotation = rotate( body.rotation, t * motion.turn );
			body.angularRadS += t * ( finalSpin - body.angularRadS );
		} else {
			const unsigned i = std::min( stages - 1, unsigned( t * stages ) );
			const auto& s = rotation[i];
			const float u = t * stages - i;
			body.rotation = rotate( s.initial, u * s.turn );
			body.angularRadS = s.spin + u * ( s.finalSpin - s.spin );
		}
		if ( simd_any( orbitCm != V3{} ) ) {
			const auto delta =
				simd_mul( simd_quaternion( body.rotation ), simd_conjugate( simd_quaternion( start ) ) );
			const V3 r = simd_act( delta, orbitCm );
			body.positionCm += r - orbitCm;
			body.velocityMps += .01f * ( simd_cross( body.angularRadS, r ) - simd_cross( prior, orbitCm ) );
		}
	}
};
struct Island {
	unsigned parent;
	bool awake, supported, disturbed, maySleep;
	unsigned retry = 0;
};
struct Candidate {
	unsigned a, b;
	const Target* target;
};
struct PairResult {
	Gap gap;
	Patch patch;
	float time;
};
struct InlineBatch {
	template <class Work> void operator()( unsigned count, const Work& work ) const {
		for ( unsigned i = 0; i < count; ++i )
			work( i );
	}
};

// Immutable snapshot for one batch. Pose and candidate storage outlive
// the synchronous join. No worker writes bodies, contact lists, state
// caches, links or event order. Each index owns a distinct output.
struct Narrowphase {
	static constexpr unsigned grain = 64, threshold = 2 * grain, capacity = 16 * grain;
	std::span<const Candidate> candidates;
	std::span<const Drift> paths;
	float now, span;
	bool sweeping;
	static float intervalHit( const auto& left, const auto& right, bool first = true ) {
		if ( left.arcCm + right.arcCm + simd_length( left.travel - right.travel ) < skinCm )
			return 2.f;
		Gap start = distance( left.initial, right.initial );
		// Only the beginning of the whole sweep has had a support solve.
		// A later angular segment may begin within the skin on approach.
		const float clearance = first ? skinCm : toleranceCm;
		if ( start.cm <= clearance ) {
			if ( left.arcCm + right.arcCm < clearance )
				return 2.f;
			const auto initial = manifold( left.initial, right.initial, start );
			for ( unsigned i = 0; i < initial.count; ++i ) {
				const auto p = initial.spots[i].point;
				if ( simd_dot( pointTravel( left, p ) - pointTravel( right, p ), start.n ) <= 0.f )
					return 2.f;
			}
			return reentry( left, right, 1.f, start, clearance );
		}
		Gap impact;
		if ( left.initial.sphere && !left.arcCm && !right.arcCm )
			return castBall( left, right, 1.f, impact );
		if ( right.initial.sphere && !right.arcCm && !left.arcCm )
			return castBall( right, left, 1.f, impact );
		return arrival( left, right, 1.f, impact );
	}

	static float sweptHit( const Drift& a, const Path& right, const Drift* b = nullptr ) {
		const unsigned n = std::max( a.stages, b ? b->stages : 1u );
		if ( simd_any( a.orbitCm != V3{} ) || ( b && simd_any( b->orbitCm != V3{} ) ) ) {
			for ( unsigned i = 0; i < n; ++i ) {
				const auto segment =
					b ? b->orbit( i, n ) : OrbitPath{ right.slice( float( i ) / n, 1.f / n ), {} };
				const float t = intervalHit( a.orbit( i, n ), segment, i == 0 );
				if ( t <= 1.f )
					return ( i + t ) / n;
			}
			return 1.f;
		}
		if ( n == 1 )
			return intervalHit( a.motion, right );
		for ( unsigned i = 0; i < n; ++i ) {
			const auto segment = b ? b->interval( i, n ) : right.slice( float( i ) / n, 1.f / n );
			const float t = intervalHit( a.interval( i, n ), segment, i == 0 );
			if ( t <= 1.f )
				return ( i + t ) / n;
		}
		return 1.f;
	}

	void evaluate( unsigned i, PairResult& result ) const noexcept {
		const auto& c = candidates[i];
		const auto& a = paths[c.a];
		const auto* b = c.b == fixed ? nullptr : &paths[c.b];
		if ( sweeping ) {
			const auto right = b ? b->motion : c.target->motion.slice( now, span );
			result.time = sweptHit( a, right, b );
		} else {
			const Frame other = b ? b->motion.initial : c.target->motion.at( now );
			result.gap = distance( a.motion.initial, other, skinCm );
			result.patch.count = 0;
			if ( result.gap.cm <= skinCm )
				result.patch = manifold( a.motion.initial, other, result.gap );
		}
	}
	template <class Batch> void execute( Batch& run, std::span<PairResult> results ) const {
		const unsigned count = unsigned( candidates.size() );
		if ( count < threshold ) {
			for ( unsigned i = 0; i < count; ++i )
				evaluate( i, results[i] );
			return;
		}
		const unsigned chunks = ( count + grain - 1 ) / grain;
		std::array<bool, capacity / grain> done{};
		run( chunks, [&]( unsigned index ) noexcept {
			if ( index >= chunks )
				return;
			const unsigned begin = index * grain;
			const unsigned end = std::min( count, begin + grain );
			for ( unsigned i = begin; i < end; ++i )
				evaluate( i, results[i] );
			done[index] = true;
		} );
		for ( unsigned i = 0; i < chunks; ++i )
			if ( !done[i] )
				throw std::logic_error( "Rigid batch did not finish" );
	}
};
struct Scratch {
	WeldMap weld;
	Candidate pairs[Narrowphase::capacity];
	PairResult results[Narrowphase::capacity];
	Tree scenery;
	Lookup<4096> support;
	Lookup<8192> events;
	Motion motion[maxBodies + 1];
	Velocity halfKick[maxBodies];
	Drift drift[maxBodies];
	unsigned order[maxBodies];
	Island groups[maxBodies];
	uint64_t supports[maxBodies];
	Joint joints[maxBodies];
	Contact contacts[maxPairs];
	unsigned contactCount;
};

template <class Batch, class Surface> struct Step {
	State& state;
	Scratch& scratch;
	V3 gravity;
	bool activeOnly;
	Batch& run;
	const Surface& scale;
	Travel* travel = nullptr;
	float now = 0;
	unsigned rootOf( unsigned index ) {
		auto* sets = scratch.groups;
		while ( sets[index].parent != index ) {
			sets[index].parent = sets[sets[index].parent].parent;
			index = sets[index].parent;
		}
		return index;
	}
	void join( unsigned a, unsigned b ) {
		if ( b != fixed ) {
			a = rootOf( a );
			b = rootOf( b );
			scratch.groups[std::max( a, b )].parent = std::min( a, b );
		}
	}
	void start( std::span<const Collider> colliders ) {
		scratch.scenery.build( colliders, {} );
		for ( unsigned i = 0; i < state.count; ++i ) {
			auto& body = state.bodies[i];
			checkBody( body );
			scratch.scenery.reserveId( body.id );
		}
		for ( unsigned i = 0; i < state.count; ++i ) {
			const auto& b = state.bodies[i];
			if ( ( !b.asleep && state.islands[i] ) ||
				 ( b.asleep && ( simd_any( b.velocityMps != V3{} ) || simd_any( b.angularRadS != V3{} ) ||
								 ( activeOnly && !state.islands[i] ) ) ) )
				state.wakeIsland( i );
		}
		scratch.events.reset();
		scratch.motion[fixed] = {};
		for ( unsigned j = 0; j < state.jointCount; ++j ) {
			auto& row = scratch.joints[j];
			const auto& link = state.joints[j];
			row.a = state.index( link.a );
			row.b = state.index( link.b );
			if ( row.a == fixed || ( link.b && row.b == fixed ) )
				throw std::logic_error( "Missing rigid joint endpoint" );
			row.broken = false;
		}
		if ( simd_any( state.gravity != gravity ) ) {
			for ( unsigned i = 0; i < state.count; ++i )
				state.wake( i );
			state.gravity = gravity;
			state.warmCount = 0;
		}
	}

	// Build one angular trajectory per component and retain the precise
	// centre arc of every child for both broad and narrow phases.
	void componentPaths( float dt ) {
		const auto& map = scratch.weld;
		for ( unsigned i = 0; i < map.count; ++i ) {
			const auto& g = map.groups[i];
			const auto& root = state.bodies[g.root];
			if ( root.asleep )
				continue;
			const auto v = root.velocityMps - simd_cross( root.angularRadS, map.offsetM[g.root] );
			const auto travel = v * ( 100.f * dt );
			const float square = simd_length_squared( dt * root.angularRadS );
			RotationStage stages[maxRotationStages];
			unsigned n = 1;
			while ( n < std::size( stages ) && square > .0625f * n * n )
				n *= 2;
			V4 q = g.orientation;
			V3 w = root.angularRadS;
			float arc = 0.f;
			for ( unsigned k = 0; k < n; ++k ) {
				stages[k].set( q, w, g.moment, g.inverse, dt / n );
				arc += simd_length( stages[k].turn );
				w = stages[k].finalSpin;
				if ( k + 1 < n )
					q = rotate( q, stages[k].turn );
			}
			for ( unsigned j = g.start; j < g.end; ++j ) {
				const auto k = map.order[j];
				scratch.drift[k].component( state.bodies[k], state.welds[k], 100.f * map.offsetM[k], travel,
											stages, n, arc );
			}
		}
	}
	// The static/kinematic tree covers the entire tick. Dynamic proxies
	// use a short one-axis sweep and prune. Order dynamic pairs by stable
	// identity so a broadphase axis crossing cannot reverse the normal.
	template <class Visit> void pairs( bool sweeping, Visit&& visit ) {
		auto* order = scratch.order;
		auto* drift = scratch.drift;
		const float span = sweeping ? 1.f - now : 0.f;
		if ( state.weldCount )
			scratch.weld.align( state );
		unsigned count = 0;
		auto flush = [&] {
			const Narrowphase work{ { scratch.pairs, count }, { drift, state.count }, now, span, sweeping };
			work.execute( run, { scratch.results, count } );
			for ( unsigned i = 0; i < count; ++i )
				visit( scratch.pairs[i], scratch.results[i] );
			count = 0;
		};
		auto enqueue = [&]( unsigned a, unsigned b, const Target* target ) {
			auto& pair = scratch.pairs[count++];
			pair.a = a;
			pair.b = b;
			pair.target = target;
			if ( count == Narrowphase::capacity )
				flush();
		};
		for ( unsigned i = 0; i < state.count; ++i ) {
			order[i] = i;
			drift[i].prepare( state.bodies[i],
							  state.weldCount && state.welds[i].group ? 0.f : SimulationTick * span );
		}
		if ( state.weldCount && sweeping )
			componentPaths( span * SimulationTick );
		std::sort( order, order + state.count, [&]( unsigned i, unsigned j ) {
			const float x = drift[i].bounds.low.x, y = drift[j].bounds.low.x;
			return x < y || ( x == y && state.bodies[i].id < state.bodies[j].id );
		} );
		for ( unsigned i = 0; i < state.count; ++i ) {
			const unsigned a = order[i];
			const Body& first = state.bodies[a];
			const auto& range = drift[a].bounds;
			if ( !activeOnly || !first.asleep )
				scratch.scenery.visit( range, [&]( const Target& target ) {
					if ( !acceptsPair( first, target ) )
						return;
					if ( sweeping && first.asleep && !target.motion.arcCm &&
						 !simd_any( target.motion.travel != V3{} ) )
						return;
					enqueue( a, fixed, &target );
				} );
			for ( unsigned j = i + 1; j < state.count; ++j ) {
				const unsigned b = order[j];
				if ( drift[b].bounds.low.x > range.high.x )
					break;
				const auto& second = state.bodies[b];
				if ( state.weldCount && scratch.weld.owner[a] == scratch.weld.owner[b] )
					continue;
				if ( ( ( sweeping || activeOnly ) && first.asleep && second.asleep ) ||
					 !acceptsPair( first, second ) || !range.meets( drift[b].bounds ) )
					continue;
				if ( first.id < second.id )
					enqueue( a, b, nullptr );
				else
					enqueue( b, a, nullptr );
			}
		}
		if ( count )
			flush();
	}
	bool collectContacts() {
		bool promoted = false;
		scratch.contactCount = 0;
		std::fill_n( scratch.supports, state.count, 0ull );
		for ( unsigned i = 0; i < state.count; ++i )
			scratch.groups[i] = { i, false, false, false, true };
		if ( state.weldCount )
			for ( unsigned k = 0; k < state.weldCount; ++k ) {
				const unsigned i = scratch.weld.order[k];
				join( i, scratch.weld.owner[i] );
			}
		for ( unsigned j = 0; j < state.jointCount; ++j ) {
			const auto& row = scratch.joints[j];
			if ( !row.broken ) {
				join( row.a, row.b );
				if ( row.b == fixed )
					scratch.groups[row.a].supported = true;
			}
		}
		pairs( false, [&]( const Candidate& candidate, const PairResult& result ) {
			const auto& patch = result.patch;
			if ( !patch.count )
				return;
			const unsigned a = candidate.a, b = candidate.b;
			const auto* target = candidate.target;
			if ( activeOnly && ( state.bodies[a].asleep || ( b != fixed && state.bodies[b].asleep ) ) ) {
				// Include a newly contacted island's previously dormant
				// supporting rows before *any* contact applies an impulse.
				if ( state.bodies[a].asleep )
					state.wakeIsland( a );
				if ( b != fixed && state.bodies[b].asleep )
					state.wakeIsland( b );
				promoted = true;
				return;
			}
			const auto& gap = result.gap;
			const auto& A = scratch.drift[a].motion.initial;
			const auto B = target ? target->motion.at( now ) : scratch.drift[b].motion.initial;
			if ( scratch.contactCount == maxPairs )
				throw std::length_error( "Rigid contact capacity" );
			auto& contact = scratch.contacts[scratch.contactCount++];
			const auto& body = state.bodies[a];
			contact.set( a, b, body, state.bodies, A, B, target, gap, patch, now, scale );
			// Losing just one of several supports can overturn a sleeping
			// object even if it still touches the ground. Hash adjacency
			// without depending on traversal order or simulation origin.
			auto signature = []( uint64_t id ) {
				uint64_t x = id * 0x9e3779b97f4a7c15ULL;
				return ( x ^ ( x >> 29 ) ) * 0x94d049bb133111ebULL;
			};
			scratch.supports[a] ^= signature( contact.other );
			if ( b != fixed )
				scratch.supports[b] ^= signature( body.id );
			join( a, b );
			auto& group = scratch.groups[a];
			if ( target ) {
				group.supported |= simd_dot( gap.n, gravity ) < 0.f;
				group.disturbed |= simd_any( target->v != V3{} ) || simd_any( target->spin != V3{} );
			}
			group.disturbed |= gap.cm < -skinCm;
		} );
		return promoted;
	}
	void collect() {
		// A retry is possible only after at least one sleeping island
		// became active. All complete batches are merged in source order.
		while ( collectContacts() ) {
		}
		for ( unsigned i = 0; i < state.count; ++i ) {
			const auto& body = state.bodies[i];
			if ( activeOnly && body.asleep )
				continue;
			const auto& group = scratch.groups[i];
			auto& root = scratch.groups[rootOf( i )];
			root.awake |=
				!body.asleep || simd_any( body.velocityMps != V3{} ) || simd_any( body.angularRadS != V3{} );
			root.supported |= group.supported;
			root.disturbed |= group.disturbed || ( body.asleep && state.supports[i] != scratch.supports[i] );
		}
		for ( unsigned i = 0; i < state.count; ++i ) {
			auto& body = state.bodies[i];
			const auto& group = scratch.groups[rootOf( i )];
			if ( !activeOnly && body.asleep &&
				 ( group.awake || group.disturbed || ( !group.supported && simd_any( gravity != V3{} ) ) ) )
				state.wake( i );
		}
	}
	void rest() {
		for ( unsigned i = 0; i < state.count; ++i ) {
			auto& body = state.bodies[i];
			if ( body.asleep )
				continue;
			const float speed = simd_length( body.velocityMps ) +
								.01f * simd_length( body.angularRadS ) * simd_length( body.shape.halfCm );
			auto& group = scratch.groups[rootOf( i )];
			if ( speed > .016f || ( !group.supported && ( speed > 0 || simd_any( gravity != V3{} ) ) ) )
				group.disturbed = true;
		}
		for ( unsigned i = 0; i < state.count; ++i ) {
			auto& body = state.bodies[i];
			if ( body.asleep )
				continue;
			auto& group = scratch.groups[rootOf( i )];
			body.sleepTicks = group.disturbed ? 0 : std::min( quietTicks, 1u + body.sleepTicks );
			group.maySleep &= body.sleepTicks >= quietTicks;
		}
		for ( unsigned i = 0; i < state.count; ++i ) {
			auto& body = state.bodies[i];
			if ( activeOnly && body.asleep )
				continue;
			if ( !body.asleep && scratch.groups[rootOf( i )].maySleep ) {
				state.slept[state.sleepCount++] = body.id;
				body.asleep = true;
				body.velocityMps = {};
				body.angularRadS = {};
			}
			state.supports[i] = body.asleep ? scratch.supports[i] : 0;
			state.islands[i] = body.asleep ? state.bodies[rootOf( i )].id : 0;
		}
	}

	Ends ends( unsigned a, unsigned b ) {
		if ( !state.weldCount )
			return { scratch.motion[a], scratch.motion[b] };
		const auto& w = scratch.weld;
		return { scratch.motion[w.owner[a]], scratch.motion[w.owner[b]], w.offsetM[a], w.offsetM[b] };
	}
	void record( const Contact& c, bool remember, float fraction, const Ends& e ) {
		const Body& body = state.bodies[c.a];
		V3 impulse{}, arm{}, otherArm{}, torqueA{}, torqueB{};
		const bool measured =
			state.weldCount && ( state.welds[c.a].group || ( c.b != fixed && state.welds[c.b].group ) );
		float load = 0.f;
		double loss = 0., sliding = 0.;
		for ( unsigned i = 0; i < c.count; ++i ) {
			const auto& p = c.samples[i];
			const V3 j = c.n * p.load + p.tangent;
			impulse += j;
			if ( measured ) {
				torqueA += simd_cross( p.ra, j );
				torqueB -= simd_cross( p.rb, j );
			}
			arm += p.ra * p.load;
			otherArm += p.rb * p.load;
			load += p.load;
			// Signed work of the net reaction, including the warm start
			// only once. At a boundary assign all impulses (including the
			// force kick) their common pre/post velocities. A stationary
			// support cannot gain fracture energy from its own weight.
			V3 before = p.before;
			const auto after = p.relative( e );
			// A quiet but sliding support can still be accelerating.
			// At the final solve, keep the island active if the friction
			// bound is exhausted and the remaining slip would cross the
			// contact skin in one quiet interval.
			if ( remember && fraction == 1.f && p.load > 0.f ) {
				const float limit = p.friction * p.load;
				constexpr float slack = 8.f * std::numeric_limits<float>::epsilon();
				constexpr float slow = .01f * skinCm / ( quietTicks * SimulationTick );
				if ( simd_length_squared( p.tangent ) >= ( 1.f - slack ) * limit * limit &&
					 simd_length_squared( after - c.n * simd_dot( after, c.n ) ) > slow * slow )
					scratch.groups[rootOf( c.a )].disturbed = true;
			}
			V3 size = simd_abs( p.before ) + simd_abs( after );
			if ( remember ) {
				before = p.beforeForces( body, c.b == fixed ? nullptr : &state.bodies[c.b] );
				size += simd_abs( scratch.halfKick[c.a].at( p.ra ) );
				if ( c.b != fixed )
					size += simd_abs( scratch.halfKick[c.b].at( p.rb ) );
			}
			// A support cancels gravity in float. The residual at an
			// endpoint can be smaller than a few ulps of the terms being
			// cancelled. Test each velocity component independently so
			// that a normal reaction cannot erase small, real slip.
			constexpr float u = .5f * std::numeric_limits<float>::epsilon();
			constexpr float gamma8 = ( 8.f * u ) / ( 1.f - 8.f * u );
			auto speedSum = before + after;
			if ( remember && p.target > 0.f ) {
				// For an actual rebound, contract the normal impulse
				// with velocities at the impact instant. The force kick
				// follows an opening impact and precedes a closing one.
				const auto offset = simd_dot( c.n, p.before - before );
				speedSum += ( fraction == 0.f ? -offset : offset ) * c.n;
			}
			for ( int axis = 0; axis < 3; ++axis ) {
				if ( std::abs( speedSum[axis] ) <= gamma8 * size[axis] )
					continue;
				loss -= .5 * double( j[axis] ) * speedSum[axis];
				sliding -= .5 * double( p.tangent[axis] ) * speedSum[axis];
			}
		}
		if ( load <= 0.f )
			return;
		const auto anchors = c.charts( state.bodies, fraction );
		if ( remember ) {
			auto& support = state.warm[state.warmCount++];
			support.a = body.id;
			support.b = c.other;
			support.normal = c.n;
			support.count = 0;
			for ( unsigned i = 0; i < c.count; ++i ) {
				const auto& p = c.samples[i];
				if ( p.load > 0 && !p.target )
					support.samples[support.count++] = { simd_mul( p.ra, anchors.first ),
														 simd_mul( p.rb, anchors.second ),
														 c.n * p.load + p.tangent };
			}
			if ( !support.count )
				--state.warmCount;
		}
		auto& slot = scratch.events.get( state.events, body.id, c.other );
		if ( !slot ) {
			if ( state.eventCount == maxEvents )
				throw std::length_error( "Rigid event capacity" );
			slot = ++state.eventCount;
			if ( state.materialLoads )
				for ( auto& v : state.reactions[slot - 1] )
					v = V3{};
			state.events[slot - 1] = { body.id,	 c.other,	 body.positionCm + arm * ( 100.f / load ),
									   c.n,		 c.incoming, {},
									   fraction, 0.f };
			// Use relative arms to preserve small coordinates in a rebased
			// scene. A material point follows the first loaded patch, not
			// the body pose after the remaining drift and projection.
			auto& event = state.events[slot - 1];
			const auto& [axesA, axesB] = anchors;
			event.firstRotationA = body.rotation;
			if ( c.surface ) {
				const auto q = c.surface->motion.sourceRotation;
				event.firstRotationB = simd_any( q != V4{} ) ? q : simd_quaternion( axesB ).vector;
			} else
				event.firstRotationB = state.bodies[c.b].rotation;
			event.workAtContact = loss > 0. || sliding > 0.;
			event.localPointACm = simd_mul( arm * ( 100.f / load ), axesA );
			event.localPointBCm = simd_mul( otherArm * ( 100.f / load ), axesB );
			event.materialB = c.surface ? c.surface->material : state.bodies[c.b].material;
			event.frictionB = c.surface ? c.surface->friction : state.bodies[c.b].friction;
			event.restitutionB = c.surface ? c.surface->restitution : state.bodies[c.b].restitution;
		} else if ( loss != 0. || sliding != 0. ) {
			// The pair shares a signed budget across phases. A later
			// contribution must never finance an earlier release.
			state.events[slot - 1].workAtContact = false;
		}
		if ( measured ) {
			auto& r = state.reactions[slot - 1];
			r[0] = r[0].vector() + simd_mul( impulse, anchors.first );
			r[1] = r[1].vector() + simd_mul( torqueA, anchors.first );
			r[2] = r[2].vector() - simd_mul( impulse, anchors.second );
			r[3] = r[3].vector() + simd_mul( torqueB, anchors.second );
		}
		state.events[slot - 1].impulseNs += impulse;
		state.events[slot - 1].dissipatedJ += float( loss );
		state.events[slot - 1].slidingJ += float( sliding );
	}

	// Kick on either side of the drift. Contact impulses during the
	// drift re-use neither gravity nor the support impulse from the last
	// half step. Position projection runs once at the final pose.
	void solve( bool boundary, bool final ) {
		collect();
		if ( boundary && !final && state.weldCount && scratch.contactCount )
			scratch.weld.projectIncoming( state, scratch.motion );
		// A broken row can redistribute load through a chain. Keep the
		// incoming velocity and applied forces intact until a solve commits.
		const auto begin = [&]( unsigned i ) {
			auto& motion = scratch.motion[i];
			motion.set( state.bodies[i], scratch.drift[i].motion.initial );
			if ( boundary ) {
				motion.speed.v += scratch.halfKick[i].v;
				motion.speed.w += scratch.halfKick[i].w;
			}
		};
		for ( unsigned i = 0; i < state.count; ++i )
			if ( !state.bodies[i].asleep )
				begin( i );
		if ( state.weldCount )
			scratch.weld.reduce( state, scratch.motion, []( unsigned ) { return true; } );
		if ( boundary && state.warmCount ) {
			scratch.support.reset();
			for ( unsigned i = 0; i < state.warmCount; ++i ) {
				const auto& s = state.warm[i];
				scratch.support.get( state.warm, s.a, s.b ) = i + 1;
			}
		}
		for ( unsigned i = 0; i < scratch.contactCount; ++i ) {
			auto& c = scratch.contacts[i];
			if ( state.bodies[c.a].asleep )
				continue;
			const auto slot = boundary && state.warmCount
								  ? scratch.support.get( state.warm, state.bodies[c.a].id, c.other )
								  : 0u;
			c.prepare( ends( c.a, c.b ), slot ? state.warm + slot - 1 : nullptr,
					   boundary ? state.bodies : nullptr, !final && boundary );
		}
		if ( boundary )
			state.warmCount = 0;
		for ( unsigned j = 0; j < state.jointCount; ++j ) {
			auto& row = scratch.joints[j];
			if ( !row.broken && !state.bodies[row.a].asleep )
				row.prepare( state.joints[j], state.bodies, ends( row.a, row.b ) );
		}
		auto visit = [&]( auto&& apply ) {
			for ( unsigned i = 0; i < scratch.contactCount; ++i ) {
				auto& c = scratch.contacts[i];
				if ( !state.bodies[c.a].asleep )
					apply( c, ends( c.a, c.b ) );
			}
		};
		if ( boundary )
			visit( []( auto& c, auto e ) { c.warm( e ); } );
		const float remaining = ( 1.f - now ) * SimulationTick;
		auto iterate = [&]( auto selected ) {
			for ( unsigned pass = 0; pass < velocityPasses; ++pass ) {
				for ( unsigned j = 0; j < state.jointCount; ++j ) {
					auto& row = scratch.joints[j];
					if ( !row.broken && !state.bodies[row.a].asleep && selected( row.a ) )
						row.solve( state.joints[j], ends( row.a, row.b ), remaining );
				}
				visit( [&]( auto& c, auto e ) {
					if ( selected( c.a ) )
						c.solve( e );
				} );
			}
		};
		iterate( []( unsigned ) { return true; } );
		// Only the net impulse after all iterations can release a joint.
		// Retire all current overloads together. A retry always removes
		// at least one row, bounding the number by the original row count.
		for ( unsigned retry = 1; retry <= state.jointCount; ++retry ) {
			bool released = false;
			for ( unsigned j = 0; j < state.jointCount; ++j ) {
				auto& row = scratch.joints[j];
				if ( row.broken || state.bodies[row.a].asleep || !row.overloaded( state.joints[j] ) )
					continue;
				released = row.broken = true;
				auto& group = scratch.groups[rootOf( row.a )];
				group.retry = retry;
				group.disturbed = true;
			}
			if ( !released )
				break;
			// Rebuild only the affected island. Discard provisional joint
			// and contact impulses, including the support warm start. The
			// pre-solve targets, chart positions and contact frames remain valid.
			const auto selected = [&]( unsigned i ) { return scratch.groups[rootOf( i )].retry == retry; };
			for ( unsigned i = 0; i < state.count; ++i )
				if ( !state.bodies[i].asleep && selected( i ) )
					begin( i );
			if ( state.weldCount )
				scratch.weld.reduce( state, scratch.motion, selected );
			for ( unsigned j = 0; j < state.jointCount; ++j ) {
				auto& row = scratch.joints[j];
				if ( !row.broken && selected( row.a ) )
					row.load = {};
			}
			visit( [&]( auto& c, auto ) {
				if ( selected( c.a ) )
					for ( unsigned k = 0; k < c.count; ++k ) {
						c.samples[k].load = 0;
						c.samples[k].tangent = {};
					}
			} );
			iterate( selected );
		}
		if ( final ) {
			for ( int pass = 0; pass < 4; ++pass ) {
				for ( unsigned j = 0; j < state.jointCount; ++j ) {
					auto& row = scratch.joints[j];
					if ( !row.broken && !state.bodies[row.a].asleep )
						row.separate( state.joints[j], state.bodies, ends( row.a, row.b ) );
				}
				visit( []( auto& c, auto e ) { c.separate( e ); } );
			}
		}
		for ( unsigned i = 0; i < scratch.contactCount; ++i ) {
			const auto& c = scratch.contacts[i];
			if ( !state.bodies[c.a].asleep )
				record( c, boundary, now, ends( c.a, c.b ) );
		}
		for ( unsigned i = 0; i < state.count; ++i ) {
			auto& body = state.bodies[i];
			if ( body.asleep )
				continue;
			if ( state.weldCount && state.welds[i].group ) {
				const auto& m = scratch.motion[scratch.weld.owner[i]];
				const auto arm = scratch.weld.offsetM[i];
				body.velocityMps = m.speed.at( arm );
				body.angularRadS = m.speed.w;
				if ( final ) {
					const auto turn = disc( m.split.w, .25f );
					const auto q = simd_quaternion( rotate( identity, turn ) );
					const auto finalArm = simd_act( q, arm );
					body.positionCm += 100.f * ( m.split.v + ( finalArm - arm ) );
					body.velocityMps = m.speed.at( finalArm );
					body.rotation = rotate( body.rotation, turn );
				}
				continue;
			}
			const auto& m = scratch.motion[i];
			body.velocityMps = m.speed.v;
			body.angularRadS = m.speed.w;
			if ( final ) {
				body.positionCm += 100.f * m.split.v;
				body.rotation = rotate( body.rotation, disc( m.split.w, .25f ) );
			}
		}
	}
	// A contact on an isolated trajectory need not truncate every
	// other body's drift. Try its response locally, then check the
	// outgoing sweep against the complete remaining set. Any potential
	// coupling puts the event back into the chronological shared solve.
	bool independent( unsigned a ) {
		auto& current = scratch.drift[a];
		if ( current.connected )
			return false;
		const float t = current.stop;
		const float fraction = now + ( 1.f - now ) * t;
		Body body = state.bodies[a];
		current.advance( body, t );
		const Frame A = frame( body.positionCm, body.shape, body.rotation );
		const auto bounds = swept( A.centre, A.centre, A.extent() + skinCm );
		Contact contact;
		unsigned touching = 0;
		auto accepts = [&]( const auto& target ) { return acceptsPair( body, target ); };
		scratch.scenery.visit( bounds, [&]( const Target& target ) {
			if ( !accepts( target ) || touching > 1 )
				return;
			const Frame B = target.motion.at( fraction );
			const Gap gap = distance( A, B, skinCm );
			if ( gap.cm > skinCm )
				return;
			const Patch patch = manifold( A, B, gap );
			if ( patch.count && ++touching == 1 )
				contact.set( a, fixed, body, state.bodies, A, B, &target, gap, patch, fraction, scale );
		} );
		if ( touching != 1 )
			return false;
		Motion response;
		response.set( body, A );
		const Ends e{ response, scratch.motion[fixed] };
		contact.prepare( e, nullptr );
		for ( unsigned pass = 0; pass < velocityPasses; ++pass )
			contact.solve( e );
		body.velocityMps = response.speed.v;
		body.angularRadS = response.speed.w;
		Drift outgoing{};
		outgoing.prepare( body, ( 1.f - fraction ) * SimulationTick );
		outgoing.begin = t;
		for ( unsigned i = 0; i < state.count; ++i )
			if ( i != a && accepts( state.bodies[i] ) && outgoing.bounds.meets( scratch.drift[i].bounds ) )
				return false;
		bool another = false;
		scratch.scenery.visit( outgoing.bounds, [&]( const Target& target ) {
			if ( another || !accepts( target ) )
				return;
			const Path other = target.motion.slice( fraction, 1.f - fraction );
			another = Narrowphase::sweptHit( outgoing, other ) < 1.f;
		} );
		if ( another )
			return false;
		if ( travel )
			travel->append( a, state.bodies[a], current, now, fraction );
		current = outgoing;
		state.bodies[a] = body;
		state.wake( a );
		record( contact, false, fraction, e );
		return true;
	}
	void drift() {
		for ( unsigned pass = 0; pass <= maxCoupledHits; ++pass ) {
			auto* paths = scratch.drift;
			pairs( true, [&]( const Candidate& candidate, const PairResult& result ) {
				const auto a = candidate.a, b = candidate.b;
				if ( b != fixed )
					paths[a].connected = paths[b].connected = true;
				const float t = result.time;
				paths[a].stop = std::min( t, paths[a].stop );
				if ( b != fixed )
					paths[b].stop = std::min( t, paths[b].stop );
			} );
			for ( unsigned j = 0; j < state.jointCount; ++j ) {
				const auto& row = scratch.joints[j];
				if ( !row.broken ) {
					paths[row.a].connected = true;
					if ( row.b != fixed )
						paths[row.b].connected = true;
				}
			}
			auto* hits = scratch.order;
			unsigned count = 0;
			for ( unsigned i = 0; i < state.count; ++i )
				if ( paths[i].stop < 1.f )
					hits[count++] = i;
			std::sort( hits, hits + count, [&]( unsigned a, unsigned b ) {
				return paths[a].stop < paths[b].stop ||
					   ( paths[a].stop == paths[b].stop && state.bodies[a].id < state.bodies[b].id );
			} );
			float first = 1.f;
			for ( unsigned k = 0; k < count; ++k )
				if ( !independent( hits[k] ) ) {
					first = paths[hits[k]].stop;
					break;
				}
			// Only a sequence of interacting contacts consumes the cap.
			// Stop at the next swept hit instead of crossing thin geometry.
			const bool clamp = pass == maxCoupledHits;
			if ( clamp && state.weldCount ) {
				const auto& map = scratch.weld;
				for ( unsigned i = 0; i < map.count; ++i ) {
					const auto& g = map.groups[i];
					float stop = 1.f;
					for ( unsigned j = g.start; j < g.end; ++j )
						stop = std::min( stop, paths[map.order[j]].stop );
					for ( unsigned j = g.start; j < g.end; ++j )
						paths[map.order[j]].stop = stop;
				}
			}
			for ( unsigned i = 0; i < state.count; ++i ) {
				auto& p = paths[i];
				const float to = clamp ? p.stop : first;
				if ( travel ) {
					const float start = now + ( 1.f - now ) * p.begin;
					const float end = to == 1.f ? 1.f : now + ( 1.f - now ) * to;
					travel->append( i, state.bodies[i], p, start, end );
				}
				p.advance( state.bodies[i], ( to - p.begin ) / ( 1.f - p.begin ) );
			}
			if ( clamp || first >= 1.f )
				break;
			now += ( 1.f - now ) * first;
			solve( false, false );
		}
		now = 1.f;
	}
	void finish() {
		// Average work is signed per point. Clamp only after accumulating
		// the complete pair across all rows and impact phases.
		for ( unsigned i = 0; i < state.eventCount; ++i ) {
			auto& event = state.events[i];
			event.dissipatedJ = std::max( 0.f, event.dissipatedJ );
			event.slidingJ = std::clamp( event.slidingJ, 0.f, event.dissipatedJ );
		}
		unsigned count = 0;
		for ( unsigned j = 0; j < state.jointCount; ++j )
			if ( scratch.joints[j].broken )
				state.broken[state.brokenCount++] = state.joints[j].id;
			else
				state.joints[count++] = state.joints[j];
		state.jointCount = count;
		rest();
		for ( unsigned i = 0; i < state.count; ++i )
			checkBody( state.bodies[i] );
	}
};
} // namespace rigid
} // namespace orra::physics
