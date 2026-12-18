// Build: which shader source reaches the compiler. The cartridges a selection pulls in and in what order, the
// modules and buffer slots of a project's recipe, and the files that recipe is kept as. Nothing here compiles.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Build/ShaderPipeline.hpp"

#include <fstream>

using namespace engine::build;
namespace fx = engine::fx;

namespace {

// --- Feature cartridges ---------------------------------------------------------------------------------------
// The six cartridges of the engine's own test, word for word, and the faults that test plants in them.

struct Fixtures {
	FeatureCartridgeRegistry registry;
	FeatureValidationEnvironment env;
};

void add( FeatureCartridgeRegistry& registry, FeatureCartridgeSpec spec ) {
	if ( auto added = registry.registerCartridge( std::move( spec ) ); !added )
		throw std::invalid_argument( added.error().rawMessage );
}

constexpr const char* brdfHelpers = "float evalSheenVisibility(float roughness, float ndotv, float ndotl) {\n"
									"    float r = clamp(roughness, 0.045f, 1.0f);\n"
									"    float denom = 4.0f * (ndotl + ndotv - ndotl * ndotv) + 0.05f * r;\n"
									"    return 1.0f / max(denom, 1e-4f);\n"
									"}\n"
									"float evalClothSheenBrdf(float roughness, float ndotv, float ndotl, float f0) {\n"
									"    float vis = evalSheenVisibility(roughness, ndotv, ndotl);\n"
									"    float fr = schlickFresnel(f0, ndotv);\n"
									"    float comp = fresnelEnergyComp(f0, roughness);\n"
									"    return vis * fr * comp;\n"
									"}";

[[nodiscard]] Fixtures fixtures() {
	Fixtures pack;

	FeatureCartridgeSpec fresnel{};
	fresnel.featureId = "shared_fresnel_helpers";
	fresnel.displayName = "Shared Fresnel Helpers";
	fresnel.sourceFile = "Engine/Shaders/SharedFresnelHelpers.metal";
	fresnel.sourceLine = 12u;
	fresnel.category = "brdf_math";
	fresnel.exportedSymbols = { "schlickFresnel", "fresnelEnergyComp" };
	fresnel.renderStageName = "compute_shade";
	fresnel.requiredFrameworks = { "Metal" };
	fresnel.exportAsDynamicLibrary = true;
	fresnel.dynamicLibraryDecls = "extern float schlickFresnel(float f0, float cosTheta);\n"
								  "extern float fresnelEnergyComp(float f0, float roughness);\n";
	fresnel.shaderSource = "float schlickFresnel(float f0, float cosTheta) {\n"
						   "    float m = clamp(1.0f - cosTheta, 0.0f, 1.0f);\n"
						   "    float m2 = m * m;\n"
						   "    return f0 + (1.0f - f0) * (m2 * m2 * m);\n"
						   "}\n"
						   "float fresnelEnergyComp(float f0, float roughness) {\n"
						   "    float r = clamp(roughness, 0.04f, 1.0f);\n"
						   "    return 1.0f + f0 * (1.0f - r) * 0.125f;\n"
						   "}";
	add( pack.registry, std::move( fresnel ) );

	FeatureCartridgeSpec brdf{};
	brdf.featureId = "shared_brdf_math";
	brdf.displayName = "Shared BRDF Math";
	brdf.sourceFile = "Engine/Shaders/SharedBrdfMath.metal";
	brdf.sourceLine = 10u;
	brdf.category = "brdf_math";
	brdf.dependsOnFeatures = { "shared_fresnel_helpers" };
	brdf.exportedSymbols = { "evalCharlieDistribution", "evalSheenVisibility", "evalClothSheenBrdf" };
	brdf.requiredSymbols = { "schlickFresnel", "fresnelEnergyComp" };
	brdf.renderStageName = "compute_shade";
	brdf.requiredFrameworks = { "Metal" };
	brdf.exportAsDynamicLibrary = true;
	brdf.dynamicLibraryDecls = "extern float evalCharlieDistribution(float roughness, float ndoth);\n"
							   "extern float evalSheenVisibility(float roughness, float ndotv, float ndotl);\n"
							   "extern float evalClothSheenBrdf(float roughness, float ndotv, float ndotl, float f0);\n";
	brdf.shaderSource = std::string( "float evalCharlieDistribution(float roughness, float ndoth) {\n"
									 "    float r = max(roughness, 0.045f);\n"
									 "    float invR = 1.0f / r;\n"
									 "    float cos2h = ndoth * ndoth;\n"
									 "    float sin2h = max(1.0f - cos2h, 0.0078125f);\n"
									 "    return (2.0f + invR) * pow(sin2h, invR * 0.5f) / 6.2831853f;\n"
									 "}\n" ) +
						brdfHelpers;
	add( pack.registry, std::move( brdf ) );

	FeatureCartridgeSpec cloth{};
	cloth.featureId = "cloth_sheen";
	cloth.displayName = "Cloth Charlie Sheen";
	cloth.sourceFile = "Engine/Shaders/ClothSheen.metal";
	cloth.sourceLine = 20u;
	cloth.category = "material_lobe";
	cloth.dependsOnFeatures = { "shared_brdf_math" };
	cloth.exportedSymbols = { "SheenSurfaceInput", "SheenSurfaceOutput", "shadeClothFeatureBundle" };
	cloth.requiredSymbols = { "evalCharlieDistribution", "evalClothSheenBrdf", "schlickFresnel" };
	cloth.functionConstants = { FeatureFunctionConstantSpec::makeBool( "kEnableClothSheen", 0u, true ),
								FeatureFunctionConstantSpec::makeFloat32( "kSheenIntensityScale", 1u, 1.0f ) };
	cloth.configModulePath = "Materials/ClothSheen";
	cloth.requiredConfigKeys = { "sheen_roughness", "sheen_tint" };
	cloth.bufferBindings = {
		FeatureBindingSpec{ 0u, "surfaceInputs", BindingAccessMode::ReadOnly, 32u, "compute_shade", "SheenSurfaceInput" },
		FeatureBindingSpec{ 1u, "surfaceOutputs", BindingAccessMode::WriteOnly, 16u, "compute_shade", "SheenSurfaceOutput" },
	};
	cloth.renderStageName = "compute_shade";
	cloth.physicalFieldBusPorts = { "fabric_microfiber_field" };
	cloth.requiredFrameworks = { "Metal", "Foundation" };
	cloth.podAbiStructName = "SheenSurfaceInput";
	cloth.podAbiSizeBytes = 32u;
	cloth.exportAsDynamicLibrary = false;
	cloth.shaderSource =
		"struct SheenSurfaceInput {\n"
		"    float roughness;\n"
		"    float ndoth;\n"
		"    float ndotv;\n"
		"    float ndotl;\n"
		"    float baseAlbedoR;\n"
		"    float baseAlbedoG;\n"
		"    float baseAlbedoB;\n"
		"    float f0;\n"
		"};\n"
		"struct SheenSurfaceOutput {\n"
		"    float r;\n"
		"    float g;\n"
		"    float b;\n"
		"    float sheenTerm;\n"
		"};\n"
		"kernel void shadeClothFeatureBundle(\n"
		"    device const SheenSurfaceInput* inputs [[buffer(0)]],\n"
		"    device SheenSurfaceOutput* outputs [[buffer(1)]],\n"
		"    uint gid [[thread_position_in_grid]]) {\n"
		"    SheenSurfaceInput s = inputs[gid];\n"
		"    float sheen = 0.0f;\n"
		"    if (kEnableClothSheen) {\n"
		"        float primaryD = evalCharlieDistribution(s.roughness, s.ndoth);\n"
		"        float grazingD = evalCharlieDistribution(clamp(s.roughness * 0.75f, 0.05f, 1.0f), s.ndoth);\n"
		"        float brdfBase = evalClothSheenBrdf(s.roughness, s.ndotv, s.ndotl, s.f0);\n"
		"        float fres = schlickFresnel(s.f0, s.ndotv);\n"
		"        sheen = (0.5f * (primaryD + grazingD) * brdfBase + 0.05f * fres) * kSheenIntensityScale;\n"
		"    }\n"
		"    SheenSurfaceOutput outVal;\n"
		"    outVal.r = s.baseAlbedoR + sheen;\n"
		"    outVal.g = s.baseAlbedoG + sheen * 0.9f;\n"
		"    outVal.b = s.baseAlbedoB + sheen * 0.8f;\n"
		"    outVal.sheenTerm = sheen;\n"
		"    outputs[gid] = outVal;\n"
		"}";
	add( pack.registry, std::move( cloth ) );

	FeatureCartridgeSpec skin{};
	skin.featureId = "subsurface_skin";
	skin.displayName = "Subsurface Skin Diffusion";
	skin.sourceFile = "Engine/Shaders/SubsurfaceSkin.metal";
	skin.sourceLine = 5u;
	skin.category = "material_lobe";
	skin.dependsOnFeatures = { "shared_fresnel_helpers" };
	skin.exportedSymbols = { "evalSubsurfaceProfile" };
	skin.requiredSymbols = { "schlickFresnel" };
	skin.renderStageName = "compute_skin";
	skin.requiredFrameworks = { "Metal" };
	skin.shaderSource = "float evalSubsurfaceProfile(float radius, float ndotl) {\n"
						"    return exp(-max(radius, 0.01f)) * max(ndotl, 0.0f) * (1.0f - schlickFresnel(0.028f, ndotl));\n"
						"}";
	add( pack.registry, std::move( skin ) );

	FeatureCartridgeSpec glare{};
	glare.featureId = "anamorphic_glare";
	glare.displayName = "Anamorphic Streak Glare";
	glare.sourceFile = "Engine/Shaders/AnamorphicGlare.metal";
	glare.sourceLine = 8u;
	glare.category = "post_process";
	glare.exportedSymbols = { "evalAnamorphicStreak" };
	glare.renderStageName = "compute_post";
	glare.requiredFrameworks = { "Metal", "MetalFX" };
	glare.shaderSource = "float evalAnamorphicStreak(float luma, float dist) {\n"
						 "    return max(luma - 1.0f, 0.0f) * exp(-abs(dist) * 2.5f);\n"
						 "}";
	add( pack.registry, std::move( glare ) );

	FeatureCartridgeSpec snow{};
	snow.featureId = "snow_deform";
	snow.displayName = "Snow Compression Field";
	snow.sourceFile = "Engine/Shaders/SnowDeform.metal";
	snow.sourceLine = 15u;
	snow.category = "terrain_deform";
	snow.exportedSymbols = { "evalSnowIndentDepth" };
	snow.renderStageName = "compute_terrain";
	snow.physicalFieldBusPorts = { "snow_height_field" };
	snow.requiredFrameworks = { "Metal", "compression" };
	snow.shaderSource = "float evalSnowIndentDepth(float loadPa, float densityKgM3) {\n"
						"    return clamp(loadPa / max(densityKgM3 * 9.80665f, 1.0f), 0.0f, 0.5f);\n"
						"}";
	add( pack.registry, std::move( snow ) );

	pack.env.inlineConfigJsonByModule["Materials/ClothSheen"] = R"({
		"schema_version": 1,
		"sheen_roughness": 0.35,
		"sheen_tint": [0.95, 0.92, 0.88]
	})";
	pack.env.hostAbiStructSizes["SheenSurfaceInput"] = 32u;
	pack.env.hostAbiStructSizes["SheenSurfaceOutput"] = 16u;
	pack.env.availableFrameworks = { "Metal", "Foundation", "Accelerate" };
	pack.env.compilerFlags = { "-std=metal3.1", "-fmetal-math-mode=safe" };
	pack.env.enforceConfigKeys = true;
	pack.env.enforceAbiStrides = true;
	pack.env.enforceFrameworks = true;
	return pack;
}

// The faults of the engine's test, one at a time.
enum class Canary {
	None,
	DeletedHelperBody,
	MissingDependency,
	CircularDependency,
	DuplicateExportedSymbol,
	SlotCollisions,
	ConfigAbiAndFramework,
};

// Which features are asked for. Glare needs MetalFX and snow needs compression, which the test's host does not link
// beside Metal, Foundation and Accelerate; a host that links them can have those features.
struct Features {
	bool clothSheen = true, subsurfaceSkin = false, anamorphicGlare = false, snowDeform = false;
	Canary canary = Canary::None;
	// The default of a function constant of the sheen, which is part of the bundle's key.
	float sheenIntensityScale = 1.f;
	bool hostLinksMetalFx = false, hostLinksCompression = false;
};

struct Constant {
	std::string featureId, name;
	uint32_t index = 0;
	FunctionConstantType type{};
};

// What the resolver put together, without how long it took.
struct Linked {
	std::vector<std::string> resolvedTopoOrder, requiredFrameworks, physicalFieldBusPorts;
	std::vector<std::pair<std::string, std::string>> requiredConfigKeys;
	std::vector<Constant> activeFunctionConstants;
	std::vector<ResolvedBindingEntry> bindingManifest;
	std::vector<SourceMapEntry> sourceMap;
	Digest256 bundleActionKey{};
	std::string composedMetalSource;
};

[[nodiscard]] fx::Result<Linked, std::string> linked( const Features& in, const FeatureShaderGraphConfig& config ) {
	using Answer = fx::Result<Linked, std::string>;
	Fixtures fixture = fixtures();
	std::vector<std::string> selected;
	if ( in.clothSheen )
		selected.push_back( "cloth_sheen" );
	if ( in.subsurfaceSkin )
		selected.push_back( "subsurface_skin" );
	if ( in.anamorphicGlare )
		selected.push_back( "anamorphic_glare" );
	if ( in.snowDeform )
		selected.push_back( "snow_deform" );
	if ( in.hostLinksMetalFx )
		fixture.env.availableFrameworks.insert( "MetalFX" );
	if ( in.hostLinksCompression )
		fixture.env.availableFrameworks.insert( "compression" );

	FeatureCartridgeSpec cloth = *fixture.registry.find( "cloth_sheen" );
	cloth.functionConstants[1] = FeatureFunctionConstantSpec::makeFloat32( "kSheenIntensityScale", 1u, in.sheenIntensityScale );
	const auto also = [&]( const char* feature ) {
		if ( std::find( selected.begin(), selected.end(), feature ) == selected.end() )
			selected.emplace_back( feature );
	};
	switch ( in.canary ) {
		case Canary::None:
			break;
		case Canary::DeletedHelperBody: {
			// The body of evalCharlieDistribution is gone, and the cartridge still says it exports it.
			FeatureCartridgeSpec broken = *fixture.registry.find( "shared_brdf_math" );
			broken.shaderSource = brdfHelpers;
			fixture.registry.replaceCartridge( std::move( broken ) );
			break;
		}
		case Canary::MissingDependency: {
			FeatureCartridgeSpec broken{};
			broken.featureId = "caustics_pass";
			broken.sourceFile = "Engine/Shaders/CausticsPass.metal";
			broken.sourceLine = 33u;
			broken.dependsOnFeatures = { "nonexistent_caustics_math" };
			broken.exportedSymbols = { "evalCaustics" };
			broken.shaderSource = "float evalCaustics(float x) { return x; }";
			add( fixture.registry, std::move( broken ) );
			also( "caustics_pass" );
			break;
		}
		case Canary::CircularDependency: {
			const auto node = [&]( const std::string& id, const std::string& needs, uint32_t line ) {
				FeatureCartridgeSpec spec{};
				spec.featureId = id;
				spec.sourceFile = "Engine/Shaders/" + id + ".metal";
				spec.sourceLine = line;
				spec.dependsOnFeatures = { needs };
				spec.exportedSymbols = { "fn_" + id };
				spec.shaderSource = "float fn_" + id + "(float v) { return v; }";
				add( fixture.registry, std::move( spec ) );
			};
			node( "cycle_alpha", "cycle_beta", 11u );
			node( "cycle_beta", "cycle_gamma", 22u );
			node( "cycle_gamma", "cycle_alpha", 33u );
			also( "cycle_alpha" );
			break;
		}
		case Canary::DuplicateExportedSymbol: {
			FeatureCartridgeSpec clone{};
			clone.featureId = "legacy_fresnel_clone";
			clone.sourceFile = "Engine/Shaders/LegacyFresnelClone.metal";
			clone.sourceLine = 44u;
			clone.exportedSymbols = { "schlickFresnel" };
			clone.shaderSource = "float schlickFresnel(float f0, float c) { return f0 + (1.0f - f0) * (1.0f - c); }";
			add( fixture.registry, std::move( clone ) );
			also( "cloth_sheen" );
			also( "legacy_fresnel_clone" );
			break;
		}
		case Canary::SlotCollisions: {
			cloth.textureBindings.push_back( FeatureBindingSpec{ 2u, "sheenLutTex", BindingAccessMode::Sample, 0u, "compute_shade", "" } );
			FeatureCartridgeSpec collider{};
			collider.featureId = "slot_collider_pass";
			collider.sourceFile = "Engine/Shaders/SlotCollider.metal";
			collider.sourceLine = 55u;
			collider.renderStageName = "compute_shade";
			collider.exportedSymbols = { "evalColliderPass" };
			collider.shaderSource = "float evalColliderPass(float x) { return x * 0.5f; }";
			collider.bufferBindings = { FeatureBindingSpec{ 0u, "collidingUniforms", BindingAccessMode::ReadOnly, 16u, "compute_shade", "" } };
			collider.textureBindings = { FeatureBindingSpec{ 2u, "collidingNoiseTex", BindingAccessMode::Sample, 0u, "compute_shade", "" } };
			collider.functionConstants = { FeatureFunctionConstantSpec::makeBool( "kEnableCollider", 0u, false ) };
			add( fixture.registry, std::move( collider ) );
			also( "cloth_sheen" );
			also( "slot_collider_pass" );
			break;
		}
		case Canary::ConfigAbiAndFramework:
			// No sheen_tint, a host struct of 24 bytes against the shader's 32, and a feature that needs MetalFX.
			fixture.env.inlineConfigJsonByModule["Materials/ClothSheen"] = R"({
				"schema_version": 1,
				"sheen_roughness": 0.35
			})";
			fixture.env.hostAbiStructSizes["SheenSurfaceInput"] = 24u;
			also( "cloth_sheen" );
			also( "anamorphic_glare" );
			break;
	}
	fixture.registry.replaceCartridge( std::move( cloth ) );

	const FeatureGraphResolver resolver( config );
	auto resolved = resolver.resolve( fixture.registry, selected, fixture.env );
	if ( !resolved )
		return Answer::failure( DiagnosticRemapper::formatTerminal( resolved.error() ) );
	const ResolvedFeatureBundle& bundle = resolved.value();
	Linked out{ bundle.resolvedTopoOrder, bundle.requiredFrameworks, bundle.physicalFieldBusPorts, bundle.requiredConfigKeys, {},
				bundle.bindingManifest,	  bundle.sourceMap.entries,	 bundle.bundleActionKey,	   bundle.composedMetalSource };
	for ( const ResolvedFunctionConstant& each : bundle.activeFunctionConstants )
		out.activeFunctionConstants.push_back( { each.featureId, each.spec.name, each.spec.index, each.spec.type } );
	return Answer::success( std::move( out ) );
}

// --- A project's shader recipe --------------------------------------------------------------------------------
// A small project in a folder of the run's own, laid out as a game lays its recipe out: modules that import one
// another, one of them a folder of generated graphs, and two features that each own a buffer of one entry point.

struct Recipe {
	uint32_t generatedGraphs = 3;
	bool rainIsARoot = false;
	uint32_t exposureBuffer = 3, fogBuffer = 4;
	// Two ways for a recipe to be wrong, and a graph that is checked before it is saved.
	bool weatherImportsScene = false, fogProfileLacksItsOption = false;
	bool draftOfANewGraph = false;
};

struct Project {
	std::filesystem::path root;
	shaders::Manifest manifest;
	shaders::Draft draft;
};

[[nodiscard]] Project project( const Recipe& in, const std::filesystem::path& root ) {
	std::error_code ignored;
	std::filesystem::remove_all( root, ignored );
	const auto put = [&]( const std::string& name, const std::string& text ) {
		std::filesystem::create_directories( ( root / name ).parent_path() );
		std::ofstream( root / name ) << text;
	};
	for ( const char* name : { "Engine/Camera/CameraOptics.h", "Engine/Camera/CameraOptics.metal", "Game/Runtime/Shared.h",
							   "Game/Lighting/Transport.h", "Game/Lighting/LayerOrder.metal", "Game/Lighting/Storm.metal",
							   "Game/Lighting/Rain.metal", "Game/Scene/Composite.metal", "tests/CameraOpticsTest.cpp",
							   "tests/AtmosphereTest.cpp" } )
		put( name, "// " + std::string( name ) + "\n" );
	std::filesystem::create_directories( root / "Game/Graphs/Generated" );
	for ( uint32_t graph = 0; graph < in.generatedGraphs; ++graph )
		put( "Game/Graphs/Generated/Graph" + std::string( graph < 10 ? "0" : "" ) + std::to_string( graph ) + ".metal", "// a graph\n" );
	put( "Config/camera_profile.json", R"({"exposure_ev": 0.0})" );
	put( "Config/atmosphere_profile.json", in.fogProfileLacksItsOption ? R"({"haze_density": 0.02})" : R"({"fog_density": 0.02})" );

	Project out;
	out.root = root;
	out.manifest.roots = { "scene" };
	if ( in.rainIsARoot )
		out.manifest.roots.push_back( "rain" );
	out.manifest.modules = {
		{ "camera", {}, { "Engine/Camera/CameraOptics.h", "Engine/Camera/CameraOptics.metal" } },
		{ "frame", {}, { "Game/Runtime/Shared.h" } },
		{ "graphs", { "frame" }, { "Game/Graphs/Generated/*.metal" } },
		{ "atmosphere", { "frame" }, { "Game/Lighting/Transport.h", "Game/Lighting/LayerOrder.metal" } },
		{ "weather", { "atmosphere" }, { "Game/Lighting/Storm.metal" } },
		{ "rain", { "weather" }, { "Game/Lighting/Rain.metal" } },
		{ "scene", { "camera", "graphs", "weather" }, { "Game/Scene/Composite.metal" } },
	};
	if ( in.weatherImportsScene )
		out.manifest.modules[4].imports.push_back( "scene" );
	out.manifest.bindings = {
		{ "exposure", "camera", "composite", "fragment", "exposure", in.exposureBuffer, "Engine/Camera/CameraOptics.h",
		  "Config/camera_profile.json", "exposure_ev", "tests/CameraOpticsTest.cpp" },
		{ "fog", "atmosphere", "composite", "fragment", "fog", in.fogBuffer, "Game/Lighting/Transport.h",
		  "Config/atmosphere_profile.json", "fog_density", "tests/AtmosphereTest.cpp" },
	};
	if ( in.draftOfANewGraph ) {
		// As a preview stages one: the text under the index, standing in for a member the folder does not have yet.
		out.draft = { "Game/Graphs/Generated/Unsaved.metal", "Saved/OrraDag/index/shader-drafts/active/Input.metal" };
		put( out.draft.staged.generic_string(), "#line 1 \"Game/Graphs/Generated/Unsaved.metal\"\n// a draft\n" );
	}
	return out;
}

[[nodiscard]] shaders::Plan plan( const Project& made, const FeatureShaderGraphConfig& config ) {
	return shaders::resolve( made.manifest, made.root, config, made.draft.input.empty() ? nullptr : &made.draft );
}

struct Importers {
	std::string module;
	std::vector<std::string> dependents;
};

struct Resolved {
	std::vector<std::string> order;
	std::vector<shaders::Source> files;
	std::vector<shaders::Binding> bindings;
	std::vector<Importers> dependents;
};

// What is asked of a plan's description.
enum class Subject { Everything, Feature, Module, SourceFile, UnknownName };

struct Query {
	Subject subject = Subject::Feature;
};

[[nodiscard]] std::string named( Subject subject ) {
	switch ( subject ) {
		case Subject::Feature:
			return "fog";
		case Subject::Module:
			return "atmosphere";
		case Subject::SourceFile:
			return "Storm.metal";
		case Subject::UnknownName:
			return "bloom";
		default:
			return {};
	}
}

struct Reported {
	std::string description, bindingHeader, inputs, report;
};

// What becomes of the recipe's files once they are written.
struct Afterwards {
	// The body of a shader is edited, which is no part of a recipe.
	uint32_t stormBodyRevision = 1;
	// The written translation unit is changed behind the recipe's back.
	bool translationUnitEdited = false;
};

struct Kept {
	std::string recipeKey, source, bindings, translationUnit;
};

const orra::bench::Bound shaderBuild{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Build/FeatureShaderGraph.hpp", "Feature cartridge closure, link order and merged manifest" )
		.config<FeatureShaderGraphConfig>()
		.input<Features>()
		.limit( "sheenIntensityScale", 0., 4. )
		.answer( []( const Features& in, const FeatureShaderGraphConfig& config ) { return linked( in, config ); } );

	bind.at( "OrraMetal/Engine/Build/ShaderManifest.hpp", "Shader module order, sources and buffer slots" )
		.config<FeatureShaderGraphConfig>()
		.input<Recipe>()
		.limit( "generatedGraphs", 0, 24 )
		.limit( "exposureBuffer", 0, 30 )
		.limit( "fogBuffer", 0, 30 )
		.answer( []( const Recipe& in, const FeatureShaderGraphConfig& config, orra::bench::Scratch& scratch ) {
			const Project made = project( in, scratch.folder() / "project" );
			shaders::Plan from = plan( made, config );
			Resolved out{ from.order, std::move( from.files ), std::move( from.bindings ), {} };
			for ( const std::string& module : out.order )
				out.dependents.push_back( { module, from.dependents.at( module ) } );
			return out;
		} )
		.sweep( "generatedGraphs", 0, 12 );

	bind.at( "OrraMetal/Engine/Build/ShaderReport.hpp", "Generated binding header and recipe description" )
		.config<FeatureShaderGraphConfig>()
		.input<Recipe>()
		.input( "query", Query{} )
		.limit( "generatedGraphs", 0, 24 )
		.limit( "exposureBuffer", 0, 30 )
		.limit( "fogBuffer", 0, 30 )
		.answer( []( const Recipe& in, const Query& query, const FeatureShaderGraphConfig& config, orra::bench::Scratch& scratch ) {
			const shaders::Plan from = plan( project( in, scratch.folder() / "project" ), config );
			return Reported{ shaders::description( from, named( query.subject ) ), shaders::bindingHeader( from ),
							 shaders::inputs( from ), shaders::report( from ) };
		} );

	bind.at( "OrraMetal/Engine/Build/ShaderPipeline.hpp", "Recipe key and prepared shader translation unit" )
		.config<FeatureShaderGraphConfig>()
		.input<Recipe>()
		.input( "afterwards", Afterwards{} )
		.limit( "generatedGraphs", 0, 24 )
		.limit( "exposureBuffer", 0, 30 )
		.limit( "fogBuffer", 0, 30 )
		.limit( "afterwards.stormBodyRevision", 1, 9 )
		.answer( []( const Recipe& in, const Afterwards& then, const FeatureShaderGraphConfig& config, orra::bench::Scratch& scratch ) {
			const Project made = project( in, scratch.folder() / "project" );
			const shaders::Plan from = plan( made, config );
			auto dag = std::make_unique<OrraDagEngine>();
			if ( auto ready = dag->initialize( made.root, OrraDagConfig{} ); !ready )
				throw std::runtime_error( ready.error().format() );
			const shaders::RecipeFiles files = shaders::recipeFiles( *dag, from );
			shaders::prepareFiles( from, files, shaders::Preparation::Write );
			std::ofstream( made.root / "Game/Lighting/Storm.metal" ) << "// revision " << then.stormBodyRevision << "\n";
			if ( then.translationUnitEdited )
				std::ofstream( files.source, std::ios::app ) << "#include <Game/Lighting/Unlisted.metal>\n";
			// Whether what is on disk is still this recipe, which is asked before every compile. The engine names a
			// file by its whole path, which is in a folder of this run's own: it is named here from the project's
			// root, so that one request is refused in the same words every time.
			try {
				shaders::prepareFiles( from, files, shaders::Preparation::Verify );
			} catch ( const std::invalid_argument& refused ) {
				std::string said = refused.what();
				const std::string root = made.root.string() + "/";
				for ( size_t at = said.find( root ); at != std::string::npos; at = said.find( root ) )
					said.erase( at, root.size() );
				throw std::invalid_argument( said );
			}
			return Kept{ files.source.parent_path().filename().string(), files.source.lexically_relative( dag->repoRoot() ).generic_string(),
						 files.bindings.lexically_relative( dag->repoRoot() ).generic_string(), from.translationUnit() };
		} );
} };

} // namespace
