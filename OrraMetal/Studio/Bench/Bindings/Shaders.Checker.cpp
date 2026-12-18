// Shaders: the gates a shader passes before it ships, by the engine's CPU references of them.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Shaders/OrraShaderChecker.hpp"

#include <string>
#include <vector>

using namespace engine::shaders;

namespace {

// --- Gate 3: is it physical --------------------------------------------------------------------------

// A CheckerMaterialParams, by what its parts are: the engine's clean material, and three ways to break it.
struct Material {
	simd_float3 baseColor{ .52f, .46f, .40f };
	float metallic = .05f, roughness = .35f, ior = 1.5f, wetness01 = 0.f, ageYears = 0.f;
	float sheenWeight = .15f, sheenRoughness = .45f, coatWeight = .10f, coatRoughness = .12f;
	float energyScale = 1.f, asymmetryBias = 0.f;
	bool forceDivZeroNan = false, forceNegativeRadiance = false, forcePositiveInf = false;
};

// A Gate3PhysicsFuzzReport without how long it took. The CPU reference runs no white furnace: it tests no cell and
// gives the material's own energy scale back as the albedo, so of the furnace only that much is shown.
struct Fuzzed {
	bool passed = false, helmholtzPassed = false, cornerFuzzPassed = false, whiteFurnacePassed = false;
	float helmholtzMaxAbsError = 0.f;
	uint32_t helmholtzPairsTested = 0, helmholtzViolationCount = 0;
	CornerFuzzTrapCounters cornerCounters{};
	std::string worstCornerDescription;
	float whiteFurnaceMaxAlbedo = 0.f;
	uint32_t whiteFurnaceCellsTested = 0;
};

// --- Gate 1: is there a script node in it -------------------------------------------------------------

// The node types that Blender and Maya give a script node, and one that is none.
enum class Node { ShaderNodeBsdfPrincipled, ShaderNodeScript, oslShader, aiOslShader };

// One node at the bottom of so many groups inside one another, as a tree of nodes or as the JSON a DCC exports.
struct Nest {
	Node node = Node::ShaderNodeScript;
	uint32_t groupDepth = 3;
	bool serializedJson = false;
};
struct Scanned {
	uint32_t nodesVisited = 0, maxNestingDepthSeen = 0;
	std::vector<OslViolationFinding> oslViolations;
};

[[nodiscard]] const char* typeOf( Node node ) {
	return node == Node::ShaderNodeScript ? "ShaderNodeScript"
		   : node == Node::oslShader	  ? "oslShader"
		   : node == Node::aiOslShader	  ? "aiOslShader"
										  : "ShaderNodeBsdfPrincipled";
}

[[nodiscard]] ShaderGraphDocument documentOf( const Nest& in ) {
	const bool maya = in.node == Node::oslShader || in.node == Node::aiOslShader;
	ShaderGraphDocument out;
	out.graphName = "LayeredMaterial";
	out.dccOrigin = maya ? "maya" : "blender";
	out.sourceFile = maya ? "Materials/Layered.ma.json" : "Materials/Layered.blend.json";
	if ( in.serializedJson ) {
		std::string json = std::string( "{ \"name\": \"Leaf\", \"" ) + ( maya ? "node_type" : "bl_idname" ) + "\": \"" +
						   typeOf( in.node ) + "\" }";
		for ( uint32_t i = in.groupDepth; i > 0; --i )
			json = "{ \"name\": \"Group" + std::to_string( i ) + "\", \"children\": [ " + json + " ] }";
		out.rawSerializedJson = std::move( json );
		return out;
	}
	ShaderGraphNode node;
	node.nodeId = "Leaf";
	node.nodeType = typeOf( in.node );
	node.sourceLine = 10u + in.groupDepth;
	for ( uint32_t i = in.groupDepth; i > 0; --i ) {
		ShaderGraphNode group;
		group.nodeId = "Group" + std::to_string( i );
		group.nodeType = maya ? "compound" : "ShaderNodeGroup";
		group.sourceLine = 10u + i - 1u;
		group.nestedChildren.push_back( std::move( node ) );
		node = std::move( group );
	}
	out.rootNodes.push_back( std::move( node ) );
	return out;
}

// --- Gate 5: does it fit a tile ----------------------------------------------------------------------

// A Gate5TbdrBudgetReport without how long it took, and with its grade as a letter.
struct Budget {
	bool passed = false;
	std::string rooflineGrade;
	int32_t rooflineGradeRank = 0;
	float arithmeticIntensityOpsPerByte = 0.f, estimatedOccupancyRatio = 0.f;
	std::vector<std::string> violations;
};

// --- Gate 7: is everything it reads bound ---------------------------------------------------------------

// So many buffers and one texture that a shader declares. Each of the five numbers picks one of them, from 0, to
// go wrong in one way; -1 picks none.
struct Tables {
	uint32_t bufferCount = 5;
	int32_t omittedAtCompile = -1, unusedInShader = -1, strideMismatch = -1, unboundAtDispatch = 2, overriddenDownstream = -1;
};
struct Provenance {
	bool passed = false;
	uint32_t totalExpectedBindings = 0, verifiedBoundCount = 0;
	bool omissionCanaryExecuted = false, omissionCanaryCaughtOmission = false;
	std::string omissionCanaryTargetBinding;
	std::vector<BindingProvenanceDefect> defects;
};

const orra::bench::Bound checker{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/Shaders/OrraShaderChecker.hpp";
	bind.at( header, "Helmholtz reciprocity and corner fuzz of a material" )
		.config<OrraShaderCheckerConfig>()
		.input<Material>()
		.limit( "baseColor", 0., 1. )
		.limit( "metallic", 0., 1. )
		.limit( "roughness", 0., 1. )
		.limit( "ior", 1., 3. )
		.limit( "ageYears", 0., 500. )
		.limit( "energyScale", 0., 4. )
		.limit( "asymmetryBias", 0., 1. )
		.answer( []( const Material& in, const OrraShaderCheckerConfig& config ) {
			CheckerMaterialParams material = checker_detail::makeDefaultCleanMaterial();
			material.baseColorMetallic = simd_make_float4( in.baseColor, in.metallic );
			material.roughnessIorWetnessAge = { in.roughness, in.ior, in.wetness01, in.ageYears };
			material.sheenCoatParams = { in.sheenWeight, in.sheenRoughness, in.coatWeight, in.coatRoughness };
			material.energyScale = in.energyScale;
			material.asymmetryBias = in.asymmetryBias;
			material.faultInjectionMask = ( in.forceDivZeroNan ? uint32_t( CheckerFaultBit::ForceDivZeroNan ) : 0u ) |
										  ( in.forceNegativeRadiance ? uint32_t( CheckerFaultBit::ForceNegativeRadiance ) : 0u ) |
										  ( in.forcePositiveInf ? uint32_t( CheckerFaultBit::ForcePositiveInf ) : 0u );
			const Gate3PhysicsFuzzReport told = OrraShaderChecker( config ).runGate3CpuReference( material );
			return Fuzzed{ told.passed, told.helmholtzPassed, told.cornerFuzzPassed, told.whiteFurnacePassed,
						   told.helmholtzMaxAbsError, told.helmholtzPairsTested, told.helmholtzViolationCount,
						   told.cornerCounters, told.worstCornerDescription, told.whiteFurnaceMaxAlbedo,
						   told.whiteFurnaceCellsTested };
		} )
		.sweep( "asymmetryBias", 0., .01 );

	bind.at( header, "Script node ban through nested groups and exported JSON", "Script nodes" )
		.also( "OrraMetal/Engine/Build/FeatureShaderGraph.hpp" )
		.config<OrraShaderCheckerConfig>()
		.input<Nest>()
		.limit( "groupDepth", 0, 96 )
		.answer( []( const Nest& in, const OrraShaderCheckerConfig& config ) {
			const ShaderGraphDocument document = documentOf( in );
			// No feature is selected: this is the scan of the graph alone.
			const engine::build::FeatureCartridgeRegistry registry;
			const Gate1PreFlightReport told =
				OrraShaderChecker( config ).runGate1PreFlight( registry, {}, {}, std::span( &document, 1 ) );
			return Scanned{ told.nodesVisited, told.maxNestingDepthSeen, told.oslViolations };
		} )
		.sweep( "groupDepth", 0, 80 );

	bind.at( header, "Tile memory, texture fetch and occupancy budget grade", "Tile budget" )
		.config<OrraShaderCheckerConfig>()
		.input<TbdrBudgetInput>()
		.limit( "threadExecutionWidth", 0, 64 )
		.limit( "maxTotalThreadsPerThreadgroup", 0, 1024 )
		.limit( "staticThreadgroupMemoryBytes", 0, 65536 )
		.limit( "imageblockMemoryBytes", 0, 131072 )
		.limit( "textureFetchCount", 0, 64 )
		.limit( "bufferBindingCount", 0, 31 )
		.limit( "estimatedAluOpsPerPixel", 0, 4096 )
		.limit( "estimatedBytesPerPixel", 0, 4096 )
		.answer( []( const TbdrBudgetInput& in, const OrraShaderCheckerConfig& config ) {
			const Gate5TbdrBudgetReport told = OrraShaderChecker( config ).runGate5StaticBudget( in );
			return Budget{ told.passed, std::string( 1, told.metrics.rooflineGrade ),
						   int32_t( checker_detail::rooflineGradeRank( told.metrics.rooflineGrade ) ),
						   told.metrics.arithmeticIntensityOpsPerByte, told.metrics.estimatedOccupancyRatio, told.violations };
		} )
		.sweep( "imageblockMemoryBytes", 4096, 65536 );

	bind.at( header, "Binding provenance from manifest to reflection to dispatch", "Bindings" )
		.config<OrraShaderCheckerConfig>()
		.input<Tables>()
		.limit( "bufferCount", 1, 30 )
		.limit( "omittedAtCompile", -1, 30 )
		.limit( "unusedInShader", -1, 30 )
		.limit( "strideMismatch", -1, 30 )
		.limit( "unboundAtDispatch", -1, 30 )
		.limit( "overriddenDownstream", -1, 30 )
		.answer( []( const Tables& in, const OrraShaderCheckerConfig& config ) {
			std::vector<ShaderBindingRecord> expected, reflected, live;
			for ( uint32_t i = 0; i <= in.bufferCount; ++i ) {
				ShaderBindingRecord each;
				const bool texture = i == in.bufferCount;
				each.name = texture ? "albedoAtlas" : "buffer" + std::to_string( i );
				each.stageName = "compute_shade";
				each.slotIndex = texture ? 0u : i;
				each.kind = texture ? ShaderBindingKind::Texture : ShaderBindingKind::Buffer;
				each.expectedStrideBytes = texture ? 0u : 64u;
				expected.push_back( each );
				const int32_t at = int32_t( i );
				if ( at != in.omittedAtCompile ) {
					ShaderBindingRecord compiled = each;
					compiled.activeInShader = at != in.unusedInShader;
					if ( at == in.strideMismatch )
						compiled.expectedStrideBytes = 48u;
					reflected.push_back( compiled );
				}
				if ( at != in.unboundAtDispatch ) {
					ShaderBindingRecord bound = each;
					bound.overwrittenDownstream = at == in.overriddenDownstream;
					live.push_back( bound );
				}
			}
			const Gate7BindingProvenanceReport told =
				OrraShaderChecker( config ).runGate7BindingProvenance( expected, reflected, live );
			return Provenance{ told.passed, told.totalExpectedBindings, told.verifiedBoundCount, told.omissionCanaryExecuted,
							   told.omissionCanaryCaughtOmission, told.omissionCanaryTargetBinding, told.defects };
		} )
		.sweep( "unboundAtDispatch", -1, 8 );
} };

} // namespace
