// Core: who answers a message and in what order, and what an event bus keeps, drops and hands on.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"

#include <random>
#include <variant>

namespace ecs = engine::ecs;
namespace events = engine::events;
namespace fx = engine::fx;

namespace {

// --- A message folded through an entity's receivers ----------------------------------------------------
// The components are those of the engine's own guide. Each is handed the reply so far and gives back the next,
// and a refusal ends the fold: whoever comes after is never asked. A visit is written down through the services,
// which is the one thing a receiver is given besides the message.

enum class Receiver { SteelCuirass, WoolGambeson, HealthPool };
enum class Refusal : uint8_t { TurnedAside };
enum class Route { DispatchByPriority, SendInDeclaredOrder };

struct Visit {
	Receiver receiver{};
	float priorJoules = 0.f, replyJoules = 0.f;
	bool refused = false;
};

struct Melee {
	float ambientWetness = 0.f;
	std::vector<Visit>* visits = nullptr;

	[[nodiscard]] fx::Result<float, Refusal> answer( Receiver by, float prior, float reply ) const {
		visits->push_back( { by, prior, reply, false } );
		return fx::Result<float, Refusal>::success( reply );
	}
	[[nodiscard]] fx::Result<float, Refusal> refuse( Receiver by, float prior ) const {
		visits->push_back( { by, prior, 0.f, true } );
		return fx::Result<float, Refusal>::failure( Refusal::TurnedAside );
	}
};

struct SteelCuirass;
struct WoolGambeson;
struct HealthPool;

struct KineticImpact {
	using Reply = float;
	using Error = Refusal;
	using Services = Melee;
	using Receivers = ecs::Components<SteelCuirass, WoolGambeson, HealthPool>;

	float incomingJoules = 0.f;
	bool isBlunt = false;
	[[nodiscard]] Reply initial() const noexcept { return incomingJoules; }
};

struct SteelCuirass {
	using Handles = ecs::Messages<KineticImpact>;
	float slashDeflect = 0.f, bluntAbsorb = 0.f, turnsAsideBelowJoules = 0.f;

	auto receive( const KineticImpact& blow, const float& prior ) const {
		const float share = blow.isBlunt ? bluntAbsorb : slashDeflect;
		return fx::defer<float, Refusal, Melee>( [prior, share, least = turnsAsideBelowJoules]( const Melee& in ) {
			return prior < least ? in.refuse( Receiver::SteelCuirass, prior )
								 : in.answer( Receiver::SteelCuirass, prior, prior * ( 1.f - share ) );
		} );
	}
};

struct WoolGambeson {
	using Handles = ecs::Messages<KineticImpact>;
	float cushionRatio = 0.f;

	auto receive( const KineticImpact&, const float& prior ) const {
		return fx::defer<float, Refusal, Melee>( [prior, ratio = cushionRatio]( const Melee& in ) {
			return in.answer( Receiver::WoolGambeson, prior, prior * ( 1.f - ratio * ( 1.f - .2f * in.ambientWetness ) ) );
		} );
	}
};

struct HealthPool {
	using Handles = ecs::Messages<KineticImpact>;

	auto receive( const KineticImpact&, const float& prior ) const {
		return fx::defer<float, Refusal, Melee>(
			[prior]( const Melee& in ) { return in.answer( Receiver::HealthPool, prior, prior ); } );
	}
};

// A hundred joules against a guard in steel over wool, as in the guide, which 25.55 of them get through.
struct Impact {
	float incomingJoules = 100.f;
	bool isBlunt = false;
	float ambientWetness = .5f;
	Route route = Route::DispatchByPriority;
	bool guardAlive = true, cuirassWorn = true, gambesonWorn = true, healthTracked = true;
	int32_t cuirassPriority = 10, gambesonPriority = 20, healthPriority = 30;
	float slashDeflect = .65f, bluntAbsorb = .25f, turnsAsideBelowJoules = 45.f, cushionRatio = .3f;
};

// How the fold ended: with the last receiver's reply, or with the first refusal, which is the entity's own when
// it is no longer alive or has nobody to answer.
enum class Ended { Answered, Stale, Unhandled, TurnedAside };

struct Folded {
	Ended ended = Ended::Unhandled;
	// What is left of the blow. A fold that was refused has no reply at all.
	std::optional<float> netJoules;
	std::vector<Visit> visits;
};

[[nodiscard]] Folded folded( const Impact& in, const ecs::EntityConfig& config ) {
	ecs::Registry world( config );
	world.registerComponent<SteelCuirass>( in.cuirassPriority );
	world.registerComponent<WoolGambeson>( in.gambesonPriority );
	world.registerComponent<HealthPool>( in.healthPriority );
	const ecs::Entity guard = world.create();
	if ( in.cuirassWorn )
		world.attach( guard, SteelCuirass{ in.slashDeflect, in.bluntAbsorb, in.turnsAsideBelowJoules } );
	if ( in.gambesonWorn )
		world.attach( guard, WoolGambeson{ in.cushionRatio } );
	if ( in.healthTracked )
		world.attach( guard, HealthPool{} );
	if ( !in.guardAlive )
		world.destroy( guard );

	Folded out;
	const Melee services{ in.ambientWetness, &out.visits };
	const ecs::Context<Melee> context{ world, services };
	const KineticImpact blow{ in.incomingJoules, in.isBlunt };
	const auto reply =
		in.route == Route::DispatchByPriority ? guard.dispatch( blow ).run( context ) : guard.send( blow ).run( context );
	if ( reply ) {
		out.ended = Ended::Answered;
		out.netJoules = reply.value();
	} else if ( const ecs::Delivery* undelivered = std::get_if<ecs::Delivery>( &reply.error() ) ) {
		out.ended = *undelivered == ecs::Delivery::Stale ? Ended::Stale : Ended::Unhandled;
	} else {
		out.ended = Ended::TurnedAside;
	}
	return out;
}

// --- The bus ----------------------------------------------------------------------------------------------

// A payload that names no ring of its own, so that the config's is the one it gets.
struct Contact {
	float energyJ = 0.f;
	uint32_t publishedAs = 0;
};

// A fast domain that publishes every frame, and a slow one that drains once in so many.
struct Traffic {
	uint32_t publishedPerFrame = 8;
	uint32_t drainEveryFrames = 6;
};

struct Line {
	events::EventBus bus;
	events::EventCursor<Contact> cursor;
	events::EventBus::Snapshot counts;

	explicit Line( const events::EventBusConfig& config ) : bus( config ) {
		bus.registerEvent<Contact>();
		cursor = bus.subscribe<Contact>();
	}
};

// What one frame did to the channel. `waiting` is what a peek from the slow domain's cursor would be handed, and
// is missing when the bus refuses it one.
struct Frame {
	uint32_t committed = 0, drained = 0;
	std::optional<uint32_t> waiting;
	uint64_t committedSerial = 0, cursorSeen = 0, droppedCount = 0;
	uint32_t refusedAtPublish = 0;
	bool consumerOverrun = false;
};

// One wave of events from three domains, handed in in an order that worker threads might have hit on.
struct Wave {
	uint32_t published = 12;
	uint32_t shuffleSeed = 1;
};

struct Committed {
	uint64_t sequence = 0, simTimeNs = 0;
	engine::tick::Domain sourceDomain{};
	uint32_t localOrder = 0, targetIndex = 0, publishedAs = 0;
};

struct Merged {
	uint32_t committed = 0, refusedAtPublish = 0;
	uint64_t dropped = 0;
	std::vector<Committed> events;
};

// Who a wave of blows is addressed to. Those that fell are destroyed after it was published and before it is
// drained, and the statues are alive and take no blows.
struct Skirmish {
	float energyJ = 80.f;
	uint32_t guards = 4, fallen = 2, statues = 3, unarmouredTrainees = 1;
	float turnsAsideBelowJoules = 45.f, staggersAboveJoules = 20.f;
};

struct Fighter {};
struct Trained {
	using Traits = ecs::TraitsList<Fighter>;
};
struct Harness {
	using Traits = ecs::TraitsList<Fighter>;
	float turnsAsideBelowJoules = 0.f;

	auto receive( const KineticImpact&, const float& prior ) const {
		return fx::defer<float, Refusal, Melee>( [prior, least = turnsAsideBelowJoules]( const Melee& ) {
			return prior < least ? fx::Result<float, Refusal>::failure( Refusal::TurnedAside )
								 : fx::Result<float, Refusal>::success( prior );
		} );
	}
};
struct Staggered {
	float energyJ = 0.f;
};

// What the route counted, and the events that its replies set off in turn.
struct Routed {
	events::DeliverySummary summary;
	uint32_t staggersCommitted = 0;
};

const orra::bench::Bound entities{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Core/Entity.hpp", "Message fold through an entity's component receivers" )
		.config<ecs::EntityConfig>()
		.input<Impact>()
		.limit( "ambientWetness", 0., 1. )
		.limit( "slashDeflect", 0., 1. )
		.limit( "bluntAbsorb", 0., 1. )
		.limit( "cushionRatio", 0., 1. )
		.limit( "cuirassPriority", 0, 40 )
		.limit( "gambesonPriority", 0, 40 )
		.limit( "healthPriority", 0, 40 )
		.answer( []( const Impact& in, const ecs::EntityConfig& config ) { return folded( in, config ); } )
		.sweep( "incomingJoules", 0., 200. );

	bind.at( "OrraMetal/Engine/Core/EventBus.hpp", "Event backlog between a fast and slow domain", "Backlog" )
		.config<events::EventBusConfig>()
		.input<Traffic>()
		.limit( "publishedPerFrame", 0, 512 )
		.limit( "drainEveryFrames", 1, 60 )
		.make( []( const events::EventBusConfig& config ) { return Line( config ); } )
		.step( []( Line& line, const Traffic& in, const orra::bench::Moment& now ) {
			Frame out;
			for ( uint32_t i = 0; i < in.publishedPerFrame; ++i )
				out.refusedAtPublish +=
					!line.bus.tryPublish<Contact>( events::SimTimeNs( now.step ) * 16'666'667ull, 1, { 1.f, i }, {}, uint16_t( i ) );
			out.committed = line.bus.flush();
			if ( now.step % in.drainEveryFrames == in.drainEveryFrames - 1 ) {
				if ( const auto slice = line.bus.tryDrain<Contact>( line.cursor ) )
					out.drained = uint32_t( slice.value().size() );
			}
			if ( const auto ahead = line.bus.tryPeek<Contact>( line.cursor ) )
				out.waiting = uint32_t( ahead.value().size() );
			else
				out.consumerOverrun = ahead.error() == events::EventError::ConsumerOverrun;
			line.bus.snapshotInto( line.counts );
			out.committedSerial = line.counts.headers.front().committedSerial;
			out.cursorSeen = line.cursor.seen;
			out.droppedCount = line.counts.headers.front().droppedCount;
			return out;
		} )
		// A burst that fills the config's ring of 256 to within sixteen before the slow domain comes round. One
		// frame more between its drains and it is overrun, which a strict channel never lets it recover from.
		.over( "publishedPerFrame", { { 0., 8. }, { 1.5, 8. }, { 1.5, 40. }, { 2.5, 40. }, { 2.5, 8. }, { 5., 8. } } )
		.during( 5., 60. );

	bind.at( "OrraMetal/Engine/Core/EventBus.hpp", "Causal commit order of one wave of events", "Commit order" )
		.config<events::EventBusConfig>()
		.input<Wave>()
		.limit( "published", 0, 1024 )
		.answer( []( const Wave& in, const events::EventBusConfig& config ) {
			events::EventBus bus( config );
			bus.registerEvent<Contact>();
			auto cursor = bus.subscribe<Contact>();
			std::vector<uint32_t> order( in.published );
			for ( uint32_t i = 0; i < in.published; ++i )
				order[i] = i;
			std::shuffle( order.begin(), order.end(), std::mt19937( in.shuffleSeed ) );

			Merged out;
			uint32_t place = 0;
			for ( const uint32_t i : order ) {
				// Two ticks of 120 Hz, three domains in each, and as many events of one domain as it takes.
				const uint32_t tick = i * 2 / std::max( in.published, 1u );
				out.refusedAtPublish +=
					!bus.tryPublish<Contact>( events::SimTimeNs( tick ) * 8'333'333ull, events::DomainId( i % 3 ), { 1.f, place },
											  ecs::Entity{ i % 4, 1 }, uint16_t( i / 3 ) );
				++place;
			}
			out.committed = bus.flush();
			const auto slice = bus.drain<Contact>( cursor );
			slice.forEach( [&]( const events::EventEnvelope<Contact>& event ) {
				out.events.push_back( { event.sequence, event.simTimeNs, engine::tick::Domain( event.sourceDomain ),
										event.localOrder, event.target.index, event.payload.publishedAs } );
			} );
			out.dropped = bus.snapshot().headers.front().droppedCount;
			return out;
		} )
		.sweep( "published", 0, 512 );

	bind.at( "OrraMetal/Engine/Core/EventBus.hpp", "Event delivery to entities with follow-up events", "Routing" )
		.config<events::EventBusConfig>()
		.input<Skirmish>()
		.limit( "guards", 0, 32 )
		.limit( "fallen", 0, 32 )
		.limit( "statues", 0, 32 )
		.limit( "unarmouredTrainees", 0, 32 )
		.answer( []( const Skirmish& in, const events::EventBusConfig& config ) -> fx::Result<Routed, events::EventError> {
			using Answer = fx::Result<Routed, events::EventError>;
			events::EventBus bus( config );
			bus.registerEvent<Contact>();
			bus.registerEvent<Staggered>();
			auto cursor = bus.subscribe<Contact>();
			ecs::Registry world;
			world.registerHandler<Harness, KineticImpact>();
			std::vector<ecs::Entity> targets, fallen;
			for ( uint32_t i = 0; i < in.guards + in.fallen; ++i ) {
				targets.push_back( world.create() );
				world.attach( targets.back(), Harness{ in.turnsAsideBelowJoules } );
				if ( i >= in.guards )
					fallen.push_back( targets.back() );
			}
			for ( uint32_t i = 0; i < in.statues; ++i )
				targets.push_back( world.create() );
			// A fighter that has nothing to take a blow with: it passes the filter and nobody answers.
			for ( uint32_t i = 0; i < in.unarmouredTrainees; ++i ) {
				targets.push_back( world.create() );
				world.attach( targets.back(), Trained{} );
			}
			uint16_t order = 0;
			for ( const ecs::Entity target : targets )
				if ( const auto put = bus.tryPublish<Contact>( 0, 0, { in.energyJ, order }, target, order ); !put )
					return Answer::failure( put.error() );
				else
					++order;
			bus.flush();
			for ( const ecs::Entity each : fallen )
				world.destroy( each );

			std::vector<Visit> unread;
			const Melee services{ 0.f, &unread };
			// An Env keeps where its services are, not the services, so both have to outlast it.
			const events::EventRuntime runtime{ &bus, 0, 1 };
			const ecs::Context<Melee> context{ world, services };
			const events::EntityEventEnv<Melee> env( runtime, context );
			const auto summary = events::routeEventToEntityOpen<Contact, KineticImpact, Fighter>(
									 cursor,
									 []( const events::EventEnvelope<Contact>& event ) {
										 return KineticImpact{ event.payload.energyJ, false };
									 },
									 [least = in.staggersAboveJoules]( const events::EventEnvelope<Contact>& event, float joules ) {
										 return events::emitIf( joules > least, Staggered{ joules }, event.target );
									 } )
									 .run( env );
			if ( !summary )
				return Answer::failure( summary.error() );
			return Answer::success( Routed{ summary.value(), bus.flush() } );
		} )
		.sweep( "energyJ", 0., 120. );
} };

} // namespace
