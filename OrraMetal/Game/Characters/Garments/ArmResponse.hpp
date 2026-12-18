#pragma once
#include "Resources/Generated/NellRecruitment.hpp"
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <array>
#include <cmath>
#include <stdexcept>
namespace orra::gesture {
using Timing = resources::NellRecruitment::Data;
struct Preparation {
	// Excitation of the elbow flexors, the arm across the ribs and the
	// abductors. Never record a displacement or a second impulse here.
	static constexpr unsigned count = 13;
	std::array<V3, count> drive{};
	V3 demand{}, speed{};
	unsigned cursor = 0, valid = 0;
	void visit( const auto& add ) const {
		if ( !valid && !simd_any( demand != V3{} ) && !simd_any( speed != V3{} ) )
			return;
		add( valid );
		auto sample = [&]( V3 x ) {
			add( x.x );
			add( x.y );
			add( x.z );
		};
		for ( unsigned i = 1; i <= valid; i++ )
			sample( drive[( cursor + count - i ) % count] );
		sample( demand );
		sample( speed );
	}
};
class ArmResponse {
	Instance<Timing, Preparation> control;

public:
	ArmResponse() : ArmResponse( resources::NellRecruitment::UpperLimb ) {}
	explicit ArmResponse( const Resource<Timing>& source ) : control( &source ) {
		const auto& p = source.data;
		if ( !( p.fastIntervals && p.linkedIntervals > p.fastIntervals &&
				p.linkedIntervals < Preparation::count && p.stretchShare > 0 && p.stretchShare < 1 &&
				p.loadedRate > 0 && p.linkedRate >= p.loadedRate && std::isfinite( p.linkedRate ) ) )
			throw std::invalid_argument( "Invalid upper limb drive" );
	}
	void visit( const auto& add ) const { control.state.visit( add ); }
	V3 demand() const { return control.state.demand; }
	void advance( V3 input, float occupied ) {
		auto& q = control.state;
		const auto& p = control.base->data;
		constexpr auto n = Preparation::count;
		if ( !std::isfinite( simd_length_squared( input ) ) || !( occupied >= 0 && occupied <= 1 ) )
			throw std::invalid_argument( "Invalid arm excitation" );
		const bool event = simd_any( input != V3{} );
		if ( !event && !q.valid && !simd_any( q.demand != V3{} ) && !simd_any( q.speed != V3{} ) )
			return;
		const auto past = [&]( unsigned lag ) {
			return lag > q.valid ? V3{} : q.drive[( q.cursor + n - lag ) % n];
		};
		// A short stretch response and the coordinated hand and shoulder
		// correction sample their own histories. Signed body momentum,
		// passive restraint and the response to user input are independent.
		const V3 target =
			past( p.fastIntervals ) * p.stretchShare + past( p.linkedIntervals ) * ( 1.f - p.stretchShare );
		q.drive[q.cursor] = input;
		q.cursor = ( q.cursor + 1u ) % n;
		q.valid = std::min( unsigned( p.linkedIntervals ), q.valid + 1u );
		while ( q.valid && !simd_any( q.drive[( q.cursor + n - q.valid ) % n] != V3{} ) )
			--q.valid;
		if ( !q.valid )
			q.cursor = 0;
		const float omega = std::lerp( p.linkedRate, p.loadedRate, occupied );
		const float decay = std::exp( -omega * SimulationTick );
		const auto a = q.demand - target, b = q.speed + omega * a;
		q.demand = target + ( a + b * SimulationTick ) * decay;
		q.speed = ( q.speed - omega * SimulationTick * b ) * decay;
		if ( !q.valid && simd_length_squared( q.speed ) < 1.e-8f && simd_length_squared( q.demand ) < 1.e-11f )
			q = {};
	}
};
} // namespace orra::gesture
