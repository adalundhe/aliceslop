#pragma once
#include "Game/Combat/CombatSample.hpp"
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Combat/Injuries.hpp"
#include "Resources/Generated/NellMotion.hpp"
#include <array>
#include <cmath>
#include <stdexcept>

namespace orra::combat {
using Trajectory = resources::NellMotion::Data;
using MotionResource = Resource<Trajectory>;
struct PhraseReceipt {
	bool landed = false;
};
using Performance = Instance<Trajectory, PhraseReceipt>;

// A field spans the four authored poses. These are references into one
// immutable packed record. No per-frame conversion or parallel key cache.
struct Channel {
	V3 Trajectory::* sample[4];
};
inline constexpr Channel centreLine{ &Trajectory::prepareCentreCm, &Trajectory::crossCentreCm,
									 &Trajectory::overshootCentreCm, &Trajectory::collectCentreCm };
inline constexpr Channel ribLine{ &Trajectory::prepareRibsDeg, &Trajectory::crossRibsDeg,
								  &Trajectory::overshootRibsDeg, &Trajectory::collectRibsDeg };
inline constexpr Channel rightLine{ &Trajectory::prepareRightCm, &Trajectory::crossRightCm,
									&Trajectory::overshootRightCm, &Trajectory::collectRightCm };
inline constexpr Channel leftLine{ &Trajectory::prepareLeftCm, &Trajectory::crossLeftCm,
								   &Trajectory::overshootLeftCm, &Trajectory::collectLeftCm };
inline constexpr Channel focusLine{ &Trajectory::prepareFocus, &Trajectory::crossFocus,
									&Trajectory::overshootFocus, &Trajectory::collectFocus };

struct MotionLimits {
	// Measured shoulder to elbow and elbow to wrist. Keep authored keys
	// inside this reach before the moving shoulder and collision solve.
	float armCm = 28.718f + 22.942f;
	bool permits( const Trajectory& t ) const {
		// Voluntary focus must stay in the forward field. The face
		// solver still checks reach from both moving eye sockets.
		const auto look = t.lookAheadCm;
		if ( !( look.x >= 100.f && look.x <= 420.f && std::abs( look.y ) <= .3f * look.x && look.z >= 75.f &&
				look.z <= 188.f ) )
			return false;
		const auto step = t.plantCm;
		const bool rooted = step.x == 0 && step.y == 0;
		if ( rooted ? t.swingCm != 0 || t.openDeg != 0
					: !( t.swingCm >= 1 && t.swingCm <= 9 && std::abs( step.y ) >= 3 ) )
			return false;
		if ( !( t.rockDeg >= 0 && t.rockDeg <= 14 && t.freeReach >= 0 && t.freeReach <= 1 ) )
			return false;
		if ( !( armCm > 0.f && std::isfinite( armCm ) && std::abs( step.x ) <= 52 && std::abs( step.y ) <= 30 &&
				step.z == 0 && simd_length_squared( step ) <= 54 * 54 && std::abs( t.openDeg ) <= 26 &&
				t.openDeg * step.y >= 0 && t.backDeg >= 0 && t.backDeg <= 12 && t.pelvisLeadTicks <= 8 &&
				t.ribsLeadTicks <= 8 && t.freeLagTicks <= 8 && t.focusLagTicks <= 8 ) )
			return false;
		for ( int k = 0; k < 4; ++k ) {
			const auto p = t.*centreLine.sample[k], ribs = t.*ribLine.sample[k];
			if ( !( std::abs( p.x ) <= 24 && std::abs( p.y ) <= 14 && p.z >= 0 && p.z <= 22 &&
					std::abs( ribs.x ) <= 26 && std::abs( ribs.y ) <= 40 && std::abs( ribs.z ) <= 18 ) )
				return false;
			for ( int i = 0; i < 2; ++i ) {
				const auto wrist = t.*( i ? rightLine : leftLine ).sample[k];
				const auto delta = wrist - V3{ -1, i ? 15.75f : -15.75f, 135.6f };
				const float r2 = simd_length_squared( delta );
				if ( !( r2 >= 19 * 19 && r2 <= armCm * armCm ) )
					return false;
			}
			// PCHIP preserves each component's range. A positive facing
			// component at every key excludes a zero vector in between.
			const auto axis = t.*focusLine.sample[k];
			const float n = simd_length_squared( axis );
			if ( !( axis.x >= .15f && n >= .90f && n <= 1.10f ) )
				return false;
		}
		return true;
	}
};

struct Repertoire;
enum class MotionFault : uint8_t { WrongMove, Missing, OutsideRange };
struct BindPhrase {
	using Receivers = Components<Repertoire>;
	using Reply = const MotionResource*;
	using Error = MotionFault;
	using Services = MotionLimits;
	Command move;
	Reply initial() const { return nullptr; }
};

// Only a newly admitted directed edge asks the player for a trajectory.
// Another rig may bind different UUIDs without changing policy or time.
struct Repertoire {
	std::array<Uuid, unsigned( Command::Point )> selections{
		resources::NellMotion::Cut.uuid, resources::NellMotion::BackCut.uuid, resources::NellMotion::Sweep.uuid,
		resources::NellMotion::Lunge.uuid, resources::NellMotion::Point.uuid };
	auto receive( const BindPhrase& request, BindPhrase::Reply ) const {
		const bool valid = directed( request.move );
		const auto key = valid ? selections[unsigned( request.move ) - 1] : Uuid{};
		return fx::defer<BindPhrase::Reply, MotionFault, MotionLimits>(
			[valid, key]( const MotionLimits& limits ) {
				using Result = fx::Result<BindPhrase::Reply, MotionFault>;
				if ( !valid )
					return Result::failure( MotionFault::WrongMove );
				const auto* motion = resources::NellMotion::find( key );
				if ( !motion )
					return Result::failure( MotionFault::Missing );
				if ( !limits.permits( motion->data ) )
					return Result::failure( MotionFault::OutsideRange );
				return Result::success( motion );
			} );
	}
};

inline const Registry& standaloneMotion() {
	// Isolated snapshots have no live engine registry. They use the same
	// immutable request, receiver, resource and range checks as play.
	static const Registry world = [] {
		Registry r;
		auto player = r.create();
		if ( !r.bind( impact::nell, player ) )
			throw std::logic_error( "Failed to bind motion recipient" );
		if ( !r.attach<Repertoire>( player, Repertoire{} ) )
			throw std::logic_error( "Failed to attach motion repertoire" );
		return r;
	}();
	return world;
}
inline const MotionResource* bindPhrase( Command edge, const Registry* engine ) {
	const auto& world = engine ? *engine : standaloneMotion();
	auto result =
		world.resolve( impact::nell ).send( BindPhrase{ edge } ).run( Context<MotionLimits>{ world, {} } );
	if ( !result ) {
		const auto* fault = std::get_if<MotionFault>( &result.error() );
		if ( !fault )
			throw std::logic_error( "Missing player motion recipient or repertoire" );
		if ( *fault == MotionFault::Missing )
			throw std::invalid_argument( "Unknown motion UUID" );
		if ( *fault == MotionFault::WrongMove )
			throw std::invalid_argument( "Motion requires a directed action" );
		throw std::invalid_argument( "Authored motion exceeds this skeleton's range" );
	}
	return result.value();
}
} // namespace orra::combat
