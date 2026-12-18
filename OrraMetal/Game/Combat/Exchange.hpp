#pragma once
#include "Game/Combat/Contact.hpp"
#include "Game/Combat/Environmental.hpp"
#include "Game/Combat/ArrivalOwner.hpp"
#include "Game/Combat/ArrestSurface.hpp"
#include "Game/Combat/Cases.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Combat/DirectedContact.hpp"
#include "Game/Combat/Receiver.hpp"
#include "Game/Combat/Recoil.hpp"
#include "Game/Combat/Delivery.hpp"
#include "Game/Combat/SyncedClash.hpp"

namespace orra::impact {
// Evaluate every moving feature in a common frame and keep only the
// earliest pair. Species select their own probes and commit windows.
class ProbePath {
public:
	static constexpr unsigned capacity = 32;
	void reset() {
		count = 0;
		depth = 0;
		first = {};
	}
	void sample( const Targets& body, unsigned n, V3 p, float radius, bool armed ) {
		if ( n >= capacity || n > count || !( radius > 0 ) || !std::isfinite( simd_length_squared( p ) ) )
			throw std::logic_error( "Invalid contact probe" );
		auto& x = points[n];
		x = { x.now, p, x.before, depth >= 2 };
		if ( n == count )
			++count;
		else if ( depth && armed )
			body.gather( first, x, radius, n );
	}
	void begin() { first = {}; }
	const Crossing& finish() {
		depth = std::min( 2, depth + 1 );
		return first;
	}
	uint64_t digest() const {
		uint64_t key = depth;
		for ( unsigned i = 0; i < count; i++ ) {
			const Trace& x = points[i];
			for ( auto p : { x.before, x.now } )
				for ( float f : { p.x, p.y, p.z } )
					key = ( key ^ std::bit_cast<uint32_t>( f ) ) * 1099511628211ull;
		}
		return key;
	}

private:
	std::array<Trace, capacity> points{};
	unsigned count = 0;
	int depth = 0;
	Crossing first{};
};

class Exchange {
public:
	// The binding is borrowed only across the owning simulation call.
	// Saved state and replay cannot hold a pointer into an earlier world.
	class Binding {
	public:
		Binding( const Registry*& slot, const Registry* world ) : address( slot ), previous( slot ) {
			address = world;
		}
		Binding( const Binding& ) = delete;
		~Binding() { address = previous; }

	private:
		const Registry*& address;
		const Registry* previous;
	};
	[[nodiscard]] Binding bind( const Registry* world ) { return { entities.address, world }; }
	// Review starts a new encounter. Keep the event sequence monotone
	// for a receiving body that survives the station change.
	void resetEncounter() {
		const auto next = serial, revision = sampleRevision + 1, priorArrival = lastArrival;
		*this = {};
		serial = next;
		lastArrival = priorArrival;
		sampleRevision = revision;
	}
	// Post-solve, before the interval is sealed. World serials occupy
	// their own range and must never replace the local journal sequence.
	Entity recipientOf( uint32_t id ) const {
		return id == nell ? incoming.addressed : ( id && id == selected ? directedOwner : Entity{} );
	}
	EnvironmentCommit environment( const Registry& world, const physics::Arrival& a,
								   const Injuries& player ) noexcept {
		const bool wearer = a.instance == nell;
		const auto owner = recipientOf( a.instance );
		if ( flights.landed || !owner || serial == UINT64_MAX || !a.serial || a.serial <= lastArrival ||
			 !bound( world, owner, a.instance ) || ( !wearer && !cases.room( a.instance ) ) ||
			 !currentSite( world, owner, a ) )
			return {};
		const auto& before = wearer ? player : cases.get( a.instance );
		const auto r = owner.send( EnvironmentRequest{ a } )
						   .run( Context<EnvironmentServices>{ world, { before, lastArrival } } );
		if ( !r || !r.value().accepted )
			return {};
		const auto& q = r.value();
		const auto id = serial + 1;
		const auto h = environmentalHit( id, a, q );
		bool recorded = false;
		// Encounter credits and answers were published before the world
		// barrier. Never resequence them by inserting a later contribution.
		if ( h && h.valid() ) {
			if ( wearer && incoming.count < Batch::capacity ) {
				// Some fitted contacts move the body without changing its
				// material. Preserve those in the support sum as for actors.
				const auto effect = prepare( world, before, h, anatomy::tissue( h.site.part ) );
				if ( !effect )
					return {};
				if ( effect.value().effective() ) {
					incoming.add( h );
					recorded = true;
				}
			} else if ( !wearer && outgoing.size() < Batch::capacity ) {
				const auto material = applause::anatomy( h.site.part );
				const auto effect = prepare( world, before, h, material );
				if ( !effect )
					return {};
				if ( effect.value().effective() ) {
					if ( !effect.value().publish( world, cases.open( a.instance, owner ), outgoing ) )
						return {};
					recorded = true;
				}
			}
		}
		if ( !recorded ) {
			// An uncharted contact, an elastic push or a full material
			// queue cannot create damage. Preserve its signed load once.
			auto load = wearer ? incoming.support : outgoing.load();
			if ( !load.include( id, a.instance, q.appliedToRecipient ? V3{} : q.impulseNs, a.serial, a.source,
								a.site ) )
				return {};
			if ( wearer )
				incoming.support = load;
			else {
				if ( !outgoing.carry( load ) )
					return {};
				cases.open( a.instance, owner );
			}
		}
		serial = id;
		lastArrival = a.serial;
		return { id, q.appliedToRecipient ? V3{} : q.impulseNs };
	}
	bool release( const Release& effect ) { return flights.release( effect ); }
	bool inFlight() const { return flights.active(); }
	// Close after the last connected producer and before perception,
	// sound, or the post-solve environmental publication.
	void finishFlights() { flights.finish( serial, incoming, interception ); }

	// One prior posed receiver for both moving objects and fixed scenery.
	// Keep the pose with the recipient journal that owns its sequence.
	struct ReceiverFrame {
		combat::ArrestBinding binding{};
		uint64_t travel{};
		V3 root{};
		float yaw{};
		std::shared_ptr<const combat::ReceivingSkin> skin;
		combat::ReceivingPose pose{};
	};
	const ReceiverFrame& previousReceiver() const { return previous; }

	// Called after the ordinary arrivals, including on quiet intervals.
	// A projected overlap, a missed endpoint or a replacement cannot
	// stand in for an inward stop on a continuously bound receiver.
	void resolveStops( const Registry& world, const physics::travel::Stops& stops, const Receiver& current,
					   V3 root, const Injuries& before, const auto& report ) {
		if ( sampledWorld )
			return;
		sampledWorld = true;
		const auto binding = combat::ArrestBinding::read( world, nell );
		const auto& fitted = current.gloves;
		if ( !binding || binding.entity != incoming.addressed || binding.version != playerWritten ||
			 !fitted.surface ) {
			previous.binding = {};
			previous.travel = 0;
			previous.skin.reset();
			return;
		}
		const bool same = previous.binding == binding;
		if ( !same )
			arrests = {};
		if ( same && previous.travel && stops.interval > previous.travel &&
			 stops.interval - previous.travel == 1 && previous.skin == fitted.surface &&
			 stops.count <= stops.axes.size() && targets.ready() && !flights.landed ) {
			for ( uint32_t i = 0; i < stops.count; ++i ) {
				const auto bill = materialStop.inspect( world, binding, arrests, stops, i, *previous.skin,
														{ previous.root, previous.yaw, previous.pose },
														{ root, fitted.facing, fitted.pose } );
				acceptStop( world, bill, before );
				report( i, bill );
			}
		}
		previous.binding = binding;
		previous.travel = stops.interval;
		previous.skin = fitted.surface;
		previous.root = root;
		previous.yaw = fitted.facing;
		previous.pose = fitted.pose;
	}
	void resolveStops( const Registry& world, const physics::travel::Stops& stops, const Receiver& current,
					   V3 root, const Injuries& before ) {
		resolveStops( world, stops, current, root, before, []( uint32_t, const combat::ArrestBill& ) {} );
	}
	const Intercept& intercept() const { return interception; }
	V2 offset( uint32_t id ) const { return cases.offset( id ); }
	void begin( const Receiver& recipient, V3 root, float dt ) {
		begin( recipient, root, dt, []( uint32_t, combat::AnchorResponse& ) {} );
	}
	void begin( const Receiver& recipient, V3 root, float dt, const auto& respond,
				const combat::Cover* cover = nullptr, ResidentActivity activity = {} ) {
		if ( dt <= 0 )
			return;
		flights.validate( dt, cover );
		sampledWorld = false;
		++sampleRevision;
		accepted = 0;
		reservation = {};

		// A persistent identity can be bound to a different entity. Keep
		// any paid stroke spent, but never connect poses across that cut.
		const auto player = endpoint( nell );
		const auto opponent = endpoint( selected );
		// A missing or mismatched contact component also ends a span.
		// A restored endpoint may seed the next interval. It cannot
		// authorize either side of the interval just completed.
		const auto playerNow = revision( player ), opponentNow = revision( opponent );
		const bool nextPlayer = player != incoming.addressed || playerNow != playerWritten;
		const bool nextSource = opponent != directedOwner || opponentNow != sourceWritten;
		discontinuity = ( nextPlayer && ( incoming.addressed || targets.sampled() ) ) ||
						( nextSource && ( directedOwner || targets.sampled() ) );
		// A released effect keeps travelling if the source leaves. It
		// still needs a continuous recipient before it can land.
		if ( nextPlayer || ( entities && !player && flights.active() ) )
			targets.disconnect();
		targets.sample( recipient, root, dt );
		if ( nextPlayer || nextSource || !targets.ready() ) {
			directed.reset();
			path.reset();
		}
		directedOwner = opponent;
		playerWritten = playerNow;
		sourceWritten = opponentNow;
		directed.begin( recipient.action, targets.sampled() && !recipient.parryTarget &&
											  !recipient.action.guard &&
											  recipient.gloves.body.usable( anatomy::Carried ) );
		cases.advance( dt, respond, book, entities, activity, incoming, outgoing );
		incoming.count = 0;
		incoming.support = {};
		incoming.addressed = player;
		outgoing.clear();
		interception = {};
		flights.advance( targets, recipient, cover );
	}
	void select( uint32_t id ) {
		if ( id != selected ) {
			cases.prepare( id );
			++sampleRevision;
			accepted = 0;
			reservation = {};
			path.reset();
			directed.reset();
			selected = id;
			directedOwner = endpoint( id );
			sourceWritten = revision( directedOwner );
		}
	}
	bool ready() const { return targets.ready() && !discontinuity; }
	bool changedOwner() const { return discontinuity; }
	bool settle( const combat::GuardSeat& seat, const Receiver& r ) {
		return interception.confirmed( seat.emitter ) && interception.reply.serial() == seat.impact.serial &&
			   incoming.addressed == seat.owner && targets.settle( r );
	}
	void start() {
		started = sampleRevision;
		connectedAtStart = connected();
		path.begin();
	}
	void sample( unsigned i, V3 centre, float radius, bool armed ) {
		path.sample( targets, i, centre, radius, armed );
	}
	// A swarm owns its trajectories. The half-space and receiver sweep
	// remain identical to a single articulated contact.
	void gather( Crossing& best, const Trace& track, float radius, unsigned probe ) const {
		const float earlier = best.time;
		targets.gather( best, track, radius, probe );
		if ( best.time < earlier )
			stamp( best );
	}
	void gatherSpan( Crossing& best, const Trace& track, float radius, unsigned probe, unsigned from,
					 unsigned to, float girth ) const {
		const float earlier = best.time;
		targets.gatherSpan( best, track, radius, probe, from, to, girth );
		if ( best.time < earlier )
			stamp( best );
	}
	Crossing finish() {
		auto first = path.finish();
		if ( started != sampleRevision || !connectedAtStart || !connected() ) {
			path.reset();
			return {};
		}
		stamp( first );
		return first;
	}
	// Two simultaneously moving palms have independent producer channels.
	Crossing palm( Crossing first, unsigned side ) const {
		if ( !connected() )
			return {};
		if ( first.sample && ( first.sample != sampleRevision || first.emitter != selected ||
							   ( entities && first.source != directedOwner ) ) )
			return {};
		if ( side > 1 )
			throw std::invalid_argument( "Unknown contact side" );
		stamp( first );
		first.channel = uint8_t( side + 1 );
		return first;
	}
	const Batch& delivered() const { return incoming; }
	const Events& returns() const { return outgoing; }
	const Injuries& injuries( uint32_t id ) const { return cases.get( id ); }
	void dismiss( uint32_t id ) {
		if ( id == selected || id == nell ) {
			reservation = {};
			directed.reset();
		}
		cases.dismiss( id );
		book.forget( id );
		if ( id == selected ) {
			++sampleRevision;
			accepted = 0;
		}
	}
	// The incoming and directed filters may select one common entry.
	// Hold only its identity until commit revalidates both endpoints.
	bool paired( const Receiver& r, uint32_t actor, const combat::SurfacePair& pair, unsigned side = 0 ) {
		const auto& field = r.gloves.surface;
		if ( !actor || actor != selected || !ready() || side > 1 || ( accepted & ( 2u << side ) ) ||
			 reservation.channel || !directed.authorizes( r, pair ) ||
			 ( entities && ( !bound( incoming.addressed, nell ) || !bound( directedOwner, actor ) ) ) )
			return false;
		reservation = { field, pair.sourceCorner, pair.targetCorner, pair.hit.fraction, uint8_t( side + 1 ) };
		return true;
	}
	bool sampleHistory() const { return directed.continuous(); }
	bool sampling() const { return directed.waiting(); }
	struct Surface {
		Location site;
		Part material;
		simd_float3x3 worldToBind;
	};
	// Only the winning feature needs a recipient chart. Its movement may
	// be passive. A committed action always belongs to the posed player.
	const Event* direct( const Receiver& recipient, uint32_t actor, const auto& observe, const auto& bind ) {
		const auto revision = sampleRevision;
		const auto owner = directedOwner, player = incoming.addressed;
		const auto* field = recipient.gloves.surface.get();
		const auto available = [&] {
			return actor && actor == selected && !reservation.channel && revision == sampleRevision &&
				   owner == directedOwner && player == incoming.addressed &&
				   recipient.gloves.surface.get() == field && directed.waiting() &&
				   directed.matches( recipient.action ) && !recipient.parryTarget && !recipient.action.guard &&
				   recipient.gloves.body.usable( anatomy::Carried ) &&
				   ( !entities || ( bound( player, nell ) && bound( owner, actor ) ) );
		};
		if ( !available() )
			return nullptr;
		DirectedPath::Scan scan( directed, targets, recipient );
		observe( scan );
		if ( !available() )
			return nullptr;
		const auto& q = scan.winner();
		if ( !q.arrived() ) {
			scan.finish();
			return nullptr;
		}
		const auto shape = actionProfile( recipient.action.move );
		const auto pair = targets.incoming( serial + 1, actor, recipient, shape, q, scan.material() );
		if ( pair.site.part != anatomy::Carried ||
			 simd_dot( pair.contact.normal, pair.contact.velocityMps ) <= 0 ) {
			scan.finish();
			return nullptr;
		}
		const Surface at = bind( q.probe );
		if ( !available() )
			return nullptr;
		scan.finish();
		auto c = pair.contact;
		c.normal = -c.normal;
		c.velocityMps = -c.velocityMps;
		c.accelerationMps2 = -c.accelerationMps2;
		Hit hit{ serial + 1, nell, actor, shape, c, at.site };
		hit.stroke = recipient.action.stroke;
		hit.slideInBind =
			simd_mul( at.worldToBind, c.velocityMps - c.normal * simd_dot( c.normal, c.velocityMps ) );
		if ( !hit.valid() )
			throw std::logic_error( "Unbound directed contact" );
		const auto* event = deliver( hit, at.material );
		if ( event ) {
			const V3 defenderRoot = targets.rootCm();
			const V3 toTarget = hit.contact.pointCm - defenderRoot;
			const float axisYaw = ( toTarget.x * toTarget.x + toTarget.y * toTarget.y > 1.e-4f )
									  ? std::atan2( float( toTarget.y ), float( toTarget.x ) )
									  : recipient.yaw;
			const V3 attackerRoot{ hit.contact.pointCm.x + 85.f * std::cos( axisYaw ),
								   hit.contact.pointCm.y + 85.f * std::sin( axisYaw ), defenderRoot.z };
			(void)combat::solveSyncedClash( hit.contact.pointCm, axisYaw, defenderRoot, recipient.yaw,
											attackerRoot, axisYaw + 3.14159265358979323846f, 0.5f );
			serial = hit.serial;
			directed.paid();
		}
		return event;
	}
	bool commit( const Receiver& recipient, Shape feature, const Crossing& w, const Location& sourceSite,
				 const Part& material, bool turned, const simd_float3x3* worldToBind = nullptr,
				 const combat::MaterialCrossing* witness = nullptr ) {
		if ( feature.delivery != Delivery::Contact )
			throw std::invalid_argument( "Detached source cannot receive a reciprocal impact" );
		if ( flights.closed || !ready() || !selected || w.emitter != selected || w.sample != sampleRevision ||
			 w.channel > 2 ||
			 ( entities && ( !bound( w.source, selected ) || w.source != directedOwner ||
							 !bound( incoming.addressed, nell ) ) ) ||
			 ( accepted & ( 1u << w.channel ) ) )
			return false;
		const size_t prefix = flights.through( w.time );
		const auto id = serial + ( prefix - flights.numbered ) + 1;
		auto h = targets.incoming( id, selected, recipient, feature, w, witness );
		if ( !h.valid() )
			throw std::logic_error( "Unbound contact pair" );
		// An initial overlap or sliding separation is support only.
		if ( simd_dot( h.contact.normal, h.contact.velocityMps ) <= 0 )
			return false;
		// A producer can decline a turn. It cannot grant itself one on a
		// different caller, an uncovered site or a consumed offer.
		turned = turned && !interception.emitter && flights.offer >= prefix &&
				 recipient.intercepts( selected, w.station );
		// Direct producers are chronological. A failed or stale candidate
		// cannot claim a turn, alter a flight or charge either endpoint.
		if ( ( incoming.count && incoming.records[incoming.count - 1].contact.fraction > w.time ) ||
			 ( interception.emitter && interception.fraction > w.time ) )
			throw std::logic_error( "Unordered connected impacts" );
		const bool reserved = !interception.emitter && ( turned || flights.offer < flights.landed );
		if ( incoming.count + flights.landed + 1 > Batch::capacity + size_t( reserved ) ||
			 flights.landed - flights.numbered >= UINT64_MAX - serial )
			throw std::length_error( "Contact batch full" );
		h.guarded = !turned && held( recipient, h.site.part );
		// The reciprocal contact uses the material that actually met
		// the attacking part. A timed turn on a sleeve cannot cut a hand.
		// A carried feature can be moving passively. Contact alone is
		// insufficient to infer a directed attack by the holder.
		const bool edge = h.site.part == anatomy::Carried;
		const bool common = !turned && !h.guarded && edge && w.channel && w.channel == reservation.channel &&
							reservation.field == recipient.gloves.surface && w.probe == reservation.source &&
							witness && witness->targetCorner == reservation.target &&
							w.time == reservation.fraction && directed.waiting() && directed.continuous() &&
							directed.matches( recipient.action ) && recipient.action.active() &&
							recipient.gloves.body.usable( anatomy::Carried );
		if ( turned || anatomy::carried( h.site.part ) ) {
			auto reflected = h.contact;
			reflected.normal = -reflected.normal;
			reflected.velocityMps = -reflected.velocityMps;
			reflected.accelerationMps2 = -reflected.accelerationMps2;
			Shape answer =
				common ? actionProfile( recipient.action.move )
				: edge
					? Shape{ Object::Sword, turned ? Action::Deflect : Action::Graze, 1.63f, { 4.1f, .62f } }
					: Shape{ Object::Guard, turned ? Action::Deflect : Action::Graze, 3.6f, { 11.4f, 7.2f } };
			if ( turned ) {
				answer.massKg = anatomy::tissue( h.site.part ).coupledKg;
				answer.diameterCm = h.shape.diameterCm;
			}
			Hit reply{ h.serial, nell, selected, answer, reflected, sourceSite };
			if ( common )
				reply.stroke = recipient.action.stroke;
			if ( worldToBind ) {
				auto n = reflected.normal;
				reply.slideInBind =
					simd_mul( *worldToBind, reflected.velocityMps - n * simd_dot( n, reflected.velocityMps ) );
			}
			if ( !reply.valid() || !material.valid() )
				throw std::invalid_argument( "Invalid reciprocal contact" );
			// A timed return changes which consequences are admitted. Both
			// endpoints still belong to the original moving feature and mount.
			const auto pair = solvePair( h, anatomy::tissue( h.site.part ), material );
			h.share = { pair.normalNs, pair.slideNs, .5f * pair.energyJ, pair.areaCm2 };
			reply.share = h.share;
			reply.share.energyJ = pair.energyJ - h.share.energyJ;
			if ( !h.valid() || !reply.valid() )
				throw std::logic_error( "Invalid shared transfer" );
			const auto* committed = deliver( reply, material );
			if ( !committed )
				return false;
			if ( common )
				directed.paid();
			if ( turned ) {
				const auto credit = committed->reply();
				if ( !credit.returnedBy( selected ) )
					throw std::logic_error( "Turn without a reciprocal receipt" );
				interception = { credit, selected,	  w.station, w.probe,
								 w.time, h.site.part, w.channel, w.source };
				// Only one work budget. The actor feels the committed transfer,
				// and the returning side carries its opposite, including friction.
				interception.reply.impact = { -committed->response.transfer.impulseNs,
											  h.contact.pointCm,
											  h.serial,
											  0.f,
											  h.site.part,
											  false,
											  h.contact.fraction };
				interception.reply.impact.drive = combat::GuardDrive::from( h, h.share );
				const V3 defenderRoot = targets.rootCm();
				const V3 outward = -h.contact.normal;
				const float axisYaw = ( outward.x * outward.x + outward.y * outward.y > 1.e-4f )
										  ? std::atan2( float( outward.y ), float( outward.x ) )
										  : recipient.yaw;
				const V3 attackerRoot{ h.contact.pointCm.x + 85.f * std::cos( axisYaw ),
									   h.contact.pointCm.y + 85.f * std::sin( axisYaw ), defenderRoot.z };
				(void)combat::solveSyncedClash( h.contact.pointCm, axisYaw, defenderRoot, recipient.yaw,
												attackerRoot, axisYaw + 3.14159265358979323846f, 0.5f );
			}
		}
		flights.number( serial, prefix );
		serial = h.serial;
		if ( !turned )
			incoming.add( h );
		if ( reservation.channel == w.channel )
			reservation = {};
		accepted |= uint8_t( 1u << w.channel );
		return true;
	}
	uint64_t digest() const {
		return serial ^ std::rotl( lastArrival, 37 ) ^ std::rotl( targets.digest(), 11 ) ^
			   std::rotl( path.digest(), 15 ) ^ std::rotl( incoming.digest(), 22 ) ^
			   std::rotl( outgoing.digest(), 33 ) ^ std::rotl( cases.digest(), 39 ) ^
			   std::rotl( flights.digest() ^ interception.digest(), 27 ) ^ std::rotl( directed.digest(), 53 ) ^
			   selected;
	}

private:
	// Connected deliveries require both endpoints to be present. A released
	// effect owns its own lifetime and needs only a current recipient.
	Entity endpoint( uint32_t id ) const {
		if ( !entities || !id )
			return {};
		const auto address = entities->resolve( id );
		if ( !address )
			return {};
		const auto* component = entities->get<ContactBody>( address );
		return component && component->instance == id ? address : Entity{};
	}
	uint64_t revision( Entity address ) const {
		return entities && address ? entities->revision<ContactBody>( address ) : 0;
	}
	// endpoint() checked the authored ID when the pose was recorded.
	// An unchanged per-body token proves the same attachment still owns it,
	// including through compaction of unrelated component rows.
	bool bound( const Registry& world, Entity address, uint32_t id ) const {
		const auto written = id == nell ? playerWritten : sourceWritten;
		return written && address && world.resolve( id ) == address &&
			   world.revision<ContactBody>( address ) == written;
	}
	bool bound( Entity address, uint32_t id ) const { return bound( *entities, address, id ); }
	bool connected() const {
		return !entities || ( bound( directedOwner, selected ) && bound( incoming.addressed, nell ) );
	}
	void stamp( Crossing& candidate ) const {
		candidate.sample = sampleRevision;
		candidate.emitter = selected;
		// An independent path may observe geometry without a live endpoint.
		// Leave the sample stamped but unowned so later reattachment
		// cannot give that observation authority through palm() or commit().
		candidate.source = connected() ? directedOwner : Entity{};
	}
	const Event* deliver( const Hit& h, const Part& material ) {
		if ( !cases.room( h.recipient ) || outgoing.size() >= Batch::capacity )
			throw std::length_error( "Contact budget" );
		const auto& world = book.recipients( entities, h.recipient );
		const auto result = prepare( world, cases.get( h.recipient ), h, material );
		if ( !result )
			throw std::logic_error( "Recipient rejected combat effect" );
		if ( !result.value().effective() )
			return nullptr;
		return result.value().publish( world, cases.open( h.recipient, world.resolve( h.recipient ) ),
									   outgoing );
	}
	struct Reservation {
		std::shared_ptr<const combat::ReceivingSkin> field{};
		uint32_t source{}, target{};
		float fraction{};
		uint8_t channel{};
	} reservation;
	ContactBook book;
	// The address belongs to a call frame. Copying a snapshot starts
	// detached. Assigning it inside a bound call keeps that call's world.
	struct Borrow {
		const Registry* address = nullptr;
		Borrow() = default;
		Borrow( const Borrow& ) noexcept {}
		Borrow& operator=( const Borrow& ) noexcept { return *this; }
		operator const Registry*() const noexcept { return address; }
		const Registry* operator->() const noexcept { return address; }
	} entities;
	uint64_t sampleRevision = 0, started = 0;
	Entity directedOwner{};
	uint64_t playerWritten{}, sourceWritten{};
	bool discontinuity = false, connectedAtStart = false;
	uint8_t accepted = 0;
	ReceiverFrame previous{};
	bool sampledWorld = true;
	combat::Arrests arrests;
	combat::ArrestSurface materialStop;
	// The movement owner already stopped the body. A fitted material
	// response may receive its own event, never another kick or answer.
	void acceptStop( const Registry& world, const combat::ArrestBill& bill, const Injuries& before ) {
		if ( !bill.loaded() || serial == UINT64_MAX || incoming.count >= Batch::capacity )
			return;
		const Hit h = bill.hit( serial + 1 );
		if ( !h || !h.valid() || h.site.part >= anatomy::joints || before.part( h.site.part ).detached ||
			 !h.external.appliedToRecipient )
			return;
		const auto effect = prepare( world, before, h, anatomy::tissue( h.site.part ) );
		if ( effect && effect.value().effective() ) {
			incoming.add( h );
			++serial;
		}
	}
	uint64_t serial = 0, lastArrival = 0;
	uint32_t selected = 0;
	Batch incoming;
	Events outgoing;
	Targets targets;
	DirectedPath directed;
	ProbePath path;
	Cases cases;
	Flights flights;
	Intercept interception{};
};
} // namespace orra::impact
