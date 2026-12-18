#pragma once
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Characters/Locomotion/FloorCatch.hpp"
#include "Game/Physics/Support.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/Graphs/Generated/FloorTransfer.hpp"
#include "Resources/Generated/LowTravel.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <cmath>

namespace orra::player {
using TravelProfile = resources::LowTravel::Data;
struct FootCourse {
	V2 axis{}, departure{};
	float length = 0;
	unsigned intervals = 0;
	bool rolling = false;
	bool valid() const { return intervals != 0; }
	float paceCmps() const { return intervals ? length * SimulationHz / intervals : 0.f; }
};
using PathChoice = Instance<TravelProfile, FootCourse>;
struct Footing;
struct FindCourse {
	using Receivers = Components<Footing>;
	using Reply = PathChoice;
	enum class Error { Config, Direction };
	struct Services {
		const City& city;
		const Cast& cast;
	};
	V3 feet;
	V2 direction, velocity;
	float wet;
	unsigned duration;
	bool rolling;
	Reply initial() const { return { &resources::LowTravel::Skip }; }
};

// Local movement queries only touch the loaded City and the authoritative
// cast. Validate before spending a paid decision and again before each sweep.
inline V3 onFloor( const City& city, const Cast& cast, V3 from, V3 aim, float radius ) {
	auto t = physics::onSupport( city, cast, from, aim, radius, .65f );
	return t.supported ? t.reachedCm : from;
}
struct Footing {
	const Resource<TravelProfile>* step = &resources::LowTravel::Skip;
	const Resource<TravelProfile>* roll = &resources::LowTravel::Turnover;
	auto receive( const FindCourse& q, const PathChoice& ) const {
		using Fail = FindCourse::Error;
		using Out = fx::Result<PathChoice, Fail>;
		using Scene = FindCourse::Services;
		return fx::defer<PathChoice, Fail, Scene>(
			[q, style = q.rolling ? roll : step]( const Scene& s ) -> Out {
				if ( !style || !style->uuid || !q.duration || q.duration > 2 * SimulationHz )
					return Out::failure( Fail::Config );
				const auto& data = style->data;
				if ( !( data.strideCm >= data.minimumCm && data.strideCm < 450.f && data.minimumCm > 0 &&
						data.shellCm >= 24.f && data.shellCm <= 60.f && data.wetRange > 0 &&
						data.wetRange <= 1.f ) )
					return Out::failure( Fail::Config );
				const float length = simd_length( q.direction );
				if ( !( length > .1f && std::isfinite( length ) && std::isfinite( simd_length( q.feet ) ) &&
						std::isfinite( simd_length( q.velocity ) ) && q.wet >= 0 && q.wet <= 1 ) )
					return Out::failure( Fail::Direction );
				const auto dir = q.direction / length;
				const float momentum = std::clamp( simd_dot( dir, q.velocity ), -150.f, 460.f );
				const float span = ( data.strideCm + ( q.rolling ? .053f : .022f ) * momentum ) *
								   std::lerp( 1.f, data.wetRange, q.wet );
				// Loaded ledges and stair risers require a transfer of their own.
				// Reject a short roll before the head has to pass through a wall.
				float distance = 0;
				V3 last = q.feet;
				const int n = int( std::ceil( span / 6.f ) );
				for ( int i = 1; i <= n; ++i ) {
					float d = span * float( i ) / n;
					V3 point = q.feet;
					point.xy += dir * d;
					V3 end = onFloor( s.city, s.cast, last, point, data.shellCm );
					if ( simd_distance( point, end ) > .28f ||
						 !s.city.room( end, data.shellCm, q.rolling ? 114.f : 167.f ) )
						break;
					distance = d;
					last = end;
				}
				if ( distance < data.minimumCm || !s.city.room( last, data.shellCm, 175.f ) )
					return Out::success( { style } );
				// Match the entry velocity, fade it before the first support
				// change and make the final world-space displacement exact.
				const V2 velocity =
					q.velocity * ( std::min( 1.f, 460.f / std::max( 1.f, simd_length( q.velocity ) ) ) );
				return Out::success( { style, { dir, velocity, distance, q.duration, q.rolling } } );
			} );
	}
};
// A requested direction has no authority over an airborne body. Reserve
// enough shoe impulse to collect the cross-step and still leave the floor.
// Re-evaluate on actual stance. The roll pose owns no velocity.
inline float transferLoad( const graph::FloorTransfer::Outputs& shape ) {
	return 1.f + 1.48f * std::clamp( shape.gather + shape.recover, 0.f, 1.f );
}
// Plan a supported departure, one unpowered coast, and a received
// deceleration. Capacity comes from the same traction law as travel.
// This is a target profile. Only resolveSupport can change momentum.
struct TreadLoad {
	float supporting = 1.f, remaining = 0.f;
};
struct FloorRelease {
	TreadLoad prior{};
	unsigned lift = 0, land = 0, end = 0;
	// Number of preparatory samples the entering stride already supplied.
	// The free interval, action duration and terminal rest are unchanged.
	unsigned gathered = 0;
	float phase( unsigned age, unsigned duration ) const {
		if ( !gathered )
			return float( age ) / duration;
		auto ramp = []( float t ) { return t * t * ( 3.f - 2.f * t ); };
		const float advance = age < lift	? ramp( float( age ) / lift )
							  : age <= land ? 1.f
											: ramp( float( duration - age ) / ( duration - land ) );
		return ( float( age ) + advance * gathered ) / duration;
	}
	float startWeight = 0, travelWeight = 0, capacity = 0, unit = 0, peak = 0;
	V2 entering{}, cruising{}, receiving{};
	float spent = 0;
	float settle( unsigned age ) const {
		if ( age < land )
			return 1.f;
		if ( age >= end )
			return 0.f;
		const float t = float( age + 1 - land ) / float( end + 1 - land );
		return 1.f - t * t * ( 3.f - 2.f * t );
	}
	// Preserve only the unexpired part of the actual incoming stance.
	// The transfer can take over from the ending stride. Adding both
	// would pay twice for the same planted boot.
	float load( unsigned age, const graph::FloorTransfer::Outputs& frame ) const {
		const float fraction = std::clamp( prior.remaining - float( age - 1 ), 0.f, 1.f );
		return std::max( transferLoad( frame ), prior.supporting * fraction );
	}
	float tranche( unsigned age, const graph::FloorTransfer::Outputs& frame ) const {
		const float reserve = load( age, frame );
		return std::min( peak, unit * reserve ) * SimulationTick;
	}
	bool fit( const FootCourse& plan, V2 velocity ) {
		if ( !( capacity > 0.f && travelWeight > 0.f && lift < land && land < end ) )
			return false;
		const float along = simd_dot( velocity, plan.axis );
		const V2 across = velocity - plan.axis * along;
		const float reach2 = capacity * capacity - simd_length_squared( across );
		if ( !( reach2 >= 0.f ) )
			return false;
		const float room = std::sqrt( reach2 );
		const float goal = ( plan.length * SimulationHz - startWeight * along ) / travelWeight;
		// Collect excessive incoming pace or a reversal on the current
		// gait. A limited friction budget must never allow a late yank.
		if ( !( goal > 0.f && along - room <= goal ) )
			return false;
		const float speed = std::min( goal, along + room );
		if ( speed < std::min( .75f * goal, capacity * .78f ) )
			return false;
		entering = velocity;
		cruising = plan.axis * speed;
		return true;
	}
	V2 request( unsigned age, const graph::FloorTransfer::Outputs& frame, V2 before ) {
		if ( age < lift ) {
			spent = std::min( capacity, spent + tranche( age, frame ) );
			return entering + ( cruising - entering ) * ( spent / capacity );
		}
		if ( age < land )
			return before;
		if ( age == land )
			receiving = before;
		return receiving * settle( age );
	}
	void visit( const auto& add ) const {
		add( prior.supporting );
		add( prior.remaining );
		add( lift );
		add( land );
		add( end );
		add( gathered );
		for ( float q : { startWeight, travelWeight, capacity, unit, peak, entering.x, entering.y, cruising.x,
						  cruising.y, receiving.x, receiving.y, spent } )
			add( q );
	}
};
struct ReleaseBudget {
	float brakeCmps2 = 0, collectCmps = 0;
	FloorRelease release{};
	// Calibrate the travel integral from the committed material and
	// the actual number of samples with a loaded sole.
	void measure( unsigned duration, bool roll ) {
		auto& law = release;
		float area = 0;
		law.capacity = law.startWeight = law.travelWeight = 0.f;
		for ( unsigned i = 1; i < law.lift; ++i ) {
			const auto shape = graph::FloorTransfer::evaluate( { law.phase( i, duration ), roll } );
			law.capacity += law.tranche( i, shape );
			area += law.capacity;
		}
		if ( law.capacity > 0 && law.land && law.lift && law.end > law.land ) {
			law.startWeight = float( law.lift - 1 ) - area / law.capacity;
			law.travelWeight = area / law.capacity + float( law.land - law.lift );
			for ( unsigned i = law.land; i < law.end; ++i )
				law.travelWeight += law.settle( i );
		}
		collectCmps = law.capacity * .575f;
	}
	// A planted runner has already prepared part of a stride. Shortening
	// its stance cannot borrow impulse from the coast or the receiving foot.
	bool tighten( unsigned duration, float peakWeight ) {
		auto& law = release;
		if ( law.lift < 3 || law.land <= law.lift || law.end <= law.land )
			return false;
		const float freeTicks = float( law.land - law.lift ) + .875f;
		if ( float( law.lift - 2 ) * ( peakWeight - 1.f ) < .5f * freeTicks )
			return false;
		--law.lift;
		--law.land;
		--law.end;
		++law.gathered;
		measure( duration, false );
		return true;
	}
	bool ready( V2 v, const FootCourse& course ) const {
		// An aligned sprint can overrun the receiving step. Preserve the
		// travel the course can carry, then share the actual stance budget
		// between the forward excess and the lateral correction.
		const float along = std::clamp( simd_dot( v, course.axis ), 0.f, course.paceCmps() );
		const V2 error = v - course.axis * along;
		return simd_length_squared( error ) <= collectCmps * collectCmps;
	}
};

inline float treadAcceleration( const Registry& world, Entity subject, float wet, float snow, float load,
								bool planted = false, uint8_t supports = 3 ) {
	const auto* motion = world.get<physics::SupportMotion>( subject );
	if ( !motion || !motion->sole || !motion->sole->uuid )
		throw std::logic_error( "Evasion has no supporting sole" );
	const auto& law = motion->sole->data;
	// Forecast from the committed soles used by resolveSupport. A wet
	// left tread cannot be averaged with an unloaded right boot.
	if ( !( supports & 3 ) || ( supports & ~3 ) )
		throw std::logic_error( "Invalid transfer stance" );
	const auto grip = motion->grip( supports, wet, snow );
	if ( !( grip.slip >= 0.f && grip.slip <= 4.f && law.peakWeight >= 1.f && law.peakWeight <= 12.f ) )
		throw std::logic_error( "Invalid braking sole" );
	// The planted profile requests slightly less than the static limit.
	// Any actual slip is still resolved by SupportMotion, which alone
	// commits the achievable change in horizontal momentum.
	const float coefficient = planted ? std::max( grip.slip, .99f * grip.stick ) : grip.slip;
	return coefficient * physics::gravityCmS2 * std::min( law.peakWeight, load );
}

inline ReleaseBudget releaseBudget( const Registry& world, Entity subject, bool roll, unsigned intervals,
									float wet, float snow, TreadLoad prior = {}, uint8_t supports = 3,
									bool sliding = false ) {
	const auto* plan = world.get<Footing>( subject );
	const auto* style = plan ? ( roll ? plan->roll : plan->step ) : nullptr;
	if ( !style || !style->uuid || intervals == 0 )
		throw std::logic_error( "Invalid release profile" );
	// Use the full stance interval to estimate the available reaction. Reserve
	// part of the impulse for turning that stance into a takeoff.
	const float base = treadAcceleration( world, subject, wet, snow, 1.f, !sliding, supports );
	const float loaded = treadAcceleration( world, subject, wet, snow, 12.f, !sliding, supports );
	ReleaseBudget result{ loaded };
	auto& law = result.release;
	law.prior = prior;
	law.unit = base;
	law.peak = loaded;
	law.end = intervals > 2 ? intervals - 2 : 0;
	for ( unsigned i = 1; i < intervals; ++i ) {
		const auto shape = graph::FloorTransfer::evaluate( { float( i ) / intervals, roll } );
		if ( shape.trail > 0.f ) {
			if ( !law.lift )
				law.lift = i;
			if ( shape.lead >= 1.f ) {
				law.land = i;
				break;
			}
		}
	}
	result.measure( intervals, roll );
	return result;
}

inline PathChoice course( const Registry& world, Entity subject, FindCourse command,
						  FindCourse::Services services ) {
	auto result = subject.send( command ).run( { world, services } );
	if ( !result )
		throw std::logic_error( "Invalid breakaway course or missing movement component" );
	return result.value();
}
} // namespace orra::player
