// AI, HTN: the facts a planner reads, the trace of how it decided, and which system owns which relation.

#include "Studio/Bench/Bind.hpp"
#include "Engine/AI/HTN/Trace.hpp"
#include "Engine/AI/HTN/WorldState.hpp"
#include "Engine/AI/HtnRelationRegistry.hpp"
#include "Game/AI/Generated/OrraEncounterHtn.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace engine::ai;
using engine::ai::htn::ByrdTrace;
using engine::ai::htn::kAny;
using engine::ai::htn::Port;
using engine::ai::htn::QueryMode;
using engine::ai::htn::TraceKind;
using engine::ai::htn::WorldState;
namespace encounter = orra::ai::OrraEncounter;

namespace {

// --- Trace -------------------------------------------------------------------------------------------

// The flanker of the engine's test: flank slots in zones from 101, each with a cover of its own, the first
// `blockedSlots` of those zones under fire, and a fall-back cover in zone 200. The encounter domain the game
// compiles is the planner that writes the trace.
struct Flank {
	uint32_t flankSlots = 4, blockedSlots = 2, stamina = 80;
	bool threatAtMidRange = true, fallbackZoneClear = true, coversOpen = true;
};

struct PlannedStep {
	encounter::Action action{};
	std::array<uint32_t, 4> args{};
};

struct TracedEvent {
	Port port{};
	TraceKind kind{};
	uint16_t depth = 0, planSize = 0, methodIndex = 0;
	std::string label;
	std::array<uint32_t, 4> args{};
};

struct Traced {
	bool planned = false;
	// The method of ExecuteFlankManeuver that the plan kept, or -1 where the planner kept none.
	int32_t flankMethod = -1;
	uint16_t planSize = 0;
	uint32_t callCount = 0, exitCount = 0, redoCount = 0, failCount = 0, totalEvents = 0;
	bool overflowed = false;
	std::vector<PlannedStep> steps;
	std::vector<TracedEvent> events;
	std::string text;
};

constexpr uint32_t flanker = 2, squad = 1, target = 900, fallbackZone = 200, fallbackCover = 20;

[[nodiscard]] std::unique_ptr<WorldState> flankWorld( const Flank& in ) {
	using encounter::Symbol;
	auto world = std::make_unique<WorldState>();
	const uint32_t cover = uint32_t( in.coversOpen ? Symbol::CoverOpen : Symbol::CoverTaken );
	encounter::assertHasRole( *world, flanker, uint32_t( Symbol::Flanker ) );
	encounter::assertThreatNear( *world, flanker, target,
								 uint32_t( in.threatAtMidRange ? Symbol::BandMid : Symbol::BandClose ) );
	for ( uint32_t slot = 1; slot <= in.flankSlots; ++slot ) {
		const uint32_t zone = 100 + slot;
		encounter::assertFlankSlot( *world, squad, slot, zone, uint32_t( Symbol::SlotFree ) );
		encounter::assertSlotCoverLink( *world, slot, 10 + slot );
		encounter::assertCoverNode( *world, 10 + slot, zone, cover );
		if ( slot > in.blockedSlots )
			encounter::assertZoneClear( *world, zone );
	}
	encounter::assertCoverNode( *world, fallbackCover, fallbackZone, cover );
	if ( in.fallbackZoneClear )
		encounter::assertZoneClear( *world, fallbackZone );
	return world;
}

// --- World state -------------------------------------------------------------------------------------

enum class CoverWanted : uint8_t { Any, CoverOpen, CoverTaken };

// The cover nodes of the engine's test: spread over zones from 101 with every so many taken, then every so
// many retracted, and new open ones in zone 102 asserted into the holes.
struct Covers {
	uint32_t coverNodes = 150, zones = 3, takenEvery = 5, retractEvery = 2, refill = 120;
};

// What a planner asks of them. A field at 0 is left unbound.
struct Pattern {
	uint32_t coverId = 0, zone = 102;
	CoverWanted state = CoverWanted::CoverOpen;
};

struct Stored {
	uint32_t asserted = 0, refused = 0, retracted = 0, totalFacts = 0, coverNodeFacts = 0, capacity = 0;
	QueryMode mode{};
	uint32_t hits = 0, firstCoverId = 0;
};

// --- Relation registry -------------------------------------------------------------------------------

struct Relation {
	uint32_t relationId = 59;
};

// A game's own relations, asked of the allocator one after another.
struct Custom {
	uint32_t customRelations = 3, allocatorCapacity = 512;
};

struct Owned {
	std::string owner;
	bool fitsDefaultWorldState = false, acceptedByDefault = false, acceptedByUnified = false;
	uint32_t customAllocated = 0, customRefused = 0, firstCustomId = 0, lastCustomId = 0, customRemaining = 0;
	bool lastCustomAcceptedByUnified = false;
	UnifiedHtnRelationSet unified, compact64;
};

const orra::bench::Bound htn{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/AI/HTN/Trace.hpp", "HTN decomposition and backtracking trace" )
		.also( "OrraMetal/Game/AI/Generated/OrraEncounterHtn.hpp" )
		.input<Flank>()
		.limit( "flankSlots", 1, 40 )
		.limit( "blockedSlots", 0, 40 )
		.limit( "stamina", 0, 100 )
		.answer( []( const Flank& in ) {
			const auto world = flankWorld( in );
			auto trace = std::make_unique<ByrdTrace>();
			encounter::Plan plan;
			Traced out;
			out.planned = encounter::planAgentPlan( *world, plan, flanker, squad, in.stamina, trace.get() );
			const uint16_t method = plan.chosenMethod[size_t( encounter::TaskId::ExecuteFlankManeuver )];
			out.flankMethod = method == 0xFFFFu ? -1 : int32_t( method );
			out.planSize = plan.size;
			out.callCount = uint32_t( trace->countPort( Port::Call ) );
			out.exitCount = uint32_t( trace->countPort( Port::Exit ) );
			out.redoCount = uint32_t( trace->countPort( Port::Redo ) );
			out.failCount = uint32_t( trace->countPort( Port::Fail ) );
			out.totalEvents = trace->totalEvents();
			out.overflowed = trace->overflowed();
			for ( size_t i = 0; i < plan.size; ++i )
				out.steps.push_back( { plan.steps[i].action, plan.steps[i].args } );
			for ( size_t i = 0; i < trace->size(); ++i ) {
				const auto& event = trace->at( i );
				out.events.push_back( { event.port, event.kind, event.depth, event.planSize, event.methodIndex,
										event.label ? event.label : "", event.args } );
			}
			out.text = trace->formatString();
			return out;
		} )
		.sweep( "blockedSlots", 0., 6. );

	bind.at( "OrraMetal/Engine/AI/HTN/WorldState.hpp", "Relational fact store capacity and three-tier queries" )
		.input<Covers>()
		.input<Pattern>( "query" )
		.limit( "coverNodes", 0, 2000 )
		.limit( "zones", 1, 64 )
		.limit( "takenEvery", 0, 20 )
		.limit( "retractEvery", 0, 20 )
		.limit( "refill", 0, 1000 )
		.answer( []( const Covers& in, const Pattern& query ) {
			using encounter::Symbol;
			auto world = std::make_unique<WorldState>();
			Stored out;
			const auto zone = [&]( uint32_t i ) { return 101 + i % std::max( 1u, in.zones ); };
			const auto state = [&]( uint32_t i ) {
				return uint32_t( in.takenEvery && i % in.takenEvery == 0 ? Symbol::CoverTaken : Symbol::CoverOpen );
			};
			for ( uint32_t i = 0; i < in.coverNodes; ++i )
				++( encounter::assertCoverNode( *world, 500 + i, zone( i ), state( i ) ) ? out.asserted : out.refused );
			if ( in.retractEvery > 0 )
				for ( uint32_t i = in.retractEvery - 1; i < in.coverNodes; i += in.retractEvery )
					out.retracted += encounter::retractCoverNode( *world, 500 + i, zone( i ), state( i ) ) ? 1 : 0;
			for ( uint32_t i = 0; i < in.refill; ++i )
				++( encounter::assertCoverNode( *world, 100000 + i, 102, uint32_t( Symbol::CoverOpen ) ) ? out.asserted
																									  : out.refused );
			out.totalFacts = world->totalFacts();
			out.coverNodeFacts = world->count( uint16_t( encounter::Relation::CoverNode ) );
			out.capacity = uint32_t( WorldState::capacity() );
			const uint32_t wanted = query.state == CoverWanted::Any			? kAny
									: query.state == CoverWanted::CoverOpen ? uint32_t( Symbol::CoverOpen )
																			: uint32_t( Symbol::CoverTaken );
			auto cursor = world->openQuery( uint16_t( encounter::Relation::CoverNode ), 3, query.coverId ? query.coverId : kAny,
											query.zone ? query.zone : kAny, wanted );
			out.mode = cursor.mode;
			std::array<uint32_t, 4> row{};
			while ( world->next( cursor, row ) ) {
				if ( out.hits == 0 )
					out.firstCoverId = row[0];
				++out.hits;
			}
			return out;
		} )
		.sweep( "coverNodes", 0., 700. );

	bind.at( "OrraMetal/Engine/AI/HtnRelationRegistry.hpp", "Relation-id ownership ranges and world-state fit" )
		.input<Relation>()
		.input<Custom>( "custom" )
		.limit( "relationId", 0, 2048 )
		.limit( "custom.customRelations", 0, 1024 )
		.limit( "custom.allocatorCapacity", 0, 2048 )
		.answer( []( const Relation& in, const Custom& custom ) {
			const uint16_t id = uint16_t( in.relationId );
			auto small = std::make_unique<htn::WorldState>();
			auto unified = std::make_unique<UnifiedHtnWorldState>();
			Owned out;
			out.owner = std::string( HtnRelationRegistry::ownerOf( id ) );
			out.fitsDefaultWorldState = HtnRelationRegistry::fitsDefaultWorldState( id );
			out.acceptedByDefault = small->assertFact( id, 2u, 1u, 2u );
			out.acceptedByUnified = unified->assertFact( id, 2u, 1u, 2u );
			HtnCustomRelationAllocator allocator( uint16_t( custom.allocatorCapacity ) );
			for ( uint32_t i = 0; i < custom.customRelations; ++i ) {
				if ( const auto given = allocator.allocate() ) {
					if ( out.customAllocated++ == 0 )
						out.firstCustomId = *given;
					out.lastCustomId = *given;
				} else {
					++out.customRefused;
				}
			}
			out.customRemaining = allocator.remaining();
			out.lastCustomAcceptedByUnified =
				out.customAllocated > 0 && unified->assertFact( uint16_t( out.lastCustomId ), 2u, 1u, 777u );
			out.unified = makeUnifiedHtnRelationSet();
			out.compact64 = makeCompact64HtnRelationSet();
			return out;
		} )
		.sweep( "relationId", 0., 1100. );
} };

} // namespace
