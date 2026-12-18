#pragma once
#include "Game/Combat/FabricCondition.hpp"
#include <numbers>

namespace orra::fabric {
// A pair of translating parallel discs during one free interval. The
// textile disc represents one material cell with an explicit area. A
// pinned guide, projected overlap or the actor's outer cylinder is never
// interchangeable with this solved contact. No spin, bending impulse,
// anchoring work or anatomical share is represented by this constraint.
struct Mover {
	Binding key;
	uint64_t feature;
	V3 centreCm, velocityMps;
	float inverseKg, radiusCm;
};
struct Pair {
	uint64_t tick, producer;
	uint32_t pair;
};
struct Coupling {
	double restitution, friction;
};
namespace overlap {
struct Section {
	double areaCm2 = 0, along = 0;
};
inline Section discs( double a, double b, double d ) {
	if ( !( a > 0. && b > 0. && d >= 0. && d < a + b && std::isfinite( a + b ) ) )
		return {};
	if ( d <= std::abs( a - b ) )
		return { std::numbers::pi * std::min( a * a, b * b ), a <= b ? 0. : 1. };
	// The signed first moments of the two circular segments about
	// their own centres cancel. Only the translation of B remains.
	const double chord = .5 * ( d + ( a - b ) * ( a + b ) / d );
	const double h = std::sqrt( std::max( 0., ( a - chord ) * ( a + chord ) ) );
	auto segment = [&]( double x, double r ) {
		const double u = std::atan2( h, x );
		return u < .01 ? r * r * u * u * u * ( 2. / 3. + u * u * ( -2. / 15. + u * u * 4. / 315. ) )
					   : r * r * u - x * h;
	};
	const double right = segment( chord, a ), left = segment( d - chord, b );
	return left + right > 0. ? Section{ left + right, left / ( left + right ) } : Section{};
}
} // namespace overlap

// A is the free textile sample, B a lossless rigid translator. The only
// damped and sliding interface belongs to A. Never use this convention
// to attribute the motion of an unrelated rigid-body pair to fabric.
inline std::optional<exchange::Observation> touch( const DressStudy& s, weave::Loom& loom, Wear& marks,
												   Binding garment, unsigned guide, V3 normal, Mover& mover,
												   Coupling coefficients, Pair id, double duration ) {
	if ( !marks.accepts( garment, id.tick, { exchange::Source::Cloth, id.producer, id.pair } ) ||
		 !mover.key.owner || !mover.key.generation || mover.key.owner == garment.owner || !mover.feature ||
		 !( duration > 0. && duration <= .025 ) || !loom.initialized || guide >= loom.mark.size() ||
		 guide >= s.panel.guide.size() || loom.pull.size() != s.panel.edge.size() ||
		 !( mover.inverseKg > 0 && std::isfinite( mover.inverseKg ) && mover.radiusCm > 0 ) ||
		 !exchange::finite( mover.centreCm ) || !exchange::finite( mover.velocityMps ) ||
		 !( coefficients.restitution >= 0. && coefficients.restitution <= 1. && coefficients.friction >= 0. &&
			std::isfinite( coefficients.friction ) ) ||
		 !( std::abs( simd_length_squared( normal ) - 1.f ) < 1.e-5f ) )
		return {};
	auto& m = loom.mark[guide];
	const auto& source = s.panel.guide[guide];
	if ( !( source.freeM > 0 && source.areaM2 > 0 && m.inverseKg > 0 && std::isfinite( m.inverseKg ) ) )
		return {};
	const V3 textile = m.baseSpeed + m.speed;
	const V3 relative = textile - mover.velocityMps;
	const V3 centre = loom.origin + 100.f * m.point;
	const V3 start = centre - mover.centreCm;
	const double gap = simd_dot( start, normal ), closing = -simd_dot( relative, normal );
	if ( !( gap > 0. && closing > 0. && std::isfinite( gap ) && std::isfinite( closing ) &&
			gap <= 100. * duration * closing ) )
		return {};
	const double t = gap / ( 100. * closing );
	const V3 separation = start + relative * float( t * 100. );
	const V3 offset = normal * simd_dot( separation, normal ) - separation;
	const auto patch = overlap::discs( std::sqrt( 10000. * source.areaM2 / std::numbers::pi ), mover.radiusCm,
									   simd_length( offset ) );
	if ( !( patch.areaCm2 > 0. ) )
		return {};
	const double inv = double( m.inverseKg ) + mover.inverseKg;
	const double impulse = ( 1. + coefficients.restitution ) * closing / inv;
	const V3 slide = relative + float( closing ) * normal;
	const double speed = simd_length( slide );
	const double brake = std::min( speed / inv, coefficients.friction * impulse );
	const V3 drag = speed > 0. ? slide * float( -brake / speed ) : V3{};
	const V3 push = normal * float( impulse ) + drag;
	const V3 a = m.speed + push * m.inverseKg, b = mover.velocityMps - push * mover.inverseKg;
	const double yield = .5 * ( 1. - coefficients.restitution ) * closing * impulse;
	const double rubbing = brake * ( speed - .5 * brake * inv );
	const auto address = atGuide( s, guide );
	exchange::Observation q{};
	q.tick = id.tick;
	q.pair = id.pair;
	q.ordinal = 1;
	q.phase = exchange::Phase::First;
	q.fraction = t / duration;
	q.a.owner = garment.owner;
	q.a.generation = garment.generation;
	q.a.feature = uint64_t( guide ) + 1;
	q.a.chart = exchange::Chart{ address.cut, guide, address.grid, {} };
	q.a.material = address.material;
	q.a.areaCm2 = patch.areaCm2;
	q.a.allocated = exchange::Settlement{ yield + rubbing, rubbing };
	q.b.owner = mover.key.owner;
	q.b.generation = mover.key.generation;
	q.b.feature = mover.feature;
	q.b.areaCm2 = patch.areaCm2;
	q.normal = normal;
	q.pointCm = centre + textile * float( 100. * t ) + offset * float( patch.along );
	q.relativeBeforeMps = relative;
	q.relativeAfterMps = m.baseSpeed + a - b;
	q.impulse = exchange::Impulse{ impulse, drag };
	const exchange::Batch batch{ std::span( &q, 1 ), q.a.allocated, exchange::Source::Cloth, id.producer };
	if ( !exchange::valid( batch ) )
		return {};
	auto view = marks.observe( s, loom );
	if ( !exchange::publish( batch, view ) )
		return {};
	// Both endpoints carry the post-solve velocities into integration.
	// No extra displacement or new gameplay input is manufactured.
	m.speed = a;
	mover.velocityMps = b;
	return q;
}
} // namespace orra::fabric
