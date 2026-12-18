#pragma once
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Physics/Flight.hpp"
#include "Game/Physics/Traction.hpp"
#include <bit>
#include <cmath>
#include <stdexcept>

namespace orra::physics {
struct SurfaceTravel {
	V3 reachedCm{}, normal{};
	float floorCm{};
	bool blocked{}, supported{};
};

// A landing plane is separate from the upright envelope swept through the
// loaded scene. The stair riser is a discontinuity, not a smooth incline.
inline SurfaceTravel onSupport( const City& city, const Cast& cast, V3 from, V3 aim, float radiusCm,
								float maxRiseCm ) {
	if ( !( radiusCm > 0 && radiusCm <= 500.f && maxRiseCm >= 0 && maxRiseCm <= 500.f &&
			simd_length_squared( from ) < 1.e14f && simd_length_squared( aim ) < 1.e14f ) )
		throw std::invalid_argument( "Invalid support interval" );
	const V3 reached = city.collide( from, cast.collide( from, aim, radiusCm ), radiusCm );
	const float floor = city.landingFloor( from, reached.xy );
	const bool level = std::isfinite( floor ) && std::abs( floor - from.z ) <= maxRiseCm;
	return { level ? simd_make_float3( reached.xy, floor ) : from, V3{ 0, 0, 1 }, floor,
			 !level || simd_any( reached.xy != aim.xy ), level };
}

struct SupportTravel {
	V3 reachedCm{}, velocityCmps{}, counterNs{}, normal{}, slipCmps{};
	float floorCm{}, supportWorkJ{}, peakSupportN{};
	bool blocked{}, supported{};
	V2 residueCm{};
};
struct SupportMotion;
struct GroundObservation {
	using Receivers = Components<SupportMotion>;
	using Reply = traction::Interval;
	using Error = traction::Fault;
	using Services = traction::Placement;
	enum class Phase : uint8_t { Record, Begin, Cut };
	Phase phase;
	traction::Stamp reading{};
	Reply initial() const { return {}; }
};
struct SupportRequest {
	using Receivers = Components<SupportMotion>;
	using Reply = SupportTravel;
	enum class Error { Data, Interval, Geometry };
	struct Services {
		const City& city;
		const Cast& cast;
	};
	// Velocity already contains prior slip. Delta is a new velocity
	// change paid for by one committed physical impulse, exactly once.
	V3 fromCm{}, velocityCmps{}, desiredDeltaCm{}, deltaCmps{}, slipCmps{};
	float massKg{}, radiusCm = 28.f, maxRiseCm = .65f, wet{}, snow{};
	uint8_t supportMask{}; // soles 0..1, palms 2..3, hip/back/shoulder 4..6
	V2 residueCm{};
	float load = 1.f;
	float launchCmps = 0.f, heightCm = 169.f;
	Reply initial() const { return {}; }
};
using SupportResult = fx::Result<SupportTravel, SupportRequest::Error>;
using FootingMaterial = Resource<resources::Footing::Data>;

struct SupportMotion {
	const FootingMaterial* sole = &resources::Footing::Tread;
	const FootingMaterial* palm = &resources::Footing::Palm;
	const FootingMaterial* rolling = &resources::Footing::Drape;
	traction::Interval ground{};
	auto receive( const GroundObservation& q, const traction::Interval& ) const {
		using Result = fx::Result<traction::Interval, traction::Fault>;
		return fx::defer<traction::Interval, traction::Fault, traction::Placement>(
			[previous = ground.next, sole = sole, q]( const traction::Placement& p ) -> Result {
				if ( !p.owner || !sole || !sole->uuid || !traction::valid( sole->data ) )
					return Result::failure( traction::Fault::Data );
				if ( !std::isfinite( simd_length_squared( p.rootCm ) ) || !std::isfinite( p.yaw ) )
					return Result::failure( traction::Fault::Pose );
				switch ( q.phase ) {
					case GroundObservation::Phase::Record:
						if ( !q.reading.present() )
							return Result::success( {} );
						if ( !traction::matches( q.reading, p ) )
							return Result::failure( traction::Fault::Pose );
						for ( auto foot : q.reading.purchase.foot )
							if ( foot.receiver && !foot.valid() )
								return Result::failure( traction::Fault::Data );
						return Result::success( { q.reading, {} } );
					case GroundObservation::Phase::Begin:
						if ( traction::matches( previous, p ) )
							return Result::success( { {}, previous.purchase } );
						break;
					case GroundObservation::Phase::Cut:
						break;
				}
				return Result::success( {} );
			} );
	}
	traction::Coefficients grip( unsigned mask, float wet, float snow ) const {
		const auto* base = ( mask & 3 ) ? sole : ( mask & 12 ) ? palm : rolling;
		if ( !( base && base->uuid && traction::valid( base->data ) ) )
			throw std::logic_error( "Invalid contact support" );
		const auto& law = base->data;
		if ( !( mask & ground.active.mask() ) )
			return traction::unlocated( law, wet, snow );
		const auto fallback = graph::SupportGrip::evaluate( { 1, 1, law.wetRatio, law.snowRatio, wet, snow } );
		const auto ratio = ground.active.ratio( mask, fallback.stick );
		return { law.hold * ratio, law.slide * ratio };
	}
	auto receive( const SupportRequest& q, const SupportTravel& ) const {
		using Fail = SupportRequest::Error;
		const auto* surface = ( q.supportMask & 3 ) ? sole : ( q.supportMask & 12 ) ? palm : rolling;
		return fx::defer<SupportTravel, Fail, SupportRequest::Services>(
			[surface, q, contact = *this]( const SupportRequest::Services& s ) {
				using Result = SupportResult;
				if ( !surface || !surface->uuid )
					return Result::failure( Fail::Data );
				const auto& law = surface->data;
				if ( !traction::valid( law ) )
					return Result::failure( Fail::Data );
				if ( !( q.massKg > 0.f && q.massKg < 1.e7f && q.wet >= 0 && q.wet <= 1 && q.snow >= 0 &&
						q.snow <= 1 && q.radiusCm > 0 && q.radiusCm <= 500 && q.maxRiseCm >= 0 &&
						q.maxRiseCm <= 500 && q.load >= 0 && q.load <= 12.f && q.launchCmps >= 0 &&
						q.launchCmps < 5000 && q.heightCm > 0.f && q.heightCm < 500.f && q.supportMask < 128 &&
						simd_length_squared( q.fromCm ) < 1.e14f &&
						simd_length_squared( q.velocityCmps ) < 1.e12f &&
						simd_length_squared( q.slipCmps ) < 1.e12f &&
						simd_length_squared( q.desiredDeltaCm ) < 1.e8f &&
						simd_length_squared( q.deltaCmps ) < 1.e12f &&
						simd_length_squared( q.residueCm ) < 4.f ) )
					return Result::failure( Fail::Interval );
				auto grip = contact.grip( q.supportMask, q.wet, q.snow );
				constexpr float dt = SimulationTick;
				V3 origin = q.fromCm;
				if ( q.velocityCmps.z != 0.f || !q.supportMask || q.launchCmps > 0.f ) {
					origin.z = s.city.landingFloor( q.fromCm, q.fromCm.xy );
					if ( !std::isfinite( origin.z ) )
						return Result::failure( Fail::Geometry );
				}
				const bool engaged = q.supportMask != 0 && q.fromCm.z <= origin.z + .001f;
				const bool drive = ( q.supportMask & 15 ) != 0;
				const V2 before = q.velocityCmps.xy;
				const V2 commanded = q.desiredDeltaCm.xy * float( SimulationHz );
				// Friction on a rolling support can retard travel but
				// cannot supply positive work to chase a prescribed pose.
				V2 goal = commanded;
				if ( !drive ) {
					const float speed2 = simd_length_squared( before );
					const float progress =
						speed2 > 0 ? std::clamp( simd_dot( commanded, before ) / speed2, 0.f, 1.f ) : 0.f;
					goal = before * progress;
				}
				const float load = engaged ? std::min( law.peakWeight, q.load ) : 0.f;
				ORRA_MARK_MODULE_RAN( "Physics/Rigid/Gravity" );
				const float normalBudget = load * gravityCmS2 * dt;
				// A transfer may share support between sole, palm and back.
				// Split one normal budget. Only matching tread points can
				// spend their observed traction. A rolling patch cannot push.
				if ( load > 0.f && ( q.supportMask & contact.ground.active.mask() ) &&
					 ( q.supportMask & ~3u ) && grip.stick < law.hold ) {
					const unsigned count = std::popcount( unsigned( q.supportMask ) );
					const bool braking = simd_length_squared( goal ) <= simd_length_squared( before ) &&
										 simd_dot( goal - before, before ) <= 0.f;
					traction::Coefficients blend{};
					for ( unsigned i = 1; i < 128; i <<= 1 ) {
						if ( !( q.supportMask & i ) || ( i >= 16 && !braking ) )
							continue;
						const auto* base = i < 4 ? contact.sole : i < 16 ? contact.palm : contact.rolling;
						if ( !base || !base->uuid || !traction::valid( base->data ) )
							return Result::failure( Fail::Data );
						const auto part = contact.grip( i, q.wet, q.snow );
						const float share = ( std::min( base->data.peakWeight, q.load ) / load ) / count;
						blend.stick += part.stick * share;
						blend.slip += part.slip * share;
					}
					grip = blend;
				}
				const V2 effort = goal - before;
				const float need = simd_length( effort );
				// Use the available static reaction when it can bring the
				// support to the requested speed. Otherwise oppose slip
				// without ever crossing the target.
				const bool sliding = simd_length_squared( q.slipCmps.xy ) > 1.e-6f;
				const float limit = traction::allowed( need, normalBudget, grip, sliding );
				const V2 driveDelta = need > limit ? effort * ( limit / need ) : effort;
				const V2 driven = need > limit ? before + driveDelta : goal;
				const V2 free = driven + q.deltaCmps.xy;
				V3 aim = origin;
				const V2 displacement = free * dt + q.residueCm;
				aim.xy += displacement;
				const auto path = onSupport( s.city, s.cast, origin, aim, q.radiusCm, q.maxRiseCm );
				if ( !std::isfinite( path.floorCm ) )
					return Result::failure( Fail::Geometry );
				SupportTravel out;
				out.reachedCm = path.reachedCm;
				out.floorCm = path.floorCm;
				out.normal = path.normal;
				const double vz = double( q.velocityCmps.z ) + q.deltaCmps.z + q.launchCmps;
				const bool moving = q.fromCm.z > out.floorCm || vz != 0.;
				FlightInterval flight{};
				if ( moving ) {
					const float roof = s.city.ceiling( path.reachedCm, q.radiusCm ) - q.heightCm;
					if ( !( roof >= path.floorCm ) )
						return Result::failure( Fail::Geometry );
					flight = flightInterval( q.fromCm.z, vz, path.floorCm, roof, dt );
					out.reachedCm.z = float( flight.heightCm );
				}
				out.supported = path.supported && q.supportMask && ( !moving || flight.landed );
				out.blocked = path.blocked || flight.capped;
				out.residueCm = displacement - ( aim.xy - q.fromCm.xy );
				V2 final = free;
				if ( path.blocked ) {
					// Relative projection at a wall. Keep the unobstructed
					// tangent even for an oblique incoming push.
					const V2 lost = aim.xy - path.reachedCm.xy;
					const float length2 = simd_length_squared( lost );
					if ( !path.supported )
						final = {};
					else if ( length2 > 0 && simd_dot( free, lost ) > 0.f ) {
						// Reconstruct from the tangent. Subtracting nearly equal
						// normal components leaves a spurious velocity at rest.
						if ( lost.x == 0.f )
							final.y = 0.f;
						else if ( lost.y == 0.f )
							final.x = 0.f;
						else {
							const V2 tangent{ -lost.y, lost.x };
							final = tangent * ( simd_dot( free, tangent ) / length2 );
						}
					}
					out.residueCm = {};
				}
				out.velocityCmps = simd_make_float3( final, float( flight.velocityCmps ) );
				out.slipCmps = simd_make_float3( final - goal, 0.f );
				if ( out.blocked )
					out.slipCmps = simd_make_float3( final - driven, 0.f );
				out.counterNs =
					simd_make_float3( ( final - before - q.deltaCmps.xy ) * ( .01f * q.massKg ),
									  ( .01f * q.massKg ) * ( out.velocityCmps.z - q.velocityCmps.z -
															  q.deltaCmps.z + gravityCmS2 * dt ) );
				out.peakSupportN = q.massKg * .01f * std::hypot( simd_length( driveDelta ), normalBudget ) / dt;
				out.supportWorkJ = std::abs( .00005f * q.massKg * simd_dot( driven + before, driveDelta ) );
				return Result::success( out );
			} );
	}
};

// One material observation from the committed pose. The next movement
// interval consumes it once. A cut, changed owner or unmatched pose clears
// the observation. No predicted motion writes a second contact.
inline traction::Drive changeGround( Registry& world, traction::Placement place, GroundObservation event,
									 traction::Drive prior = {} ) {
	const auto* motion = world.get<SupportMotion>( place.owner );
	if ( !motion )
		return {}; // Isolated clients can bind only the dynamic body probes.
	if ( !event.reading.present() && !motion->ground.next.present() && !motion->ground.active.mask() )
		return {};
	auto reply = place.owner.send( event ).run( Context<traction::Placement>{ world, place } );
	if ( !reply )
		throw std::logic_error( "Invalid physical footing or pose" );
	auto next = *motion;
	next.ground = reply.value();
	const unsigned mask = next.ground.active.mask();
	traction::Drive d{};
	if ( mask ) {
		const auto grip = next.grip( mask, 0, 0 );
		const auto& sole = next.sole->data;
		// The actuator already bounds dry motion. An unchanged or stronger
		// surface cannot create new power. Preserve the original path exactly.
		if ( grip.stick < sole.hold )
			d = { grip,	 sole.peakWeight, prior.continuous( place.owner, next.ground.active ),
				  false, place.owner,	  next.ground.active };
	}
	if ( !world.replace( place.owner, next ) )
		throw std::logic_error( "Physical support lost at commit" );
	return d;
}
inline traction::Drive beginGround( Registry& world, Entity actor, V3 rootCm, float yaw, bool cut,
									traction::Drive prior ) {
	using Phase = GroundObservation::Phase;
	return changeGround( world, { actor, rootCm, yaw }, { cut ? Phase::Cut : Phase::Begin }, prior );
}
inline void attachSupport( Registry& world, Entity e ) {
	if ( !world.attach( e, SupportMotion{} ) )
		throw std::logic_error( "Invalid support component" );
}
inline SupportTravel resolveSupport( const Registry& world, Entity e, const SupportRequest& request,
									 const City& city, const Cast& cast ) {
	const auto result = e.send( request ).run( Context<SupportRequest::Services>{ world, { city, cast } } );
	if ( !result )
		throw std::logic_error( "Invalid physical travel or missing support surface" );
	return result.value();
}
} // namespace orra::physics
