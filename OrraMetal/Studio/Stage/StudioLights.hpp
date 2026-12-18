#pragma once

// Lights that are set by hand: the engine's LightStudio, which makes a light of any of its twelve types from one
// description, holds its numbers to what a light can have, and gives it to each of the renderer's lists. A rig
// (Lights.hpp) is a lamp and the way it moves. One of these stays where it is put, and is all about the shape of
// what gives the light and where the light goes.

#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Render/Lighting/LightStudio.hpp"
#include "Limits.hpp"
#include "Show.hpp"
#include "Stage.hpp"
#include "World.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace orra::stage {

namespace lighting = ::engine::render::lighting;

class StudioLights final : public System {
public:
	static void describe( std::vector<Kind>& kinds, const lighting::LightStudioConfig& config ) {
		const lighting::StudioLightDesc start = usual( config );
		Kind light = Kind::of<lighting::StudioLightDesc>( "light", "studio_light" );
		light.rules = describe::rules( start );
		Json properties = light.rules.at( "properties" );
		for ( const auto& [name, bit] : switches() )
			properties.set( name, Json::object().set( "type", "boolean" ).set( "default", ( start.flags & bit ) != 0 ) );
		light.rules.set( "properties", std::move( properties ) );

		static const std::string noGobo = std::to_string( lighting::kAreaInvalidTexSlice );
		light.own( "flags" )
			// The engine keeps these and reads them nowhere.
			.own( "upHint" )
			.own( "shadowExcludeMask" )
			.place( "positionCm" )
			.place( "tubeEndBCm" )
			.place( "polygonVerts" )
			// Which of its fields each type of light goes by. A polygon stands where its corners are, and a tube and
			// a polygon face the way their ends and corners make them.
			.unless( "positionCm", "type", { "PolygonArea" } )
			.unless( "direction", "type", { "Point", "EmissiveMesh", "TubeArea", "PolygonArea" } )
			.when( "tubeEndBCm", "type", { "TubeArea" } )
			.when( "polygonVerts", "type", { "PolygonArea" } )
			.unless( "influenceRadiusCm", "type", { "Directional" } )
			.when( "widthCm", "type", { "RectArea", "EmissiveMesh", "SkyPortal", "BounceCard", "NegativeFillFlag" } )
			.when( "heightCm", "type", { "RectArea", "EmissiveMesh", "SkyPortal", "BounceCard", "NegativeFillFlag" } )
			.when( "radiusCm", "type", { "Point", "EmissiveMesh", "DiskArea", "TubeArea" } )
			.when( "innerConeDeg", "type", { "Spot" } )
			.when( "outerConeDeg", "type", { "Spot" } )
			.when( "goboSlice", "type", { "Spot", "IesGoboFixture" } )
			.when( "goboFovDeg", "type", { "Spot", "IesGoboFixture" } )
			.unless( "goboFovDeg", "goboSlice", { noGobo } )
			.when( "iesSlice", "type", { "Spot", "IesGoboFixture" } )
			.when( "reflectanceRgb", "type", { "BounceCard" } )
			.when( "negativeFillAbsorption", "type", { "NegativeFillFlag" } )
			.when( "skyPortalGain", "type", { "SkyPortal" } )
			.unless( "unit", "type", { "SkyPortal", "NegativeFillFlag" } )
			.unless( "photometricValue", "type", { "SkyPortal", "NegativeFillFlag" } )
			.when( "refLuxDistanceM", "unit", { "kPhotometricLux" } )
			.when( "kelvin", "useCustomColor", { "false" } )
			.when( "kelvin", "hasExplicitIlluminant", { "false" } )
			.when( "tintDuv", "useCustomColor", { "false" } )
			.when( "tintDuv", "hasExplicitIlluminant", { "false" } )
			.when( "illuminantPreset", "hasExplicitIlluminant", { "true" } )
			.when( "barnDoorsRad", "barnDoors", { "true" } )
			.when( "emitterTexSlice", "texturedEmitter", { "true" } )
			.unless( "flickerSeed", "flicker", { "kFlickerSteady" } );

		light.aim( "direction" )
			.end( "tubeEndBCm" )
			.reach( "influenceRadiusCm" )
			.reach( "radiusCm", { .other = "type", .values = { "Point", "EmissiveMesh" } } )
			.reach( "radiusCm", { .about = "direction", .other = "type", .values = { "DiskArea" } } )
			.reach( "radiusCm", { .about = "tubeEndBCm", .other = "type", .values = { "TubeArea" } } )
			.cone( "innerConeDeg", "outerConeDeg", { .about = "direction" } )
			.cone( {}, "goboFovDeg", { .about = "direction", .whole = true } )
			.size( "widthCm", "heightCm",
				   { .across = "tangentDir",
					 .up = "bitangentDir",
					 .other = "type",
					 .values = { "RectArea", "SkyPortal", "BounceCard", "NegativeFillFlag" } } )
			.shines( "outerConeDeg", "resolvedLinearColorRgb", "flickerScale" )
			.looks( "light", "fourth" )
			.first( { "type", "unit", "photometricValue", "kelvin", "influenceRadiusCm" } );
		limited( light, asked( -kFarTooMuch ), asked( kFarTooMuch ) );
		kinds.push_back( std::move( light ) );
	}

	void build( Setting& setting, Recorder& record ) override {
		using namespace lighting;
		const auto mine = []( const Item& item ) { return item.kind == "light.studio_light"; };
		if ( std::none_of( setting.document.items.begin(), setting.document.items.end(), mine ) )
			return;
		const LightStudioConfig config = configured<LightStudioConfig>( setting, "Render/Lighting/LightStudio" );
		studio_ = LightStudio( config );
		alone_ = LightStudio( config );
		for ( const Item& item : setting.document.items ) {
			if ( !mine( item ) )
				continue;
			StudioLightDesc start = usual( config );
			const size_t said = setting.faults.size();
			Item plain = item;
			plain.values = Json::object();
			for ( const auto& [key, value] : item.values.members() ) {
				const auto found = std::find_if( switches().begin(), switches().end(),
												 [&key = key]( const auto& each ) { return each.first == key; } );
				if ( found == switches().end() )
					plain.values.set( key, value );
				else if ( !value.isBool() )
					setting.faults.push_back( { item.id, key, "is a switch: true or false" } );
				else
					start.flags = uint8_t( value.boolean() ? start.flags | found->second : start.flags & ~found->second );
			}
			const auto given = made<StudioLightDesc>( plain, setting.faults, {}, {}, start );
			if ( !given || setting.faults.size() > said )
				continue;
			if ( given->type == StudioLightType::PolygonArea && given->polygonVertCount < 3u ) {
				setting.faults.push_back( { item.id, "polygonVerts", "needs three corners to have a face" } );
				continue;
			}
			const StudioLightHandle taken = built( studio_, *given ).commit();
			const StudioLightDesc* light = studio_.get( taken );
			if ( !light ) {
				setting.faults.push_back( { item.id, "", "the engine would not take it: it holds no more of these" } );
				continue;
			}
			lights_.emplace_back( item.id, taken );

			// The light as the engine holds it, and what it makes of it: the way its width and its height run, its
			// colour, and how strong it is.
			simd_float3 across{}, up{};
			areaBuildOrthonormalBasis( light->direction, across, up );
			recordAll( record, item.id, *light );
			record.place( item.id, "tangentDir", v3( across ) );
			record.place( item.id, "bitangentDir", v3( up ) );
			record.place( item.id, "resolvedLinearColorRgb", v3( light->resolvedLinearColor() ) );
			record.text( item.id, "illuminant",
						 std::string( studioIlluminantPresetName( StudioIlluminantPreset( light->toSpectralMeta().studioPreset ) ) ) );
			// A sun has no strength at its own place, and a portal and a flag none of their own at all. What gives
			// its light from a face has the area of the face, and is so bright to look at.
			if ( light->type != StudioLightType::Directional && light->type != StudioLightType::SkyPortal &&
				 light->type != StudioLightType::NegativeFillFlag )
				record.value( item.id, "candela", light->resolvedPhotometricStrength( false ) );
			if ( light->type == StudioLightType::RectArea || light->type == StudioLightType::DiskArea ||
				 light->type == StudioLightType::TubeArea || light->type == StudioLightType::PolygonArea ||
				 light->type == StudioLightType::BounceCard ) {
				record.value( item.id, "luminanceNits", light->resolvedPhotometricStrength( true ) );
				record.value( item.id, "areaM2", light->areaSquareMeters() );
			}
			if ( light->type == StudioLightType::PolygonArea ) {
				// Its corners are places. That they are joined, and the last to the first, is said here.
				Shape face{ "line", "fourth", {} };
				for ( uint32_t i = 0; i <= light->polygonVertCount; ++i )
					face.points.push_back( v3( light->polygonVerts[i % light->polygonVertCount] ) );
				record.shape( item.id, std::move( face ) );
			}
		}
	}

	void step( Frame& frame, Recorder& record ) override {
		using namespace lighting;
		const simd_float3 subject{ float( frame.subjectCm.x ), float( frame.subjectCm.y ), float( frame.subjectCm.z ) };
		for ( const auto& [id, handle] : lights_ ) {
			const StudioLightDesc& light = *studio_.get( handle );
			frame.places[id] = v3( light.positionCm );
			record.value( id, "flickerScale",
						  areaEvalFlickerWaveform( light.flicker, float( frame.seconds ), light.flickerSeed ) );
			// How much of it reaches what the shot attends to, as the engine tells every other system: through its
			// field bus. Each is published by itself, so that the answer is known to be that light's.
			alone_.clear();
			(void)alone_.addDescriptor( light );
			if ( alone_.publishToSpectralIlluminantPort( port_, subject ) )
				record.value( id, "subjectLux", port_.activeIlluminants().front().intensityLux );
		}
		// All of them together are on the performance's bus, beside the lights of the systems before this one.
		if ( frame.world && studio_.publishToSpectralIlluminantPort( port_, subject ) )
			(void)frame.world->light( port_.activeIlluminants() );
	}

private:
	// A light as the engine starts one, with the gaffer's tools as the engine's own makers of them start those.
	[[nodiscard]] static lighting::StudioLightDesc usual( const lighting::LightStudioConfig& config ) {
		using namespace lighting;
		LightStudio studio( config );
		const auto begun = [&]( LightBuilder maker ) {
			studio.clear();
			return *studio.get( maker.commit() );
		};
		StudioLightDesc out;
		out.reflectanceRgb = begun( studio.addBounceCard( {} ) ).reflectanceRgb;
		out.negativeFillAbsorption = begun( studio.addNegativeFillFlag( {} ) ).negativeFillAbsorption;
		out.skyPortalGain = begun( studio.addSkyPortal( {} ) ).skyPortalGain;
		return out;
	}

	// What the engine's builder makes of a light whose numbers are all asked to be the same.
	[[nodiscard]] static lighting::StudioLightDesc asked( float number ) {
		lighting::LightStudio studio;
		return *studio.get( studio.addPointLight( {} )
								.size( number, number )
								.radius( number )
								.cone( number, number )
								.gobo( 0u, number )
								.kelvin( number, number )
								.absorption( number )
								.portalGain( number )
								.commit() );
	}

	// A light by the verbs of the engine's builder, which hold each number to what a light can have and work out
	// where a polygon stands and which way a tube lies.
	[[nodiscard]] static lighting::LightBuilder built( lighting::LightStudio& studio, const lighting::StudioLightDesc& given ) {
		using namespace lighting;
		LightBuilder light( studio, given );
		light.range( given.influenceRadiusCm )
			.size( given.widthCm, given.heightCm )
			.radius( given.radiusCm )
			.cone( given.innerConeDeg, given.outerConeDeg )
			.gobo( given.goboSlice, given.goboFovDeg, false )
			.reflectance( given.reflectanceRgb )
			.absorption( given.negativeFillAbsorption )
			.portalGain( given.skyPortalGain );
		if ( given.type == StudioLightType::TubeArea )
			light.segment( given.positionCm, given.tubeEndBCm );
		else if ( given.type == StudioLightType::PolygonArea )
			light.polygon( std::span( given.polygonVerts.data(), given.polygonVertCount ) );
		else
			light.at( given.positionCm ).direction( given.direction );
		switch ( given.unit ) {
			case kPhotometricLumens:
				light.lumens( given.photometricValue );
				break;
			case kPhotometricCandela:
				light.candela( given.photometricValue );
				break;
			case kPhotometricLux:
				light.lux( given.photometricValue, given.refLuxDistanceM );
				break;
			case kPhotometricNits:
				light.nits( given.photometricValue );
				break;
			case kPhotometricEv100:
				light.ev100( given.photometricValue );
				break;
		}
		if ( !given.useCustomColor ) {
			if ( given.hasExplicitIlluminant )
				light.illuminant( given.illuminantPreset );
			else
				light.kelvin( given.kelvin, given.tintDuv );
		}
		return light;
	}

	// The engine keeps a light's switches as the bits of one number, each bit with a name. Here each is a switch of
	// its own by that name, without what all the names begin with: kStudioFlagCastShadows is castShadows.
	[[nodiscard]] static const std::vector<std::pair<std::string, uint8_t>>& switches() {
		static const auto all = [] {
			const auto names = []<size_t... Bit>( std::index_sequence<Bit...> ) {
				return std::array<std::string_view, sizeof...( Bit )>{
					describe::detail::spelled<lighting::StudioLightFlags( 1u << Bit )>()... };
			}( std::make_index_sequence<8>{} );
			std::string_view shared = names.front();
			for ( const std::string_view name : names )
				while ( !name.empty() && !name.starts_with( shared ) )
					shared.remove_suffix( 1 );
			std::vector<std::pair<std::string, uint8_t>> out;
			for ( size_t bit = 0; bit < names.size(); ++bit ) {
				// The engine raises this one itself, when a light is given one of its illuminants.
				if ( names[bit].empty() || ( 1u << bit ) == uint32_t( lighting::kStudioFlagHasIlluminantSpd ) )
					continue;
				std::string name( names[bit].substr( shared.size() ) );
				name.front() = char( std::tolower( static_cast<unsigned char>( name.front() ) ) );
				out.emplace_back( std::move( name ), uint8_t( 1u << bit ) );
			}
			return out;
		}();
		return all;
	}

	// All of them together, and one at a time to be asked what it alone gives.
	lighting::LightStudio studio_, alone_;
	::engine::core::fields::SpectralIlluminantPort port_;
	std::vector<std::pair<std::string, lighting::StudioLightHandle>> lights_;
};

} // namespace orra::stage
