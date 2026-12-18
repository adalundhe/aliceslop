#pragma once
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

// Metal's in-memory compiler has no search path. Assemble the same dependency
// as the application, relative to the consumer's actual include.
namespace render_test {
template <class Read> std::string sharedFacets( const std::string& path, std::string source, Read read ) {
	constexpr std::string_view marker = "#ifndef ORRA_RENDER_MICROFACET_H_INCLUDED";
	const auto guard = source.find( marker );
	if ( guard == source.npos )
		return source;
	const auto line = source.find( "#include \"", guard + marker.size() );
	if ( line == source.npos )
		throw std::runtime_error( "Microfacet source missing in " + path );
	const auto begin = line + 10u;
	const auto end = source.find( '"', begin );
	if ( end == source.npos )
		throw std::runtime_error( "Invalid microfacet include in " + path );
	auto root = std::filesystem::path( path ).parent_path();
	const auto include = std::filesystem::path( source.substr( begin, end - begin ) );
	if ( include == "Engine/Render/PBR/Microfacet.h" ) {
		while ( !root.empty() && root != root.root_path() && root.filename() != "Engine" )
			root = root.parent_path();
		if ( root.filename() != "Engine" )
			throw std::runtime_error( "Engine header path required in " + path );
		root = root.parent_path();
	} else if ( include != "Microfacet.h" ) {
		throw std::runtime_error( "Unexpected microfacet include in " + path );
	}
	const auto child = ( root / include ).lexically_normal();
	if ( child.filename() != "Microfacet.h" )
		throw std::runtime_error( "Wrong microfacet include in " + path );
	source.replace( line, end + 1 - line, read( child.string() ) );
	return source;
}
// The game links HiZBuild.metal once. An in-memory library used by either
// reflection test needs the same independent entry points.
template <class Read> std::string withDepthBuilder( const std::string& path, std::string body, Read read ) {
	const std::filesystem::path shader( path );
	if ( shader.filename() != "HiZReflections.metal" && shader.filename() != "HybridReflections.metal" )
		return body;
	const auto root = shader.parent_path().parent_path();
	if ( root.filename() != "Render" )
		throw std::runtime_error( "Missing depth builder root for " + path );
	return read( ( root / "Reflections/HiZBuild.metal" ).string() ) + "\n" + body;
}
template <class Read> std::string reflectedSource( const std::string& path, std::string body, Read read ) {
	body = sharedFacets( path, std::move( body ), read );
	const auto root = std::filesystem::path( path ).parent_path().parent_path();
	for ( const char* relative :
		  { "WaveOptics/Interface.h", "Rays/SceneRay.metal", "Reflections/HiZGrid.h" } ) {
		const auto include = std::string( "#include \"Engine/Render/" ) + relative + "\"";
		const auto pos = body.find( include );
		if ( pos != std::string::npos )
			body.replace( pos, include.size(), read( ( root / relative ).string() ) );
	}
	return withDepthBuilder( path, std::move( body ), read );
}
} // namespace render_test
