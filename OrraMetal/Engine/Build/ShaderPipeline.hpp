#pragma once
#include "Engine/Build/OrraDag.hpp"
#include "Engine/Build/ShaderReport.hpp"

namespace engine::build::shaders {
struct RecipeFiles {
	std::filesystem::path source, bindings;
};
// The command uses one immutable directory per *recipe*. The host project can
// give the pair stable paths inside its own serialized build. In either case
// shader body edits go through Metal's own dependency scanner.
inline RecipeFiles recipeFiles( const OrraDagEngine& dag, const Plan& plan ) {
	const auto key =
		Sha256::hashString( Sha256::hashString( bindingHeader( plan ) ).toHex() + plan.translationUnit() )
			.toHex();
	const auto dir = dag.repoRoot() / dag.config().indexRootRelPath / "shader-recipes" / key;
	return { dir / "Module.metal", dir / "OrraShaderBindings.h" };
}
enum class Preparation { Verify, Write };
inline void prepareFiles( const Plan& plan, const RecipeFiles& files, Preparation mode ) {
	namespace fs = std::filesystem;
	if ( files.source.extension() != ".metal" || files.bindings.filename() != "OrraShaderBindings.h" ||
		 files.source.parent_path() != files.bindings.parent_path() )
		throw std::invalid_argument(
			"A shader translation unit and its binding header must share one directory" );
	auto publish = [&]( const fs::path& p, const std::string& data ) {
		if ( fs::is_symlink( p ) )
			throw std::invalid_argument( "Redirected shader file " + p.string() );
		if ( auto existing = Sha256::hashFile( p ); existing && existing.value() == Sha256::hashString( data ) )
			return;
		if ( mode == Preparation::Verify )
			throw std::invalid_argument( "Shader recipe changed. Rebuild " + p.string() );
		if ( !p.parent_path().empty() )
			fs::create_directories( p.parent_path() );
		if ( auto status = ::engine::build::detail::atomicWriteText( p, data ); !status )
			throw std::runtime_error( status.error().format() );
	};
	publish( files.bindings, bindingHeader( plan ) );
	publish( files.source, plan.translationUnit() );
}
// Compile only the recipe requested by this project. The engine owns its AIR,
// dependent inputs, linking, cache and optional pipeline prewarming.
inline ShaderPrewarmStats compile( OrraDagEngine& dag, const Plan& plan, const RecipeFiles& files,
								   const std::filesystem::path& library,
								   const std::filesystem::path& archive = {}, bool prewarm = true ) {
	namespace fs = std::filesystem;
	prepareFiles( plan, files, Preparation::Verify );
	const auto& repo = dag.repoRoot();
	const auto system = repo / "OrraMetal";
	auto result = dag.buildIncrementalShaderPipeline(
		{ files.source }, { repo, system, system / "Engine/Compat", system / "Engine/Core" }, library, archive,
		prewarm );
	if ( !result )
		throw std::runtime_error( result.error().format() );
	std::set<std::string> required;
	auto relative = [&]( const fs::path& path ) {
		return ( path.is_absolute() ? path.lexically_relative( repo ) : path ).generic_string();
	};
	for ( const auto& file : plan.files )
		required.insert( relative( file.path ) );
	required.insert( relative( files.source ) );
	if ( !plan.bindings.empty() )
		required.insert( relative( files.bindings ) );
	for ( const auto& dep : result.value().compilerInputs )
		required.erase( relative( dep ) );
	if ( !required.empty() )
		throw std::runtime_error( "Metal did not register the declared input " + *required.begin() );
	prepareFiles( plan, files, Preparation::Verify );
	return std::move( result ).value();
}
} // namespace engine::build::shaders
