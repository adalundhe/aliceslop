#include "Game/Runtime/ProjectConfig.hpp"
#include "Engine/Render/Visuals/AaaShadingModels.hpp"
#include "Engine/Rigging/Frontier/FacialRigSystem.hpp"
#include "Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp"
#include <cstdio>
#include <fstream>
#include <unistd.h>

namespace {
using namespace engine::core;
using namespace game::orra::runtime;
using Face = engine::rigging::frontier::FacialRigSystemConfig;
using Skin = engine::rigging::frontier::GpuSkinningAndMicroDeformConfig;
using Light = engine::render::visuals::AaaShadingModelsConfig;
namespace fs = std::filesystem;
void require( bool ok ) {
	if ( !ok )
		throw std::runtime_error( "Wrong Frontier preset or precedence" );
}
std::string identity( std::string_view s ) {
	return std::string( s );
}
void write( const fs::path& path, std::string_view text ) {
	fs::create_directories( path.parent_path() );
	std::ofstream out( path );
	out << text;
	out.close();
	require( out.good() );
}
template <class T> const T& value( ConfigRegistry& r ) {
	return *requireConfigOrThrow( T::loadDefaultConfig( r ) );
}
template <class F> void reject( F&& f ) {
	try {
		f();
	} catch ( const ConfigException& ) {
		return;
	}
	throw std::runtime_error( "Accepted invalid studio setting" );
}
} // namespace
int main() {
	char tmp[] = "/tmp/orra-studio-XXXXXXXX";
	require( mkdtemp( tmp ) != nullptr );
	const fs::path root( tmp );
	struct Cleanup {
		fs::path dir;
		~Cleanup() { fs::remove_all( dir ); }
	} cleanup{ root };
	require( !std::getenv( "ORRA_CONFIG_OVERRIDES" ) );
	const fs::path engine = fs::absolute( "OrraMetal/Engine" );
	fs::create_directory_symlink( engine, root / "Engine" );
	fs::create_directories( root / "Game" );
	fs::create_directory_symlink( fs::absolute( "OrraMetal/Game/Config" ), root / "Game/Config" );
	auto first = projectRegistry( identity, root );
	const Face& face = value<Face>( *first );
	const Skin& skin = value<Skin>( *first );
	const Light& optics = value<Light>( *first );
	require( face.auChannelCount == 96 && skin.maxBoneInfluences == 12 && optics.hairGlintWeight == .50f );
	const fs::path file = "Engine/Config/Rigging/Frontier/gpu_skinning_and_micro_deform_config.json";
	const fs::path profile = "Game/Config/Runtime/studio_profiles_config.json";
	const fs::path project = root / "Game/Overrides";
	write( project / file, R"({"max_bone_influences":13})" );
	auto second = projectRegistry( identity, root );
	require( value<Skin>( *second ).maxBoneInfluences == 13 );
	write( root / "three" / file, R"({"max_bone_influences":14})" );
	require( setenv( "ORRA_CONFIG_OVERRIDES", ( root / "three" ).c_str(), 1 ) == 0 );
	auto third = projectRegistry( identity, root );
	const Skin& thirdSkin = value<Skin>( *third );
	require( thirdSkin.maxBoneInfluences == 14 && skin.maxBoneInfluences == 12 );
	size_t matches = 0;
	for ( const auto& m : third->sourceSnapshot() )
		if ( m.module == file ) {
			++matches;
			require( m.inputs.size() == 5 &&
					 m.inputs[1].file.string().find( "HeroAnatomical" ) != std::string::npos &&
					 m.inputs[2].file.string().find( "FacialCloseUp" ) != std::string::npos &&
					 m.inputs[3].file == project / file && m.inputs.back().file == root / "three" / file );
		}
	require( matches == 1 );
	write( root / "session" / file, R"({"max_bone_influences":15})" );
	third->addOverrideSearchRoot( root / "session" );
	require( third->reloadAllModified().errors.empty() && third->get<Skin>().maxBoneInfluences == 15 &&
			 thirdSkin.maxBoneInfluences == 14 );
	write( root / "session" / file, R"({"max_bone_influences":0})" );
	require( !third->reloadAllModified().errors.empty() && third->get<Skin>().maxBoneInfluences == 15 );
	require( unsetenv( "ORRA_CONFIG_OVERRIDES" ) == 0 );
	fs::remove( project / file );
	for ( const auto* bad :
		  { R"({"presets":["Does/Not/Exist"]})", R"({"presets":["../x"]})", R"({"presets":["a","a"]})",
			R"({"presets":[3]})", R"({"preset":["x"]})", R"({"presets":[""]})", R"({"presets":["."]})",
			R"({"presets":["Rigging/FullFace/"]})", R"({"presets":["Rigging/FullFace","Rigging/FullFace/"]})",
			R"({"presets":["a//b"]})", R"({"presets":["a/./b"]})" } ) {
		write( project / profile, bad );
		reject( [&] { (void)projectRegistry( identity, root ); } );
	}
	write( project / profile, R"({"presets":[]})" );
	auto empty = projectRegistry( identity, root );
	require( value<Face>( *empty ).auChannelCount == 48 && value<Skin>( *empty ).maxBoneInfluences == 8 );
	require( value<Light>( *empty ).hairGlintWeight == .35f && face.auChannelCount == 96 );
	write( project / profile, R"({"presets":["biomechanics.ballet_dancer_athletic"]})" );
	auto dotted = projectRegistry( identity, root );
	require( dotted->presetLayers()->size() == 1 &&
			 dotted->presetLayers()->at( 0 ).id == "biomechanics.ballet_dancer_athletic" );
	// A compact catalog can come on either side of a directory preset.
	// Reproduce both orders without touching the installed preset library.
	const fs::path shelf = root / "TestLibrary";
	const fs::path hero = "Subsystems/Rigging/HeroAnatomical_12Weights_400Bones";
	const fs::path catalog = shelf / "Film.preset_catalog.json";
	fs::create_directories( ( shelf / hero ).parent_path() );
	fs::copy( engine / "Presets" / hero, shelf / hero, fs::copy_options::recursive );
	const std::string entry = R"({"schema_version":1,"catalog_id":"Portrait","category":"Catalog",
            "domain":"Rigging","description":"Test character layers",
            "presets":[{"id":"Rigging/FullFace","title":"Dense face","summary":"High bone count",
            "recommended_stack_layer":3,"tags":["skin"],
            "overrides":{"Rigging/Frontier/gpu_skinning_and_micro_deform_config.json":{
                         "max_bone_influences":16}}}]})";
	write( catalog, entry );
	write( project / "Engine/Config/Core/preset_library_config.json",
		   R"({"default_presets_relative_dir":"TestLibrary"})" );
	write( project / profile,
		   R"({"presets":["Rigging/FullFace","Subsystems/Rigging/HeroAnatomical_12Weights_400Bones"]})" );
	auto leading = projectRegistry( identity, root );
	require( value<Skin>( *leading ).maxBoneInfluences == 12 );
	require( leading->presetLayers()->size() == 2 &&
			 leading->presetLayers()->at( 0 ).manifest.fingerprint == entry &&
			 leading->presetLayers()->at( 0 ).manifest.file == catalog );
	write( project / profile,
		   R"({"presets":["Subsystems/Rigging/HeroAnatomical_12Weights_400Bones","Rigging/FullFace"]})" );
	auto trailing = projectRegistry( identity, root );
	require( value<Skin>( *trailing ).maxBoneInfluences == 16 );
	write( project / file, R"({"max_bone_influences":13})" );
	auto local = projectRegistry( identity, root );
	require( value<Skin>( *local ).maxBoneInfluences == 13 );
	local->setEngineOverrideJson( "Rigging/Frontier/GpuSkinningAndMicroDeform",
								  R"({"max_bone_influences":14})" );
	require( local->reloadAllModified().errors.empty() && local->get<Skin>().maxBoneInfluences == 14 );
	require( trailing->get<Skin>().maxBoneInfluences == 16 && leading->get<Skin>().maxBoneInfluences == 12 );
	require( !PresetLibrary::applyDefaults( *local, std::array<std::string_view, 1>{ "Rigging/Missing" } ) &&
			 local->get<Skin>().maxBoneInfluences == 14 && local->presetLayers()->size() == 2 );
	const auto loadedProfiles = StudioProfiles::loadDefaultConfig( *local );
	require( loadedProfiles && loadedProfiles.value()->presets.size() == 2 );
	std::puts(
		"Registry-owned directory/catalog mix, precedence, manifests, bad selection and isolation passed." );
	std::puts( "Project preset selection, 96 facial channels, 12 influences, glint, 4 override priorities, "
			   "ordered files, frozen binding and rejected inputs passed." );
}
