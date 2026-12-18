#pragma once
#include "Engine/Build/ShaderPipeline.hpp"
#include <iostream>
#include <iterator>

namespace engine::build::shaders {
// Check the draft against the consuming program. Do not replace any saved graph,
// generated file, game library, live pipeline or archive.
inline void preview( OrraDagEngine& engine, core::ConfigRegistry& registry, const std::string& recipe,
					 const std::string& source, std::istream& input, std::ostream& out ) {
	namespace fs = std::filesystem;
	const auto& root = engine.repoRoot();
	const fs::path path = source;
	detail::check( path.extension() == ".metal" && path.has_filename(), source, "expected a Metal source" );
	detail::name( path.filename().generic_string() );
	const auto parent = detail::item( root, "draft", path.parent_path().generic_string(), true );
	detail::check( ( parent / path.filename() ).generic_string() == source, "draft", "noncanonical path" );
	const auto& manifest = *core::requireConfigOrThrow( registry.loadGame<Manifest>( recipe ) );

	// A new graph can join an existing generated-source wildcard without being
	// saved first. Existing members retain their authored order and ownership.
	const bool isNew = !fs::exists( root / path );
	if ( !isNew )
		(void)detail::item( root, "draft", source );
	std::string text{ std::istreambuf_iterator<char>( input ), std::istreambuf_iterator<char>() };
	detail::check( !input.bad() && !text.empty() && text.find( '\0' ) == std::string::npos, source,
				   "expected draft Metal on stdin" );
	// A preview is a scratch build. Reuse one dependency-tracked translation
	// unit and let the engine's content cache own the historical artifacts.
	const auto stage = fs::path( engine.config().indexRootRelPath ) / "shader-drafts" / "active";
	const auto folder = root / stage;
	fs::create_directories( folder );
	detail::check( fs::canonical( folder ) == folder, source, "redirected draft folder" );
	// A direct CLI check can enter without the outer project lock. Do not
	// wait for another draft while holding a lock its compiler might need.
	TwoPhaseJobLock slot;
	if ( auto held = slot.tryAcquire( folder / "check.lock" ); !held )
		throw std::runtime_error( "Could not reserve the draft compiler. " + held.error().format() );
	const auto previewFile = stage / "Input.metal";
	const auto local = root / previewFile;
	detail::check( !fs::is_symlink( local ), source, "redirected draft output" );
	const auto content = "#line 1 \"" + source + "\"\n" + text;
	if ( auto h = Sha256::hashFile( local ); !h || h.value() != Sha256::hashString( content ) ) {
		if ( auto published = ::engine::build::detail::atomicWriteText( local, content ); !published )
			throw std::runtime_error( published.error().format() );
	}
	const Draft staged{ path, previewFile };
	const auto& graph = *core::requireConfigOrThrow( FeatureShaderGraphConfig::loadDefaultConfig( registry ) );
	const auto plan = resolve( manifest, root, graph, &staged );
	auto owner = std::find_if( plan.files.begin(), plan.files.end(),
							   [&]( const auto& f ) { return f.path == previewFile; } );
	detail::check( owner != plan.files.end(), source, "module not active" );
	// Attest to the exact ordered project list seen by this compile. A new
	// unsaved wildcard member is the only allowed addition to that list.
	std::string inputsOnDisk;
	for ( const auto& file : plan.files ) {
		if ( file.path == previewFile && isNew )
			continue;
		inputsOnDisk += ( file.path == previewFile ? source : file.path.generic_string() ) + "\n";
	}
	const RecipeFiles files{ folder / "Module.metal", folder / "OrraShaderBindings.h" };
	prepareFiles( plan, files, Preparation::Write );
	const auto stats = compile( engine, plan, files, folder / "Draft.metallib", {}, false );
	if ( auto final = Sha256::hashFile( local ); !final || final.value() != Sha256::hashString( content ) )
		throw std::runtime_error( "The draft changed while compiling. Check it again." );
	out << "{\"module\":" << std::quoted( owner->owner ) << ",\"path\":" << std::quoted( source )
		<< ",\"inputs\":" << plan.files.size() << ",\"compiled\":" << stats.shadersCompiled
		<< ",\"cached\":" << stats.shadersCached << ",\"new\":" << ( isNew ? "true" : "false" )
		<< ",\"project_inputs_sha256\":\"" << Sha256::hashString( inputsOnDisk ).toHex() << "\""
		<< ",\"source_sha256\":\"" << Sha256::hashString( text ).toHex() << "\",\"library_sha256\":\""
		<< stats.metallibDigest.toHex() << "\"}\n";
}
} // namespace engine::build::shaders
