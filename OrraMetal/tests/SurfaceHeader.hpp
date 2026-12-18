#pragma once
#include "SharedFacets.hpp"

namespace render_test {
// Resolve the engine's optical headers before submitting in-memory Metal source.
// Both consumers include the same liquid header, which also consumes the spectrum.
template <class Read> std::string surfaceHeader( const std::string& path, std::string text, Read read ) {
	text = sharedFacets( path, std::move( text ), read );
	const auto root = std::filesystem::path( path ).parent_path().parent_path().parent_path();
	for ( const char* part :
		  { "Render/Visuals/FilmSurface.h", "Color/SpectralOptics.h", "Physics/Thermo/LiquidSpecies.h" } ) {
		const auto marker = std::string( "#include \"Engine/" ) + part + "\"";
		const auto at = text.find( marker );
		if ( at == std::string::npos )
			continue;
		if ( root.filename() != "Engine" )
			throw std::runtime_error( "Missing renderer root for " + path );
		text.replace( at, marker.size(), read( ( root / part ).lexically_normal().string() ) );
	}
	return text;
}
} // namespace render_test
