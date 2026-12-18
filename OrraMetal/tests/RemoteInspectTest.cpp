#include "Engine/Remote/Inspect.hpp"
#include "Game/Runtime/RemoteSession.hpp"
#include "Game/Runtime/RenderSettings.hpp"

#include <cstdint>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// The engine's component catalog on a registry of its own, with components made up here: what a remote
// client is told about entities and their components, and what it is never told.

namespace {

using namespace engine;
using remote::Json;

void expect( bool condition, const char* message ) {
	if ( !condition )
		throw std::runtime_error( std::string( "RemoteInspectTest failure: " ) + message );
}

struct Reach {
	float cm = 0.f;
	uint32_t uses = 0;
};

struct Marked {};

struct Tint {
	float red = 0.f;
};

// A component made from a shared record, as the game's are.
struct Made {
	const core::Resource<Tint>* base = nullptr;
	uint64_t serial = 0;
};

static_assert( remote::hasMembers<Reach, 2> );
static_assert( remote::hasMembers<Made, 2> );
static_assert( remote::hasMembers<Tint, 1> );

constexpr core::Resource<Tint> rust{ core::Uuid{ { 0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc, 0xde, 0xf0, 0x01, 0x23,
												   0x45, 0x67, 0x89, 0xab, 0xcd, 0xef } },
									 Tint{ .5f } };
constexpr std::string_view rustText = "12345678-9abc-def0-0123-456789abcdef";

void describe( remote::ComponentCatalog& catalog ) {
	namespace schema = remote::schema;
	catalog.add<Reach>( "Reach", "How far it reaches." )
		.field( "cm", schema::number( 0., 500., "Centimetres." ),
				[]( const Reach& part ) { return remote::rounded( part.cm, 100. ); } )
		.field( "uses", schema::integer( 0, 1000, "Times used." ),
				[]( const Reach& part ) { return Json( part.uses ); } );
	catalog.tag<Marked>( "Marked", "Set apart." );
	catalog.add<Made>( "Made", "Built from a tint." )
		.resource( "Tint", []( const Made& part ) { return part.base; } )
		.field( "serial", schema::wide( "Its serial." ),
				[]( const Made& part ) { return remote::wide( part.serial ); } );
}

void testIds() {
	expect( remote::entityId( ecs::Entity{ 12, 3 } ) == "12:3", "an id is index:generation" );
	const ecs::Entity back = remote::parseEntityId( "12:3" );
	expect( back.index == 12 && back.generation == 3, "an id parses back to its entity" );
	for ( const std::string_view bad : { "", "12", "12:", ":3", "12:3 ", " 12:3", "a:b", "12:3:4", "-1:2",
										 "99999999999:1", "1:99999999999" } )
		expect( !remote::parseEntityId( bad ), "a malformed id is the invalid entity" );
	expect( !remote::parseEntityId( "5:0" ), "generation zero names no entity" );
}

void testValues() {
	expect( remote::rounded( -0.7200000286102295 ).number() == -0.72, "a float reads as it was written" );
	expect( remote::rounded( std::numeric_limits<double>::infinity() ).isNull(), "infinity has no JSON form" );
	expect( remote::rounded( std::numeric_limits<double>::quiet_NaN() ).isNull(), "nor has a NaN" );
	const Json place = remote::centimetres( core::V3{ 1.234f, 2.f, -3.456f } );
	expect( place.size() == 3 && place.items()[0].number() == 1.23 && place.items()[1].number() == 2. &&
				place.items()[2].number() == -3.46,
			"a place is three numbers to a hundredth of a centimetre" );
	expect( remote::vector( core::V2{ .5f, .25f } ).size() == 2, "a pair is two numbers" );
	expect( remote::vector( core::V4{ 1.f, 2.f, 3.f, 4.f } ).size() == 4, "a quad is four" );
	expect( remote::wide( 18446744073709551615ull ).string() == "18446744073709551615",
			"all 64 bits travel, as decimal text" );
	expect( remote::uuidText( rust.uuid ) == rustText, "a UUID reads as the resource tables write it" );
	const Json identity = remote::resourceIdentity( "Tint", &rust );
	expect( identity.at( "uuid" ).string() == rustText && identity.at( "family" ).string() == "Tint",
			"a resource is named by its UUID and its table" );
	expect( remote::resourceIdentity<Tint>( "Tint", nullptr ).isNull(), "no resource is null" );
}

void testCatalog() {
	namespace schema = remote::schema;
	remote::ComponentCatalog catalog;
	describe( catalog );

	ecs::Registry world;
	const ecs::Entity plain = world.create();
	const ecs::Entity reaching = world.create();
	const ecs::Entity both = world.create();
	const ecs::Entity made = world.create();
	expect( world.attach( reaching, Reach{ 120.456f, 3 } ), "a component attaches" );
	expect( world.attach( both, Reach{ 50.f, 0 } ) && world.attach( both, Marked{} ), "two components attach" );
	expect( world.attach( made, Made{ &rust, 18446744073709551615ull } ), "a made component attaches" );

	// What the types are, in the order they were described.
	const Json described = catalog.describe( world );
	const auto& types = described.at( "types" ).items();
	expect( types.size() == 3, "every described type is listed" );
	expect( types[0].at( "name" ).string() == "Reach" &&
				types[0].at( "summary" ).string() == "How far it reaches." &&
				types[0].at( "count" ).integer() == 2,
			"a type gives its name, its sentence and how many carry it" );
	const auto& fields = types[0].at( "fields" ).items();
	expect( fields.size() == 2 && fields[0].at( "name" ).string() == "cm" &&
				fields[0].at( "schema" ).at( "maximum" ).number() == 500. &&
				fields[1].at( "name" ).string() == "uses",
			"fields keep their order and their schemas" );
	expect( types[1].at( "name" ).string() == "Marked" && types[1].at( "fields" ).size() == 0 &&
				types[1].at( "count" ).integer() == 1,
			"a tag is a type with no fields" );
	expect( catalog.find( "Made" ) != nullptr && catalog.find( "Missing" ) == nullptr,
			"types are found by name" );

	// Which entities there are: the union of the described pools, once each, lowest index first.
	const std::vector<ecs::Entity> all = catalog.entities( world );
	expect( all.size() == 3 && all[0].index == reaching.index && all[1].index == both.index &&
				all[2].index == made.index,
			"entities come once each in index order" );
	for ( const ecs::Entity found : all )
		expect( found.index != plain.index, "an entity that carries nothing described cannot be found" );
	const std::vector<ecs::Entity> marked = catalog.entities( world, catalog.find( "Marked" ) );
	expect( marked.size() == 1 && marked[0].index == both.index && marked[0].generation == both.generation,
			"one type gives only its carriers" );

	// What one entity holds.
	const Json names = catalog.names( world, both );
	expect( names.size() == 2 && names.items()[0].string() == "Reach" && names.items()[1].string() == "Marked",
			"an entity's types are named in description order" );
	const Json reach = catalog.components( world, reaching );
	expect( reach.size() == 1 && reach.items()[0].at( "type" ).string() == "Reach" &&
				reach.items()[0].at( "fields" ).at( "cm" ).number() == 120.46 &&
				reach.items()[0].at( "fields" ).at( "uses" ).integer() == 3,
			"a component is read through its described fields" );
	expect( !reach.items()[0].has( "resource" ), "a component with no record has no resource" );
	const Json parts = catalog.components( world, made );
	expect( parts.size() == 1 && parts.items()[0].at( "resource" ).at( "uuid" ).string() == rustText &&
				parts.items()[0].at( "resource" ).at( "family" ).string() == "Tint" &&
				parts.items()[0].at( "fields" ).at( "serial" ).string() == "18446744073709551615",
			"a made component names its record and sends wide values as text" );
	expect( catalog.components( world, plain ).size() == 0 && catalog.names( world, plain ).size() == 0,
			"an entity with nothing described reads as empty" );

	const ecs::Entity bare = world.create();
	expect( world.attach( bare, Made{ nullptr, 7 } ), "a component without its record attaches" );
	expect( !catalog.components( world, bare ).items()[0].has( "resource" ), "a missing record is left out" );

	// An id outlives its entity, and must then read as nothing, never as the slot's next occupant.
	expect( world.destroy( reaching ), "an entity is destroyed" );
	expect( catalog.entities( world ).size() == 3, "a destroyed entity is no longer listed" );
	expect( catalog.components( world, reaching ).size() == 0 && catalog.names( world, reaching ).size() == 0,
			"a destroyed entity reads as empty" );
	const ecs::Entity reused = world.create();
	expect( world.attach( reused, Marked{} ), "a new entity takes a component" );
	if ( reused.index == reaching.index ) {
		expect( reused.generation != reaching.generation, "a reused slot has a new generation" );
		expect( catalog.names( world, reaching ).size() == 0,
				"an old id never reads the slot's next occupant" );
		expect( catalog.names( world, reused ).size() == 1, "the new occupant reads as itself" );
	}

	// Describing is done once, so a repeat is a programming error.
	bool threw = false;
	try {
		catalog.add<Reach>( "Reach", "Again." );
	} catch ( const std::logic_error& ) {
		threw = true;
	}
	expect( threw, "a type cannot be described twice" );
	threw = false;
	try {
		catalog.add<Tint>( "Tint", "A colour." )
			.field( "red", schema::anyNumber(), []( const Tint& part ) { return remote::rounded( part.red ); } )
			.field( "red", schema::anyNumber(),
					[]( const Tint& part ) { return remote::rounded( part.red ); } );
	} catch ( const std::logic_error& ) {
		threw = true;
	}
	expect( threw, "a field cannot be described twice" );
}

void testLaunchAndTiming() {
	namespace session = game::orra::runtime::session;
	auto registry = game::orra::runtime::projectRegistry();
	registry->setGameOverrideJson( "Runtime/FrameStats", R"({
        "target_fps":40.0, "floor_fps":24.0, "max_ticks_per_frame_budget":3,
        "max_ticks_per_frame_floor":5, "history_capacity":63
    })" );
	registry->setEngineOverrideJson( "Telemetry/Profiler", R"({
        "thread_capacity":1, "per_thread_samples":64, "gpu_ring_capacity":128
    })" );
	const auto settings = *core::requireConfigOrThrow( FrameStats::Profile::loadDefaultConfig( *registry ) );
	const auto profile = *core::requireConfigOrThrow( telemetry::ProfilerConfig::loadDefaultConfig( *registry ) );
	FrameStats monitor( settings );
	telemetry::Profiler profiler( profile );
	const auto original = registry->generation();
	const auto keys = Json::object().set( "keys", Json::array()
													 .push( "Engine/Telemetry/Profiler" )
													 .push( "Game/Runtime/FrameStats" )
													 .push( "Game/Runtime/Unknown" ) );
	const auto status = session::configStatus( *registry, keys );
	expect( status.at( "loaded" ).size() == 2 && status.at( "projectOverrides" ).string() == "Game/Overrides",
			"the inspector reports only loaded keys and the real project root" );
	expect( !status.at( "reloadable" ).boolean( true ) && status.at( "requiresRelaunch" ).boolean(),
			"changes require a new launch" );
	const auto presets = registry->presetLayers();
	expect( presets && status.at( "presets" ).size() == presets->size(), "all launch presets reported" );
	for ( size_t i = 0; i < presets->size(); ++i )
		expect( status.at( "presets" ).items()[i].string() == presets->at( i ).id, "preset order" );
	{
		telemetry::ScopedProfilerThread main( profiler, "Inspector" );
		ORRA_PROFILE_SCOPE( "RemoteInspectTest.Session" );
		FrameStats::Commands work;
		work.record( FrameStats::Commands::Stream, 1., 1.015, false, profiler, .5 );
		work.record( FrameStats::Commands::Render, 1.015, 1.020, false, profiler, .5 );
		const auto receipt = monitor.submit( 0, 0, 0 );
		monitor.complete( receipt, work );
		monitor.present( receipt, 2. );
	}
	const auto scopes = session::profileScopes( profiler, 1 );
	expect( scopes.at( "total" ).integer() == 1 &&
				scopes.at( "scopes" ).items()[0].at( "name" ).string() == "RemoteInspectTest.Session",
			"the session owns the profiler scopes" );
	telemetry::Profiler independent( profile );
	expect( session::profileScopes( independent, 1 ).at( "total" ).integer() == 0, "profiler isolation" );
	registry->setGameOverrideJson( "Runtime/FrameStats", R"({"target_fps":60.0})" );
	const auto timing = session::framePacing( monitor.snapshot() );
	const auto& submissions = timing.at( "submissions" );
	expect( timing.at( "targetFps" ).number() == 40. && timing.at( "floorFps" ).number() == 24. &&
				timing.at( "historyCapacity" ).integer() == 63 && !monitor.snapshot().gpu.overBudget,
			"inspection reports the frozen frame budget" );
	expect( submissions.at( "count" ).integer() == 2 && submissions.at( "sumMs" ).number() == 20. &&
				submissions.at( "stream" ).at( "sumMs" ).number() == 15. &&
				submissions.at( "render" ).at( "sumMs" ).number() == 5. &&
				submissions.at( "readback" ).at( "count" ).integer() == 0,
			"reports every completed submission exactly once" );
	expect( registry->generation() == original, "inspection never reloads launch data" );
}

void testRenderSettings() {
	namespace display = ::game::orra::runtime::display;
	struct {
		struct {
			float exposureCompensation = 0.5f;
		} runtimeConfig;
		bool log = false, inspectMaterials = false, fullDistrict = false;
		int diagnostic = 0;
		float compensation = 0.5f;
	} game;
	auto change = Json::object().set( "stops", -1. ).set( "view", "depth" ).set( "unculled", true );
	game.log = true;
	auto result = display::change( game, change );
	expect( !result && result.error().code == remote::code::refused && !game.fullDistrict &&
				game.diagnostic == 0 && game.compensation == 0.5f,
			"a take has one render state" );
	game.log = false;
	expect( bool( display::change( game, change ) ) && game.fullDistrict && game.compensation == .25f &&
				std::string_view( display::viewNames.at( game.diagnostic ) ) == "depth",
			"edits after the take" );
	change.set( "view", "roughness" ).set( "compensation", .75 );
	expect( !display::change( game, change ) && game.compensation == .25f, "missing inspection pipeline" );
	game.inspectMaterials = true;
	expect( bool( display::change( game, change ) ) && game.compensation == .75f &&
				std::string_view( display::viewNames.at( game.diagnostic ) ) == "roughness",
			"raw multiplier and view" );
	expect( !display::change( game, Json::object().set( "view", "unknown" ) ), "unknown view" );
}

} // namespace

int main() {
	testIds();
	testValues();
	testCatalog();
	testLaunchAndTiming();
	testRenderSettings();
	std::printf( "RemoteInspectTest: ALL PASSED\n" );
	return 0;
}
