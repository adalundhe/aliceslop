#pragma once
#include "Game/Combat/Receiver.hpp"
#include "Game/Combat/ContactEvents.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/RigidQuery.hpp"

namespace orra::combat {
// Borrow only for this simulation step. Actors have their own moving sites.
struct Cover {
	V3 originCm{};
	std::span<const physics::Collider> surfaces, fixtures;
	std::span<const physics::Body> bodies;
	const physics::RigidIndex* surfaceIndex = nullptr;
	const physics::RigidIndex* fixtureIndex = nullptr;
	float first( V3 from, V3 to, float radius ) const {
		from -= originCm;
		to -= originCm;
		auto fraction = []( const physics::Collision& hit ) { return hit.b ? hit.fraction : 2.f; };
		float a = 2.f;
		if ( surfaceIndex ) {
			physics::rigid::Cast cast( from, to, radius, ~0u, 0, 0.f, 1.f );
			surfaceIndex->consider( cast );
			for ( const auto& b : bodies )
				cast.object( b );
			a = fraction( cast.hit );
		} else {
			a = fraction( physics::sweepSphere( from, to, radius, surfaces, bodies ) );
		}
		if ( !a )
			return 0.f;
		if ( fixtureIndex )
			return std::min( a, fraction( fixtureIndex->sweepSphere( from, to, radius ) ) );
		if ( fixtures.empty() )
			return a;
		return std::min( a, fraction( physics::sweepSphere( from, to, radius, fixtures ) ) );
	}
	float first( V3 from, V3 to, float radius, const physics::RigidIndex& indexedSurfaces ) const {
		Cover accelerated = *this;
		accelerated.surfaceIndex = &indexedSurfaces;
		return accelerated.first( from, to, radius );
	}
};
} // namespace orra::combat

namespace orra::impact {
inline bool held( const Receiver& r, unsigned site ) {
	return r.gloves.body.authority().covers( r.action.guard, site );
}

// The emitter supplies two world marks and a duration in fixed game ticks.
// A release remains independent of focus, later motion and camera sampling.
struct Release {
	uint32_t emitter = 0;
	Shape feature{};
	V3 startCm{}, endCm{};
	float radiusCm = 0;
	uint32_t ticks = 0;
	bool valid() const {
		return emitter && emitter != nell && emitter != environmentSource &&
			   feature.delivery != Delivery::Environmental && feature.valid() &&
			   feature.delivery != Delivery::Contact && radiusCm > 0.f && radiusCm <= 1000.f && ticks &&
			   ticks <= 30 * SimulationHz && simd_length_squared( startCm ) < 1.e14f &&
			   simd_length_squared( endCm ) < 1.e14f && simd_distance_squared( startCm, endCm ) > 0.f &&
			   simd_distance( startCm, endCm ) <= 5000.f * ticks;
	}
};
struct Intercept {
	Reply reply{};
	uint32_t emitter = 0;
	unsigned station = 0, probe = 0;
	float fraction = 0.f;
	uint8_t site = 0, channel = 0;
	Entity source{};
	// Detached fronts have no second body to receive a reciprocal hit.
	// Their contact can still be heard. No injury, status or material
	// failure is inferred from a successful return.
	Event deflection{};
	bool confirmed( uint32_t id ) const { return emitter == id && reply.returnedBy( id ); }
	uint64_t digest() const {
		if ( !emitter )
			return 0;
		const uint64_t address = ( uint64_t( station ) << 32 ) | probe;
		uint64_t stamp = reply.serial() ^ std::rotl( reply.impact.drive.digest(), 17 );
		if ( reply.impact.serial )
			for ( auto v : { reply.impact.impulseNs, reply.impact.pointCm } )
				for ( float f : { v.x, v.y, v.z } )
					stamp = ( stamp ^ std::bit_cast<uint32_t>( f ) ) * 1099511628211ull;
		return stamp ^ ( uint64_t( reply.resonance ) << 19 ) ^ ( uint64_t( emitter ) << 32 ) ^
			   std::rotl( address, 9 ) ^ std::bit_cast<uint32_t>( fraction ) ^ ( uint64_t( site ) << 40 ) ^
			   ( uint64_t( channel ) << 48 );
	}
};
class Flights {
public:
	// A single encounter can use both hands on this tick. Reserve both
	// slots up front. Refuse a new release before charging its producer.
	static constexpr size_t capacity = Batch::capacity - 2;
	bool release( const Release& effect ) {
		if ( !effect.valid() )
			throw std::invalid_argument( "Invalid detached combat effect" );
		if ( count == capacity )
			return false;
		pending[count++] = { effect, 0 };
		return true;
	}
	bool active() const { return count != 0; }

private:
	friend class Exchange;
	void validate( float dt, const combat::Cover* cover ) const {
		if ( landed )
			throw std::logic_error( "Previous flight contacts still pending" );
		if ( count && ( !cover || dt != SimulationTick ) )
			throw std::logic_error( "Detached combat requires cover and one simulation tick" );
	}
	// Snapshot the actual hit and its eligibility. No reference to the
	// caller's receiver, cover, or moving pose survives the sweep.
	struct Candidate {
		Hit hit;
		unsigned station;
	};
	std::array<Candidate, capacity> candidates{};
	size_t landed = 0, numbered = 0, offer = capacity;
	bool closed = false;
	void advance( const Targets& targets, const Receiver& r, const combat::Cover* cover ) {
		closed = false;
		if ( !count )
			return;
		struct Arrival {
			Crossing at;
			Release effect;
		};
		std::array<Arrival, capacity> contacts;
		size_t arrivals = 0, keep = 0;
		for ( size_t i = 0; i < count; ++i ) {
			auto item = pending[i];
			const auto& effect = item.effect;
			auto position = [&]( uint32_t k ) {
				if ( k == effect.ticks )
					return effect.endCm;
				return effect.startCm + ( effect.endCm - effect.startCm ) * ( float( k ) / effect.ticks );
			};
			Trace path{ position( item.age ), position( item.age + 1 ) };
			if ( item.age ) {
				path.earlier = position( item.age - 1 );
				path.continuous = true;
			}
			Crossing first;
			targets.gather( first, path, effect.radiusCm, 0 );
			// Equal-time cover wins. Reject an occluded crossing before
			// assigning a serial or opening a receiving chart.
			const auto obstruction = cover->first( path.before, path.now, effect.radiusCm );
			if ( obstruction <= 1.f && obstruction <= first.time )
				continue;
			if ( first.arrived() ) {
				contacts[arrivals++] = { first, effect };
			} else if ( ++item.age < effect.ticks )
				pending[keep++] = item;
		}
		count = keep;
		// Stable ties fall back to release order.
		for ( size_t i = 1; i < arrivals; ++i )
			for ( size_t j = i; j && contacts[j].at.time < contacts[j - 1].at.time; --j )
				std::swap( contacts[j], contacts[j - 1] );
		for ( size_t i = 0; i < arrivals; ++i ) {
			auto& [at, effect] = contacts[i];
			// A local ordinal validates this private candidate. The encounter
			// assigns its journal sequence only after ordering both producers.
			auto h = targets.incoming( landed + 1, effect.emitter, r, effect.feature, at );
			if ( !h.valid() )
				throw std::logic_error( "Unbound detached contact" );
			if ( simd_dot( h.contact.normal, h.contact.velocityMps ) <= 0.f )
				continue;
			if ( offer == capacity && turnable( h.shape.delivery ) && r.intercepts( h.source, at.station ) )
				offer = landed;
			h.guarded = h.shape.delivery != Delivery::Hex && held( r, h.site.part );
			candidates[landed++] = { h, at.station };
		}
	}
	// Connected producers submit in time order. Reserve earlier flights'
	// serials only when the connected transaction succeeds. Ties go to
	// the already released flight and then to the first release.
	size_t through( float fraction ) const {
		size_t end = numbered;
		while ( end < landed && candidates[end].hit.contact.fraction <= fraction )
			++end;
		return end;
	}
	void number( uint64_t& serial, size_t end ) {
		while ( numbered < end )
			candidates[numbered++].hit.serial = ++serial;
	}
	void finish( uint64_t& serial, Batch& incoming, Intercept& turned ) {
		if ( !landed )
			return;
		if ( landed - numbered > UINT64_MAX - serial )
			throw std::length_error( "Flight journal exhausted" );
		number( serial, landed );
		for ( size_t i = 0; i < landed; ++i ) {
			auto& [h, station] = candidates[i];
			if ( i == offer && !turned.emitter ) {
				h.guarded = false;
				// Cancel only the intercepted effect. The distant emitter
				// did not touch the guard and cannot take reciprocal damage.
				turned = { {}, h.source, station, 0, h.contact.fraction, h.site.part, 0 };
				turned.reply.opponent = h.source;
				turned.reply.sequence = h.serial;
				turned.reply.turned = true;
				// The released effect owns its momentum. No remote force
				// or damage is addressed back to its original source.
				const auto transfer = evaluate( h, anatomy::tissue( h.site.part ) ).transfer;
				if ( transfer.moving() ) {
					turned.reply.impact = {
						transfer.impulseNs, h.contact.pointCm, h.serial, 0.f, h.site.part, false,
						h.contact.fraction };
					turned.reply.impact.drive = combat::GuardDrive::from(
						h, { transfer.normalNs, transfer.slideNs, transfer.energyJ, transfer.areaCm2 } );
					auto& contact = turned.deflection;
					contact.hit = h;
					contact.response.transfer = transfer;
					contact.response.outcome.guard = combat::Guard::Turned;
					contact.surface = anatomy::tissue( h.site.part ).surface;
				}
				if ( h.shape.delivery == Delivery::Spell )
					turned.reply.resonance = h.shape.effect;
				continue;
			}
			// Preserve every committed reciprocal serial. No producer can
			// mistake this insertion for a second connected receipt.
			size_t at = incoming.count;
			if ( at == Batch::capacity )
				throw std::logic_error( "Unreserved flight contact" );
			while ( at && incoming.records[at - 1].serial > h.serial ) {
				incoming.records[at] = incoming.records[at - 1];
				--at;
			}
			incoming.records[at] = h;
			++incoming.count;
		}
		landed = numbered = 0;
		offer = capacity;
		closed = true;
	}
	uint64_t digest() const {
		uint64_t hash = 0;
		auto mix = [&]( uint32_t n ) { hash = ( hash ^ n ) * 1099511628211ull; };
		if ( landed ) {
			mix( uint32_t( offer ) );
			mix( uint32_t( numbered ) );
			for ( size_t i = 0; i < landed; ++i ) {
				const auto h = candidates[i].hit.digest();
				mix( uint32_t( h ) );
				mix( uint32_t( h >> 32 ) );
				mix( candidates[i].station );
			}
		}
		for ( size_t i = 0; i < count; ++i ) {
			const auto& item = pending[i];
			const auto& e = item.effect;
			mix( e.emitter );
			mix( e.ticks );
			mix( item.age );
			mix( uint32_t( e.feature.delivery ) | ( uint32_t( e.feature.object ) << 8 ) |
				 ( uint32_t( e.feature.action ) << 16 ) | ( uint32_t( e.feature.effect ) << 24 ) );
			for ( float x : { e.startCm.x, e.startCm.y, e.startCm.z, e.endCm.x, e.endCm.y, e.endCm.z,
							  e.radiusCm, e.feature.massKg, e.feature.diameterCm.x, e.feature.diameterCm.y } )
				mix( std::bit_cast<uint32_t>( x ) );
		}
		return hash;
	}

	struct Pending {
		Release effect;
		uint32_t age;
	};
	std::array<Pending, capacity> pending{};
	size_t count = 0;
};
} // namespace orra::impact
