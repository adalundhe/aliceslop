#pragma once
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Combat/ContactEvents.hpp"
#include "Game/Physics/LightTransfer.hpp"
#include "Game/Physics/Matter.hpp"

namespace orra::physics {
struct Emission {
	uint64_t seed;
	Material material;
	V3 pointCm, outward, incidentMps;
	float energyJ, spreadCm, fraction;
};

// The receiving chart checks identity, the source component selects
// transport. Evaluation is read-only. Commit checks the generation and
// the consumed serial again after the job barrier.
struct ReceiverChart;
struct ParticleSource;
enum class TransferFault : uint8_t { WrongOwner, InvalidContact, MissingChart, Repeated };
struct TransferSpace {
	V3 originCm;
};
struct TransferDelta {
	uint64_t expected{}, serial{};
	uint32_t recipient{};
	bool admitted = false;
	Emission release{};
	uint64_t session = 0;
};
struct Transfer {
	using Receivers = Components<ReceiverChart, ParticleSource>;
	using Services = TransferSpace;
	using Reply = TransferDelta;
	using Error = TransferFault;
	uint32_t recipient;
	uint64_t serial;
	Emission source;
	Reply initial() const { return {}; }
	static Transfer from( const impact::Event& e, bool delayed ) {
		static_assert( unsigned( impact::Debris::Count ) == unsigned( Material::Limestone ) );
		const auto& h = e.hit;
		const auto& r = e.response;
		const auto& c = h.contact;
		const Material m = r.effective() ? Material( r.debris ) : Material::None;
		return { h.recipient,
				 h.serial,
				 { h.digest(), m, c.pointCm, -c.normal, c.velocityMps, r.transfer.energyJ, r.sizeCm,
				   delayed ? 0.f : c.fraction } };
	}
};
using TransferResult = fx::Result<TransferDelta, TransferFault>;
struct ReceiverChart {
	uint32_t instance;
	auto receive( const Transfer& request, const TransferDelta& ) const {
		return fx::defer<TransferDelta, TransferFault, TransferSpace>(
			[owner = instance, request]( const TransferSpace& chart ) {
				if ( !owner || request.recipient != owner )
					return TransferResult::failure( TransferFault::WrongOwner );
				Emission source = request.source;
				source.pointCm -= chart.originCm;
				if ( !request.serial ||
					 !( source.material > Material::None && source.material < Material::Limestone &&
						source.energyJ >= 0.f && source.energyJ <= 1.e14f && source.spreadCm >= 0.f &&
						source.spreadCm <= 1.e4f && source.fraction >= 0 && source.fraction <= 1 &&
						simd_length_squared( source.pointCm ) < 1.e14f &&
						simd_length_squared( source.incidentMps ) <= 1.e8f &&
						std::abs( simd_length_squared( source.outward ) - 1.f ) < .002f ) )
					return TransferResult::failure( TransferFault::InvalidContact );
				return TransferResult::success( { 0, request.serial, owner, false, source } );
			} );
	}
};
struct ParticleSource {
	uint64_t consumed = 0, session = 1;
	auto receive( const Transfer&, const TransferDelta& prior ) const {
		return fx::defer<TransferDelta, TransferFault, TransferSpace>(
			[last = consumed, previous = session, prior]( const TransferSpace& ) {
				if ( !prior.recipient )
					return TransferResult::failure( TransferFault::MissingChart );
				if ( prior.serial <= last )
					return TransferResult::failure( TransferFault::Repeated );
				auto ready = prior;
				ready.admitted = true;
				ready.expected = last;
				ready.session = previous;
				return TransferResult::success( ready );
			} );
	}
};
inline void attachCharacter( Registry& world, Entity entity, uint32_t owner ) {
	if ( !entity || !owner || world.resolve( owner ) != entity ||
		 !world.attach( entity, ReceiverChart{ owner } ) || !world.attach( entity, ParticleSource{} ) ||
		 !world.attach( entity, light_transfer::Sink{ { &resources::Afterglow::Air, { owner } } } ) )
		throw std::logic_error( "Character physics attachment" );
}
// A station change can retain both the character and its entity generation.
// Old jobs and contact numbers refer to the previous encounter.
inline void beginTransfers( Registry& world ) {
	world.each<ParticleSource>( [&]( Entity e, const ParticleSource& source ) {
		const auto session = source.session + 1;
		if ( !session || !world.replace( e, ParticleSource{ 0, session } ) )
			throw std::logic_error( "Invalid contact session" );
	} );
}
inline bool consume( Registry& world, Entity entity, const TransferDelta& delta ) {
	const auto* current = world.get<ParticleSource>( entity );
	const auto* chart = world.get<ReceiverChart>( entity );
	if ( !delta.admitted || world.resolve( delta.recipient ) != entity || !current || !chart ||
		 chart->instance != delta.recipient || current->session != delta.session ||
		 current->consumed != delta.expected || delta.serial <= delta.expected )
		return false;
	return world.replace( entity, ParticleSource{ delta.serial, delta.session } );
}
} // namespace orra::physics
