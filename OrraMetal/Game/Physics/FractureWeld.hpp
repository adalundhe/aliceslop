#pragma once
#include "Game/Physics/FractureGraph.hpp"
#include "Game/Physics/RigidWeld.hpp"

namespace orra::physics::fracture {
// A snapshot of one connected, unsupported set. Bond life is the original
// construction's wear word, so an archive does not need a second graph.
struct Branch {
	const Resource<Pattern>* source{};
	uint64_t base{};
	Wear wear{};
	unsigned mask{};
	Weld binding( uint64_t id ) const {
		const unsigned index = id & 15;
		if ( !source || base != ( id & ~uint64_t( 15 ) ) || !( mask & ( 1u << index ) ) )
			throw std::invalid_argument( "Unrelated fracture member" );
		if ( std::has_single_bit( mask ) )
			return {};
		return { base | unsigned( std::countr_zero( mask ) ), source->data.pieces[index].centreCm };
	}
};
struct Damage {
	Wear wear{};
	float spentJ{};
};

// Free flight has no foundation. Subtract the velocity field needed
// for rigid motion from the externally supplied impulse and couple.
// The remaining wrench is balanced about the component mass centre.
inline Damage stress( const Pattern& plan, unsigned mask, Wear initial, unsigned target,
					  const WeldReaction& contact, float availableJ, const auto& member ) {
	using D = simd_double3;
	if ( target >= plan.count || !( mask & ( 1u << target ) ) || plan.component( target, initial ) != mask ||
		 !( availableJ >= 0.f && std::isfinite( availableJ ) ) ||
		 !rigid::bounded( contact.impulseNs, 1.e10f ) || !rigid::bounded( contact.momentNms, 1.e12f ) )
		throw std::invalid_argument( "Invalid free fracture reaction" );
	const auto& pieces = plan.pieces;
	if ( !availableJ || std::has_single_bit( mask ) )
		return { initial };
	rigid::CompoundMass mass;
	for ( unsigned bits = mask; bits; bits &= bits - 1 ) {
		const unsigned k = std::countr_zero( bits );
		mass.add( member( k ), pieces[k].centreCm );
	}
	mass.finish();
	const D j = rigid::wideCoordinates( contact.impulseNs );
	const D couple =
		rigid::wideCoordinates( contact.momentNms ) + simd_cross( mass.arm( pieces[target].centreCm ), j );
	const D spin = simd_mul( mass.inverse, couple );
	double entering[pieceLimit][6]{};
	for ( unsigned bits = mask; bits; bits &= bits - 1 ) {
		const unsigned k = std::countr_zero( bits );
		const auto& body = member( k );
		const D arm = mass.arm( pieces[k].centreCm );
		const D linear = double( massKg( body ) ) * ( j / mass.kg + simd_cross( spin, arm ) );
		const D angular = rigid::wideCoordinates( inertiaKgM2( body ) ) * spin + simd_cross( arm, linear );
		for ( unsigned d = 0; d < 3; ++d ) {
			entering[k][d] = ( k == target ? j[d] : 0. ) - linear[d];
			entering[k][3 + d] = ( k == target ? couple[d] : 0. ) - angular[d];
		}
	}
	Wear wear = initial;
	double spent = 0;
	for ( unsigned pass = 0; pass < plan.joints; ++pass ) {
		double load[pieceLimit][6]{}, flow[seamLimit][6]{};
		for ( unsigned i = 0; i < plan.count; ++i )
			std::copy_n( entering[i], 6, load[i] );
		plan.distribute( mask, 1u << target, wear, load, flow );
		const double remaining = double( availableJ ) - spent;
		float peak = .42f;
		unsigned candidate = plan.joints;
		for ( unsigned i = 0; i < plan.joints; ++i ) {
			const auto& link = plan.seams[i];
			if ( lost( wear, i ) == 15 || !( mask & ( 1u << link.a ) ) ||
				 remaining < double( link.workJ ) / 15. )
				continue;
			const D force{ flow[i][0], flow[i][1], flow[i][2] };
			const D moment{ flow[i][3], flow[i][4], flow[i][5] };
			const D bending = moment - simd_cross( mass.arm( link.centreCm ), force );
			const float ratio = plan.utilization( i, wear, rigid::narrow( force ), rigid::narrow( bending ) );
			if ( ratio > peak ) {
				candidate = i;
				peak = ratio;
			}
		}
		if ( candidate == plan.joints || !plan.advance( candidate, peak, remaining, wear, spent ) )
			break;
		// An alternate path may need the rest of the load. A real split
		// ends this impulse. Its subsequent contacts use the new masses.
		if ( plan.component( target, wear ) != mask )
			break;
	}
	return { wear, std::min( availableJ, float( spent ) ) };
}
inline Damage stress( const Branch& branch, unsigned target, const WeldReaction& contact, float availableJ,
					  const auto& member ) {
	if ( !branch.source )
		throw std::invalid_argument( "Missing detached structure" );
	return stress( branch.source->data, branch.mask, branch.wear, target, contact, availableJ, member );
}
} // namespace orra::physics::fracture
