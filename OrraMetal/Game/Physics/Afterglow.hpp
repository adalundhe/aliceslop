#pragma once
#include "Game/Physics/LightTransfer.hpp"
#include "Game/Physics/Transfer.hpp"
#include "Game/Physics/RigidQuery.hpp"
#include "Game/Physics/FieldHash.h"

namespace orra::physics::light_transfer {
// A light-bearing contact splits the last measured emitting area amongst
// short-lived, optically thin parcels. No extra force, body or heat.
class Scatter {
	static constexpr unsigned maxPackets = 128;
	struct Motion {
		V3 bindLocalCm{}, velocityMps{}, initialRGB{};
		float area{}, radius{}, from{};
		const Resource<Law>* law{};
	};
	std::array<impact::Carrier, maxPackets> signals{};
	std::array<Motion, maxPackets> moves{};
	V3 origin{};
	unsigned count{};
	uint64_t cursor{};
	Account ledger{};
	static bool admissible( const Law& k ) {
		return k.lifetimeS > 0 && k.lifetimeS < 2.f && k.halfLifeS > 0 && k.halfLifeS <= k.lifetimeS &&
			   k.relaxationS > 0 && k.relaxationS <= 2.f && k.split > 0 && k.split <= 1.f &&
			   k.normalShare >= 0 && k.tangentShare >= 0 && k.spread >= 0 &&
			   k.normalShare + k.tangentShare + k.spread <= 1.f && k.extent > 0 && k.extent < 1 &&
			   k.packets > 1 && k.packets <= maxPackets && k.split <= k.extent * k.extent * k.packets;
	}
	void place( const Launch& q, const Resource<Law>& resource ) {
		const auto& p = q.light;
		const auto& law = resource.data;
		const float area = p.areaCm2 * ( law.split / float( law.packets ) );
		const float r = p.radiusCm * law.extent;
		const V3 bound = p.velocityMps - q.relativeMps;
		const float closing = std::max( 0.f, -simd_dot( q.relativeMps, q.outward ) );
		const V3 tangent = q.relativeMps - q.outward * simd_dot( q.relativeMps, q.outward );
		const V3 axis = std::abs( q.outward.z ) < .8f ? V3{ 0, 0, 1 } : V3{ 1, 0, 0 };
		const V3 u = simd_normalize( simd_cross( axis, q.outward ) ), v = simd_cross( q.outward, u );
		const unsigned seed = field_sample::mixBits( unsigned( p.id ) ^ unsigned( p.id >> 32 ) ^ q.owner );
		const float offset = field_sample::unitSample( seed );
		// The surface moves in world coordinates. Tangential flow is
		// carried through separately from outward release and dispersion.
		const float spread = std::hypot( closing, simd_length( tangent ) ) * law.spread;
		for ( unsigned i = 0; i < law.packets; ++i ) {
			const float f = ( float( i ) + .5f ) / law.packets;
			const float a = ( offset + .61803399f * float( i ) ) * 2.f * std::numbers::pi_v<float>;
			const V3 spreadDir = u * std::cos( a ) + v * std::sin( a );
			const V3 velocity = bound + law.tangentShare * tangent +
								q.outward * ( closing * law.normalShare * std::sqrt( 1.f - f ) ) +
								spreadDir * ( spread * std::sqrt( f ) );
			const auto index = count++;
			const auto serial = ++cursor;
			moves[index] = { q.pointCm - origin, velocity, p.emittedRGB, area, r, q.from, &resource };
			signals[index] = { serial, q.source,   q.pointCm,	 velocity, r,
							   0.f,	   p.material, p.emittedRGB, area,	   0.f };
			ledger.launchedCm2 += area;
		}
		++ledger.accepted;
	}

public:
	const Account& account() const { return ledger; }
	bool active() const { return count != 0; }
	std::span<const impact::Carrier> view() const { return { signals.data(), count }; }
	void frame( V3 next ) {
		if ( simd_all( next == origin ) )
			return;
		for ( unsigned i = 0; i < count; ++i )
			moves[i].bindLocalCm += origin - next;
		origin = next;
	}
	// A session invalidates every earlier plan. Commit is all-or-none
	// for a source. A full page records a refusal, never a late revival.
	bool commit( Registry& world, const Launch& q ) {
		const auto* sink = world.get<Sink>( q.receiver );
		const auto* owner = world.get<ParticleSource>( q.receiver );
		if ( !sink || !owner || owner->session != q.session || world.resolve( q.owner ) != q.receiver )
			return false;
		const auto& credit = sink->instance.state;
		const auto current = credit.session == q.session ? credit : Credit{ credit.owner, 0, q.session };
		if ( credit.owner != q.owner || current.serial != q.expected || q.seen != current.seen ||
			 !current.accepts( q.serial ) )
			return false;
		const auto* profile = sink->instance.base;
		if ( !profile || !profile->uuid || !admissible( profile->data ) )
			throw std::invalid_argument( "Invalid radiance release" );
		const auto packets = profile->data.packets;
		const auto& law = profile->data;
		// Bound input to the same domain used when packing the field,
		// including the fastest possible tangent and expanding direction.
		const float bound = simd_length( q.light.velocityMps - q.relativeMps ) +
							( law.normalShare + law.tangentShare + law.spread ) * simd_length( q.relativeMps );
		if ( !( bound < 1.e4f &&
				simd_length( q.pointCm ) + 100.f * law.lifetimeS * std::max( bound, 100.f ) < 1.e7f ) )
			return false;
		if ( cursor > UINT64_MAX - packets )
			throw std::overflow_error( "Light identity exhausted" );
		if ( !world.replace( q.receiver, Sink{ { profile, current.with( q.serial ) } } ) )
			return false;
		++ledger.received;
		ledger.offeredCm2 += q.light.areaCm2;
		if ( packets > maxPackets - count ) {
			++ledger.rejected;
			return false;
		}
		place( q, *profile );
		return true;
	}
	bool accept( Registry& world, const impact::Event& e, bool delayed ) {
		if ( !e.hit.carrier.id )
			return false;
		const auto who = world.resolve( e.hit.recipient );
		const auto* body = world.get<ParticleSource>( who );
		if ( !body )
			return false;
		const auto proposal =
			who.send( Quench::settled( who, e, delayed ) ).run( Context<Medium>{ world, { body->session } } );
		if ( !proposal )
			return false;
		return commit( world, proposal.value() );
	}
	// Movement uses the actual fraction remaining since entry, exact
	// linear drag at constant carrier velocity and the collision query's
	// own swept time interval. A stopped or obstructed point expires.
	template <class Trace> void advance( V3 windMps, const Trace& trace ) {
		unsigned kept = 0;
		for ( unsigned i = 0; i < count; ++i ) {
			auto m = moves[i];
			auto c = signals[i];
			const auto& law = m.law->data;
			const float dt = ( 1.f - m.from ) * SimulationTick;
			const float age = c.ageSeconds + dt;
			if ( age >= law.lifetimeS ) {
				++ledger.retired;
				continue;
			}
			const float relative = -std::expm1( -dt / law.relaxationS );
			const V3 offset = m.velocityMps - windMps;
			const V3 next = m.bindLocalCm + 100.f * ( windMps * dt + offset * ( law.relaxationS * relative ) );
			if ( dt > 0 && trace( m.bindLocalCm, next, std::max( 0.f, m.from ) ) ) {
				++ledger.occluded;
				continue;
			}
			m.from = 0;
			m.velocityMps -= offset * relative;
			m.bindLocalCm = next;
			c.velocityMps = m.velocityMps;
			c.worldCm = origin + next;
			c.trajectoryAgeSeconds = c.ageSeconds = age;
			const float fall = age / law.lifetimeS;
			const float fade = std::exp2( -age / law.halfLifeS ) * ( 1.f - fall * fall );
			c.areaCm2 = m.area * ( 1.f - .85f * fall );
			c.emittedRGB = m.initialRGB * fade;
			c.radiusCm = m.radius * std::sqrt( 1.f - .85f * fall );
			signals[kept] = c;
			moves[kept++] = m;
		}
		count = kept;
	}
	uint64_t digest() const {
		if ( !ledger.received )
			return 0;
		uint64_t h = cursor;
		auto word = [&]( uint64_t x ) { h = ( h ^ x ) * 1099511628211ull; };
		auto scalar = [&]( float x ) { word( std::bit_cast<uint32_t>( x ) ); };
		auto vec = [&]( V3 p ) {
			scalar( p.x );
			scalar( p.y );
			scalar( p.z );
		};
		word( ledger.received );
		word( ledger.accepted );
		word( ledger.rejected );
		word( ledger.occluded );
		word( ledger.retired );
		word( std::bit_cast<uint64_t>( ledger.launchedCm2 ) );
		word( std::bit_cast<uint64_t>( ledger.offeredCm2 ) );
		for ( unsigned i = 0; i < count; ++i ) {
			auto& c = signals[i];
			const auto& m = moves[i];
			word( c.id );
			word( c.owner );
			for ( auto k : c.material.bytes )
				word( k );
			for ( auto k : m.law->uuid.bytes )
				word( k );
			vec( m.bindLocalCm );
			vec( m.velocityMps );
			vec( m.initialRGB );
			scalar( c.ageSeconds );
			scalar( m.area );
			scalar( m.radius );
			scalar( m.from );
		}
		return h;
	}
};
} // namespace orra::physics::light_transfer
