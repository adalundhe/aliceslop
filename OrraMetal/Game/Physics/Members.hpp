#pragma once
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/Fracture.hpp"
#include "Game/Physics/Matter.hpp"
#include "Game/Physics/Surface.hpp"
#include "Game/Physics/RigidMass.hpp"
#include "Game/Physics/Porous.hpp"
#include <algorithm>

namespace orra::physics {
// A member keeps the same logical identity and material when the graph
// releases it. Only the motion component changes. Static City tiles are
// never inserted in these pools.
struct Mechanical;
struct Fastening;
struct Motion;
struct MechanicsSpace {
	V3 originCm{};
};
enum class MotionFault : uint8_t { WrongMember, WrongMaterial, InvalidState };
struct MotionDelta {
	Body pose{};
	bool recognized = false, allowed = false;
};
struct Detach {
	using Receivers = Components<Mechanical, Fastening>;
	using Reply = MotionDelta;
	using Error = MotionFault;
	using Services = MechanicsSpace;
	Body released;
	Reply initial() const { return {}; }
};
// This effect grants an impulse at a point. A single body cannot
// predict the admitted velocity of a connected rigid component.
struct PushGrant {
	uint64_t id{};
	V3 impulseNs{}, pointCm{};
	bool allowed = false;
};
using PushResult = fx::Result<PushGrant, MotionFault>;
struct Push {
	static constexpr bool requireAll = true;
	using Receivers = Components<Mechanical, Motion>;
	using Reply = PushGrant;
	using Error = MotionFault;
	using Services = MechanicsSpace;
	uint64_t id;
	V3 impulseNs, pointCm; // point in the current simulation chart
	Reply initial() const { return {}; }
};
struct FilterGrant {
	uint64_t id{};
	CollisionFilter expected{}, next{};
	bool allowed{};
};
using FilterAnswer = fx::Result<FilterGrant, MotionFault>;
struct Refilter {
	static constexpr bool requireAll = true;
	using Receivers = Components<Mechanical, Motion>;
	using Reply = FilterGrant;
	using Error = MotionFault;
	using Services = MechanicsSpace;
	uint64_t id;
	CollisionFilter expected, next;
	Reply initial() const { return {}; }
};
using MotionResult = fx::Result<MotionDelta, MotionFault>;
struct MemberState {
	uint64_t id;
	Shape shape;
};
struct Mechanical {
	Instance<Substance, MemberState> matter;
	auto receive( const Detach& event, const MotionDelta& ) const {
		return fx::defer<MotionDelta, MotionFault, MechanicsSpace>(
			[instance = matter, b = event.released]( const MechanicsSpace& ) {
				if ( b.id != instance.state.id || b.shape.kind != instance.state.shape.kind ||
					 simd_any( b.shape.halfCm != instance.state.shape.halfCm ) )
					return MotionResult::failure( MotionFault::WrongMember );
				const auto& material = instance.base->data;
				if ( unsigned( b.material ) != material.materialSlot || b.densityKgM3 != material.densityKgM3 )
					return MotionResult::failure( MotionFault::WrongMaterial );
				return MotionResult::success( { b, true, false } );
			} );
	}
	auto receive( const Refilter& event, const FilterGrant& ) const {
		return fx::defer<FilterGrant, MotionFault, MechanicsSpace>(
			[id = matter.state.id, request = event.id]( const MechanicsSpace& ) {
				if ( !id || request != id )
					return FilterAnswer::failure( MotionFault::WrongMember );
				return FilterAnswer::success( { id } );
			} );
	}
	auto receive( const Push& event, const PushGrant& ) const {
		return fx::defer<PushGrant, MotionFault, MechanicsSpace>(
			[id = matter.state.id, request = event.id]( const MechanicsSpace& ) {
				if ( !id || request != id )
					return PushResult::failure( MotionFault::WrongMember );
				return PushResult::success( { id } );
			} );
	}
};
struct Fastening {
	V3 worldCm;
	V4 orientation;
	auto receive( const Detach&, const MotionDelta& prior ) const {
		return fx::defer<MotionDelta, MotionFault, MechanicsSpace>( [prior]( const MechanicsSpace& ) {
			if ( !prior.recognized )
				return MotionResult::failure( MotionFault::WrongMember );
			return MotionResult::success( { prior.pose, true, true } );
		} );
	}
};
// A read-only snapshot is replaced at the solver barrier. The hot
// arrays in RigidWorld also retain the contact and island caches.
struct Motion {
	Body state;
	V3 originCm;
	auto receive( const Refilter& request, const FilterGrant& prior ) const {
		return fx::defer<FilterGrant, MotionFault, MechanicsSpace>(
			[request, prior, id = state.id, filter = CollisionFilter::of( state )]( const MechanicsSpace& ) {
				if ( !id || prior.id != id || request.id != id )
					return FilterAnswer::failure( MotionFault::WrongMember );
				if ( request.expected != filter )
					return FilterAnswer::failure( MotionFault::InvalidState );
				return FilterAnswer::success( { id, filter, request.next, true } );
			} );
	}
	auto receive( const Push& request, const PushGrant& prior ) const {
		return fx::defer<PushGrant, MotionFault, MechanicsSpace>(
			[request, prior, id = state.id]( const MechanicsSpace& ) {
				if ( !id || prior.id != id || request.id != id )
					return PushResult::failure( MotionFault::WrongMember );
				if ( !rigid::bounded( request.impulseNs, 1.e10f ) || !rigid::bounded( request.pointCm, 1.e7f ) )
					return PushResult::failure( MotionFault::InvalidState );
				return PushResult::success( { id, request.impulseNs, request.pointCm, true } );
			} );
	}
};

class Members {
	struct Entry {
		uint64_t id;
		Entity entity;
		porous::History exposure{};
		uint64_t deadline{};
		bool porousMaterial{};
		uint64_t exchangeKey() const {
			if ( !deadline )
				return 0;
			return fracture::mix( id ^ fracture::mix( deadline ) ^ fracture::mix( exposure.reach ) ^
								  std::bit_cast<uint32_t>( exposure.rain ) ^
								  fracture::mix( std::bit_cast<uint64_t>( exposure.dryKgS ) ) );
		}
	};
	static constexpr unsigned capacity = FractureResidency::capacity + maxBodies;
	std::array<Entry, capacity> items{};
	unsigned count = 0;
	static constexpr uint64_t interval = SimulationHz * 2;
	uint64_t earliest = UINT64_MAX, scheduledDigest = 0;
	bool raining = false, saturated = false;
	unsigned slot( uint64_t id ) const {
		return unsigned( std::lower_bound( items.begin(), items.begin() + count, id,
										   []( const Entry& v, uint64_t key ) { return v.id < key; } ) -
						 items.begin() );
	}
	Entity insert( Registry& world, uint64_t id, Material material, Shape shape, bool freeBody = false ) {
		const unsigned i = slot( id );
		if ( !id || count == capacity || ( i < count && items[i].id == id ) )
			throw std::logic_error( "Mechanical member collision" );
		const auto& resource = matterResource( material );
		const auto e = world.create();
		if ( !world.attach( e, Mechanical{ { &resource, { id, shape } } } ) ||
			 ( surface::finish( material ) && !world.attach( e, surface::Layer{} ) ) )
			throw std::logic_error( "Mechanical component missing" );
		std::move_backward( items.begin() + i, items.begin() + count, items.begin() + count + 1 );
		const auto* p = porous::profile( material );
		if ( p && !world.attach( e, porous::Layer{ { p, id } } ) )
			throw std::logic_error( "Unbound pore material" );
		items[i] = { id, e, {}, 0, freeBody && p };
		++count;
		return e;
	}

public:
	Entity find( uint64_t id ) const {
		const unsigned i = slot( id );
		return i < count && items[i].id == id ? items[i].entity : Entity{};
	}
	void reserve( Registry& world ) {
		const auto slots = world.size() + capacity + 64;
		world.reserve( slots );
		world.reserve<Mechanical>( slots );
		world.reserve<Motion>( slots );
		world.reserve<Fastening>( slots );
		world.reserve<surface::Layer>( slots );
		world.reserve<porous::Layer>( slots );
	}
	void retire( Registry& world, uint64_t id ) {
		const unsigned i = slot( id );
		if ( i == count || items[i].id != id || !world.destroy( items[i].entity ) )
			throw std::logic_error( "Lost live body" );
		scheduledDigest ^= items[i].exchangeKey();
		std::move( items.begin() + i + 1, items.begin() + count, items.begin() + i );
		--count;
	}
	void clear( Registry& world ) {
		while ( count )
			retire( world, items[count - 1].id );
		earliest = UINT64_MAX;
		raining = saturated = false;
	}
	// A single deadline check and a rain onset/cessation edge. A full
	// scan only runs at that event or when a prior deadline expires.
	void wakeExchange( auto& rigid, uint64_t step, float exposedRain = 0.f, float relativeHumidity = 0.f ) {
		const bool edge = raining != ( exposedRain > 0.f ) || saturated != ( relativeHumidity >= 1.f );
		saturated = relativeHumidity >= 1.f;
		raining = exposedRain > 0.f;
		if ( !edge && step < earliest )
			return;
		earliest = UINT64_MAX;
		for ( unsigned i = 0; i < count; ++i ) {
			auto& item = items[i];
			if ( !item.porousMaterial )
				continue;
			if ( edge || ( item.deadline && item.deadline <= step ) )
				rigid.wakeExchange( item.id );
			else if ( item.deadline )
				earliest = std::min( earliest, item.deadline );
		}
	}
	void sleepExchange( uint64_t id, uint64_t step ) {
		const unsigned i = slot( id );
		if ( i == count || items[i].id != id )
			throw std::logic_error( "Unbound sleeping solid" );
		auto& item = items[i];
		if ( !item.exposure.running || item.deadline )
			return;
		item.deadline = step + interval;
		scheduledDigest ^= item.exchangeKey();
		earliest = std::min( earliest, item.deadline );
	}
	uint64_t exchangeDigest() const {
		return scheduledDigest ^ ( saturated ? fracture::mix( 0x7661706full ) : 0 ) ^
			   ( raining ? fracture::mix( 0x7261696eull ) : 0 );
	}
	// Fluid reservations and component commits run in the same ordered
	// pass as the rigid force evaluations, before parallel pair work.
	MassExchange exchange( const Registry& world, Body& b, auto& fluid, V3 gravity, uint64_t step,
						   const weather::Exposure& exterior, bool sheltered ) {
		MassExchange receipt{ b.velocityMps, b.angularRadS };
		if ( !porous::profile( b.material ) ) {
			fluid.apply( b, gravity );
			return receipt;
		}
		const unsigned i = slot( b.id );
		if ( i == count || items[i].id != b.id )
			throw std::logic_error( "Unbound porous solid" );
		auto& item = items[i];
		const uint64_t missed =
			item.deadline && step > item.deadline - interval ? step - ( item.deadline - interval ) - 1 : 0;
		const porous::Environment environment{ exterior, gravity, sheltered, item.exposure, missed };
		porous::History next;
		fluid.apply( b, gravity, [&]( Body& candidate, const water::Contact& contact ) -> double {
			if ( !contact.reach && !candidate.poreKg && ( sheltered || !exterior.rain ) && !missed )
				return 0.;
			const auto signal = item.entity.send( porous::Exchange{ candidate, contact } );
			const auto answer = signal.run( Context<porous::Environment>{ world, environment } );
			if ( !answer )
				throw std::logic_error( "Rejected pore exchange" );
			const auto& change = answer.value();
			receipt = change.receipt;
			next = change.history;
			candidate.poreKg = change.poreKg;
			candidate.velocityMps = receipt.velocityMps;
			candidate.angularRadS = receipt.angularRadS;
			return receipt.liquidKg;
		} );
		scheduledDigest ^= item.exchangeKey();
		item.deadline = 0;
		item.exposure = next;
		return receipt;
	}
	void stream( Registry& world, const FractureResidency& edges, std::span<const Collider> fixed, V3 origin ) {
		for ( auto id : edges.retired() )
			retire( world, id );
		auto first = fixed.begin();
		for ( auto id : edges.activated() ) {
			first = std::lower_bound( first, fixed.end(), id,
									  []( const Collider& p, uint64_t k ) { return p.id < k; } );
			if ( first == fixed.end() || first->id != id )
				throw std::logic_error( "Unbound structure" );
			const Entity e = insert( world, id, first->material, first->shape );
			if ( !world.attach( e, Fastening{ first->positionCm + origin, first->rotation } ) )
				throw std::logic_error( "Unbound attachment" );
		}
	}
	Body release( Registry& world, const Body& b, V3 origin ) {
		const auto e = find( b.id );
		const auto plan = e.send( Detach{ b } );
		const auto checked = plan.run( Context<MechanicsSpace>{ world, { origin } } );
		if ( !checked || !checked.value().allowed || !world.remove<Fastening>( e ) ||
			 !world.attach( e, Motion{ checked.value().pose, origin } ) )
			throw std::logic_error( "Rejected structural release" );
		items[slot( b.id )].porousMaterial = porous::profile( b.material ) != nullptr;
		return checked.value().pose;
	}
	void add( Registry& world, const Body& b, V3 origin ) {
		const auto e = insert( world, b.id, b.material, b.shape, true );
		if ( !world.attach( e, Motion{ b, origin } ) )
			throw std::logic_error( "Unbound free body" );
	}
	[[nodiscard]] FilterResult refilter( Registry& world, auto& solver, const Refilter& request,
										 V3 origin ) const {
		const Entity target = find( request.id );
		const auto* body = solver.find( request.id );
		if ( !target || !body )
			return FilterResult::Missing;
		if ( CollisionFilter::of( *body ) != request.expected )
			return FilterResult::Stale;
		const auto result = target.send( request ).run( Context<MechanicsSpace>{ world, { origin } } );
		if ( !result || !result.value().allowed )
			return FilterResult::Rejected;
		const auto& grant = result.value();
		return solver.refilter(
			grant.id, grant.expected, grant.next, [&]( const Body& b ) { return bound( world, b ); },
			[&]( const Body& b ) { publish( world, b, origin ); } );
	}
	[[nodiscard]] bool push( Registry& world, auto& solver, const Push& request, V3 origin ) const {
		const Entity target = find( request.id );
		if ( !target || !solver.find( request.id ) )
			return false;
		const auto result = target.send( request ).run( Context<MechanicsSpace>{ world, { origin } } );
		if ( !result || !result.value().allowed )
			return false;
		const auto& grant = result.value();
		// RigidWorld owns the current centre and inertia, including liquid.
		// A prior render chart may still be attached to an idle snapshot.
		const auto admit = [&]( const Body& b ) { return bound( world, b ); };
		try {
			return solver.applyImpulse( grant.id, grant.impulseNs, grant.pointCm, admit,
										[&]( const Body& b ) { publish( world, b, origin ); } );
		} catch ( const std::invalid_argument& ) {
			return false;
		}
	}

private:
	bool bound( const Registry& world, const Body& b ) const {
		const Entity e = find( b.id );
		const auto* m = world.get<Mechanical>( e );
		const auto* v = world.get<Motion>( e );
		return m && v && !world.get<Fastening>( e ) && v->state.id == b.id && m->matter.state.id == b.id &&
			   m->matter.base == &matterResource( b.material ) && m->matter.state.shape.kind == b.shape.kind &&
			   simd_all( m->matter.state.shape.halfCm == b.shape.halfCm );
	}

public:
	void publish( Registry& world, const Body& b, V3 origin ) const {
		const auto e = find( b.id );
		if ( !world.replace( e, Motion{ b, origin } ) )
			throw std::logic_error( "Lost motion component" );
	}
};
} // namespace orra::physics
