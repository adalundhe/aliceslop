// Core: which layer of a config wins, who says so, and what a wiring audit finds wrong.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/Diagnostics/ConfigProvenanceAndWiringAuditor.hpp"
#include "Engine/Core/EventBus.hpp"

#include <fstream>

namespace core = engine::core;
namespace diagnostics = engine::core::diagnostics;
namespace events = engine::events;

namespace {

// --- The registry's own layering ----------------------------------------------------------------------------
// The engine's file for the event bus is the lowest layer, as in a game. Over it come two registered override
// roots, in the order they were registered, and a patch made in code. Each writes one key and leaves the rest.

struct Layers {
	// What each layer writes for max_wake_domains, where nought means that it has no file or patch at all.
	uint32_t firstRootMaxWakeDomains = 96, secondRootMaxWakeDomains = 0, programmaticMaxWakeDomains = 0;
	// The first root spells the key without its last letter, which the loader does not let pass.
	bool firstRootMisspelt = false;
};

// One input the registry read for the config, in the order it laid them on.
struct Source {
	std::string file, bytesParsed;
};

struct Loaded {
	events::EventBusConfig config;
	std::string modulePath;
	std::vector<Source> inputs;
};

// The last three parts of a path, which say whose file it is without saying where the folder of the run is.
[[nodiscard]] std::string shortened( const std::filesystem::path& file ) {
	return ( file.parent_path().parent_path().filename() / file.parent_path().filename() / file.filename() ).generic_string();
}

// --- The six layers, as the tracker explains them ------------------------------------------------------------
// The cascade of the engine's own test: a shadow setting that every layer has an opinion of, recorded out of
// order and with revisions that run against the layers.

struct Cascade {
	// How many of the six layers, from the engine's own file upward, set the key.
	uint32_t layersSet = 4;
	// The revision of the environment's entry. A later one does not lift it over a higher layer.
	uint32_t environmentRevision = 99;
	// Whether anything ever read the key.
	bool consumed = false;
};

struct Entry {
	diagnostics::ConfigProvenanceLayer layer{};
	std::string sourceLabel, rawValue;
	uint64_t revision = 0;
};

struct Unread {
	std::string fullKeyPath, rawValue;
};

struct Explained {
	bool found = false;
	std::optional<Entry> winner;
	uint64_t readCount = 0;
	bool unread = false;
	std::string humanSummary;
	// Lowest layer first and the winner last, then those it overrode from the highest down.
	std::vector<Entry> overrideChain, overriddenEntries;
	// What the tracker counts over all it was told, the keys of a second module included.
	uint32_t trackedKeyCount = 0, totalOverrideRecords = 0, consumedKeyCount = 0, unreadKeyCount = 0, droppedKeyCount = 0;
	uint64_t latestRevision = 0;
	std::vector<Unread> unreadKeys;
};

[[nodiscard]] Entry entryOf( const diagnostics::ProvenanceOverrideEntry& from ) {
	return { from.layer, from.sourceLabel, from.rawValue, from.revision };
}

// --- The wiring audit ----------------------------------------------------------------------------------------------
// The graph of the engine's own test, with one of each of the six ways a connection can be silently wrong. Each
// switch mends one of them.

struct Wiring {
	// The gain of the first edge in a loop of three, whose other two are 0.9 and 1.
	double dampingGain = 1.5;
	bool orphanTopicHasConsumer = false, starvedPortHasProducer = false, writersHaveArbiter = false;
	bool heightProducedInMetres = false, pyramidLevelsRead = false;
};

struct Defect {
	diagnostics::WiringDefectKind kind{};
	diagnostics::WiringSeverity severity{};
	std::string channelName;
	double measuredLoopGain = 0.;
	std::string producerUnit, consumerUnit, message, remediation;
	std::vector<std::string> cyclePath;
};

struct Audited {
	uint32_t totalDefectCount = 0, undampedFeedbackCycleCount = 0, dampedCycleCount = 0, cyclicSccCount = 0;
	uint32_t orphanedProducerCount = 0, starvedConsumerCount = 0, unarbitratedWriteConflictCount = 0;
	uint32_t siUnitMismatchCount = 0, unreadConfigKeyCount = 0;
	uint32_t nodeCount = 0, activeNodeCount = 0, edgeCount = 0, activeEdgeCount = 0;
	bool healthy = false;
	std::vector<Defect> defects;
};

const orra::bench::Bound config{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Core/ConfigBootstrap.hpp", "Config layer precedence through the typed loader" )
		.input<Layers>()
		.limit( "firstRootMaxWakeDomains", 0, 70000 )
		.limit( "secondRootMaxWakeDomains", 0, 70000 )
		.limit( "programmaticMaxWakeDomains", 0, 70000 )
		.answer( []( const Layers& in, orra::bench::Scratch& scratch ) -> core::ConfigResult<Loaded> {
			core::ConfigRegistry registry( {}, []( std::string_view bytes ) { return std::to_string( bytes.size() ); } );
			const auto root = [&]( const char* name, uint32_t value, bool misspelt ) {
				const std::filesystem::path file = scratch.folder() / name / "Core" / "event_bus_config.json";
				std::filesystem::create_directories( file.parent_path() );
				std::filesystem::remove( file );
				if ( value )
					std::ofstream( file ) << "{ \"" << ( misspelt ? "max_wake_domain" : "max_wake_domains" ) << "\": " << value << " }";
				registry.addOverrideSearchRoot( scratch.folder() / name );
			};
			root( "first_root", in.firstRootMaxWakeDomains, in.firstRootMisspelt );
			root( "second_root", in.secondRootMaxWakeDomains, false );
			if ( in.programmaticMaxWakeDomains )
				core::setEngineOverrideJsonFor<events::EventBusConfig>(
					registry, "{ \"max_wake_domains\": " + std::to_string( in.programmaticMaxWakeDomains ) + " }" );

			auto loaded = core::loadConfig<events::EventBusConfig>( registry );
			if ( !loaded ) {
				// The loader's own words, with the file named as the inputs are and not by where the run's folder is.
				core::ConfigError refused = std::move( loaded ).error();
				if ( !refused.filePath.empty() )
					refused.filePath = shortened( refused.filePath );
				return core::configErr<Loaded>( std::move( refused ) );
			}
			Loaded out{ loaded.value(), std::string( core::configModulePath<events::EventBusConfig>() ), {} };
			for ( const core::ConfigSources& each : registry.sourceSnapshot() )
				for ( const core::ConfigInput& input : each.inputs )
					out.inputs.push_back( { shortened( input.file ), input.fingerprint } );
			return core::configOk<Loaded>( std::move( out ) );
		} )
		.sweep( "programmaticMaxWakeDomains", 0, 128 );

	bind.at( "OrraMetal/Engine/Core/Diagnostics/ConfigProvenanceAndWiringAuditor.hpp", "Six-layer config provenance and unread keys",
			 "Provenance" )
		.config<diagnostics::ConfigProvenanceAndWiringAuditorConfig>()
		.input<Cascade>()
		.limit( "layersSet", 0, 6 )
		.limit( "environmentRevision", 1, 1000 )
		.answer( []( const Cascade& in, const diagnostics::ConfigProvenanceAndWiringAuditorConfig& config ) {
			using Layer = diagnostics::ConfigProvenanceLayer;
			diagnostics::ConfigProvenanceTracker tracker( config );
			const auto set = [&]( Layer layer, const char* source, uint32_t line, const char* value, uint64_t revision ) {
				if ( uint32_t( diagnostics::configProvenanceLayerRank( layer ) ) < in.layersSet )
					tracker.recordOverride( "Render/Shadows", "cascade_count", layer, source, line, value, revision );
			};
			set( Layer::RegisteredSearchRoot, "roots/studio/shadows.json", 5, "4", 3 );
			set( Layer::Environment, "ENV:ORRA_CONFIG_OVERRIDES/shadows.json", 7, "3", in.environmentRevision );
			set( Layer::EngineBase, "Engine/Config/Render/shadows_config.json", 3, "2", 50 );
			set( Layer::PresetStack, "Presets/Cinema/shadows_config.json", 3, "3", 60 );
			set( Layer::GameSparseOverride, "project_sparse/shadows_config.json", 2, "5", 1 );
			set( Layer::ProgrammaticRuntimeOverride, "<runtime:api>", 1, "6", 1 );
			// A second module from a file, with a key that nothing reads.
			(void)tracker.recordLayerJson( "Render/HiZ", R"({ "schema_version": 1, "active_tile_size": 16, "pyramid_levels": 7 })",
										   Layer::EngineBase, "Engine/Config/Render/hiz_config.json", 10 );
			tracker.markKeyConsumed( "Render/HiZ", "active_tile_size" );
			if ( in.consumed )
				tracker.markKeyConsumed( "Render/Shadows", "cascade_count" );

			const diagnostics::KeyProvenanceExplanation said = tracker.explainKey( "Render/Shadows", "cascade_count" );
			Explained out;
			out.found = said.found;
			if ( said.found )
				out.winner = entryOf( said.winner );
			out.readCount = said.readCount;
			out.unread = said.unread;
			out.humanSummary = said.humanSummary;
			for ( const auto& each : said.overrideChain )
				out.overrideChain.push_back( entryOf( each ) );
			for ( const auto& each : said.overriddenEntries )
				out.overriddenEntries.push_back( entryOf( each ) );
			const diagnostics::ProvenanceStatsPod stats = tracker.stats();
			out.trackedKeyCount = stats.trackedKeyCount;
			out.totalOverrideRecords = stats.totalOverrideRecords;
			out.consumedKeyCount = stats.consumedKeyCount;
			out.unreadKeyCount = stats.unreadKeyCount;
			out.droppedKeyCount = stats.droppedKeyCount;
			out.latestRevision = stats.latestRevision;
			for ( const diagnostics::UnreadConfigKeyRecord& each : tracker.findUnreadKeys() )
				out.unreadKeys.push_back( { each.fullKeyPath, each.winner.rawValue } );
			return out;
		} )
		.sweep( "layersSet", 0, 6 );

	bind.at( "OrraMetal/Engine/Core/Diagnostics/ConfigProvenanceAndWiringAuditor.hpp", "Wiring audit of six silent-disconnect defects",
			 "Wiring" )
		.config<diagnostics::ConfigProvenanceAndWiringAuditorConfig>()
		.input<Wiring>()
		.limit( "dampingGain", 0., 4. )
		.answer( []( const Wiring& in, const diagnostics::ConfigProvenanceAndWiringAuditorConfig& config ) {
			using Kind = diagnostics::WiringNodeKind;
			using Edge = diagnostics::WiringEdgeDesc;
			using Layer = diagnostics::ConfigProvenanceLayer;
			diagnostics::LiveWiringAuditor wiring( config );
			diagnostics::ConfigProvenanceTracker provenance( config );

			// A producer that nobody listens to.
			wiring.registerNode( "sim.orphan_pub", "OrphanPublisher", Kind::Subsystem );
			wiring.registerNode( "topic.orphan", "OrphanTopic", Kind::EventBusTopic );
			wiring.registerEdge( Edge{ "sim.orphan_pub", "topic.orphan", "unused_signal", "Pa", "", 0, 1., 60., true, false } );
			if ( in.orphanTopicHasConsumer ) {
				wiring.registerNode( "render.orphan_reader", "OrphanReader", Kind::RenderStage );
				wiring.registerEdge( Edge{ "topic.orphan", "render.orphan_reader", "unused_signal", "Pa", "Pa", 0, 1., 60., true, false } );
			}
			// A consumer of a port that nobody writes.
			wiring.registerNode( "pfb.starved", "StarvedThermalPort", Kind::PhysicalFieldBusPort );
			wiring.registerNode( "render.starved_reader", "StarvedShader", Kind::RenderStage );
			wiring.registerEdge( Edge{ "pfb.starved", "render.starved_reader", "thermal_k", "K", "K", 0, 1., 60., true, false } );
			if ( in.starvedPortHasProducer ) {
				wiring.registerNode( "sim.thermal", "ThermalSolver", Kind::Subsystem );
				wiring.registerEdge( Edge{ "sim.thermal", "pfb.starved", "thermal_k", "K", "", 0, 1., 60., true, false } );
			}
			// Two writers of one channel at one priority.
			wiring.registerNode( "sim.writer_a", "CameraShakeA", Kind::Subsystem );
			wiring.registerNode( "sim.writer_b", "CameraShakeB", Kind::Subsystem );
			wiring.registerNode( "auto.cam_fov", "CameraFovChannel", Kind::AutomationChannel, true, in.writersHaveArbiter );
			wiring.registerNode( "render.camera", "CameraStage", Kind::RenderStage );
			wiring.registerEdge( Edge{ "sim.writer_a", "auto.cam_fov", "cam_fov", "rad", "", 5, 1., 60., true, false } );
			wiring.registerEdge( Edge{ "sim.writer_b", "auto.cam_fov", "cam_fov", "rad", "", 5, 1., 60., true, false } );
			wiring.registerEdge( Edge{ "auto.cam_fov", "render.camera", "cam_fov", "rad", "rad", 0, 1., 60., true, false } );
			// Centimetres handed to somebody who expects metres.
			wiring.registerNode( "sim.height_cm", "HeightCmProducer", Kind::Subsystem );
			wiring.registerNode( "topic.elevation", "ElevationTopic", Kind::EventBusTopic );
			wiring.registerNode( "sim.nav_m", "NavMetersConsumer", Kind::Subsystem );
			wiring.registerEdge( Edge{ "sim.height_cm", "topic.elevation", "elevation", in.heightProducedInMetres ? "m" : "cm", "", 0, 1.,
									   30., true, false } );
			wiring.registerEdge( Edge{ "topic.elevation", "sim.nav_m", "elevation", "m", "m", 0, 1., 30., true, false } );
			// A loop of three.
			wiring.registerNode( "cycle.a", "CycleNodeA", Kind::Subsystem );
			wiring.registerNode( "cycle.b", "CycleNodeB", Kind::Subsystem );
			wiring.registerNode( "cycle.c", "CycleNodeC", Kind::Subsystem );
			wiring.registerEdge( Edge{ "cycle.a", "cycle.b", "loop_ab", "m", "m", 0, in.dampingGain, 60., true, false } );
			wiring.registerEdge( Edge{ "cycle.b", "cycle.c", "loop_bc", "m", "m", 0, .9, 60., true, false } );
			wiring.registerEdge( Edge{ "cycle.c", "cycle.a", "loop_ca", "m", "m", 0, 1., 60., true, false } );
			// A config key that was loaded and never read.
			wiring.registerNode( "Render/Shadows", "ShadowsConfig", Kind::ConfigModule );
			provenance.recordOverride( "Render/Shadows", "pyramid_levels", Layer::EngineBase, "Engine/Config/Render/shadows_config.json", 9,
									   "6", 1 );
			provenance.recordOverride( "Render/Shadows", "soft_radius_m", Layer::EngineBase, "Engine/Config/Render/shadows_config.json", 10,
									   "0.02", 1 );
			provenance.markKeyConsumed( "Render/Shadows", "soft_radius_m" );
			if ( in.pyramidLevelsRead )
				provenance.markKeyConsumed( "Render/Shadows", "pyramid_levels" );
			wiring.attachProvenanceTracker( &provenance );

			const diagnostics::WiringAuditReport report = wiring.audit();
			const diagnostics::WiringAuditSummaryPod& summary = report.summary;
			Audited out{ summary.totalDefectCount,
						 summary.undampedFeedbackCycleCount,
						 summary.dampedCycleCount,
						 summary.cyclicSccCount,
						 summary.orphanedProducerCount,
						 summary.starvedConsumerCount,
						 summary.unarbitratedWriteConflictCount,
						 summary.siUnitMismatchCount,
						 summary.unreadConfigKeyCount,
						 summary.nodeCount,
						 summary.activeNodeCount,
						 summary.edgeCount,
						 summary.activeEdgeCount,
						 report.healthy(),
						 {} };
			for ( const diagnostics::WiringDefect& each : report.defects )
				out.defects.push_back( { each.kind, each.severity, each.channelName, each.measuredLoopGain, each.producerUnit, each.consumerUnit,
										 each.message, each.remediation, each.cyclePath } );
			return out;
		} )
		.sweep( "dampingGain", 0., 2.5 );
} };

} // namespace
