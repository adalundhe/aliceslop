#pragma once
#include "Game/Combat/ContactEvents.hpp"
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Resources/Generated/Afterglow.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <array>
#include <cstdint>
#include <cmath>
#include <numbers>
#include <span>
namespace orra::physics::light_transfer {
// This receiver only moves the residual optical population of a paid
// source. It has no access to inertia, damage, poise or input.
using Law = resources::Afterglow::Data;
struct Account {
	uint64_t received{}, accepted{}, retired{}, occluded{}, rejected{};
	double offeredCm2{}, launchedCm2{};
};
struct Sink;
enum class Error : uint8_t { Empty, WrongOwner, Unconfirmed, Repeated, Impossible };
struct Medium {
	uint64_t session{};
};
struct Launch {
	Entity receiver{};
	uint64_t expected{}, session{}, serial{}, seen{};
	uint32_t source{}, owner{};
	V3 pointCm{}, outward{}, relativeMps{};
	impact::CarrierSource light{};
	float from = 0;
};
struct Quench {
	using Receivers = Components<Sink>;
	using Services = Medium;
	using Reply = Launch;
	using Error = light_transfer::Error;
	Entity receiver{};
	uint32_t source{}, owner{};
	uint64_t serial{};
	impact::Contact site{};
	impact::CarrierSource light{};
	bool confirmed{}, delayed{};
	Reply initial() const { return {}; }
	static Quench settled( Entity receiver, const impact::Event& e, bool delayed ) {
		const auto& h = e.hit;
		return { receiver,
				 h.source,
				 h.recipient,
				 h.serial,
				 h.contact,
				 h.carrier,
				 h.valid() && e.response.transfer.moving() &&
					 ( e.response.outcome.guard == combat::Guard::Turned
						   ? !e.response.outcome.lost && !e.response.effective() &&
								 impact::turnable( h.shape.delivery )
						   : e.response.effective() ),
				 delayed };
	}
};
using Result = fx::Result<Launch, Error>;
struct Credit {
	uint32_t owner{};
	uint64_t serial{}, session{}, seen{};
	// A current deflection and a preceding contact can be delivered to
	// the same body in opposite order. Admit only unseen serials within
	// the bounded overlap of the two journals, regardless of order.
	bool accepts( uint64_t n ) const {
		if ( !n )
			return false;
		if ( n > serial )
			return true;
		return serial - n < 64 && ( seen & ( 1ull << ( serial - n ) ) ) == 0;
	}
	Credit with( uint64_t n ) const {
		if ( n <= serial )
			return { owner, serial, session, seen | ( 1ull << ( serial - n ) ) };
		return { owner, n, session, ( ( n - serial >= 64 ? 0ull : seen << ( n - serial ) ) | 1ull ) };
	}
};
struct Sink {
	Instance<Law, Credit> instance;
	auto receive( const Quench& request, const Launch& ) const {
		return fx::defer<Launch, Error, Medium>( [now = instance.state, request]( const Medium& service ) {
			const auto& x = request;
			if ( !x.receiver || !x.owner || !x.source || x.source == x.owner || x.owner != now.owner ||
				 !service.session )
				return Result::failure( Error::WrongOwner );
			if ( !x.serial || !x.light.id )
				return Result::failure( Error::Empty );
			if ( !x.confirmed )
				return Result::failure( Error::Unconfirmed );
			const auto prior = now.session == service.session ? now : Credit{ now.owner, 0, service.session };
			if ( !prior.accepts( x.serial ) )
				return Result::failure( Error::Repeated );
			const auto& a = x.light;
			if ( !x.site.valid() || !a.valid() || simd_length_squared( a.velocityMps ) >= 1.e8f ||
				 simd_dot( x.site.velocityMps, x.site.normal ) <= 0.f ||
				 a.areaCm2 > 1.00001f * std::numbers::pi_v<float> * a.radiusCm * a.radiusCm ||
				 simd_length_squared( a.emittedRGB ) >= 1.e10f )
				return Result::failure( Error::Impossible );
			// World normals in the collision stream point INTO the receiver.
			// A delayed injury carries the original entry fraction.
			return Result::success( { x.receiver, prior.serial, service.session, x.serial, prior.seen, x.source,
									  x.owner, x.site.pointCm, -x.site.normal, x.site.velocityMps, a,
									  x.site.fraction - ( x.delayed ? 1.f : 0.f ) } );
		} );
	}
};
} // namespace orra::physics::light_transfer
