#pragma once
#include "Engine/Physics/Collision/RigidGeometry.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <array>
#include <span>

namespace orra::physics::rigid {
inline constexpr unsigned maxCoupledHits = 8, maxRotationStages = 8;

// An observation covers one accepted integration interval. The solver can
// consume one independent impact followed by one shared impact in a pass.
// Store each path once, including actual angular increments, never pointers
// into a scratch drift that the next impact will overwrite.
class Travel {
	struct Turn {
		float x, y, z;
		V3 vector() const { return { x, y, z }; }
	};
	struct Segment {
		V4 from, travel, radius, orientation;
		Turn turns[maxRotationStages];
		float begin() const { return from.w; }
		float stop() const { return travel.w; }
		void set( const Body& body, const auto& p, float start, float end ) {
			from = simd_make_float4( p.motion.initial.centre, start );
			travel = simd_make_float4( p.motion.travel, end );
			radius = simd_make_float4( p.orbitCm, float( p.stages ) );
			orientation = p.stages == 1 ? body.rotation : p.rotation[0].initial;
			for ( unsigned i = 0; i < p.stages; ++i ) {
				const V3 step = p.stages == 1 ? p.motion.turn : p.rotation[i].turn;
				turns[i] = { step.x, step.y, step.z };
			}
		}
		void visit( const Shape& shape, const auto& target, auto& sweep ) const {
			const unsigned stages = unsigned( radius.w );
			const float duration = ( 1.f - begin() ) / stages;
			auto q = orientation;
			const auto first = simd_conjugate( simd_quaternion( orientation ) );
			for ( unsigned i = 0; i < stages; ++i ) {
				const float start = begin() + i * duration;
				if ( start >= stop() || start > sweep.start + sweep.span * sweep.limit )
					break;
				const auto step = turns[i].vector();
				if ( start + duration >= sweep.start ) {
					const V3 arm =
						i ? simd_act( simd_mul( simd_quaternion( q ), first ), radius.xyz ) : radius.xyz;
					const auto centre = from.xyz + ( float( i ) / stages ) * travel.xyz + ( arm - radius.xyz );
					auto f = frame( centre, shape, q );
					if ( f.sphere )
						f.axes = simd_matrix3x3( simd_quaternion( q ) );
					const float arc = simd_length( step ) *
									  ( simd_length( arm ) + ( f.sphere ? 0.f : simd_length( f.half ) ) );
					const OrbitPath segment{ { f, travel.xyz / float( stages ), step, arc, arc ? V4{} : q },
											 arm };
					sweep.segment( target, segment, start, duration, stop() );
				}
				q = rotate( q, step );
			}
		}
	};
	struct Track {
		uint64_t id;
		CollisionFilter filter;
		Shape shape;
		V3 endCm;
		V4 endRotation;
		unsigned count;
		Segment paths[2 * ( maxCoupledHits + 1 )];
	};
	Track tracks[maxBodies];
	Bounds boxes[maxBodies];
	unsigned count = 0;
	bool finished = false;

public:
	Travel() = default;
	Travel( const Travel& other ) { *this = other; }
	Travel& operator=( const Travel& other ) {
		if ( this == &other )
			return *this;
		count = other.count;
		finished = other.finished;
		for ( unsigned i = 0; i < count; ++i ) {
			const auto& src = other.tracks[i];
			auto& dest = tracks[i];
			dest.id = src.id;
			dest.filter = src.filter;
			dest.shape = src.shape;
			dest.count = src.count;
			if ( finished ) {
				dest.endCm = src.endCm;
				dest.endRotation = src.endRotation;
			}
			if ( src.count || finished )
				boxes[i] = other.boxes[i];
			std::copy_n( src.paths, src.count, dest.paths );
		}
		return *this;
	}
	void clear() {
		count = 0;
		finished = false;
	}
	void begin( std::span<const Body> bodies ) {
		clear();
		if ( bodies.size() > maxBodies )
			throw std::length_error( "Rigid observation capacity" );
		for ( const Body& b : bodies ) {
			auto& track = tracks[count++];
			track.id = b.id;
			track.filter = CollisionFilter::of( b );
			track.shape = b.shape;
			track.count = 0;
		}
	}
	void append( unsigned index, const Body& b, const auto& p, float start, float stop ) {
		if ( b.asleep || stop <= start )
			return;
		auto& track = tracks[index];
		if ( track.count == std::size( track.paths ) || p.stages > maxRotationStages )
			throw std::length_error( "Rigid travel exceeded solver limits" );
		// Trim linear motion to what the solver actually accepted. A
		// circumscribed ball about the component also bounds whole turns
		// without expanding a six-revolution bar by six circumferences.
		const auto& m = p.motion;
		const float fraction = ( stop - start ) / ( 1.f - start );
		auto box = p.bounds;
		if ( stop < 1.f || m.arcCm > 0.f ) {
			const auto origin = m.initial.centre - p.orbitCm;
			const float range = simd_length( p.orbitCm ) + skinCm +
								( m.initial.sphere ? m.initial.half.x : simd_length( m.initial.half ) );
			const auto bound = swept( origin, origin + fraction * m.travel, V3{ range, range, range } );
			box.low = simd_max( box.low, bound.low );
			box.high = simd_min( box.high, bound.high );
		}
		if ( track.count )
			boxes[index].include( box );
		else
			boxes[index] = box;
		track.paths[track.count++].set( b, p, start, stop );
	}
	void finish( std::span<const Body> bodies ) {
		if ( count != bodies.size() )
			throw std::logic_error( "Roster changed during rigid travel" );
		for ( unsigned i = 0; i < count; ++i ) {
			const Body& b = bodies[i];
			auto& track = tracks[i];
			track.endCm = b.positionCm;
			track.endRotation = b.rotation;
			const auto f = frame( b.positionCm, b.shape, b.rotation );
			const auto box = swept( b.positionCm, b.positionCm, f.extent() + skinCm );
			if ( track.count )
				boxes[i].include( box );
			else
				boxes[i] = box;
		}
		finished = true;
	}
	std::span<const Bounds> bounds( std::span<const Body> bodies ) const {
		if ( !finished || count != bodies.size() )
			throw std::logic_error( "No completed rigid travel for this roster" );
		for ( unsigned i = 0; i < count; ++i ) {
			const auto& t = tracks[i];
			const auto& b = bodies[i];
			if ( b.id != t.id || CollisionFilter::of( b ) != t.filter || b.shape.kind != t.shape.kind ||
				 simd_any( b.shape.halfCm != t.shape.halfCm ) || simd_any( b.positionCm != t.endCm ) ||
				 simd_any( b.rotation != t.endRotation ) )
				throw std::logic_error( "Incompatible body in rigid observation" );
		}
		return { boxes, count };
	}
	void consider( unsigned index, const auto& target, auto& sweep ) const {
		const auto& t = tracks[index];
		if ( !CollisionQuery{ sweep.mask, sweep.skip }.sees( target ) )
			return;
		// A sleeping body may wake at a collision. A component stopped by
		// the impact limit remains fixed for its unsimulated tail.
		const auto hold = [&]( V3 p, V4 q, float lo, float hi ) {
			auto f = frame( p, t.shape, q );
			if ( f.sphere )
				f.axes = simd_matrix3x3( simd_quaternion( q ) );
			sweep.segment( target, OrbitPath{ { f, {}, {}, 0, q }, {} }, lo, hi - lo, hi );
		};
		if ( t.count && t.paths[0].begin() > 0 )
			hold( t.paths[0].from.xyz, t.paths[0].orientation, 0, t.paths[0].begin() );
		for ( unsigned i = 0; i < t.count; ++i ) {
			const auto& path = t.paths[i];
			if ( path.begin() > sweep.start + sweep.span * sweep.limit )
				return;
			if ( path.stop() > sweep.start )
				path.visit( t.shape, target, sweep );
		}
		const float end = t.count ? t.paths[t.count - 1].stop() : 0;
		if ( end < 1.f )
			hold( t.endCm, t.endRotation, end, 1.f );
	}
};
} // namespace orra::physics::rigid
