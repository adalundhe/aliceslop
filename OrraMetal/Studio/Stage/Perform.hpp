#pragma once

// Puts the systems together: what kinds of thing a stage can hold, and one performance of a document.

#include "CinemaOptics.hpp"
#include "Director.hpp"
#include "Fields.hpp"
#include "Figure.hpp"
#include "GafferDi.hpp"
#include "Lights.hpp"
#include "Objects.hpp"
#include "People.hpp"
#include "PredictiveShow.hpp"
#include "Rehearsal.hpp"
#include "SafetyAudit.hpp"
#include "Show.hpp"
#include "Stage.hpp"
#include "StudioLights.hpp"
#include "Terrain.hpp"
#include "Tracks.hpp"
#include "VirtualProduction.hpp"
#include "World.hpp"
#include "WorldFrontier.hpp"

#include <chrono>
#include <cstdlib>
#include <cxxabi.h>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <typeinfo>
#include <vector>

namespace orra::stage {

// What a system is called: the name of its class, which is what whoever wrote it calls it.
[[nodiscard]] inline std::string nameOf( const System& system ) {
	int status = 0;
	char* demangled = abi::__cxa_demangle( typeid( system ).name(), nullptr, nullptr, &status );
	std::string name = status == 0 && demangled ? demangled : typeid( system ).name();
	std::free( demangled );
	const size_t scope = name.rfind( "::" );
	return scope == std::string::npos ? name : name.substr( scope + 2 );
}

struct Catalog {
	std::vector<Kind> kinds;
	Json params = Json::object();
	Json inputs = Json::array();
	// What the field bus can be asked for as a layer over the ground: the numbers of each port, with units.
	Json fields = Json::array();
	Faults faults;

	[[nodiscard]] const Kind* find( std::string_view kind ) const noexcept {
		for ( const Kind& each : kinds )
			if ( each.kind == kind )
				return &each;
		return nullptr;
	}
	[[nodiscard]] Json json() const {
		Json list = Json::array();
		for ( const Kind& kind : kinds )
			list.push( kind.json() );
		Json problems = Json::array();
		for ( const Fault& fault : faults )
			problems.push( Json::object().set( "path", fault.path ).set( "message", fault.message ) );
		return Json::object()
			.set( "kinds", std::move( list ) )
			.set( "params", params )
			.set( "inputs", inputs )
			.set( "fields", fields )
			.set( "faults", std::move( problems ) );
	}
};

// Everything a stage can hold, read from the engine as it is built and from the settings this registry reads.
[[nodiscard]] inline Catalog catalog( const std::filesystem::path& repository, ::engine::core::ConfigRegistry& configs ) {
	Catalog out;
	const Document none;
	Setting setting{ none, configs, out.faults };
	Show::describe( out.kinds, out.params,
					configured<automation::UniversalAutomationDirectorConfig>(
						setting, "Core/Automation/UniversalAutomationDirector" ) );
	Rails::describe( out.kinds, out.params,
					 configured<tracks::CameraTrackSystemConfig>( setting, "Camera/TracksAndFollow/CameraTrackSystem" ),
					 configured<tracks::CameraTrackAutomationConfig>(
						 setting, "Camera/TracksAndFollow/CameraTrackAutomation" ) );
	Lights::describe( out.kinds, out.params,
					  configured<lights::LightingTrackAndAutomationConfig>(
						  setting, "Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation" ) );
	StudioLights::describe( out.kinds, configured<lighting::LightStudioConfig>( setting, "Render/Lighting/LightStudio" ) );
	People::describe( out.kinds, notesFrom( repository, "people.rule", out.faults ) );
	Objects::describe( out.kinds );
	Terrain::describe( out.kinds, configured<terrain::VolumetricTerrainSdfConfig>(
									  setting, "World/Terrain/Volumetric/VolumetricTerrainSdf" ) );
	Figures::describe( out.kinds, configured<rigging::frontier::AutoRigBuilderConfig>(
									  setting, "Rigging/Frontier/AutoRigBuilder" ) );
	Rehearsal::describe( out.kinds );
	Fields::describe( out.kinds, out.fields );
	CinemaOptics::describe(
		out.kinds,
		configured<optics::WaveOpticsAndPhotochemConfig>(
			setting, "Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor" ),
		configured<optics::CinemaSensorAndPrintConfig>( setting, "Camera/CinemaFrontier/CinemaSensorAndPrint" ) );
	GafferDi::describe( out.kinds,
						configured<gaffer::MasterGafferAndDiConfig>(
							setting, "Render/Lighting/CinemaFrontier/MasterGafferGripAndDiColorFinishing" ) );
	EditorialDirector::describe(
		out.kinds, configured<editorial::AutonomousDirectorAndMultiCamEditorialConfig>(
					   setting, "Cinematics/CinemaFrontier/AutonomousDirectorAndMultiCamEditorial" ) );
	PredictiveShow::describe(
		out.kinds, configured<automation::PredictiveAutomationConfig>(
					   setting, "Core/Automation/PredictiveControlStlConsoleAndIntentAutomation" ) );
	WorldFrontier::describe(
		out.kinds,
		configured<weather::AtmosphericWeatherCoreConfig>( setting, "World/Weather/Frontier/AtmosphericWeatherCore" ),
		configured<hydro::HydrologicalWaterConfig>( setting, "World/OpenWorld/HydrologicalWaterBodiesEngine" ),
		configured<decay::DecayAndAgingDeformationConfig>(
			setting, "Physics/Deformation/MultiScale/DecayAndAgingDeformation" ) );
	VirtualProduction::describe(
		out.kinds, configured<vp::LiveLinkAndVirtualProductionConfig>(
					   setting, "Cinematics/VirtualProduction/LiveLinkAndVirtualProduction" ) );
	for ( const auto& [name, usual] : Show::inputs() )
		out.inputs.push( Json::object().set( "name", name ).set( "usual", rounded( usual, 1.e4 ) ) );
	return out;
}

// The settings as the engine reads them and what a stage can hold by them, as both are on disk now.
//
// To read the settings and describe every kind takes several times as long as to perform a small stage, and a
// stage is performed again at every step of a drag. So both are kept, and made again when the engine's own
// registry finds that a file it read has changed. A file that could not be read is tried again every time.
class Known {
public:
	explicit Known( std::filesystem::path repository ) : repository_( std::move( repository ) ) {}

	[[nodiscard]] const Catalog& catalog() {
		if ( !configs_ || stale() ) {
			configs_ = std::make_unique<::engine::core::ConfigRegistry>( configRoot( repository_ ) );
			catalog_ = orra::stage::catalog( repository_, *configs_ );
			notes_ = notesNow();
		}
		return catalog_;
	}
	[[nodiscard]] ::engine::core::ConfigRegistry& configs() {
		(void)catalog();
		return *configs_;
	}
	[[nodiscard]] const std::filesystem::path& repository() const noexcept { return repository_; }

private:
	[[nodiscard]] bool stale() {
		if ( !catalog_.faults.empty() )
			return true;
		const auto found = configs_->reloadAllModified();
		return found.reloaded || !found.errors.empty() || notesNow() != notes_;
	}
	// When each of the host's own notes was last written, which the engine's registry knows nothing of.
	[[nodiscard]] std::map<std::string, std::filesystem::file_time_type> notesNow() const {
		std::map<std::string, std::filesystem::file_time_type> out;
		std::error_code ignored;
		for ( const auto& each : std::filesystem::directory_iterator( notesFolder( repository_ ), ignored ) )
			out[each.path().string()] = each.last_write_time( ignored );
		return out;
	}

	std::filesystem::path repository_;
	std::unique_ptr<::engine::core::ConfigRegistry> configs_;
	Catalog catalog_;
	std::map<std::string, std::filesystem::file_time_type> notes_;
};

[[nodiscard]] inline Document documentOf( const Json& given, Faults& faults ) {
	Document document;
	if ( given.at( "seconds" ).isNumber() )
		document.seconds = std::clamp( given.at( "seconds" ).number(), 0.1, 3600. );
	if ( given.at( "rate" ).isNumber() )
		document.rate = std::clamp( given.at( "rate" ).number(), 1., 240. );
	std::set<std::string> seen;
	for ( const Json& each : given.at( "items" ).items() ) {
		Item item;
		item.id = std::string( each.at( "id" ).string() );
		item.kind = std::string( each.at( "kind" ).string() );
		item.name = std::string( each.at( "name" ).string() );
		if ( each.at( "values" ).isObject() )
			item.values = each.at( "values" );
		if ( item.id.empty() || !seen.insert( item.id ).second ) {
			faults.push_back( { item.id, "", item.id.empty() ? "has no id" : "shares its id with another" } );
			continue;
		}
		document.items.push_back( std::move( item ) );
	}
	return document;
}

// Runs the whole shot and says what the engine did. The same document gives the same answer, except for what
// `timed` adds: how long each system's steps took here and now, which no two askings agree on. `layers` asks
// for numbers of the field bus as grids over the ground through the shot, each as Fields.hpp reads it.
[[nodiscard]] inline Json perform( const Json& given, Known& kept, bool timed = false, const Json& layers = Json() ) {
	const std::filesystem::path& repository = kept.repository();
	Faults faults;
	const Document document = documentOf( given, faults );
	// At most two minutes' worth of frames at the rate asked for, by lowering the rate of a longer shot.
	static constexpr double most = 7200.;
	const double rate = std::min( document.rate, most / document.seconds );
	const uint32_t frames = uint32_t( document.seconds * rate ) + 1u;

	const Catalog& known = kept.catalog();
	::engine::core::ConfigRegistry& configs = kept.configs();
	Recorder record( frames );
	Frame frame;
	for ( const Item& item : document.items ) {
		const Kind* kind = known.find( item.kind );
		if ( !kind ) {
			faults.push_back( { item.id, "", "is a " + item.kind + ", which this engine does not have" } );
			continue;
		}
		// Where a thing stands is the first place its kind names, until a system moves it.
		for ( const auto& [name, rule] : kind->rules.at( "properties" ).members() ) {
			V3 at;
			if ( rule.at( "x-point" ).boolean() && readPoint( item.values.at( name ), at ) ) {
				frame.places[item.id] = at;
				break;
			}
		}
	}

	// Made before the systems, so that it goes only after them: an engine system that feeds the field bus takes
	// itself off it as it goes.
	World world( Setting{ document, configs, faults } );
	frame.world = &world;

	std::vector<std::unique_ptr<System>> systems;
	// In the order each needs the others: what is fed in, where everybody is, where the camera that may be
	// following one of them is, what the show makes of it all, and the lights the show drives.
	auto rails = std::make_unique<Rails>();
	auto lamps = std::make_unique<Lights>( *rails );
	const Lights* lit = lamps.get();
	auto show = std::make_unique<Show>();
	const Show* showPtr = show.get();
	// What is put on the field bus by hand comes before every system that may read it, and what is read from
	// the bus comes after every system that may feed it.
	auto fields = std::make_unique<Fields>();
	auto readings = std::make_unique<FieldReadings>( *fields, layers );
	const FieldReadings* read = readings.get();
	systems.push_back( std::make_unique<Rehearsal>() );
	systems.push_back( std::move( fields ) );
	systems.push_back( std::make_unique<Objects>( repository ) );
	systems.push_back( std::make_unique<Terrain>() );
	systems.push_back( std::make_unique<Figures>() );
	systems.push_back( std::make_unique<People>( notesFrom( repository, "people.rule", faults ) ) );
	systems.push_back( std::move( rails ) );
	systems.push_back( std::move( show ) );
	systems.push_back( std::make_unique<PredictiveShow>() );
	systems.push_back( std::make_unique<WorldFrontier>() );
	systems.push_back( std::move( lamps ) );
	systems.push_back( std::make_unique<StudioLights>() );
	systems.push_back( std::make_unique<GafferDi>() );
	systems.push_back( std::make_unique<CinemaOptics>() );
	systems.push_back( std::make_unique<EditorialDirector>() );
	systems.push_back( std::make_unique<VirtualProduction>() );
	systems.push_back( std::move( readings ) );
	Setting setting{ document, configs, faults };
	setting.world = &world;
	// Each system is named while it runs, so what happens is put down to whoever made it happen, and is timed,
	// so the shot says who took how long.
	std::vector<std::string> names;
	for ( const auto& system : systems )
		names.push_back( nameOf( *system ) );
	std::vector<double> spentMicros( systems.size(), 0. ), peakMicros( systems.size(), 0. );
	for ( size_t i = 0; i < systems.size(); ++i ) {
		record.speaker( names[i] );
		systems[i]->build( setting, record );
	}
	record.speaker( {} );
	lit->outline( record );

	for ( uint32_t index = 0; index < frames; ++index ) {
		frame.index = index;
		frame.seconds = index / rate;
		frame.dt = index ? float( 1. / rate ) : 0.f;
		frame.signals.clear();
		world.beginFrame();
		for ( size_t i = 0; i < systems.size(); ++i ) {
			record.speaker( names[i] );
			const auto began = std::chrono::steady_clock::now();
			systems[i]->step( frame, record );
			const double took =
				std::chrono::duration<double, std::micro>( std::chrono::steady_clock::now() - began ).count();
			spentMicros[i] += took;
			peakMicros[i] = std::max( peakMicros[i], took );
		}
		record.speaker( {} );
		record.next();
	}

	for ( size_t i = 0; i < systems.size(); ++i ) {
		record.speaker( names[i] );
		systems[i]->finish( faults, record );
	}
	record.speaker( {} );
	auditStageSafety( document, *showPtr, record, rate, faults );

	Json problems = Json::array();
	for ( const Fault& fault : faults )
		problems.push( Json::object().set( "item", fault.item ).set( "path", fault.path ).set( "message", fault.message ) );
	// The systems in the order they ran and, when asked, the time each one's steps took in all and at worst.
	Json ran = Json::array();
	for ( size_t i = 0; i < systems.size(); ++i ) {
		Json each = Json::object().set( "name", names[i] );
		if ( timed )
			each.set( "micros", rounded( spentMicros[i], 1. ) ).set( "peakMicros", rounded( peakMicros[i], 1. ) );
		ran.push( std::move( each ) );
	}
	Json out = record.json();
	out.set( "seconds", rounded( document.seconds, 1.e4 ) )
		.set( "rate", rounded( rate, 1.e4 ) )
		.set( "frames", frames )
		.set( "systems", std::move( ran ) )
		.set( "faults", std::move( problems ) );
	if ( !frame.camera.empty() )
		out.set( "camera", frame.camera );
	if ( layers.isArray() )
		out.set( "layers", read->layers() );
	return out;
}

} // namespace orra::stage
