#pragma once
#include "Game/Physics/RigidMass.hpp"
#include "Game/Physics/RigidQuery.hpp"
#include <algorithm>
#include <array>
#include <tuple>

namespace orra::physics {
// A fixed relationship in the rigid component's local frame. Each member
// keeps its own physical material, shape, ID, contacts and fluid sampling.
// A zero group means ordinary free motion. A nonzero group names its root.
struct Weld {
	uint64_t group = 0;
	V3 centreCm{};
	V4 rotation = identity;
};

// A point impulse applied after a solve, in world axes. The scalar
// response along a unit vector is the inverse effective mass in 1/kg.
struct RigidPointResponse {
	float inverseKg;
	V3 armM;
	rigid::Axes inverseInertia;
	V3 deltaMps( V3 impulseNs ) const {
		const auto rotation = simd_mul( inverseInertia, simd_cross( armM, impulseNs ) );
		return inverseKg * impulseNs + simd_cross( rotation, armM );
	}
	float along( V3 axis ) const { return simd_dot( axis, deltaMps( axis ) ); }
};

// Complete solved impulse and its moment about one member centre,
// resolved in that member's material frame at each contact phase.
struct WeldReaction {
	V3 impulseNs{}, momentNms{};
};

namespace rigid {
inline V3 narrow( simd_double3 v ) {
	return V3{ float( v.x ), float( v.y ), float( v.z ) };
}
inline Axes narrow( simd_double3x3 a ) {
	return simd_matrix( narrow( a.columns[0] ), narrow( a.columns[1] ), narrow( a.columns[2] ) );
}
inline V4 compose( V4 world, V4 local ) {
	if ( simd_all( local == identity ) )
		return world;
	return simd_normalize( simd_mul( simd_quaternion( world ), simd_quaternion( local ) ) ).vector;
}
inline Axes rotateTensor( const Axes& basis, const Axes& tensor ) {
	return simd_mul( simd_mul( basis, tensor ), simd_transpose( basis ) );
}

// Products and offsets are SI except for the immutable source coordinates.
// Accumulate about the first member, then translate once to the mass centre.
struct CompoundMass {
	using D = simd_double3;
	double kg{};
	D referenceCm{}, first{}, centreCm{};
	simd_double3x3 tensor{}, inverse{};
	static void translate( simd_double3x3& t, D r, double m ) {
		const double diagonal = m * simd_length_squared( r );
		for ( int k = 0; k < 3; ++k ) {
			t.columns[k] -= r * ( m * r[k] );
			t.columns[k][k] += diagonal;
		}
	}
	void add( const Body& b, V3 localCm, V4 orientation = identity ) {
		const double m = massKg( b );
		if ( kg == 0. )
			referenceCm = wideCoordinates( localCm );
		const D r = .01 * ( wideCoordinates( localCm ) - referenceCm );
		const D d = wideCoordinates( inertiaKgM2( b ) );
		kg += m;
		first += m * r;
		if ( simd_all( orientation == identity ) ) {
			for ( unsigned k = 0; k < 3; ++k )
				tensor.columns[k][k] += d[k];
		} else {
			const auto axes = simd_matrix3x3( simd_quaternion( orientation ) );
			for ( unsigned k = 0; k < 3; ++k ) {
				const D axis = wideCoordinates( axes.columns[k] );
				for ( unsigned j = 0; j < 3; ++j )
					tensor.columns[j] += axis * ( axis[j] * d[k] );
			}
		}
		translate( tensor, r, m );
	}
	void finish() {
		const D centre = first / kg;
		centreCm = referenceCm + 100. * centre;
		translate( tensor, centre, -kg );
		inverse = simd_inverse( tensor );
	}
	D arm( V3 p ) const { return .01 * ( wideCoordinates( p ) - centreCm ); }
	D spin( V3 atCm, D impulse ) const { return simd_mul( inverse, simd_cross( arm( atCm ), impulse ) ); }
};

// One event may follow a split, re-entry or payload change before
// the next solve. Collect only this connected set in stable order.
// Ordinary unlinked points use the existing one-body mass path.
struct PointGroup {
	uint16_t order[maxBodies];
	unsigned count{};
	CompoundMass mass;
	template <class State> void resolve( const State& s, unsigned index ) {
		const uint64_t group = s.welds[index].group;
		for ( unsigned i = 0; i < s.count; ++i )
			if ( s.welds[i].group == group )
				order[count++] = uint16_t( i );
		std::sort( order, order + count, [&]( auto a, auto b ) { return s.bodies[a].id < s.bodies[b].id; } );
		if ( count < 2 || s.bodies[order[0]].id != group )
			throw std::logic_error( "Incomplete point impulse component" );
		for ( unsigned i = 0; i < count; ++i ) {
			const auto& b = s.bodies[order[i]];
			check( b );
			mass.add( b, b.positionCm, b.rotation );
		}
		mass.finish();
	}
	RigidPointResponse response( V3 pointCm ) const {
		return { float( 1. / mass.kg ), narrow( mass.arm( pointCm ) ), narrow( mass.inverse ) };
	}
};

// All indices are temporary, assigned in stable member order. The
// permanent links and immutable local poses live with the rigid state.
struct WeldMap {
	struct Group {
		unsigned start, end, root;
		V4 orientation;
		float inverseKg;
		Axes moment, inverse;
	};
	unsigned order[maxBodies], owner[maxBodies + 1], count;
	Group groups[maxBodies / 2];
	V3 relativeM[maxBodies], offsetM[maxBodies + 1];
	template <class State> void build( const State& s ) {
		count = 0;
		if ( !s.weldCount )
			return;
		unsigned linked = 0;
		for ( unsigned i = 0; i < s.count; ++i ) {
			owner[i] = i;
			offsetM[i] = {};
			if ( s.welds[i].group )
				order[linked++] = i;
		}
		owner[maxBodies] = maxBodies;
		offsetM[maxBodies] = {};
		if ( linked != s.weldCount )
			throw std::logic_error( "Inconsistent welded membership" );
		std::sort( order, order + linked, [&]( unsigned i, unsigned j ) {
			return std::tie( s.welds[i].group, s.bodies[i].id ) < std::tie( s.welds[j].group, s.bodies[j].id );
		} );
		for ( unsigned first = 0; first < linked; ) {
			unsigned end = first;
			const auto root = order[first];
			const auto group = s.welds[root].group;
			CompoundMass m;
			while ( end < linked && s.welds[order[end]].group == group ) {
				const auto k = order[end++];
				m.add( s.bodies[k], s.welds[k].centreCm, s.welds[k].rotation );
			}
			if ( end - first < 2 || s.bodies[root].id != group )
				throw std::logic_error( "Incomplete welded component" );
			m.finish();
			auto& g = groups[count++];
			g = { first, end, root, identity, float( 1. / m.kg ), narrow( m.tensor ), narrow( m.inverse ) };
			for ( unsigned j = first; j < end; ++j ) {
				const unsigned k = order[j];
				owner[k] = root;
				relativeM[k] = narrow( m.arm( s.welds[k].centreCm ) );
			}
			first = end;
		}
	}
	// Pose comes from the assembly frame, so accumulated world-coordinate
	// error cannot stretch a seam, including across origin changes.
	template <class State> void align( State& s ) {
		for ( unsigned i = 0; i < count; ++i ) {
			auto& g = groups[i];
			const auto& lead = s.bodies[g.root];
			g.orientation =
				compose( lead.rotation, simd_conjugate( simd_quaternion( s.welds[g.root].rotation ) ).vector );
			const auto axes = simd_matrix3x3( simd_quaternion( g.orientation ) );
			for ( unsigned j = g.start; j < g.end; ++j ) {
				const auto k = order[j];
				auto& b = s.bodies[k];
				offsetM[k] = simd_mul( axes, relativeM[k] );
				if ( k == g.root || b.asleep )
					continue;
				b.positionCm = lead.positionCm + 100.f * ( offsetM[k] - offsetM[g.root] );
				b.rotation = compose( g.orientation, s.welds[k].rotation );
			}
		}
	}
	template <class State, class Motion, class Selected>
	void reduce( const State& s, Motion* motion, Selected selected ) const {
		for ( unsigned i = 0; i < count; ++i ) {
			const auto& g = groups[i];
			if ( s.bodies[g.root].asleep || !selected( g.root ) )
				continue;
			const auto axes = simd_matrix3x3( simd_quaternion( g.orientation ) );
			simd_double3 linear{}, angular{};
			for ( unsigned j = g.start; j < g.end; ++j ) {
				const auto k = order[j];
				const auto& b = s.bodies[k];
				const auto p = double( massKg( b ) ) * wideCoordinates( motion[k].speed.v );
				const auto q = simd_quaternion( b.rotation );
				const auto l =
					simd_act( q, inertiaKgM2( b ) * simd_act( simd_conjugate( q ), motion[k].speed.w ) );
				linear += p;
				angular += wideCoordinates( l ) + simd_cross( wideCoordinates( offsetM[k] ), p );
			}
			auto& aggregate = motion[g.root];
			aggregate.invKg = g.inverseKg;
			aggregate.inverse = rotateTensor( axes, g.inverse );
			aggregate.speed = { narrow( linear ) * g.inverseKg,
								simd_mul( aggregate.inverse, narrow( angular ) ) };
		}
	}
	// A payload receipt or an external impulse applied to one member
	// can change its input velocity before the opening half kick. Contact
	// rebound and signed work must sample the assembled incoming field.
	template <class State, class Motion> void projectIncoming( State& s, Motion* motion ) const {
		for ( unsigned i = 0; i < count; ++i ) {
			const auto& g = groups[i];
			if ( s.bodies[g.root].asleep )
				continue;
			for ( unsigned j = g.start; j < g.end; ++j ) {
				const auto k = order[j];
				const auto& b = s.bodies[k];
				motion[k].speed = { b.velocityMps, b.angularRadS };
			}
		}
		reduce( s, motion, []( unsigned ) { return true; } );
		for ( unsigned i = 0; i < count; ++i ) {
			const auto& g = groups[i];
			if ( s.bodies[g.root].asleep )
				continue;
			const auto& speed = motion[g.root].speed;
			for ( unsigned j = g.start; j < g.end; ++j ) {
				const auto k = order[j];
				auto& b = s.bodies[k];
				b.velocityMps = speed.at( offsetM[k] );
				b.angularRadS = speed.w;
			}
		}
	}
};
} // namespace rigid
} // namespace orra::physics
