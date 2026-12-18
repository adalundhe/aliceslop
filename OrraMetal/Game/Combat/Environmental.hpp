#pragma once
#include "Game/Combat/Contact.hpp"
#include "Game/Physics/Environmental.hpp"

namespace orra::impact {
// The owner advances this Physics cursor only after accepting publication.
// Exchange serials on the injury record belong to a different sequence.
struct EnvironmentServices {
	const Injuries& before;
	uint64_t lastArrivalSerial;
};
struct EnvironmentTransfer {
	bool accepted = false;
	V3 impulseNs{};
	Contact contact{};
	float patchAreaCm2 = 0;
	double dissipatedJ = 0, slidingJ = 0;
	physics::Material material{};
	Location site{};
	bool appliedToRecipient = false;
	double recipientJ = 0;
	bool fitted = false;
};
// Publication is the authority to change a kinematic recipient. An
// already consumed physical response still has a receipt, but no impulse.
struct EnvironmentCommit {
	uint64_t serial = 0;
	V3 impulseNs{};
	operator bool() const noexcept { return serial != 0; }
};
struct EnvironmentRequest {
	using Receivers = Components<ContactBody>;
	using Reply = EnvironmentTransfer;
	using Error = Fault;
	using Services = EnvironmentServices;
	physics::Arrival arrival;
	Reply initial() const { return {}; }
};

inline auto ContactBody::receive( const EnvironmentRequest& request, const EnvironmentTransfer& ) const {
	return fx::defer<EnvironmentTransfer, Fault, EnvironmentServices>( [id = instance, a = request.arrival](
																		   const EnvironmentServices& state ) {
		using Result = fx::Result<EnvironmentTransfer, Fault>;
		using Cause = physics::Arrival::Cause;
		if ( !id || id != a.instance )
			return Result::failure( Fault::WrongRecipient );
		if ( !a.serial || !a.source || !a.site || ( a.cause != Cause::Dynamic && a.cause != Cause::Landing ) ||
			 ( a.cause == Cause::Landing && ( !a.appliedToRecipient || a.chart || a.part != UINT8_MAX ) ) ||
			 ( a.material == physics::Material::None &&
			   ( a.cause != Cause::Landing || ( a.source >> 48 ) != 0x1fffu ) ) ||
			 a.material >= physics::Material::Count )
			return Result::failure( Fault::Invalid );
		if ( a.serial <= state.lastArrivalSerial )
			return Result::failure( Fault::Stale );
		// Physics reports receiver minus source. Combat measures source
		// minus receiver. Normal and impulse already act on this body.
		const Contact contact{ a.worldCm, a.normal, -a.relativeMps, {}, a.fraction };
		const Location site{ a.bindCm, a.bindNormal, a.part };
		const bool landing = a.cause == Cause::Landing;
		if ( !contact.valid() ||
			 ( !landing && ( a.part >= Location::capacity || ( id == nell && a.part >= anatomy::Count ) ) ) ||
			 ( a.chart && ( !site.valid() || !( a.patchAreaCm2 > 0 && std::isfinite( a.patchAreaCm2 ) ) ) ) ||
			 ( !a.chart && ( a.patchAreaCm2 != 0.f || !simd_all( a.bindCm == V3{} ) ||
							 !simd_all( a.bindNormal == V3{} ) ) ) ||
			 !std::isfinite( simd_length_squared( a.impulseNs ) ) ||
			 !( std::isfinite( a.dissipatedJ ) && a.slidingJ >= 0 && a.slidingJ <= a.dissipatedJ &&
				a.recipientJ >= 0 && a.recipientJ <= a.dissipatedJ && a.recipientJ <= 1.e14 ) )
			return Result::failure( Fault::Invalid );
		if ( !landing && state.before.part( a.part ).detached )
			return Result::success( {} );
		const float closing = simd_dot( contact.normal, contact.velocityMps );
		if ( closing < 0.f || ( !closing && !a.slidingJ ) )
			return Result::success( {} );
		if ( simd_dot( a.normal, a.impulseNs ) <= 0.f )
			return Result::failure( Fault::Invalid );
		// An elastic load or sliding contact can carry momentum. A
		// material receipt also requires positive closing work and a
		// real contact chart. SlidingJ is already in total loss.
		const bool fitted = a.chart && closing > 0.f && a.recipientJ > 0 && a.dissipatedJ > a.slidingJ &&
							float( a.recipientJ ) > 0.f;
		return Result::success( { true, a.impulseNs, contact, a.patchAreaCm2, a.dissipatedJ, a.slidingJ,
								  a.material, site, a.appliedToRecipient, a.recipientJ, fitted } );
	} );
}
// The solver gives the arriving material. Unsupported materials may
// supply body momentum, never a substitute surface or a guessed mass.
constexpr Object worldObject( physics::Material m ) {
	using M = physics::Material;
	switch ( m ) {
		case M::Wood:
			return Object::Wood;
		case M::Iron:
			return Object::Steel;
		case M::Limestone:
			return Object::Stone;
		case M::Glass:
			return Object::Glass;
		case M::Water:
			return Object::Water;
		default:
			return Object::Count;
	}
}
inline Hit environmentalHit( uint64_t sequence, const physics::Arrival& a, const EnvironmentTransfer& q ) {
	const auto object = worldObject( q.material );
	if ( !q.accepted || !q.fitted || object == Object::Count )
		return {};
	Hit h{ sequence,   environmentSource,
		   a.instance, { object, Action::Strike, 0, {}, combat::Effect::None, Delivery::Environmental },
		   q.contact,  q.site };
	h.external = {
		a.serial, a.source, a.site, float( q.recipientJ ), q.patchAreaCm2, q.impulseNs, q.appliedToRecipient };
	return h;
}
} // namespace orra::impact
