#pragma once

// The renderer, its recordings and the settings behind them, published beside the read-outs in
// RemoteViews.hpp.
//
// Most of these answer at once. Timing the GPU takes several frames, reading the settings again from disk
// takes longer than a frame, and a recording starts on a tick that has not run yet. Those take a ticket,
// and ToolDesk answers it when they are done.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Audio/SpatialAudioEngine.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Engine/Input/Frontier/AdaptiveHapticsAndSubframeInput.hpp"
#include "Engine/Input/InputActionSystem.hpp"
#include "Engine/Remote/Server.hpp"
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"
#include "Engine/Telemetry/Profiler.hpp"
#include "Game/Audio/Sound.hpp"
#include "Game/City/City.hpp"
#include "Game/City/Tape.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/Runtime/Checkpoint.hpp"
#include "Game/Runtime/Controls.hpp"
#include "Game/Runtime/FrameStats.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/Runtime/RecordingTime.hpp"
#include "Game/Runtime/RemoteValues.hpp"
#include "Game/Runtime/RemoteViews.hpp"
#include "Game/Runtime/RenderSettings.hpp"
#include "Game/Runtime/Shared.h"
#include "Game/Wildlife/BrownRat.hpp"
#include "Game/Wildlife/RockDoves.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace game::orra::runtime {

// Finishes the calls that outlast the frame they arrived in, and reaches what only the window holds: the
// recording under way and the frame's last command buffer. Remote owns one.
class ToolDesk {
public:
	// Looks at a call again and returns its answer once there is one. Dropping a step undoes whatever it
	// holds, so a step that never finishes leaves nothing behind.
	using Step = std::function<std::optional<Reply>( bool drawn )>;

	template <class View> void attach( View* view ) {
		__weak View* weak = view;
		recording_ = [weak]() -> std::string {
			View* strong = weak;
			return strong && strong->recording ? strong->recording->name : std::string();
		};
		drawn_ = [weak]() -> id<MTLCommandBuffer> {
			View* strong = weak;
			return strong ? strong->prior : nil;
		};
		untime_ = [weak] {
			View* strong = weak;
			if ( strong && strong->recording )
				strong->recording->replay.profile = false;
		};
	}

	// The method's name must be a literal. It is kept to say whether the method is already at work.
	void wait( std::string_view method, uint64_t ticket, Step step ) {
		waiting_.push_back( Waiting{ method, ticket, std::move( step ) } );
	}

	[[nodiscard]] bool busy( std::string_view method ) const {
		return std::any_of( waiting_.begin(), waiting_.end(),
							[method]( const Waiting& each ) { return each.method == method; } );
	}

	// Called after every drawn frame, and about ten times a second while none is drawn.
	void run( remote::Server& server, bool drawn ) {
		if ( std::string name = recording_ ? recording_() : std::string(); !name.empty() )
			movie_ = std::move( name );
		for ( size_t i = 0; i < waiting_.size(); ) {
			std::optional<Reply> reply = look( waiting_[i].step, drawn );
			if ( !reply ) {
				++i;
				continue;
			}
			const uint64_t ticket = waiting_[i].ticket;
			waiting_.erase( waiting_.begin() + static_cast<std::ptrdiff_t>( i ) );
			server.resolve( ticket, std::move( *reply ) );
		}
	}

	// The movie of the recording under way, or of the last one. Empty until there has been one.
	[[nodiscard]] const std::string& movie() const noexcept { return movie_; }

	// The command buffer that finished the frame just drawn.
	[[nodiscard]] id<MTLCommandBuffer> lastCommands() const { return drawn_ ? drawn_() : nil; }

	// A recording copies the engine as it starts, timing flag and all, and exports its movie with the copy.
	void untimeRecording() const {
		if ( untime_ )
			untime_();
	}

private:
	struct Waiting {
		std::string_view method;
		uint64_t ticket = 0;
		Step step;
	};

	[[nodiscard]] static std::optional<Reply> look( const Step& step, bool drawn ) {
		try {
			return step( drawn );
		} catch ( const std::exception& problem ) {
			return remote::fail( remote::code::internalError,
								 std::string( "The call could not be finished: " ) + problem.what() );
		}
	}

	std::vector<Waiting> waiting_;
	std::string movie_;
	std::function<std::string()> recording_;
	std::function<id<MTLCommandBuffer>()> drawn_;
	std::function<void()> untime_;
};

namespace detail::tools {

using ::engine::core::ConfigError;
using ::engine::core::ConfigRegistry;

// --- The picture -----------------------------------------------------------------------------------

// What the colours of each view mean, as material(), illuminate() and temporal() in Glass.metal paint them.
struct ViewLegend {
	std::string_view view;
	const char* colours;
};
inline constexpr std::array<ViewLegend, display::viewNames.size()> viewLegends{ {
	{ "beauty", "The finished picture." },
	{ "materials", "One arbitrary flat colour for each material number." },
	{ "normals", "The shaded normal with its bumps: red X, green Y, blue Z in world axes, mid grey for zero." },
	{ "depth", "Distance from the camera on a log scale: black at 1 cm, white at 655 m." },
	{ "coverage", "White where hair, rain or mist covers the surface behind it." },
	{ "lighting", "The light alone: every surface painted the same grey, then exposed as usual." },
	{ "source", "This frame's raw samples before skin scattering, lens blur and history." },
	{ "history", "The finished picture without lens blur, to judge what earlier frames carry into it." },
	{ "vectors", "Motion since the last frame, full at one pixel: red overall, green the solid surface. Blue "
				 "is hair or rain." },
	{ "current", "The finished picture from this frame alone, with nothing carried over." },
	{ "optics", "Nell's skin: red is roughness, green reflectance, blue the share of its oily or wet coat." },
	{ "chart", "Painted detail. Skin: weight, oil, broken patches. Gloves: grain, wear, seam. Cloth: weave, "
			   "yarn, lace." },
	{ "diffuse", "Nell's face: the diffuse light on her skin. Her dress: seam seat, crown and cord." },
	{ "specular",
	  "Nell's face: the light her skin reflects. Her dress: rub, tape and compression, half for none." },
	{ "crown", "Nell's head: light through her hair from the key lamp (red), moon or sun (green) and straight "
			   "out (blue)." },
	{ "window", "The light the lit window casts on each surface." },
	{ "visibility", "White where the lit window reaches, black in its shadow or beyond its range." },
	{ "side", "Nell's skin: weights of the front and side charts, blue where the side chart holds. Her dress: "
			  "threads." },
	{ "pigment", "Surface colour before any light, after wear, water and snow." },
	{ "socket",
	  "Nell's face: the painted eye socket mask. Her dress: exposed thread, slope variance and footprint." },
	{ "lids", "Nell's eyes: gaps to the lower and upper lid in red and green, full at 10 mm, the lids' shadow "
			  "in blue." },
	{ "tear",
	  "Nell's eyes and mouth: red is wetness, green the clear film on the eye, blue its highlight's width." },
	{ "globe",
	  "Nell's eyes: red is the iris, green how fresh the tear film is, blue less where the lids shelter it." },
	{ "actors", "Red for a character with motion from the last frame, green for one without, black for Nell "
				"and the street." },
	{ "bounce", "The light Nell's cheeks throw back under her eyes." },
	{ "shadows",
	  "Where light arrives: red the two lamps with live shadows, green the moon or sun, blue the lit window." },
	{ "clay", "The most sculpted apparitions in plain clay under a fixed light, everything else dark grey." },
	{ "outline", "The same apparitions in black against light grey, to judge their silhouette." },
	{ "film", "What lies on skin and cloth: red is water, green dirt, blue drops." },
	{ "film-sites",
	  "Where skin holds what lands on it: red is water kept, green how dirt sticks, blue folds." },
	{ "tissue", "Nell's face: the fine colour and finish maps, their weight in blue. Wounds: soft tissue, "
				"bone, marrow." },
	{ "pores", "Nell's face: pore slope and, in blue, roughness change, mid grey for none. Wounds: pores, "
			   "fluid, bone." },
	{ "injury", "Marks on a body: red is the bruise or scrape, green the open cut, blue its fresh fluid." },
	{ "gas",
	  "Gaslight: red is stopped by fixed shadows, green gets past them, blue comes from the two live lamps." },
	{ "deposit", "The street: red is the water film, green snow, blue how open it is to the rain." },
	{ "indirect", "Baked indirect gaslight at four times its strength. Black when lighting is dynamic." },
	{ "rays", "Red where a reflected ray hit, green where one through glass or water hit, blue where a "
			  "reflection missed." },
	{ "transmission", "Light seen through glass and water, not exposed." },
	{ "reflections", "Sky and scene light each surface reflects, not exposed. Nell's head is left out." },
	{ "roughness", "Red is roughness, green reflectance, blue metal." },
	{ "surface-normal", "The mesh's own normal without bumps, coloured as in normals." },
	{ "facet-normal", "Each triangle's flat normal, turned to face the camera, coloured as in normals." },
	{ "fibre-response",
	  "Hair: red is a strand's highlight width, green how well strands line up, blue brows, lashes and down." },
	{ "fibre-axis", "Hair: the direction the strands run, coloured as in normals." },
	{ "sky-access",
	  "Red is the sky a surface faces, green the sky around it, blue the sky light it gets with bounces." },
	{ "liquid-index", "Open water: green where its liquid is known, red where it is not or still the authored "
					  "fill, blue its refractive index less one." },
	{ "shore-index", "The same for the banks and fittings that touch water." },
} };
static_assert(
	[] {
		for ( size_t i = 0; i < viewLegends.size(); ++i )
			if ( viewLegends[i].view != display::viewNames[i] )
				return false;
		return true;
	}(),
	"viewLegends must follow display::viewNames" );

[[nodiscard]] inline std::string formatName( MTLPixelFormat format ) {
	switch ( format ) {
		case MTLPixelFormatR8Unorm:
			return "r8Unorm";
		case MTLPixelFormatR8Unorm_sRGB:
			return "r8Unorm_srgb";
		case MTLPixelFormatR16Uint:
			return "r16Uint";
		case MTLPixelFormatR16Float:
			return "r16Float";
		case MTLPixelFormatRG16Float:
			return "rg16Float";
		case MTLPixelFormatRGBA8Unorm:
			return "rgba8Unorm";
		case MTLPixelFormatRGBA8Unorm_sRGB:
			return "rgba8Unorm_srgb";
		case MTLPixelFormatBGRA8Unorm:
			return "bgra8Unorm";
		case MTLPixelFormatBGRA8Unorm_sRGB:
			return "bgra8Unorm_srgb";
		case MTLPixelFormatRGBA16Unorm:
			return "rgba16Unorm";
		case MTLPixelFormatRGBA16Float:
			return "rgba16Float";
		case MTLPixelFormatDepth32Float:
			return "depth32Float";
		default:
			return "format " + std::to_string( static_cast<unsigned long>( format ) );
	}
}

[[nodiscard]] inline const char* memoryName( MTLStorageMode mode ) {
	switch ( mode ) {
		case MTLStorageModeShared:
			return "shared";
		case MTLStorageModePrivate:
			return "gpu";
		case MTLStorageModeMemoryless:
			return "tile";
		default:
			return "managed";
	}
}

// One texture, what the renderer keeps it for and the memory it holds.
struct Picture {
	const char* use;
	id<MTLTexture> texture;
	uint64_t bytes = 0;
};

// Adds a texture the renderer has made. Some are made only when first needed, and two districts can share one.
inline void addPicture( std::vector<Picture>& pictures, const char* use, id<MTLTexture> texture ) {
	if ( !texture || std::any_of( pictures.begin(), pictures.end(),
								  [texture]( const Picture& each ) { return each.texture == texture; } ) )
		return;
	// Tile memory holds a target only while its pass runs.
	const bool tile = texture.storageMode == MTLStorageModeMemoryless;
	pictures.push_back( Picture{ use, texture, tile ? 0 : static_cast<uint64_t>( texture.allocatedSize ) } );
}

[[nodiscard]] inline Json pictureRecord( const Picture& picture ) {
	NSString* label = picture.texture.label;
	return Json::object()
		.set( "label", label ? std::string( label.UTF8String ) : std::string() )
		.set( "use", picture.use )
		.set( "width", picture.texture.width )
		.set( "height", picture.texture.height )
		.set( "format", formatName( picture.texture.pixelFormat ) );
}

[[nodiscard]] inline uint64_t totalBytes( const std::vector<Picture>& pictures ) {
	uint64_t bytes = 0;
	for ( const Picture& picture : pictures )
		bytes += picture.bytes;
	return bytes;
}

template <class Game> void pictureMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"render.views",
		"Lists the views render.set can show, in order, and what the colours of each mean. available is false "
		"for one that needs a launch with --inspect, and active marks the one on screen.",
		Access::Read,
		schema::object( { { "limit",
							schema::integer( 1, static_cast<int64_t>( viewLegends.size() ),
											 "How many views to list. All of them when left out." ),
							false } } ),
		schema::any(), [g]( const Json& params, Call& ) {
			const size_t total = viewLegends.size();
			const auto listed =
				static_cast<size_t>( params.at( "limit" ).integer( static_cast<int64_t>( total ) ) );
			Json list = Json::array();
			for ( size_t i = 0; i < std::min( listed, total ); ++i ) {
				const int view = static_cast<int>( i );
				const bool inspection = display::needsInspection( view );
				list.push( Json::object()
							   .set( "view", viewLegends[i].view )
							   .set( "available", !inspection || g->inspectMaterials )
							   .set( "needsInspect", inspection )
							   .set( "active", g->diagnostic == view )
							   .set( "colours", viewLegends[i].colours ) );
			}
			const size_t kept = list.size();
			return remote::ok( Json::object()
								   .set( "total", total )
								   .set( "omitted", total - kept )
								   .set( "views", std::move( list ) ) );
		} } );

	methods.add( Method{
		"render.targets",
		"Lists what the renderer draws into, shadow maps first: label, size in pixels, format, samples and "
		"bytes. One in tile memory lives only while its pass runs and takes no room. The storm shadow, the "
		"lens targets and the native output appear once something has needed them.",
		Access::Read, schema::object( { { "limit", limitOf( "targets" ), false } } ), schema::any(),
		[g]( const Json& params, Call& ) {
			std::vector<Picture> pictures;
			for ( id<MTLTexture> map : { g->depthLight, g->otherLight, g->moonDepth, g->nearMoon,
										 g->windowDepth, g->nearWindow, g->stormDepth } )
				addPicture( pictures, "shadow", map );
			for ( id<MTLTexture> target :
				  { g->sampleDepth, g->sampleColor, g->sampleFlow, g->sampleSkin, g->depth, g->color, g->flow,
					g->skinLight, g->pigment, g->coverage, g->fibreDirection, g->nearPath, g->farLight,
					g->farPath, g->history[0], g->history[1], g->result } )
				addPicture( pictures, "frame", target );
			for ( id<MTLTexture> target : { g->lensScene, g->lensDome, g->lensFlux,
                g->objective.quarterColorTexture(), g->objective.quarterBokehTexture(),
                g->objective.eighthGhostsTexture(), g->objective.veilFluxTexture(),
                g->objective.veilSpreadTexture(), g->emulsion.eighthHalationTexture(),
                g->cinema.glareQuarterTexture(), g->cinema.quarterCocTexture(),
                g->cinema.quarterBokehTexture(), g->cinema.glareCombinedTexture() } )
				addPicture( pictures, "lens", target );
			const size_t kept =
				std::min( pictures.size(), static_cast<size_t>( params.at( "limit" ).integer( usualListed ) ) );
			Json list = Json::array();
			for ( size_t i = 0; i < kept; ++i )
				list.push( pictureRecord( pictures[i] )
							   .set( "samples", pictures[i].texture.sampleCount )
							   .set( "memory", memoryName( pictures[i].texture.storageMode ) )
							   .set( "sizeBytes", pictures[i].bytes ) );
			return remote::ok( Json::object()
								   .set( "total", pictures.size() )
								   .set( "omitted", pictures.size() - kept )
								   .set( "totalBytes", totalBytes( pictures ) )
								   .set( "targets", std::move( list ) ) );
		} } );

	methods.add( Method{
		"render.textures",
		"Lists the textures the renderer samples, largest first: label, use, size in pixels, slices, mip "
		"levels, format and bytes. The previous district's fields are kept so that turning back costs nothing.",
		Access::Read, schema::object( { { "limit", limitOf( "textures" ), false } } ), schema::any(),
		[g]( const Json& params, Call& ) {
			std::vector<Picture> pictures;
			for ( id<MTLTexture> map : g->maps )
				addPicture( pictures, "material", map );
			for ( id<MTLTexture> stone : g->architecture.textures() )
				addPicture( pictures, "stone", stone );
			for ( const auto* cell : { &g->district, &g->lastDistrict } )
				for ( id<MTLTexture> field : { cell->bounce, cell->heavens, cell->gas, cell->cover } )
					addPicture( pictures, cell == &g->district ? "district" : "previous district", field );
			for ( id<MTLTexture> volume : g->crowns )
				addPicture( pictures, "hair", volume );
			for ( id<MTLTexture> volume : g->lengths )
				addPicture( pictures, "hair", volume );
			std::stable_sort( pictures.begin(), pictures.end(),
							  []( const Picture& a, const Picture& b ) { return a.bytes > b.bytes; } );
			const size_t kept =
				std::min( pictures.size(), static_cast<size_t>( params.at( "limit" ).integer( usualListed ) ) );
			Json list = Json::array();
			for ( size_t i = 0; i < kept; ++i ) {
				const id<MTLTexture> texture = pictures[i].texture;
				list.push( pictureRecord( pictures[i] )
							   .set( "slices", texture.depth * texture.arrayLength )
							   .set( "mips", texture.mipmapLevelCount )
							   .set( "sizeBytes", pictures[i].bytes ) );
			}
			return remote::ok( Json::object()
								   .set( "total", pictures.size() )
								   .set( "omitted", pictures.size() - kept )
								   .set( "totalBytes", totalBytes( pictures ) )
								   .set( "textures", std::move( list ) ) );
		} } );

	methods.add( Method{
		"render.quality",
		"Reads the picture this session was launched to draw, beyond what engine.info reports: drawable size, "
		"display rate, the size of each shadow map and the grid that sorts the street lamps. engine.info has "
		"the samples, ray backend and lighting mode.",
		Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
			const auto& options = g->runtimeConfig;
			const auto& grid = g->sharedConfig;
			return remote::ok(
				Json::object()
					.set( "displayHz", options.preferredFps )
					.set( "drawable", Json::object().set( "widthPx", g->width ).set( "heightPx", g->height ) )
					.set( "shadows", Json::object()
										 .set( "gasPx", options.shadowGasSize )
										 .set( "skyPx", options.shadowMoonSize )
										 .set( "windowPx", options.shadowWindowSize )
										 .set( "nearPx", options.shadowNearSize )
										 .set( "stormPx", options.shadowStormSize )
										 .set( "stormMade", g->stormDepth != nil ) )
					.set( "lightGrid", Json::object()
										   .set( "side", grid.lightGridSide )
										   .set( "pitchCm", grid.lightPitchCm )
										   .set( "reachCm", grid.lightReachCm ) ) );
		} } );

	methods.add( Method{
		"render.pipelines",
		"Reports the pipeline cache since launch: the render and compute pipelines it holds, how many came "
		"from the archive on disk (archiveHits), were compiled (archiveMisses) or were already built (reused), "
		"and what loading and compiling one cost. archiveUnsaved is true when the archive on disk lacks some "
		"of them. cacheBytes is the cache's own bookkeeping and not the GPU's code.",
		Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
			const auto& stream = g->pipelines->stream;
			const ::engine::streaming::ShaderTelemetry counts = stream.telemetry();
			const ::engine::streaming::ShaderMemoryFootprint held = stream.memoryFootprint();
			const auto cost = []( double medianUs, double p99Us ) {
				return Json::object()
					.set( "medianMs", rounded( medianUs * 1.e-3 ) )
					.set( "p99Ms", rounded( p99Us * 1.e-3 ) );
			};
			return remote::ok( Json::object()
								   .set( "render", held.renderPsoCount )
								   .set( "compute", held.computePsoCount )
								   .set( "archiveHits", counts.archiveHitCount )
								   .set( "archiveMisses", counts.archiveMissCount )
								   .set( "reused", counts.dedupHitCount )
								   .set( "fallbacks", counts.fallbackServeCount )
								   .set( "archiveUnsaved", stream.isArchiveDirty() )
								   .set( "cacheBytes", held.totalMetaBytes )
								   .set( "load", cost( counts.p50ArchiveHitUs, counts.p99ArchiveHitUs ) )
								   .set( "compile", cost( counts.p50ColdMissUs, counts.p99ColdMissUs ) ) );
		} } );
}

// --- The GPU's time --------------------------------------------------------------------------------

// The groups Engine::render splits a frame into when it is timed, in the order it draws them and by the
// names an export prints. The last is whatever its final command buffer holds.
struct FrameGroup {
	const char* name;
	const char* covers;
};
inline constexpr std::array<FrameGroup, 7> frameGroups{
	{ { "key", "Nell's pose and the gas lamps' shadow maps." },
	  { "moon", "The moon, sun and lightning shadow maps." },
	  { "clerestory", "The lit window's shadow maps." },
	  { "opaque", "The street, the characters and the sky." },
	  { "hair", "Hair, rain, mist and airborne particles." },
	  { "resolve", "Skin scattering, lens blur and reprojection." },
	  { "grade", "Rain on the lens, the film curve and the copy to the screen." } } };

[[nodiscard]] inline Json withTimes( Json record, std::vector<double> times ) {
	std::sort( times.begin(), times.end() );
	const bool any = !times.empty();
	record.set( "medianMs",
				any ? rounded( times[::FrameStats::percentileIndex( times.size(), 50 )], 1000. ) : Json() );
	record.set( "worstMs", any ? rounded( times.back(), 1000. ) : Json() );
	return record;
}

// Times the frames drawn while it lives. Engine::render then commits each group on its own and waits for
// the GPU before it encodes the next, as an export with --profile does.
template <class Game> class FrameTiming {
	using Clock = std::chrono::steady_clock;
	using Work = ::FrameStats::Commands;
	static_assert( frameGroups.size() == std::tuple_size_v<decltype( Game::stages )> + 1,
				   "frameGroups must follow the splits in Engine::render" );

public:
	FrameTiming( Game* game, const ToolDesk& desk, size_t wanted )
		: game_( game ), desk_( desk ), wanted_( wanted ) {
		game_->profile = true;
	}
	FrameTiming( const FrameTiming& ) = delete;
	FrameTiming& operator=( const FrameTiming& ) = delete;
	~FrameTiming() {
		game_->profile = false;
		game_->stages = {};
	}

	[[nodiscard]] std::optional<Reply> look( bool drawn ) {
		const Clock::time_point now = Clock::now();
		if ( !drawn ) {
			if ( now - lastDrawn_ < std::chrono::seconds( 2 ) )
				return std::nullopt;
			return remote::fail( remote::code::unavailable,
								 "No frame is being drawn, so none can be timed. The game window is hidden or "
								 "minimized. Bring it on screen and call again." );
		}
		lastDrawn_ = now;
		if ( game_->log ) {
			desk_.untimeRecording();
			return remote::fail( remote::code::refused,
								 "A recording started, so the timing was given up. Stop it and call again." );
		}
		const id<MTLCommandBuffer> last = desk_.lastCommands();
		[last waitUntilCompleted];
		// The frame before the first timed one can still be on the GPU, and would count in its times.
		if ( !std::exchange( alone_, true ) )
			return std::nullopt;
		std::array<id<MTLCommandBuffer>, frameGroups.size()> parts{};
		std::copy( game_->stages.begin(), game_->stages.end(), parts.begin() );
		parts.back() = last;
		Work work;
		for ( size_t i = 0; i < parts.size(); ++i ) {
			const id<MTLCommandBuffer> part = parts[i];
			if ( !part )
				continue;
			const double ms = work.add( Work::Render, part.GPUStartTime, part.GPUEndTime,
										part.status != MTLCommandBufferStatusCompleted );
			if ( ms > 0. )
				groups_[i].push_back( ms );
		}
		if ( work.errors )
			return remote::fail( remote::code::internalError,
								 "The GPU reported an error while a frame was being timed. Call again." );
		frames_.push_back( work.totalMs() );
		if ( frames_.size() < wanted_ )
			return std::nullopt;
		return remote::ok( report() );
	}

private:
	[[nodiscard]] Json report() const {
		Json groups = Json::array();
		for ( size_t i = 0; i < groups_.size(); ++i )
			groups.push( withTimes( Json::object().set( "group", frameGroups[i].name ), groups_[i] )
							 .set( "frames", groups_[i].size() )
							 .set( "covers", frameGroups[i].covers ) );
		return withTimes( Json::object().set( "frames", frames_.size() ), frames_ )
			.set( "groups", std::move( groups ) );
	}

	Game* game_;
	const ToolDesk& desk_;
	size_t wanted_;
	std::array<std::vector<double>, frameGroups.size()> groups_;
	std::vector<double> frames_;
	Clock::time_point lastDrawn_ = Clock::now();
	bool alone_ = false;
};

template <class Game> void timingMethods( remote::Registry& methods, Game* g, ToolDesk* desk ) {
	methods.add( Method{
		"render.profile",
		"Times each group of the frame's GPU work for a number of frames, then replies with the median and "
		"worst of each, and of the whole frame, in milliseconds. Each group's frames says how many of them it "
		"had work in. While it measures, the game waits for the GPU after every group, so it drops frames, and "
		"those count in frame.stats. Only a review session allows it, and not while a recording is running.",
		Access::Write, schema::object( { { "frames", schema::integer( 1, 60, "How many frames to time." ) } } ),
		schema::any(), [g, desk]( const Json& params, Call& call ) {
			if ( Reply gate = permitted( g, { "time its frames", "timing its frames" } ); !gate )
				return gate;
			if ( desk->busy( "render.profile" ) )
				return remote::fail( remote::code::busy,
									 "Frames are already being timed. Wait for that reply." );
			const auto frames = static_cast<size_t>( params.at( "frames" ).integer() );
			const auto timing = std::make_shared<FrameTiming<Game>>( g, *desk, frames );
			desk->wait( "render.profile", call.defer(),
						[timing]( bool drawn ) { return timing->look( drawn ); } );
			return remote::ok();
		} } );
}

// --- Recordings ------------------------------------------------------------------------------------

// The R key as this file last pressed it, and how many events had reached a tick by then.
struct RecordPress {
	double seconds = 0.;
	uint64_t consumed = 0;
};

// Goes through the queue the keyboard uses, so the edge lands on a tick as it does in play.
[[nodiscard]] inline RecordPress pressRecord( ::orra::Controls& controls ) {
	const double now = NSProcessInfo.processInfo.systemUptime;
	const RecordPress press{ now, controls.stats().consumed };
	controls.key( now, ControlsConfig::record, true );
	controls.key( now + 1.e-4, ControlsConfig::record, false );
	return press;
}

// Whether that press still waits for a tick, which it does for as long as the simulation is paused. The
// controls keep a receipt for every event a tick has taken, for as many events as their queue holds.
[[nodiscard]] inline bool waitsForTick( const ::orra::Controls& controls,
										const std::optional<RecordPress>& press ) {
	if ( !press )
		return false;
	const uint64_t since = controls.stats().consumed - press->consumed;
	if ( since > controls.capacity )
		return false;
	for ( size_t i = 0; i < since; ++i ) {
		const ::orra::Controls::Event& event = controls.recent( i ).event;
		if ( event.kind == ::orra::Controls::Kind::Key && event.code == ControlsConfig::record &&
			 event.seconds == press->seconds )
			return false;
	}
	return true;
}

template <class Game>
[[nodiscard]] Json takeState( const Game* g, const ::orra::Controls& controls, const ToolDesk& desk,
							  const std::optional<RecordPress>& press ) {
	const bool running = g->log != nullptr;
	const size_t ticks = running ? g->log->size() : 0;
	std::error_code ignored;
	const std::filesystem::path movie =
		desk.movie().empty() ? std::filesystem::path() : std::filesystem::absolute( desk.movie(), ignored );
	return Json::object()
		.set( "recording", running )
		.set( "pending", waitsForTick( controls, press ) )
		.set( "seconds", rounded( static_cast<double>( ticks ) / ::engine::core::SimulationHz, 100. ) )
		.set( "ticks", ticks )
		.set( "pictures", ::orra::recording::pictures( ticks ) )
		.set( "limitSeconds", ::orra::recording::maxSeconds )
		.set( "movie", movie.empty() ? Json() : Json( movie.string() ) )
		.set( "written", !running && !movie.empty() && std::filesystem::exists( movie, ignored ) )
		.set( "allowed", adjustable( g ) );
}

template <class Game>
void takeMethods( remote::Registry& methods, Game* g, ::orra::Controls* controls, ToolDesk* desk ) {
	const auto press = std::make_shared<std::optional<RecordPress>>();

	methods.add( Method{
		"take.status",
		"Reads the recording the R key starts and stops: whether one is running, its length so far, how many "
		"60 Hz pictures it will make and the path of its movie, or of the last one. written says whether that "
		"movie is complete, pending whether a start or stop still waits for a tick, and allowed whether "
		"take.start may be called.",
		Access::Read, schema::nothing(), schema::any(), [g, controls, desk, press]( const Json&, Call& ) {
			return remote::ok( takeState( g, *controls, *desk, *press ) );
		} } );

	methods.add( Method{
		"take.start",
		"Starts recording every simulation tick, as the R key does, and replies once it runs, with the path "
		"its movie will have. While the simulation is paused the reply has recording false and pending true, "
		"and the recording starts with the next tick. It stops by itself after " +
			std::to_string( ::orra::recording::maxSeconds ) + " seconds. Only a review session allows it.",
		Access::Write, schema::nothing(), schema::any(), [g, controls, desk, press]( const Json&, Call& call ) {
			if ( Reply gate = permitted( g, { "start a recording", "starting another" } ); !gate )
				return gate;
			if ( waitsForTick( *controls, *press ) )
				return remote::fail( remote::code::busy,
									 "A start or stop is already waiting for the next tick. If the simulation "
									 "is paused, call sim.resume or sim.step, then take.status." );
			*press = pressRecord( *controls );
			const auto asked = std::chrono::steady_clock::now();
			desk->wait(
				"take.start", call.defer(), [g, controls, desk, press, asked]( bool ) -> std::optional<Reply> {
					if ( !g->log ) {
						if ( std::chrono::steady_clock::now() - asked < std::chrono::milliseconds( 500 ) )
							return std::nullopt;
						if ( !waitsForTick( *controls, *press ) )
							return remote::fail( remote::code::internalError,
												 "The recording did not keep running. The game's log says "
												 "why." );
					}
					return remote::ok( takeState( g, *controls, *desk, *press ) );
				} );
			return remote::ok();
		} } );

	methods.add( Method{
		"take.stop",
		"Stops the recording and writes its movie. The reply comes first, with the movie's path. Then the game "
		"stands still and answers nothing while it draws and encodes every picture, which can take minutes. "
		"The file appears under that path once it is complete. While the simulation is paused the recording "
		"stops with the next tick. Only a review session allows it.",
		Access::Write, schema::nothing(), schema::any(), [g, controls, desk, press]( const Json&, Call& ) {
			// A recording under way is the usual reason to refuse. Here it is what the call is for.
			if ( !g->review || g->checkpoint.enabled() )
				return permitted( g, { "stop a recording", "stopping it" } );
			if ( waitsForTick( *controls, *press ) )
				return remote::fail( remote::code::busy,
									 "A start or stop is already waiting for the next tick. If the simulation "
									 "is paused, call sim.resume or sim.step, then take.status." );
			if ( !g->log )
				return remote::fail( remote::code::unavailable,
									 "Nothing is being recorded. Call take.start first." );
			*press = pressRecord( *controls );
			return remote::ok( takeState( g, *controls, *desk, *press ) );
		} } );
}

// --- Settings --------------------------------------------------------------------------------------

// A path as it reads from the project folder, which is where the game runs.
[[nodiscard]] inline std::string fromProject( std::string path ) {
	static const std::string root = std::filesystem::current_path().string() + "/";
	if ( path.starts_with( root ) )
		path.erase( 0, root.size() );
	return path;
}

// One source of a module's settings. The registry applies the kinds in this order, and a later source wins
// key by key.
struct Source {
	enum Kind : uint8_t { Default, Preset, Project, Session, Count };
	Kind kind = Default;
	std::string path;
	std::string sha256;
	bool operator==( const Source& ) const = default;
};

struct Module {
	std::string key;
	std::vector<Source> sources;
};

// Every module a registry holds, by name, with its sources in the order they were applied. The registry
// lists the files it read and leaves out patches from a preset catalog, so those are put back in their place.
[[nodiscard]] inline std::vector<Module> modulesOf( const ConfigRegistry& registry ) {
	const auto presets = registry.presetLayers();
	const std::filesystem::path project =
		::engine::core::detail::discoverConfigRoot( registry.rootOverride() ) / projectOverrides;
	std::vector<Module> modules;
	for ( const ::engine::core::ConfigSources& held : registry.sourceSnapshot() ) {
		Module entry{ held.key, {} };
		size_t next = 0;
		const auto take = [&]( Source::Kind kind ) {
			const auto& input = held.inputs[next++];
			entry.sources.push_back( Source{ kind,
											 input.file.empty() ? std::string( "set by the running program" )
																: fromProject( input.file.string() ),
											 input.fingerprint } );
		};
		const auto takeFrom = [&]( Source::Kind kind, const std::filesystem::path& folder ) {
			const std::string prefix = folder.string() + "/";
			while ( next < held.inputs.size() && held.inputs[next].file.string().starts_with( prefix ) )
				take( kind );
		};
		if ( !held.inputs.empty() )
			take( Source::Default );
		if ( presets ) {
			for ( const ::engine::core::ConfigPresetLayer& preset : *presets ) {
				if ( !preset.modules ) {
					takeFrom( Source::Preset, preset.manifest.file.parent_path() );
					continue;
				}
				const std::string wanted = held.module.generic_string();
				if ( std::any_of( preset.modules->begin(), preset.modules->end(),
								  [&wanted]( const auto& patch ) {
									  return wanted == "Engine/Config/" + patch.moduleRelPath;
								  } ) )
					entry.sources.push_back(
						Source{ Source::Preset, fromProject( preset.manifest.file.string() ) + "#" + preset.id,
								preset.manifest.fingerprint } );
			}
		}
		takeFrom( Source::Project, project );
		while ( next < held.inputs.size() )
			take( Source::Session );
		modules.push_back( std::move( entry ) );
	}
	std::sort( modules.begin(), modules.end(),
			   []( const Module& a, const Module& b ) { return a.key < b.key; } );
	return modules;
}

template <class Game> void settingsMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"config.sources",
		"Lists the settings modules this session loaded, by name, with the files behind each in the order they "
		"were applied: default, presets, project, session. A later one wins key by key. layers counts them, "
		"and sha256 holds one hash for each in that order.",
		Access::Read, schema::object( { { "limit", limitOf( "modules" ), false } } ), schema::any(),
		[g]( const Json& params, Call& ) {
			const std::vector<Module> modules = modulesOf( *g->configRegistry );
			const size_t kept =
				std::min( modules.size(), static_cast<size_t>( params.at( "limit" ).integer( usualListed ) ) );
			Json list = Json::array();
			for ( size_t i = 0; i < kept; ++i ) {
				// One column for each kind keeps a record flat enough to read as a row.
				std::array<std::string, Source::Count> paths;
				Json hashes = Json::array();
				for ( const Source& source : modules[i].sources ) {
					std::string& path = paths[source.kind];
					path += ( path.empty() ? "" : ", " ) + source.path;
					hashes.push( source.sha256 );
				}
				list.push( Json::object()
							   .set( "module", modules[i].key )
							   .set( "layers", modules[i].sources.size() )
							   .set( "default", paths[Source::Default] )
							   .set( "presets", paths[Source::Preset] )
							   .set( "project", paths[Source::Project] )
							   .set( "session", paths[Source::Session] )
							   .set( "sha256", std::move( hashes ) ) );
			}
			return remote::ok( Json::object()
								   .set( "total", modules.size() )
								   .set( "omitted", modules.size() - kept )
								   .set( "modules", std::move( list ) ) );
		} } );
}

// What a launch reads after projectRegistry() has read the preset selection and the preset library, in the
// order Engine's members read it. config.check names any module this leaves out as unread.
template <class Game>
using LaunchSettings =
	std::tuple<::engine::core::AllCoreRuntimeConfig, ::engine::jobs::JobsConfig,
			   ::engine::streaming::ShaderStreamerConfig, typename Game::Options, SharedConfig,
			   ::orra::Checkpoint::Journal, ::engine::telemetry::ProfilerConfig, ControlsConfig,
			   ::engine::input::InputActionSystemConfig,
			   ::engine::input::frontier::AdaptiveHapticsAndSubframeInputConfig, FrameStatsConfig,
			   ::game::orra::audio::SoundConfig, ::game::orra::audio::RainSoundConfig,
			   ::game::orra::audio::ThunderSoundConfig, ::engine::audio::SpatialAudioEngineConfig,
			   ::orra::WitnessSettings, ::game::orra::city::CityConfig, ::orra::doves::DoveSettings,
			   ::orra::rats::RatSettings, remote::ServerConfig>;

template <class... Settings>
void readAll( std::type_identity<std::tuple<Settings...>>, ConfigRegistry& registry,
			  std::vector<ConfigError>& problems ) {
	const auto read = [&problems]( auto loaded ) {
		if ( !loaded )
			problems.push_back( std::move( loaded ).error() );
	};
	( read( Settings::loadDefaultConfig( registry ) ), ... );
}

// A problem that has no file and line of its own.
[[nodiscard]] inline ConfigError plainProblem( std::string key, std::string message ) {
	return ConfigError{
		::engine::core::ConfigErrorCode::RangeViolation, {}, std::move( key ), 0, 0, std::move( message ) };
}

// The registry a new launch would start from. When the preset selection itself is refused the launch stops
// there. The other modules are then read without presets, so that their problems show as well.
[[nodiscard]] inline std::shared_ptr<ConfigRegistry> launchRegistry( ::engine::core::ConfigFingerprint identify,
																	 std::vector<ConfigError>& problems ) {
	try {
		return projectRegistry( identify );
	} catch ( const ::engine::core::ConfigException& refused ) {
		problems.push_back( refused.error() );
	} catch ( const std::exception& refused ) {
		problems.push_back( plainProblem( "presets", refused.what() ) );
	}
	return std::make_shared<ConfigRegistry>( std::filesystem::path(), identify, projectOverrides );
}

// Reads everything in a registry of its own, so it may run on any thread. running is what the session loaded.
template <class Game>
[[nodiscard]] Json checkSettings( ::engine::core::ConfigFingerprint identify,
								  const std::vector<Module>& running ) {
	std::vector<ConfigError> problems;
	const std::shared_ptr<ConfigRegistry> registry = launchRegistry( identify, problems );
	readAll( std::type_identity<LaunchSettings<Game>>{}, *registry, problems );
	// Two rules the launch enforces outside the modules' own readers.
	if ( const auto* pace = registry->tryGet<FrameStatsConfig>();
		 pace && pace->simulationHz != ::engine::core::SimulationHz )
		problems.push_back( plainProblem(
			"simulation_hz", "Game/Runtime/FrameStats must match the simulation's " +
								 std::to_string( ::engine::core::SimulationHz ) + " ticks a second." ) );
	if ( const auto* sound = registry->tryGet<::engine::audio::SpatialAudioEngineConfig>();
		 sound && sound->defaultSampleRateHz != ::orra::ambience::rate )
		problems.push_back( plainProblem( "default_sample_rate_hz",
										  "Engine/Audio/SpatialAudioEngine must match the game's 48000 Hz." ) );

	Json listed = Json::array();
	for ( const ConfigError& problem : problems )
		listed.push(
			Json::object()
				.set( "file", problem.filePath.empty() ? Json() : Json( fromProject( problem.filePath ) ) )
				.set( "line", problem.line ? Json( problem.line ) : Json() )
				.set( "key", problem.keyPath )
				.set( "message", problem.message ) );

	const std::vector<Module> found = modulesOf( *registry );
	Json changed = Json::array(), unread = Json::array();
	for ( const Module& before : running ) {
		const auto now = std::find_if( found.begin(), found.end(),
									   [&before]( const Module& each ) { return each.key == before.key; } );
		if ( now == found.end() )
			unread.push( before.key );
		else if ( now->sources != before.sources )
			changed.push( before.key );
	}
	return Json::object()
		.set( "valid", problems.empty() )
		.set( "modules", found.size() )
		.set( "problems", std::move( listed ) )
		.set( "changed", std::move( changed ) )
		.set( "unread", std::move( unread ) );
}

template <class Game> void checkMethods( remote::Registry& methods, Game* g, ToolDesk* desk ) {
	methods.add( Method{
		"config.check",
		"Reads the project's settings again from disk, as a new launch would, and lists every problem that "
		"would stop one: file, line, key and what is wrong. The running session keeps its own. A module "
		"reports only the first problem it meets, so check again after fixing it. changed names the modules a "
		"relaunch would read differently and unread those this session loaded that could not be read. The "
		"whole preset library is read on another thread, so play goes on and the reply takes a moment.",
		Access::Read,
		schema::object(
			{ { "scope", schema::choice( { "loaded" }, "Which modules to read: the ones a launch of "
													   "the game loads." ) } } ),
		schema::any(), [g, desk]( const Json&, Call& call ) {
			if ( desk->busy( "config.check" ) )
				return remote::fail( remote::code::busy,
									 "The settings are already being read. Wait for that reply." );
			const ConfigRegistry& session = *g->configRegistry;
			const auto answer = std::make_shared<std::future<Json>>( std::async(
				std::launch::async, [identify = session.fingerprintFunction(), running = modulesOf( session )] {
					Json checked;
					@autoreleasepool {
						checked = checkSettings<Game>( identify, running );
					}
					return checked;
				} ) );
			desk->wait( "config.check", call.defer(), [answer]( bool ) -> std::optional<Reply> {
				if ( answer->wait_for( std::chrono::seconds( 0 ) ) != std::future_status::ready )
					return std::nullopt;
				return remote::ok( answer->get() );
			} );
			return remote::ok();
		} } );
}

} // namespace detail::tools

// Registers every method in this file. Called once, when the game first serves remote calls. The ones that
// need the window, or finish later than the call, are left out when there is no desk to finish them.
template <class Game>
void bindTools( remote::Registry& methods, Game* g, ::orra::Controls* controls, ToolDesk* desk = nullptr ) {
	detail::tools::pictureMethods( methods, g );
	detail::tools::settingsMethods( methods, g );
	if ( !desk )
		return;
	detail::tools::timingMethods( methods, g, desk );
	detail::tools::takeMethods( methods, g, controls, desk );
	detail::tools::checkMethods( methods, g, desk );
}

} // namespace game::orra::runtime
