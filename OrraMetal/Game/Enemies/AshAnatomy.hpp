#pragma once
#include "Game/Enemies/AshRig.hpp"
#include "Game/City/Exposure.hpp"
#include "Game/Combat/Injuries.hpp"

namespace orra::carrion {
static_assert( AshRegions * 4 <= impact::Location::capacity );

// Each generated animal uses its own local origin. Lay the 180 rest
// spaces side by side for the persistent mark so two abdomens sharing
// the very same coordinates cannot coalesce in Injuries::writeMark.
inline constexpr float chartStrideCm = 128.f;
inline V3 chart( unsigned animal, V3 p ) {
	p.x += chartStrideCm * float( animal );
	return p;
}

inline impact::Part anatomy( unsigned region, float kg ) {
	using impact::Medium;
	switch ( region ) {
		case AshThorax:
			return { Medium::Horn, kg, 3.8f, 4.35f, false };
		case AshFace:
			return { Medium::Horn, kg * .74f, 5.65f, 5.4f, false };
		case AshLeft:
		case AshRight:
			return { Medium::Brood, kg * .49f, 7.9f, 7.2f, false };
		case AshAbdomen:
			return { Medium::Brood, kg * .85f, 5.3f, 4.73f, false };
		default:
			throw std::invalid_argument( "Missing Ashmouth tissue" );
	}
}

// One call sends the first contacting member of a six-animal company.
// Estimate coupled mass from the individual and a small part of the
// moving company. Diameter belongs to the part that actually arrived.
// Values are authored for these oversized adults, in kg and cm.
inline float massKg( unsigned animal ) {
	const auto j = int( animal / seats );
	auto mass = [j]( int slot ) {
		const float s = ashScale( j, slot );
		return .112f * s * s * s;
	};
	float cohort = 0.f;
	for ( int i = 0; i < seats; ++i )
		cohort += mass( i );
	return .77f * mass( int( animal % seats ) ) + .23f * cohort;
}
inline impact::Shape shape( unsigned animal, unsigned region, float wet ) {
	using impact::Action;
	using impact::Object;
	const float kg = massKg( animal ) * ( 1.f + .073f * wet );
	const float scale = ashScale( int( animal / seats ), int( animal % seats ) );
	switch ( region ) {
		case AshThorax:
			return { Object::Swarm, Action::Strike, kg, scale * V2{ 3.71f, 3.18f } };
		case AshFace:
			return { Object::Swarm, Action::Pierce, kg * .74f, scale * V2{ 1.83f, 1.12f },
					 combat::Effect::Poison };
		case AshLeft:
		case AshRight:
			return { Object::Wing, Action::Graze, kg * .18f, scale * V2{ 1.92f, .29f } };
		case AshAbdomen:
			return { Object::Swarm, Action::Sweep, kg * .85f, scale * V2{ 3.32f, 2.55f } };
		default:
			throw std::invalid_argument( "Missing Ashmouth contact shape" );
	}
}

// Conditions belong to the inner and outer flights on each side. Keep
// all twenty functional channels in Injuries. For the visible response
// take the strongest inhibited organ in each flight, and locate its most
// recent mark if retained. The fallback value 180 describes group load
// only, so an evicted mark cannot be painted on an unrelated insect.
inline V4 impairment( const impact::Injuries& body ) {
	V4 result{};
	if ( !body.active() )
		return result;
	for ( unsigned group = 0; group < 4; ++group ) {
		unsigned winner = 0;
		float strength = 0;
		for ( unsigned region = 0; region < AshRegions; ++region ) {
			const auto slot = group * AshRegions + region;
			const auto& q = body.part( slot );
			if ( q.inhibition > strength ) {
				strength = q.inhibition;
				winner = slot;
			}
		}
		if ( !strength )
			continue;
		float youngest = 1801.f;
		int animal = seats * companies;
		for ( const auto& m : body.marks() ) {
			if ( !m.active() || m.site.part != winner || m.age >= youngest )
				continue;
			const auto id = int( std::round( m.site.bindCm.x / chartStrideCm ) );
			if ( id < 0 || id >= seats * companies || unsigned( ashGroup( id / seats ) ) != group )
				throw std::logic_error( "Unbound Ashmouth damage chart" );
			youngest = m.age;
			animal = id;
		}
		// A split membrane stays split after a motor can contribute
		// again. Its edge opens over the first 100 ms of the mark.
		const float wear =
			impact::unit( 3.12f * body.part( winner ).integrityLoss ) * ease( youngest, 0.f, .10f );
		result[group] = encodeFault( animal, winner % AshRegions, strength, wear );
	}
	return result;
}

// Wind is in world m/s. Applied force uses the actor's local axes. A
// transient droplet adds a small load to the normally shedding cuticle.
inline V4 weatherLoad( const weather::Coating& coat, float yaw ) {
	if ( !coat.local.valid() || !std::isfinite( yaw ) ||
		 !( coat.water >= 0.f && coat.water <= 1.f && coat.drops >= 0.f && coat.drops <= 1.f ) )
		throw std::invalid_argument( "Invalid Ashmouth weather" );
	const V3 local = ashYaw( coat.local.windMps, -yaw );
	const float film = .82f * coat.water + .18f * coat.drops;
	return simd_make_float4( local / ( 1.f + simd_length( local ) / 8.f ), film );
}
inline BodyLoad resting( const impact::Injuries& body, const weather::Coating& coat, float yaw ) {
	return { {}, {}, impairment( body ), weatherLoad( coat, yaw ) };
}

inline bool available( unsigned mask, int team, unsigned region ) {
	const unsigned block = ( mask >> ( AshRegions * ashGroup( team ) ) );
	const unsigned flight = ( 1u << AshFace ) | ( 1u << AshThorax );
	const unsigned wings = ( 1u << AshLeft ) | ( 1u << AshRight );
	return !( block & ( flight | ( 1u << region ) ) ) && ( block & wings ) != wings;
}
} // namespace orra::carrion
