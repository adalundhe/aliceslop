#pragma once
#include "Engine/Remote/Protocol.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace game::orra::runtime::display {
namespace remote = ::engine::remote;
// The --inspect names in their launch order. Modes 1, 2, 5 and 10 onward need pipelines that are only
// compiled when the launch itself named one of them.
inline constexpr std::array<const char*, 47> viewNames{
	"beauty",		  "materials",	  "normals",	 "depth",		 "coverage",	   "lighting",
	"source",		  "history",	  "vectors",	 "current",		 "optics",		   "chart",
	"diffuse",		  "specular",	  "crown",		 "window",		 "visibility",	   "side",
	"pigment",		  "socket",		  "lids",		 "tear",		 "globe",		   "actors",
	"bounce",		  "shadows",	  "clay",		 "outline",		 "film",		   "film-sites",
	"tissue",		  "pores",		  "injury",		 "gas",			 "deposit",		   "indirect",
	"rays",			  "transmission", "reflections", "roughness",	 "surface-normal", "facet-normal",
	"fibre-response", "fibre-axis",	  "sky-access",	 "liquid-index", "shore-index" };

[[nodiscard]] inline constexpr bool needsInspection( int view ) noexcept {
	return view == 1 || view == 2 || view == 5 || view >= 10;
}

// Commands carry the camera every tick. The picture settings belong to
// the start of the take. Refuse edits before changing any of its fields.
[[nodiscard]] inline remote::Reply change( auto& game, const remote::Json& params ) {
	if ( game.log )
		return remote::fail( remote::code::refused, "Finish recording before changing picture settings." );
	if ( params.has( "view" ) ) {
		const std::string_view wanted = params.at( "view" ).string();
		const auto found = std::find_if( viewNames.begin(), viewNames.end(),
										 [wanted]( const char* name ) { return wanted == name; } );
		if ( found == viewNames.end() )
			return remote::fail( remote::code::invalidParams,
								 "No view has that name. Call render.get for the views this launch has." );
		const int index = static_cast<int>( found - viewNames.begin() );
		if ( needsInspection( index ) && !game.inspectMaterials )
			return remote::fail( remote::code::unavailable,
								 "That view needs inspection pipelines, which are only compiled when the "
								 "game is launched with --inspect followed by a view name." );
		game.diagnostic = index;
	}
	if ( params.has( "stops" ) )
		game.compensation = game.runtimeConfig.exposureCompensation *
							static_cast<float>( std::exp2( params.at( "stops" ).number() ) );
	if ( params.has( "compensation" ) )
		game.compensation = static_cast<float>( params.at( "compensation" ).number() );
	// Each view's draw plan is keyed on this flag, so the next frame rebuilds them all.
	if ( params.has( "unculled" ) )
		game.fullDistrict = params.at( "unculled" ).boolean();
	return remote::ok();
}
} // namespace game::orra::runtime::display
