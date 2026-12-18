// Build: what an edit costs. Which actions a changed input reaches, which of them run again, which come out of
// the cache, and when a comparison of two builds counts as a regression.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Build/OrraDag.hpp"

using namespace engine::build;
namespace fx = engine::fx;

namespace {

// --- A content pipeline, built again after every edit ---------------------------------------------------------
// The in-process nodes of the engine's own test: a bundle cooked from one spec, four tiles baked from another, and
// all five packed into one archive. Nothing here starts a compiler or any other program, and every file is in a
// folder of the run's own. Paths are given from that folder, so that a key is the same on every run.

constexpr const char* bundleSpec = "assets/bundle_spec.json";
constexpr const char* tileSpec = "assets/tile_spec.json";
constexpr const char* bundleOut = "out/world.orck";
constexpr const char* packOut = "out/world.orrapak";
constexpr int32_t tileCount = 4;

// What the two specs say. Nothing that is cooked depends on the revision: an edit that changes no output.
struct Spec {
	uint32_t rev = 1, meshCount = 16, materialCount = 4;
	uint32_t tileLod = 0;
	int32_t tileOffsetX = 0;
};

struct Pipeline {
	OrraDagEngine dag;
	std::filesystem::path root;
};

[[nodiscard]] std::string tileOut( int32_t tile ) { return "out/tile_" + std::to_string( tile ) + ".orst"; }

// The specs as the engine's test writes its one, each with the keys its own reader asks for.
[[nodiscard]] DagResult<fx::Unit> write( const std::filesystem::path& root, const Spec& in ) {
	if ( auto put = detail::atomicWriteText( root / bundleSpec,
											 "{\"schema_version\":1,\"rev\":" + std::to_string( in.rev ) +
												 ",\"mesh_count\":" + std::to_string( in.meshCount ) +
												 ",\"material_count\":" + std::to_string( in.materialCount ) + "}" );
		 !put )
		return put;
	return detail::atomicWriteText( root / tileSpec, "{\"schema_version\":1,\"tile_lod\":" + std::to_string( in.tileLod ) +
														 ",\"tile_offset_x\":" + std::to_string( in.tileOffsetX ) + "}" );
}

[[nodiscard]] DagResult<fx::Unit> cook( const OrraDagEngine& dag, const DagExecutionContext& at ) {
	auto spec = engine::core::parseConfigFile( at.repoRoot / bundleSpec );
	if ( !spec || !spec.value().isObject() )
		return dagErr<fx::Unit>( DagStatus::ValidationFailed, bundleSpec, "failed to parse cook spec" );
	engine::core::ConfigReader read( spec.value().asObject(), bundleSpec );
	(void)read.requireSchemaVersion( 1u );
	(void)read.requireUint( "rev", 1u, 100000u );
	const uint32_t meshes = read.requireUint( "mesh_count", 1u, 1024u );
	const uint32_t materials = read.requireUint( "material_count", 1u, 256u );
	if ( auto strict = read.finishStrict(); !strict )
		return dagErr<fx::Unit>( DagStatus::ValidationFailed, bundleSpec, strict.error().format() );
	auto cooked = dag.cookAndValidateBundleInProcess( at.repoRoot / bundleOut, meshes, materials, false );
	if ( !cooked )
		return dagErr<fx::Unit>( std::move( cooked ).error() );
	return dagOk<fx::Unit>( fx::Unit{} );
}

[[nodiscard]] DagResult<fx::Unit> bake( const OrraDagEngine& dag, const DagExecutionContext& at, int32_t tile ) {
	auto spec = engine::core::parseConfigFile( at.repoRoot / tileSpec );
	if ( !spec || !spec.value().isObject() )
		return dagErr<fx::Unit>( DagStatus::ValidationFailed, tileSpec, "failed to parse tile bake spec" );
	engine::core::ConfigReader read( spec.value().asObject(), tileSpec );
	(void)read.requireSchemaVersion( 1u );
	const uint32_t lod = read.requireUint( "tile_lod", 0u, 8u );
	const int32_t offsetX = read.requireInt( "tile_offset_x", -1024, 1024 );
	if ( auto strict = read.finishStrict(); !strict )
		return dagErr<fx::Unit>( DagStatus::ValidationFailed, tileSpec, strict.error().format() );
	auto baked = dag.bakeStaticTileInProcess( tile + offsetX, 0, lod, at.repoRoot / tileOut( tile ), false );
	if ( !baked )
		return dagErr<fx::Unit>( std::move( baked ).error() );
	return dagOk<fx::Unit>( fx::Unit{} );
}

[[nodiscard]] DagResult<std::unique_ptr<Pipeline>> pipeline( const OrraDagConfig& config, const std::filesystem::path& root ) {
	using Made = DagResult<std::unique_ptr<Pipeline>>;
	auto made = std::make_unique<Pipeline>();
	made->root = root;
	std::error_code ignored;
	std::filesystem::remove_all( root, ignored );
	std::filesystem::create_directories( root / "assets", ignored );
	// The config's own places, all of which are given from the root and are therefore in this folder.
	if ( auto ready = made->dag.initialize( root, config ); !ready )
		return Made::failure( std::move( ready ).error() );
	const OrraDagEngine* dag = &made->dag;

	DagNodeSpec cooking{};
	cooking.id = "cook:world_bundle";
	cooking.kind = NodeKind::CookAsset;
	cooking.inputFiles = { bundleSpec };
	cooking.outputFiles = { bundleOut };
	cooking.toolFingerprint = "inproc-cook-spec-driven-v2";
	cooking.inProcessFn = [dag]( const DagExecutionContext& at ) { return cook( *dag, at ); };
	if ( auto added = made->dag.addNode( std::move( cooking ) ); !added )
		return Made::failure( std::move( added ).error() );

	DagNodeSpec packing{};
	packing.id = "pack:world_orrapak";
	packing.kind = NodeKind::CookAsset;
	packing.outputFiles = { packOut };
	packing.toolFingerprint = "inproc-orrapak-v1";
	std::vector<std::filesystem::path> packed;
	for ( int32_t tile = 0; tile < tileCount; ++tile ) {
		DagNodeSpec baking{};
		baking.id = "bake:tile_" + std::to_string( tile );
		baking.kind = NodeKind::BakeTile;
		baking.inputFiles = { tileSpec };
		baking.outputFiles = { tileOut( tile ) };
		baking.toolFingerprint = "inproc-tile-qbvh4-spec-v2";
		baking.inProcessFn = [dag, tile]( const DagExecutionContext& at ) { return bake( *dag, at, tile ); };
		packing.deps.push_back( baking.id );
		packed.emplace_back( tileOut( tile ) );
		if ( auto added = made->dag.addNode( std::move( baking ) ); !added )
			return Made::failure( std::move( added ).error() );
	}
	packing.deps.push_back( "cook:world_bundle" );
	packed.emplace_back( bundleOut );
	packing.inProcessFn = [dag, packed]( const DagExecutionContext& ) -> DagResult<fx::Unit> {
		auto archive = dag->packOrraPakInProcess( packOut, packed, false );
		if ( !archive )
			return dagErr<fx::Unit>( std::move( archive ).error() );
		return dagOk<fx::Unit>( fx::Unit{} );
	};
	if ( auto added = made->dag.addNode( std::move( packing ) ); !added )
		return Made::failure( std::move( added ).error() );
	return Made::success( std::move( made ) );
}

// One node of a build, without how long it took and what it printed.
struct Node {
	std::string id;
	NodeKind kind{};
	bool executed = false, cacheHit = false, earlyCutoffSkip = false, cachePublished = false, clonefileRestored = false;
	uint64_t bytesRestored = 0;
	std::string actionKey, outputContentDigest;
};

// The engine's BuildStats, without its timings.
struct Built {
	uint32_t totalNodes = 0, executedNodes = 0, casHits = 0, earlyCutoffSkips = 0, failedNodes = 0, clonefileRestores = 0;
	uint64_t bytesRestored = 0;
	bool lockAcquired = false;
	std::vector<Node> nodes;
};

[[nodiscard]] Built summary( const BuildStats& stats ) {
	Built out{ stats.totalNodes, stats.executedNodes, stats.casHits, stats.earlyCutoffSkips, stats.failedNodes,
			   stats.clonefileRestores, stats.bytesRestored, stats.lockAcquired, {} };
	for ( const DagNodeResult& each : stats.nodeResults )
		out.nodes.push_back( { each.id, each.kind, each.executed, each.cacheHit, each.earlyCutoffSkip, each.cachePublished,
							   each.clonefileRestored, each.bytesRestored, each.actionKey.shortHex( 12 ),
							   each.outputContentDigest.shortHex( 12 ) } );
	return out;
}

// --- The plan for a change ------------------------------------------------------------------------------------
// The graph of the engine's full pipeline test, as ids, kinds, edges and declared inputs. It is only planned: a
// plan runs nothing.

enum class Changed { Nothing, UnitSource, SharedPch, ShaderSource, CookSpec, FileOfNoNode };

struct Change {
	Changed changed = Changed::SharedPch;
	bool filterByChanged = true;
	uint32_t apps = 2, unitsPerApp = 2, shaders = 4, tiles = 4;
	// Two ways for a graph to be wrong.
	bool testFeedsItsOwnCompile = false, linkNeedsMissingNode = false;
};

[[nodiscard]] std::string changedFile( Changed changed ) {
	switch ( changed ) {
		case Changed::UnitSource:
			return "src/unit_0.cpp";
		case Changed::SharedPch:
			return "inc/orra_pch.hpp";
		case Changed::ShaderSource:
			return "shaders/stage_0.metal";
		case Changed::CookSpec:
			return "assets/world_cook_spec.json";
		case Changed::FileOfNoNode:
			return "docs/readme.md";
		default:
			return {};
	}
}

// What the plan says, with each list beside its length.
struct Planned {
	std::vector<std::string> affectedNodes, topoOrder, changedFiles;
	std::vector<std::vector<std::string>> executionWaves;
	Digest256 graphMerkleDigest{};
};

[[nodiscard]] DagResult<Planned> planned( const Change& in, const std::filesystem::path& root ) {
	using Answer = DagResult<Planned>;
	auto dag = std::make_unique<OrraDagEngine>();
	if ( auto ready = dag->initialize( root, OrraDagConfig{} ); !ready )
		return Answer::failure( std::move( ready ).error() );
	const auto add = [&]( std::string id, NodeKind kind, std::vector<std::string> deps, std::vector<std::filesystem::path> inputs,
						  std::string_view tool ) {
		DagNodeSpec node{};
		node.id = std::move( id );
		node.kind = kind;
		node.deps = std::move( deps );
		node.inputFiles = std::move( inputs );
		node.toolFingerprint = tool;
		return dag->addNode( std::move( node ) );
	};
	const auto compile = [&]( const std::string& name, std::vector<std::string> deps ) {
		return add( "cxx:" + name, NodeKind::CxxCompile, std::move( deps ), { "src/" + name + ".cpp", "inc/orra_pch.hpp" },
					"clang++20-O3-pch" );
	};
	for ( uint32_t app = 0; app < in.apps; ++app ) {
		const std::string name = "app_" + std::string( 1, char( 'a' + app ) );
		std::vector<std::string> objects;
		for ( uint32_t unit = 0; unit < in.unitsPerApp; ++unit ) {
			const std::string source = "unit_" + std::to_string( app * in.unitsPerApp + unit );
			if ( auto added = compile( source, {} ); !added )
				return Answer::failure( std::move( added ).error() );
			objects.push_back( "cxx:" + source );
		}
		if ( auto added = compile( name, in.testFeedsItsOwnCompile ? std::vector<std::string>{ "test:" + name }
																   : std::vector<std::string>{} );
			 !added )
			return Answer::failure( std::move( added ).error() );
		objects.push_back( "cxx:" + name );
		if ( in.linkNeedsMissingNode )
			objects.push_back( "cxx:generated_" + name );
		if ( auto added = add( "link:" + name, NodeKind::Link, std::move( objects ), {}, "clang++20-link" ); !added )
			return Answer::failure( std::move( added ).error() );
		if ( auto added = add( "test:" + name, NodeKind::Test, { "link:" + name }, {}, "bench-test-v1" ); !added )
			return Answer::failure( std::move( added ).error() );
	}
	std::vector<std::string> airs;
	for ( uint32_t shader = 0; shader < in.shaders; ++shader ) {
		airs.push_back( "shader:air_" + std::to_string( shader ) );
		if ( auto added = add( airs.back(), NodeKind::ShaderAir, {}, { "shaders/stage_" + std::to_string( shader ) + ".metal" },
							   "metal-air-v2" );
			 !added )
			return Answer::failure( std::move( added ).error() );
	}
	if ( auto added = add( "shader:metallib", NodeKind::ShaderMetallib, std::move( airs ), {}, "metallib-v2" ); !added )
		return Answer::failure( std::move( added ).error() );
	if ( auto added = add( "shader:binary_archive", NodeKind::ShaderBinaryArchive, { "shader:metallib" }, {}, "mtl-binary-archive-v2" );
		 !added )
		return Answer::failure( std::move( added ).error() );
	std::vector<std::string> packed;
	for ( uint32_t tile = 0; tile < in.tiles; ++tile ) {
		packed.push_back( "bake:tile_" + std::to_string( tile ) );
		if ( auto added = add( packed.back(), NodeKind::BakeTile, {}, { "assets/world_cook_spec.json" }, "inproc-tile-qbvh4-spec-v2" );
			 !added )
			return Answer::failure( std::move( added ).error() );
	}
	if ( auto added = add( "cook:world_bundle", NodeKind::CookAsset, {}, { "assets/world_cook_spec.json" }, "inproc-cook-spec-driven-v2" );
		 !added )
		return Answer::failure( std::move( added ).error() );
	packed.push_back( "cook:world_bundle" );
	if ( auto added = add( "pack:world_orrapak", NodeKind::CookAsset, std::move( packed ), {}, "inproc-orrapak-v1" ); !added )
		return Answer::failure( std::move( added ).error() );

	std::vector<std::string> files;
	if ( in.changed != Changed::Nothing )
		files.push_back( changedFile( in.changed ) );
	auto plan = dag->plan( files, in.filterByChanged );
	if ( !plan )
		return Answer::failure( std::move( plan ).error() );
	DagPlan from = std::move( plan ).value();
	return Answer::success( Planned{ std::move( from.affectedNodes ), std::move( from.topoOrder ), std::move( from.changedFiles ),
									 std::move( from.executionWaves ), from.graphMerkleDigest } );
}

// --- Two builds compared --------------------------------------------------------------------------------------
// The timings of the engine's own counterexample: a baseline that always takes the same, and a candidate that is
// faster but for a few slow trials. The number of trials is the config's.

struct Trials {
	double baselineMs = 100., candidateMs = 90.;
	uint32_t slowTrials = 1;
	double slowTrialMs = 300.;
	bool exactOutputMatch = true, verifyOutputEquivalence = true;
};

const orra::bench::Bound build{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Build/OrraDag.hpp", "Incremental rebuild, cache hits and early cutoff after edits" )
		.config<OrraDagConfig>()
		.input<Spec>()
		.limit( "rev", 0, 100 )
		.limit( "meshCount", 0, 256 )
		.limit( "materialCount", 0, 64 )
		.limit( "tileLod", 0, 9 )
		.limit( "tileOffsetX", -64, 64 )
		.make( []( const OrraDagConfig& config, orra::bench::Scratch& scratch ) {
			return pipeline( config, scratch.folder() / "pipeline" );
		} )
		.step( []( Pipeline& made, const Spec& in ) -> DagResult<Built> {
			if ( auto written = write( made.root, in ); !written )
				return dagErr<Built>( std::move( written ).error() );
			auto built = made.dag.execute();
			if ( !built )
				return dagErr<Built>( std::move( built ).error() );
			return dagOk<Built>( summary( built.value() ) );
		} )
		// One build a second. Every other one follows an edit, and the rest find nothing to do: more meshes, coarser
		// tiles, both taken back, another material, the tiles moved, and last a revision that changes no output.
		.over( "meshCount", { { 0., 16. }, { 2., 18. }, { 7., 16. } } )
		.over( "tileLod", { { 0., 0. }, { 4., 1. }, { 6., 0. } } )
		.over( "materialCount", { { 0., 4. }, { 8., 5. } } )
		.over( "tileOffsetX", { { 0., 0. }, { 10., 2. } } )
		.over( "rev", { { 0., 1. }, { 11., 2. } } )
		.during( 12., 1. );

	bind.at( "OrraMetal/Engine/Build/OrraDag.hpp", "Affected nodes and execution waves for a change", "Plan" )
		.input<Change>()
		.limit( "apps", 1, 8 )
		.limit( "unitsPerApp", 0, 16 )
		.limit( "shaders", 0, 32 )
		.limit( "tiles", 0, 32 )
		.answer( []( const Change& in, orra::bench::Scratch& scratch ) { return planned( in, scratch.folder() / "plan" ); } )
		.sweep( "unitsPerApp", 0, 16 );

	bind.at( "OrraMetal/Engine/Build/OrraDag.hpp", "Regression gate over paired build timings", "Regression gate" )
		.config<OrraDagConfig>()
		.input<Trials>()
		.limit( "baselineMs", 1., 1000. )
		.limit( "candidateMs", 1., 1000. )
		.limit( "slowTrials", 0, 16 )
		.limit( "slowTrialMs", 1., 2000. )
		.answer( []( const Trials& in, const OrraDagConfig& config ) {
			const std::vector<double> baseline( config.abMeasuredTrials, in.baselineMs );
			std::vector<double> candidate( config.abMeasuredTrials, in.candidateMs );
			for ( uint32_t slow = 0; slow < in.slowTrials && slow < candidate.size(); ++slow )
				candidate[candidate.size() - 1 - slow] = in.slowTrialMs;
			// What the engine's own comparison writes down of its request before it evaluates.
			AbComparisonResult out{};
			out.labelA = "baseline";
			out.labelB = "candidate";
			out.measuredTrials = config.abMeasuredTrials;
			OrraAbComparator::evaluateTimings( baseline, candidate, 0u, 0u, 0u, 0u, config.abMaxRegressionPct,
											   config.abSignificanceAlpha, in.exactOutputMatch, in.verifyOutputEquivalence, out );
			return out;
		} )
		.sweep( "candidateMs", 80., 130. );
} };

} // namespace
