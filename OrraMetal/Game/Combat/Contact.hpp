#pragma once
#include "Game/Combat/ContactEvents.hpp"
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Combat/GuardSeat.hpp"
#include "Game/Combat/GuardLoad.hpp"
#include <optional>
#include "Game/Graphs/Generated/RestAdmission.hpp"
#include "Game/Characters/Nell/NellParts.hpp"

namespace orra::impact {
// Component effects see only the recipient's completed state. A simulation
// owns the component storage for its moving sites, wounds and recovery.
// Dense storage lives with the body solver. Its owner must match the
// generational address even if a different body has an identical record.
struct ContactState {
	Entity owner{};
	Injuries wounds{};
};
struct ContactServices {
	const Injuries& before;
	std::optional<combat::GuardSupport> support{};
};
enum class Fault : uint8_t { Invalid, WrongRecipient, MissingBody, Stale };
struct ContactBody;
struct Protection;
struct EnvironmentRequest;
struct EnvironmentTransfer;
struct Resolution {
	bool armored = false;
	uint32_t recipient = 0;
	Response response{};
};
struct ContactRequest {
	using Receivers = Components<ContactBody, Protection>;
	using Reply = Resolution;
	using Error = Fault;
	using Services = ContactServices;
	Hit hit;
	Part material;
	Reply initial() const { return {}; }
};
// Reject a corrupt support claim before it can select a limb, access
// an injury slot, or spend a serial. A turn without mass carries no load.
inline bool validSupport( const combat::GuardImpact& load, uint64_t sequence ) {
	if ( !load.serial )
		return !simd_length_squared( load.impulseNs ) && !load.load && !load.broken && !load.fraction &&
			   load.drive.same( {} );
	const auto magnitude2 = simd_length_squared( load.impulseNs );
	return load.fraction >= 0.f && load.fraction <= 1.f && load.serial == sequence &&
		   load.drive.matches( load.site, load.impulseNs ) && anatomy::carried( load.site ) && magnitude2 > 0 &&
		   std::isfinite( magnitude2 ) && std::isfinite( simd_length_squared( load.pointCm ) ) && !load.load &&
		   !load.broken;
}
// The payment is already committed on the opposing body. A pose
// consumer may read its exact surface once, before advancing history.
struct SeatEvidence {
	const Reply& payment;
	const combat::GuardSeat& surface;
};
struct SeatRequest {
	using Receivers = Components<ContactBody>;
	using Reply = combat::GuardSeat;
	using Error = Fault;
	using Services = SeatEvidence;
	uint64_t serial;
	Reply initial() const { return {}; }
};
struct CreditRequest {
	using Receivers = Components<ContactBody>;
	using Reply = impact::Reply;
	using Error = Fault;
	using Services = ContactServices;
	impact::Reply credit;
	Reply initial() const { return {}; }
};

// Only a changed activity sample needs a request. Actors can settle
// with free or occupied hands. Entering a guard, swapping equipment,
// evading or remaining under threat keeps the same recovery suspended.
struct RestRequest {
	using Receivers = Components<ContactBody>;
	using Reply = bool;
	using Error = Fault;
	using Services = ContactServices;
	uint32_t who;
	graph::RestAdmission::Inputs posture;
	bool initial() const { return false; }
};
struct Protection {
	auto receive( const ContactRequest& request, const Resolution& prior ) const {
		return fx::defer<Resolution, Fault, ContactServices>(
			[prior, armor = request.material.armor]( const ContactServices& ) {
				using Result = fx::Result<Resolution, Fault>;
				if ( !prior.recipient )
					return Result::failure( Fault::MissingBody );
				auto next = prior;
				next.armored = armor > 0.f;
				return Result::success( next );
			} );
	}
};
struct ContactBody {
	using TrackChanges = void;
	uint32_t instance;
	auto receive( const EnvironmentRequest&, const EnvironmentTransfer& ) const;
	auto receive( const SeatRequest& request, const combat::GuardSeat& ) const {
		return fx::defer<combat::GuardSeat, Fault, SeatEvidence>( [id = instance,
																   request]( const SeatEvidence& e ) {
			using Result = fx::Result<combat::GuardSeat, Fault>;
			const auto& w = e.surface;
			const auto& a = w.material;
			const auto& b = e.payment.support();
			if ( id != nell || !w.owner )
				return Result::failure( Fault::WrongRecipient );
			if ( !request.serial || !e.payment.returnedBy( w.emitter ) || request.serial != e.payment.serial() )
				return Result::failure( Fault::Stale );
			const float normal = simd_length_squared( a.inward );
			const float total = w.weights.x + w.weights.y + w.weights.z;
			if ( !validSupport( b, request.serial ) || !b.serial || b.site != a.site || !a.valid() ||
				 w.receiving == UINT32_MAX ||
				 !( normal > .999f && normal < 1.001f && std::abs( total - 1.f ) < 1.e-5f ) ||
				 !simd_all( w.weights >= -1.e-5f ) ||
				 !std::isfinite( simd_length_squared( a.bindCm ) + simd_length_squared( a.relative.from ) +
								 simd_length_squared( a.relative.to ) + simd_length_squared( a.earlier ) ) )
				return Result::failure( Fault::Invalid );
			auto out = w;
			out.impact = b;
			return Result::success( out );
		} );
	}
	auto receive( const ContactRequest& request, const Resolution& prior ) const {
		return fx::defer<Resolution, Fault, ContactServices>( [id = instance, request,
															   prior]( const ContactServices& s ) {
			using Result = fx::Result<Resolution, Fault>;
			const auto& h = request.hit;
			if ( !h.valid() || !request.material.valid() )
				return Result::failure( Fault::Invalid );
			if ( id != h.recipient )
				return Result::failure( Fault::WrongRecipient );
			if ( !s.before.fresh( h.serial ) )
				return Result::failure( Fault::Stale );
			auto result = prior;
			result.recipient = id;
			if ( !s.before.part( h.site.part ).detached )
				result.response = evaluate( h, request.material );
			auto& resolved = result.response;
			if ( s.support && id == nell && h.guarded && anatomy::carried( h.site.part ) &&
				 request.material.armor > 0 && resolved.transfer.moving() ) {
				const auto bearing = combat::guardLoad( { resolved.transfer.impulseNs, h.contact.pointCm,
														  h.serial, 0, h.site.part, false, h.contact.fraction },
														*s.support );
				resolved.guardDemand = bearing.load;
				resolved.gaveWay = bearing.broken;
			}
			return Result::success( result );
		} );
	}
	auto receive( const RestRequest& request, const bool& ) const {
		return fx::defer<bool, Fault, ContactServices>( [id = instance, request]( const ContactServices& ) {
			using Result = fx::Result<bool, Fault>;
			if ( !id || id != request.who )
				return Result::failure( Fault::WrongRecipient );
			return Result::success( graph::RestAdmission::evaluate( request.posture ).resting );
		} );
	}
	auto receive( const CreditRequest& request, const Reply& ) const {
		return fx::defer<Reply, Fault, ContactServices>(
			[id = instance, request]( const ContactServices& services ) {
				using Result = fx::Result<Reply, Fault>;
				if ( id != nell )
					return Result::failure( Fault::WrongRecipient );
				if ( !validSupport( request.credit.support(), request.credit.serial() ) )
					return Result::failure( Fault::Invalid );
				if ( !services.before.accepts( request.credit ) )
					return Result::failure( Fault::Stale );
				return Result::success( request.credit );
			} );
	}
};
inline void attachContact( Registry& world, Entity e, uint32_t instance ) {
	if ( !instance || !world.alive( e ) || world.resolve( instance ) != e )
		throw std::invalid_argument( "Unbound contact recipient" );
	world.attach<ContactBody>( e, ContactBody{ instance } );
	world.attach<Protection>( e, Protection{} );
}

// Keep a compact value through the job barrier. All effects above can be
// inspected or repeated against the same snapshot. Only this owner step
// writes a condition, recovery opportunity or publishable contact event.
class ContactWrite {
public:
	static auto prepare( Entity e, ContactRequest request ) {
		return e.send( request ).map( [e, request]( const Resolution& result ) {
			auto material = request.material;
			if ( !result.armored )
				material.armor = 0;
			return ContactWrite( e, request.hit, material, result.response );
		} );
	}
	bool effective() const { return response.effective(); }
	const Event* publish( const Registry& world, ContactState& state, Events& events ) const {
		const auto* body = world.get<ContactBody>( target );
		if ( !effective() || state.owner != target || !state.wounds.fresh( hit.serial ) || !body ||
			 body->instance != hit.recipient || world.resolve( hit.recipient ) != target ||
			 ( part.armor > 0 && !world.get<Protection>( target ) ) )
			return nullptr;
		if ( events.size() >= Batch::capacity )
			throw std::length_error( "Anatomy event budget" );
		return events.commit( state.wounds, hit, part, response );
	}

private:
	ContactWrite( Entity e, const Hit& h, const Part& p, const Response& r )
		: target( e ), hit( h ), part( p ), response( r ) {}
	Entity target;
	Hit hit;
	Part part;
	Response response;
};

inline auto prepare( const Registry& world, const Injuries& body, const Hit& hit, const Part& part,
					 std::optional<combat::GuardSupport> support = {} ) {
	const auto target = world.resolve( hit.recipient );
	return ContactWrite::prepare( target, { hit, part } )
		.run( Context<ContactServices>{ world, { body, support } } );
}

// Compare the raw activity channels before scheduling a component
// effect. A different generation must establish its own decision.
class RestGate {
public:
	using Posture = graph::RestAdmission::Inputs;
	bool update( const Registry& world, ContactState& health, uint32_t id, Posture posture ) {
		const auto entity = world.resolve( id );
		if ( !entity || ( health.owner && entity != health.owner ) )
			return false;
		const unsigned sample = unsigned( posture.supported ) | ( unsigned( posture.moving ) << 1 ) |
								( unsigned( posture.engaged ) << 2 ) | ( unsigned( posture.threat ) << 3 ) |
								( unsigned( posture.changingGear ) << 4 ) |
								( unsigned( posture.evading ) << 5 ) | ( unsigned( posture.recovering ) << 6 );
		if ( owner == entity && sample == last && health.owner == owner && health.wounds.atRest() == granted &&
			 world.get<ContactBody>( owner ) )
			return true;
		const auto effect = entity.send( RestRequest{ id, posture } );
		const auto r = effect.run( Context<ContactServices>{ world, { health.wounds } } );
		if ( !r )
			return false;
		health.owner = owner = entity;
		last = sample;
		granted = r.value();
		health.wounds.setResting( granted );
		return true;
	}

private:
	Entity owner{};
	unsigned last = 0;
	bool granted = false;
};
// Snapshot simulations own their endpoints. In play, registrations come
// exclusively from the Engine. Never synthesize a missing live component.
class ContactBook {
public:
	const Registry& recipients( const Registry* engine, uint32_t id ) {
		if ( engine )
			return *engine;
		if ( !isolated.alive( isolated.resolve( id ) ) ) {
			auto e = isolated.create();
			if ( !isolated.bind( id, e ) )
				throw std::logic_error( "Failed to bind contact identity" );
			attachContact( isolated, e, id );
		}
		return isolated;
	}
	void forget( uint32_t id ) {
		const auto e = isolated.resolve( id );
		if ( isolated.alive( e ) )
			isolated.destroy( e );
	}

private:
	Registry isolated;
};
} // namespace orra::impact
