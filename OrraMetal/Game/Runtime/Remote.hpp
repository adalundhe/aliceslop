#pragma once

// The engine's remote protocol bound to the live game.
//
// Nothing here runs unless ORRA_REMOTE is set, so an ordinary launch, a timed test and an export behave
// exactly as they did before this file existed. Every method runs on the main thread between simulation
// ticks. Simulation input goes through Controls, which puts it on the command tape. Pause and step change
// when ticks run and never what a tick computes.

#import <AppKit/AppKit.h>
#import <GameController/GameController.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Engine/Remote/Server.hpp"
#include "Game/Characters/Nell/PlayerIntent.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/Enemies/Procession.hpp"
#include "Game/Runtime/Controls.hpp"
#include "Game/Runtime/Inspect.hpp"
#include "Game/Runtime/RemoteCharacter.hpp"
#include "Game/Runtime/RemotePause.hpp"
#include "Game/Runtime/RemotePhysics.hpp"
#include "Game/Runtime/RemoteTools.hpp"
#include "Game/Runtime/RemoteValues.hpp"
#include "Game/Runtime/RemoteViews.hpp"
#include "Game/Runtime/RemoteWorld.hpp"
#include "Game/Runtime/RenderSettings.hpp"
#include "Game/Runtime/StartMark.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <unistd.h>
#include <utility>
#include <vector>

namespace game::orra::runtime {

namespace remote = ::engine::remote;
using remote::Json;
using remote::Reply;

class Remote {
public:
	// Resolve the opt-in service before Shot seals the registry. Offline
	// exports and timed routes never open a remote control socket.
	static void prepare( ::engine::core::ConfigRegistry& registry ) {
		const char* wanted = std::getenv( "ORRA_REMOTE" );
		if ( wanted && *wanted && std::string_view( wanted ) != "0" )
			(void)::engine::core::requireConfigOrThrow( remote::ServerConfig::loadDefaultConfig( registry ) );
	}

	// Null unless the launch asked for remote control. A socket that cannot be opened is reported and
	// play goes on without it.
	template <class View> [[nodiscard]] static std::unique_ptr<Remote> open( View* view ) {
		const char* wanted = std::getenv( "ORRA_REMOTE" );
		if ( !wanted || !*wanted || std::string_view( wanted ) == "0" )
			return nullptr;
		std::error_code ignored;
		const std::filesystem::path root = std::filesystem::current_path( ignored );
		const std::filesystem::path socket = std::string_view( wanted ) == "1"
												 ? root / "Saved" / "OrraMetal" / "Remote" / "engine.sock"
												 : std::filesystem::path( wanted );
		const auto& config = view->game->configRegistry->template get<remote::ServerConfig>();
		auto opened = remote::Server::open( socket, config,
											Json::object()
												.set( "engine", "OrraMetal" )
												.set( "game", "Saint Orra" )
												.set( "pid", static_cast<int64_t>( ::getpid() ) )
												.set( "root", root.string() )
												.set( "socket", socket.string() ) );
		if ( !opened ) {
			std::fprintf( stderr, "Remote control is off: %s\n", opened.error().message.c_str() );
			return nullptr;
		}
		std::unique_ptr<Remote> made(
			new Remote( std::move( opened ).value(), socket.string(), root.string() ) );
		made->attach( view );
		std::fprintf( stderr, "Remote control listening on %s\n", socket.c_str() );
		return made;
	}

	Remote( const Remote& ) = delete;
	Remote& operator=( const Remote& ) = delete;

	~Remote() {
		finish( uptime() );
		if ( monitor_ )
			[NSEvent removeMonitor:monitor_];
		if ( heartbeat_ )
			dispatch_source_cancel( heartbeat_ );
	}

	// Ends this session's part in the input at one instant, before the last of it is taken in. What was to be
	// let go by then is let go, at the times that were asked for. After a pause the clock starts again there,
	// since the shutdown drain would otherwise play the whole paused interval. That holds for a resume too,
	// until a frame has taken it up. Whoever ends the session calls it with the instant the drain runs
	// through. Without that call it is the moment the remote goes.
	void finish( double when ) {
		if ( const auto last = std::exchange( finish_, nullptr ) )
			last( when );
	}

	// Called once per drawn frame before the tick loop. Runs queued calls, then says whether simulation
	// ticks may run this frame.
	template <class Game> [[nodiscard]] bool admit( Game& game, ::orra::Controls& controls, double now ) {
		if ( !bound_ )
			bind( game, controls );
		lastFrame_ = now;
		server_->pump();
		release( controls, now );
		if ( !pause_.on() ) {
			if ( pause_.wake() ) {
				if ( !rebase( controls, now, game.ticks ) ) {
					(void)pause_.set( true );
					return false;
				}
				attachStick_();
			}
			lastRun_ = now;
			return true;
		}
		if ( !stepRemaining_ )
			return false;
		// A step runs as many ticks as fit in one draw. The clock restarts just far enough back for
		// exactly that many to be due, which needs that much wall time since ticks last ran.
		const uint64_t chunk = std::min<uint64_t>( stepRemaining_, controls.ticksPerDraw );
		const double begin = now - ( static_cast<double>( chunk ) + .5 ) / ::engine::core::SimulationHz;
		if ( begin < lastRun_ )
			return false;
		if ( !rebase( controls, begin, game.ticks ) ) {
			endStep( remote::fail( remote::code::unavailable, "The input clock could not be restarted." ) );
			return false;
		}
		stepRemaining_ -= chunk;
		lastRun_ = now;
		return true;
	}

	// A paused view, including single-step, shows the exact tick endpoint.
	[[nodiscard]] bool paused() const noexcept { return pause_.on(); }

	// True while a capture waits for the next frame, which must then render to the readable target.
	[[nodiscard]] bool wantsFrame() const noexcept { return captureTicket_ != 0; }

	// Called once per drawn frame after it was submitted.
	template <class Game> void frame( Game& game, bool readback, double displayRate ) {
		displayRate_ = displayRate;
		if ( captureTicket_ && readback ) {
			const uint64_t ticket = std::exchange( captureTicket_, 0 );
			try {
				const std::string path = capturePath( game.frame );
				(void)game.save( path );
				server_->resolve( ticket, remote::ok( Json::object()
														  .set( "path", path )
														  .set( "width", game.width )
														  .set( "height", game.height )
														  .set( "frame", game.frame )
														  .set( "tick", game.ticks ) ) );
				prune();
			} catch ( const std::exception& problem ) {
				server_->resolve(
					ticket, remote::fail( remote::code::internalError,
										  std::string( "The frame could not be saved: " ) + problem.what() ) );
			}
		}
		if ( stepTicket_ && !stepRemaining_ && game.ticks >= stepTarget_ ) {
			endStep( remote::ok( Json::object().set( "ticks", game.ticks ).set( "stepped", stepCount_ ) ) );
			announce( game.ticks );
		}
		if ( server_->wanted( tickTopic_ ) && lastFrame_ - lastTick_ >= .1 ) {
			lastTick_ = lastFrame_;
			server_->publish( tickTopic_, Json::object()
											  .set( "frame", game.frame )
											  .set( "ticks", game.ticks )
											  .set( "framesPerSecond", rounded( displayRate, 10. ) )
											  .set( "paused", pause_.on() ) );
		}
		desk_.run( *server_, true );
	}

private:
	enum class Held : uint8_t { Key, Shift, Stick };
	struct Release {
		double due = 0;
		Held kind = Held::Key;
		uint16_t code = 0;
	};

	static constexpr size_t keptCaptures = 12;

	static constexpr std::array<const char*, ::orra::PlayerIntent::count> actionNames{
		"crouch",  "traverse", "stow",	"roll",	 "step",	  "cut",
		"backCut", "sweep",	   "lunge", "point", "guardLeft", "guardRight" };

	Remote( std::unique_ptr<remote::Server> server, std::string socket, std::string root )
		: server_( std::move( server ) ), socket_( std::move( socket ) ), root_( std::move( root ) ) {
		tickTopic_ = server_->registry().add(
			remote::Topic{ "frame.tick", "Sent about ten times a second while frames are drawn.",
						   remote::schema::any( "frame, ticks, framesPerSecond and paused." ) } );
		stateTopic_ = server_->registry().add(
			remote::Topic{ "sim.state", "Sent when the simulation pauses, resumes or finishes a step.",
						   remote::schema::any( "paused and ticks." ) } );
		layoutTopic_ = server_->registry().add(
			remote::Topic{ "studio.layout", "Sent when a client asks the Studio panels to arrange themselves.",
						   remote::schema::any( "The fields given to studio.arrange." ) } );
	}

	[[nodiscard]] static double uptime() { return NSProcessInfo.processInfo.systemUptime; }

	// --- The window --------------------------------------------------------------------------------

	template <class View> void attach( View* view ) {
		view_ = view;
		sound_ = &view->sound;
		desk_.attach( view );
		__weak View* weak = view;
		quit_ = [weak] {
			dispatch_async( dispatch_get_main_queue(), ^{
			  View* strong = weak;
			  if ( strong )
				  [strong stopPlay];
			} );
		};
		detachStick_ = [weak] {
			View* strong = weak;
			if ( !strong )
				return;
			if ( strong->inputHost )
				strong->inputHost->detach();
		};
		attachStick_ = [weak] {
			View* strong = weak;
			if ( strong && strong->inputHost && strong->inputHub && !strong->inputHost->isAttached() )
				strong->inputHost->attach( *strong->inputHub );
		};

		Remote* owner = this;
		const NSEventMask mask = NSEventMaskKeyDown | NSEventMaskKeyUp | NSEventMaskFlagsChanged |
								 NSEventMaskLeftMouseDown | NSEventMaskLeftMouseDragged |
								 NSEventMaskScrollWheel;
		monitor_ = [NSEvent addLocalMonitorForEventsMatchingMask:mask
														 handler:^NSEvent*( NSEvent* event ) {
														   return owner->filter( event );
														 }];
		// Frames stop when the window is hidden. Calls must still be answered, so a slow timer pumps the
		// queue whenever frames have not.
		heartbeat_ = dispatch_source_create( DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_main_queue() );
		dispatch_source_set_timer( heartbeat_, dispatch_time( DISPATCH_TIME_NOW, 100 * NSEC_PER_MSEC ),
								   100 * NSEC_PER_MSEC, 20 * NSEC_PER_MSEC );
		dispatch_source_set_event_handler( heartbeat_, ^{
		  owner->idle();
		} );
		dispatch_resume( heartbeat_ );
	}

	void idle() {
		const double now = uptime();
		if ( now - lastFrame_ < .25 )
			return;
		server_->pump();
		if ( captureTicket_ && now - captureAsked_ > 2. ) {
			server_->resolve(
				std::exchange( captureTicket_, 0 ),
				remote::fail( remote::code::unavailable,
							  "No frame is being drawn, so none can be captured. The game window is hidden "
							  "or minimized. Bring it on screen and call again." ) );
		}
		if ( stepTicket_ &&
			 now - stepAsked_ > 2. + static_cast<double>( stepCount_ ) / ::engine::core::SimulationHz ) {
			stepRemaining_ = 0;
			endStep( remote::fail( remote::code::unavailable,
								   "No frame is being drawn, so the simulation cannot step. The game window is "
								   "hidden or minimized. Bring it on screen and call again." ) );
		}
		desk_.run( *server_, false );
	}

	// While paused the game must not collect input it cannot consume. Keys aimed at the play view are
	// dropped. A drag or scroll over it still moves the camera, so a paused scene can be looked around.
	[[nodiscard]] NSEvent* filter( NSEvent* event ) {
		NSView* view = view_;
		if ( !pause_.on() || !view || event.window != view.window )
			return event;
		switch ( event.type ) {
			case NSEventTypeKeyDown:
			case NSEventTypeKeyUp:
			case NSEventTypeFlagsChanged:
				if ( view.window.firstResponder != view )
					return event;
				// A Command shortcut belongs to the application, not the player: quitting, or a tool
				// attached to this window. The menu gets it; the play view still does not.
				if ( event.type == NSEventTypeKeyDown &&
					 ( event.modifierFlags & NSEventModifierFlagCommand ) ) {
					[NSApp.mainMenu performKeyEquivalent:event];
					return nil;
				}
				// Escape still ends the session.
				return event.type == NSEventTypeKeyDown && event.keyCode == ControlsConfig::escape ? event
																								   : nil;
			case NSEventTypeLeftMouseDown:
				dragOnView_ = [view.window.contentView hitTest:event.locationInWindow] == view;
				return event;
			case NSEventTypeLeftMouseDragged:
				if ( !dragOnView_ )
					return event;
				if ( orbit_ )
					orbit_( event.deltaX, event.deltaY );
				return nil;
			case NSEventTypeScrollWheel:
				if ( [view.window.contentView hitTest:event.locationInWindow] != view )
					return event;
				if ( dolly_ )
					dolly_( event.scrollingDeltaY );
				return nil;
			default:
				return event;
		}
	}

	[[nodiscard]] Reply loadStudio() {
		if ( studio_ )
			return remote::ok( Json::object().set( "loaded", true ).set( "already", true ) );
		const std::string library = root_ + "/Saved/OrraMetal/Studio/libOrraStudioOverlay.dylib";
		void* image = ::dlopen( library.c_str(), RTLD_NOW | RTLD_LOCAL );
		if ( !image ) {
			const char* why = ::dlerror();
			return remote::fail( remote::code::unavailable, "The Studio overlay could not be loaded from " +
																library + ": " +
																( why ? why : "unknown error" ) +
																". Build it with OrraMetal/Studio/build.sh." );
		}
		using Attach = void ( * )( void* window, void* view, const char* socket, const char* root );
		const auto attachOverlay = reinterpret_cast<Attach>( ::dlsym( image, "orra_studio_attach" ) );
		NSView* view = view_;
		if ( !attachOverlay || !view || !view.window ) {
			return remote::fail(
				remote::code::unavailable,
				"The Studio overlay has no orra_studio_attach entry, or the game has no window." );
		}
		attachOverlay( (__bridge void*)view.window, (__bridge void*)view, socket_.c_str(), root_.c_str() );
		studio_ = true;
		return remote::ok( Json::object().set( "loaded", true ) );
	}

	// --- The clock ---------------------------------------------------------------------------------

	[[nodiscard]] static bool rebase( ::orra::Controls& controls, double when, uint64_t tick ) {
		try {
			controls.start( when, tick );
			return true;
		} catch ( const std::exception& problem ) {
			std::fprintf( stderr, "Remote control could not restart the input clock: %s\n", problem.what() );
			return false;
		}
	}

	void setPaused( bool on, ::orra::Controls& controls ) {
		if ( !pause_.set( on ) )
			return;
		if ( on ) {
			// Held keys and the stick are let go, as when the window loses focus. Nothing new is
			// collected until play resumes.
			controls.blur( uptime() );
			releases_.clear();
			detachStick_();
		} else {
			stepRemaining_ = 0;
		}
	}

	void endStep( Reply reply ) {
		if ( stepTicket_ )
			server_->resolve( std::exchange( stepTicket_, 0 ), std::move( reply ) );
		stepRemaining_ = 0;
	}

	void announce( uint64_t ticks ) {
		if ( server_->wanted( stateTopic_ ) )
			server_->publish( stateTopic_,
							  Json::object().set( "paused", pause_.on() ).set( "ticks", ticks ) );
	}

	// --- Input -------------------------------------------------------------------------------------

	void release( ::orra::Controls& controls, double now ) {
		for ( size_t i = 0; i < releases_.size(); ) {
			if ( releases_[i].due > now ) {
				++i;
				continue;
			}
			// Keep the requested edge time even when draws are delayed.
			const Release done = releases_[i];
			releases_.erase( releases_.begin() + static_cast<std::ptrdiff_t>( i ) );
			if ( done.kind == Held::Key )
				controls.key( done.due, done.code, false );
			else if ( done.kind == Held::Shift )
				controls.shift( done.due, false );
			else
				controls.stick( done.due, 0.f, 0.f );
		}
	}

	// --- Captures ----------------------------------------------------------------------------------

	[[nodiscard]] std::string capturePath( unsigned frameNumber ) const {
		const std::filesystem::path folder =
			std::filesystem::path( root_ ) / "Saved" / "OrraMetal" / "Remote" / "Captures";
		std::filesystem::create_directories( folder );
		return ( folder / ( "frame-" + std::to_string( frameNumber ) + ".png" ) ).string();
	}

	// Full-size frames are large, so only the most recent few are kept.
	void prune() const {
		std::error_code ignored;
		const std::filesystem::path folder =
			std::filesystem::path( root_ ) / "Saved" / "OrraMetal" / "Remote" / "Captures";
		std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> found;
		for ( const auto& entry : std::filesystem::directory_iterator( folder, ignored ) ) {
			const std::string name = entry.path().filename().string();
			if ( name.starts_with( "frame-" ) && name.ends_with( ".png" ) )
				found.emplace_back( entry.last_write_time( ignored ), entry.path() );
		}
		if ( found.size() <= keptCaptures )
			return;
		std::sort( found.begin(), found.end() );
		for ( size_t i = 0; i + keptCaptures < found.size(); ++i )
			std::filesystem::remove( found[i].second, ignored );
	}

	// --- Methods -----------------------------------------------------------------------------------

	template <class Game> [[nodiscard]] Json status( const Game& game ) const {
		simd_float3 feet = game.rig.position;
		feet.z = game.rig.supportZ();
		return Json::object()
			.set( "ticks", game.ticks )
			.set( "seconds",
				  rounded( static_cast<double>( game.ticks ) / ::engine::core::SimulationHz, 1000. ) )
			.set( "frame", game.frame )
			.set( "paused", pause_.on() )
			.set( "stepping", stepRemaining_ )
			.set( "drawing", uptime() - lastFrame_ < .25 )
			.set( "session", game.review ? "review" : "campaign" )
			.set( "recording", game.log != nullptr )
			.set( "district", ::orra::City::district( feet ) )
			.set( "place", game.place )
			.set( "framesPerSecond", rounded( displayRate_, 10. ) )
			.set( "drawable", Json::object().set( "width", game.width ).set( "height", game.height ) )
			.set( "samples", game.samples )
			.set( "clients", static_cast<int64_t>( server_->clients() ) )
			.set( "studio", studio_ )
			.set( "fault", fault_.empty() ? Json() : Json( fault_ ) );
	}

	template <class Game> void bind( Game& game, ::orra::Controls& controls ) {
		namespace schema = remote::schema;
		using remote::Access;
		using remote::Call;
		using remote::Method;
		Game* g = &game;
		::orra::Controls* c = &controls;
		remote::Registry& methods = server_->registry();
		bound_ = true;
		const ControlsConfig& tuning = c->profile;
		finish_ = [this, g, c]( double when ) {
			release( *c, when );
			if ( pause_.stale() )
				(void)rebase( *c, when, g->ticks );
		};

		orbit_ = [g, c]( double dx, double dy ) {
			c->profile.orbit( *g, static_cast<float>( dx ), static_cast<float>( dy ) );
		};
		dolly_ = [g, c]( double dy ) { c->profile.dolly( *g, static_cast<float>( dy ) ); };

		methods.add( Method{ "engine.status",
							 "Reports the running game: tick count, place, session kind, whether it is paused, "
							 "recording or drawing, frame rate and drawable size. Start here.",
							 Access::Read, schema::nothing(), schema::any(),
							 [this, g]( const Json&, Call& ) { return remote::ok( status( *g ) ); } } );

		methods.add( Method{ "engine.quit", "Ends the session cleanly, as the Escape key does.",
							 Access::Destructive, schema::nothing(), schema::any(),
							 [this]( const Json&, Call& ) {
								 quit_();
								 return remote::ok( Json::object().set( "quitting", true ) );
							 } } );

		methods.add(
			Method{ "sim.pause",
					"Stops simulation ticks. Frames keep drawing and the camera can still be moved. Held "
					"keys are let go.",
					Access::Write, schema::nothing(), schema::any(), [this, g, c]( const Json&, Call& ) {
						setPaused( true, *c );
						announce( g->ticks );
						return remote::ok( Json::object().set( "paused", true ).set( "ticks", g->ticks ) );
					} } );

		methods.add(
			Method{ "sim.resume", "Lets simulation ticks run again in real time.", Access::Write,
					schema::nothing(), schema::any(), [this, g, c]( const Json&, Call& ) {
						if ( stepTicket_ )
							endStep( remote::fail( remote::code::cancelled, "The simulation was resumed." ) );
						setPaused( false, *c );
						announce( g->ticks );
						return remote::ok( Json::object().set( "paused", false ).set( "ticks", g->ticks ) );
					} } );

		methods.add( Method{
			"sim.step",
			"Runs an exact number of 120 Hz simulation ticks and pauses again, pausing first if needed. Ticks "
			"run no faster than real time, so 120 ticks take about a second. Replies once they have run.",
			Access::Write,
			schema::object(
				{ { "ticks", schema::integer( 1, 1200, "How many ticks to run. 120 is one second." ) } } ),
			schema::any(), [this, g, c]( const Json& params, Call& call ) {
				if ( stepTicket_ )
					return remote::fail( remote::code::busy,
										 "A step is already running. Wait for it to reply." );
				setPaused( true, *c );
				stepCount_ = static_cast<uint64_t>( params.at( "ticks" ).integer() );
				stepRemaining_ = stepCount_;
				stepTarget_ = g->ticks + stepCount_;
				stepAsked_ = uptime();
				stepTicket_ = call.defer();
				return remote::ok();
			} } );

		methods.add( Method{
			"player.get",
			"Reads the player character: position in centimetres, heading, speed, support, the actions in "
			"their committed phase, and the exertion model (burst, legs, oxygen, lactate and so on, each 0 to "
			"1).",
			Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
				const ::orra::Rig& rig = g->rig;
				const ::orra::Recovery effort = rig.recovery();
				Json actions = Json::array();
				const uint16_t doing = rig.actions();
				for ( unsigned i = 0; i < ::orra::PlayerIntent::count; ++i ) {
					if ( doing & ::orra::PlayerIntent::bit( ::orra::ActionKey( i ) ) )
						actions.push( actionNames[i] );
				}
				return remote::ok(
					Json::object()
						.set( "name", "Nell" )
						.set( "position", centimetres( rig.position ) )
						.set( "yaw", rounded( rig.yaw ) )
						.set( "speed", rounded( rig.speed, 100. ) )
						.set( "verticalSpeed", rounded( rig.verticalCmps(), 100. ) )
						.set( "supportZ", rounded( rig.supportZ(), 100. ) )
						.set( "district", ::orra::City::district( rig.position ) )
						.set( "airborne", rig.airborne() )
						.set( "freeStanding", rig.freeStanding() )
						.set( "dashing", rig.dashing() )
						.set( "parrying", rig.parrying() )
						.set( "evading", rig.evading() )
						.set( "gearStowed", rig.gearStowed() )
						.set( "actions", std::move( actions ) )
						.set( "gaitPhase", rounded( rig.phase ) )
						.set( "breath", rounded( rig.breath ) )
						.set( "flush", rounded( rig.flush ) )
						.set( "effort", Json::object()
											.set( "burst", rounded( effort.burst ) )
											.set( "legs", rounded( effort.legs ) )
											.set( "form", rounded( effort.form ) )
											.set( "oxygen", rounded( effort.oxygen ) )
											.set( "lactate", rounded( effort.lactate ) )
											.set( "warmth", rounded( effort.warmth ) )
											.set( "breath", rounded( effort.breath ) )
											.set( "burstDebt", rounded( effort.burstDebt ) )
											.set( "pulse", rounded( effort.pulse ) )
											.set( "heartReserve", rounded( effort.heartReserve ) )
											.set( "glycolytic", rounded( effort.glycolytic ) )
											.set( "fuelUsed", rounded( effort.fuelUsed ) )
											.set( "neuralLoad", rounded( effort.neuralLoad ) )
											.set( "thermalLoad", rounded( effort.thermalLoad ) )
											.set( "localLeg", rounded( effort.localLeg ) )
											.set( "localCore", rounded( effort.localCore ) )
											.set( "localArm", rounded( effort.localArm ) ) ) );
			} } );

		methods.add( Method{
			"input.press",
			"Presses a player action through the same input queue the keyboard uses, so it lands on the "
			"command tape. With no duration it is a tap; with one the control is held for that long.",
			Access::Write,
			schema::object(
				{ { "action", schema::choice( { "jump", "dash", "parry", "focus", "answer", "sprint", "crouch",
												"traverse", "stow", "roll", "step", "cut", "backCut", "sweep",
												"lunge", "point", "guardLeft", "guardRight" },
											  "Which control to press." ) },
				  { "seconds", schema::number( 0., 30., "How long to hold it. Leave out for a tap." ),
					false } } ),
			schema::any(), [this, c]( const Json& params, Call& ) {
				const std::string_view action = params.at( "action" ).string();
				const double held = params.at( "seconds" ).number( 0. );
				const double now = uptime();
				// A tap is a press and release inside one tick interval, which Controls turns into one command.
				const double until = now + std::max( held, 1.e-4 );
				if ( action == "sprint" ) {
					c->shift( now, true );
					if ( held > 0. )
						releases_.push_back( Release{ until, Held::Shift, 0 } );
					else
						c->shift( until, false );
					return remote::ok();
				}
				uint16_t code = 0;
				if ( action == "jump" )
					code = ControlsConfig::space;
				else if ( action == "dash" )
					code = ControlsConfig::g;
				else if ( action == "parry" )
					code = ControlsConfig::f;
				else if ( action == "focus" )
					code = ControlsConfig::q;
				else if ( action == "answer" )
					code = ControlsConfig::answer;
				else {
					for ( unsigned i = 0; i < ::orra::PlayerIntent::count; ++i ) {
						if ( action == actionNames[i] )
							code = c->profile.actionBindings[i];
					}
				}
				c->key( now, code, true );
				if ( held > 0. )
					releases_.push_back( Release{ until, Held::Key, code } );
				else
					c->key( until, code, false );
				return remote::ok();
			} } );

		methods.add( Method{
			"input.move",
			"Pushes the movement stick, through the input queue. Forward and side run from -1 to 1 relative to "
			"the camera. With a duration the stick returns to rest afterwards; without one it stays until "
			"changed or released.",
			Access::Write,
			schema::object(
				{ { "forward", schema::number( -1., 1., "Away from the camera is positive." ) },
				  { "side", schema::number( -1., 1., "To the camera's right is positive." ) },
				  { "sprint", schema::boolean( "Hold the sprint control as well." ), false },
				  { "seconds", schema::number( 0., 60., "How long to hold. Leave out to hold until changed." ),
					false } } ),
			schema::any(), [this, c]( const Json& params, Call& ) {
				const double now = uptime();
				const double held = params.at( "seconds" ).number( 0. );
				std::erase_if( releases_, []( const Release& each ) { return each.kind != Held::Key; } );
				c->stick( now, static_cast<float>( params.at( "side" ).number() ),
						  static_cast<float>( params.at( "forward" ).number() ) );
				const bool sprint = params.at( "sprint" ).boolean();
				c->shift( now, sprint );
				if ( held > 0. ) {
					releases_.push_back( Release{ now + held, Held::Stick, 0 } );
					if ( sprint )
						releases_.push_back( Release{ now + held, Held::Shift, 0 } );
				}
				return remote::ok();
			} } );

		methods.add( Method{ "input.release", "Lets go of every held control and centres the stick.",
							 Access::Write, schema::nothing(), schema::any(), [this, c]( const Json&, Call& ) {
								 releases_.clear();
								 c->blur( uptime() );
								 return remote::ok();
							 } } );

		const auto camera = [g] {
			return Json::object()
				.set( "yaw", rounded( g->yaw ) )
				.set( "pitch", rounded( g->pitch ) )
				.set( "zoom", rounded( g->zoom ) )
				.set( "portrait", g->portrait )
				.set( "levelCm", rounded( g->cameraLevelCm, 100. ) );
		};
		methods.add(
			Method{ "camera.get",
					"Reads the orbit camera: yaw and pitch in radians, zoom, and whether it is in the close "
					"portrait framing.",
					Access::Read, schema::nothing(), schema::any(),
					[camera]( const Json&, Call& ) { return remote::ok( camera() ); } } );

		methods.add( Method{
			"camera.set",
			"Moves the orbit camera. Give only the fields to change. The camera always orbits the player; "
			"there is no free camera.",
			Access::Write,
			schema::object(
				{ { "portrait",
					schema::boolean( "Switch between the close portrait and the travel framing. This "
									 "resets yaw, pitch and zoom, so it is applied first." ),
					false },
				  { "yaw", schema::number( -1000., 1000., "Heading in radians." ), false },
				  { "pitch",
					schema::number( bound( tuning.pitchMinRad ), bound( tuning.pitchMaxRad ),
									"Elevation in radians." ),
					false },
				  { "zoom",
					schema::number( bound( tuning.zoomMin ), bound( tuning.zoomMax ),
									"Boom length. The control profile sets the portrait threshold." ),
					false },
				  { "cut", schema::boolean( "Treat the move as a hard cut, which resets temporal history." ),
					false } } ),
			schema::any(), [g, camera, tuning]( const Json& params, Call& ) {
				if ( params.has( "portrait" ) )
					g->setPortrait( params.at( "portrait" ).boolean() );
				if ( params.has( "yaw" ) )
					g->yaw = static_cast<float>( params.at( "yaw" ).number() );
				if ( params.has( "pitch" ) )
					g->pitch = static_cast<float>( params.at( "pitch" ).number() );
				if ( params.has( "zoom" ) ) {
					g->zoom = static_cast<float>( params.at( "zoom" ).number() );
					g->portrait = g->zoom < tuning.portraitZoomThreshold;
				}
				if ( params.at( "cut" ).boolean() )
					g->cut = g->logCut = g->filterCut = true;
				return remote::ok( camera() );
			} } );

		methods.add( Method{
			"world.places",
			"Lists the named places and encounter sites the player can be moved to in a review session.",
			Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
				Json list = Json::array();
				for ( int i = 0; i <= Game::lastStation; ++i ) {
					const auto site = Game::station( i );
					if ( !site )
						continue;
					const bool encounter = i >= 10 && i < 10 + ::orra::Cast::encounters;
					list.push( Json::object()
								   .set( "place", i )
								   .set( "name", site->name )
								   .set( "kind", encounter ? "encounter" : "place" )
								   .set( "position", centimetres( site->cm ) )
								   .set( "district", ::orra::City::district( site->cm ) ) );
				}
				return remote::ok( Json::object()
									   .set( "current", g->place )
									   .set( "movable", g->review && !g->log )
									   .set( "places", std::move( list ) ) );
			} } );

		methods.add( Method{
			"world.goto",
			"Moves the player to a place from world.places. Only a review session allows it, and not while a "
			"recording is running.",
			Access::Write,
			schema::object( { { "place", schema::integer( 0, Game::lastStation,
														  "The place number from world.places." ) } } ),
			schema::any(), [g]( const Json& params, Call& ) {
				const int index = static_cast<int>( params.at( "place" ).integer() );
				if ( !Game::station( index ) )
					return remote::fail( remote::code::invalidParams,
										 "No place has that number. Call world.places for the list." );
				if ( !g->review || g->checkpoint.enabled() )
					return remote::fail(
						remote::code::unavailable,
						"This is a campaign session, which cannot be relocated. Relaunch the game "
						"with --review to move between places." );
				if ( g->log )
					return remote::fail(
						remote::code::refused,
						"A recording is running and moving would break its replay. Stop it first." );
				g->mark( index );
				return remote::ok(
					Json::object().set( "place", g->place ).set( "position", centimetres( g->rig.position ) ) );
			} } );

		methods.add( Method{
			"world.here",
			"Reads where the player is, the time of day and the weather there: rain, sleet, snow, fog and "
			"wetness from 0 to 1, wind in metres per second, air temperature, daylight, storm strength and "
			"shelter. clockSeconds runs from 0 to daySeconds; loopPhaseSeconds is the place in the weather "
			"front, which repeats every loopSeconds.",
			Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
				const simd_float3 feet = g->rig.position;
				return remote::ok( Json::object()
									   .set( "district", ::orra::City::district( feet ) )
									   .set( "place", g->place )
									   .set( "clockSeconds", rounded( dayPhaseSeconds( g->city ), 100. ) )
									   .set( "daySeconds", ::orra::weather::Sky::daySeconds )
									   .set( "loopPhaseSeconds", rounded( g->city.sky.time, 100. ) )
									   .set( "loopSeconds", ::orra::weather::Sky::loopSeconds )
									   .set( "climate", climateAt( g->city.climate( feet ) ) ) );
			} } );

		methods.add( Method{
			"world.actors",
			"Lists the characters currently present near the player: the cast of witnesses and the "
			"apparitions, each with its instance number, position, heading and action.",
			Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
				Json list = Json::array();
				list.push( Json::object()
							   .set( "family", "player" )
							   .set( "name", "Nell" )
							   .set( "position", centimetres( g->rig.position ) )
							   .set( "yaw", rounded( g->rig.yaw ) ) );
				const auto add = [&list]( const char* family, const std::vector<::orra::Actor>& visible ) {
					for ( const ::orra::Actor& actor : visible ) {
						list.push( Json::object()
									   .set( "family", family )
									   .set( "name", actor.name )
									   .set( "instance", actor.instance )
									   .set( "position", centimetres( actor.pos ) )
									   .set( "yaw", rounded( actor.yaw ) )
									   .set( "action", actor.action )
									   .set( "phase", rounded( actor.phase ) ) );
					}
				};
				add( "cast", g->cast.visible );
				add( "apparition", g->procession.visible );
				return remote::ok( Json::object().set( "actors", std::move( list ) ) );
			} } );

		const auto picture = [g] {
			using display::viewNames;
			Json views = Json::array();
			for ( size_t i = 0; i < viewNames.size(); ++i ) {
				if ( !display::needsInspection( static_cast<int>( i ) ) || g->inspectMaterials )
					views.push( viewNames[i] );
			}
			const bool known = g->diagnostic >= 0 && static_cast<size_t>( g->diagnostic ) < viewNames.size();
			return Json::object()
				.set( "compensation", rounded( g->compensation ) )
				.set( "stops", rounded( std::log2( g->compensation / g->runtimeConfig.exposureCompensation ) ) )
				.set( "view", known ? viewNames[static_cast<size_t>( g->diagnostic )] : "beauty" )
				.set( "views", std::move( views ) )
				.set( "inspection", g->inspectMaterials )
				.set( "unculled", g->fullDistrict )
				.set( "width", g->width )
				.set( "height", g->height )
				.set( "samples", g->samples );
		};
		methods.add(
			Method{ "render.get",
					"Reads the picture settings that can change while running: exposure, the diagnostic "
					"view, whether culling is off, and which views this launch can show.",
					Access::Read, schema::nothing(), schema::any(),
					[picture]( const Json&, Call& ) { return remote::ok( picture() ); } } );

		methods.add( Method{
			"render.set",
			"Changes exposure, the diagnostic view or whether the whole streamed district is drawn. None "
			"affects the simulation. A view that needs inspection pipelines is only available when the game "
			"was launched with --inspect. Picture settings are fixed while recording.",
			Access::Write,
			schema::object(
				{ { "stops", schema::number( -12., 12., "Exposure in stops from the default." ), false },
				  { "compensation", schema::number( .01, 16., "Exposure as the raw multiplier." ), false },
				  { "view", schema::string( "A view name from render.get, such as beauty or depth." ), false },
				  { "unculled",
					schema::boolean( "Draw the whole streamed district in every view instead of only what "
									 "each can see. Slower; it shows whether culling hides anything." ),
					false } } ),
			schema::any(), [g, picture]( const Json& params, Call& ) {
				auto changed = display::change( *g, params );
				if ( !changed )
					return changed;
				return remote::ok( picture() );
			} } );

		methods.add( Method{
			"frame.capture",
			"Saves the next drawn frame as a full-size PNG and returns its path, size, frame number and tick. "
			"Only the most recent few captures are kept.",
			Access::Read, schema::nothing(), schema::any(), [this]( const Json&, Call& call ) {
				if ( captureTicket_ )
					return remote::fail( remote::code::busy,
										 "A capture is already waiting for the next frame." );
				captureAsked_ = uptime();
				captureTicket_ = call.defer();
				return remote::ok();
			} } );

		methods.add(
			Method{ "frame.stats",
					"Reports frame pacing since launch: frames submitted, presented and dropped, the spread of "
					"display intervals and GPU times in milliseconds, and peak memory.",
					Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
						const auto totals = g->stats->snapshot();
						const auto spread = []( const auto& each ) {
							return Json::object()
								.set( "samples", each.samples )
								.set( "medianMs", rounded( each.medianMs, 1000. ) )
								.set( "p95Ms", rounded( each.p95Ms, 1000. ) )
								.set( "p99Ms", rounded( each.p99Ms, 1000. ) )
								.set( "peakMs", rounded( each.peakMs, 1000. ) )
								.set( "overBudget", each.overBudget )
								.set( "overFloor", each.overFloor );
						};
						return remote::ok(
							Json::object()
								.set( "submitted", totals.submitted )
								.set( "presented", totals.presented )
								.set( "dropped", totals.dropped )
								.set( "missingDrawable", totals.missingDrawable )
								.set( "display", spread( totals.display ) )
								.set( "gpu", spread( totals.gpu ) )
								.set( "processPeakBytes", totals.processPeakBytes )
								.set( "metalPeakBytes", totals.metalPeakBytes )
								.set( "metalBytes", static_cast<uint64_t>( g->gpu.currentAllocatedSize ) ) );
					} } );

		methods.add( Method{ "studio.open",
							 "Loads the Studio panels into the game window, if they are not already there.",
							 Access::Write, schema::nothing(), schema::any(),
							 [this]( const Json&, Call& ) { return loadStudio(); } } );

		methods.add( Method{
			"studio.arrange",
			"Asks Studio, when it is in the game window, to arrange itself: show an editor, open one thing in "
			"it, show or hide the side panels, or put text in the search field. Give only the fields to "
			"change. "
			"Reports whether Studio was attached to receive it.",
			Access::Write,
			schema::object(
				{ { "editor",
					schema::choice( { "scene", "graphs", "resources", "systems", "runs", "agents" },
									"Which editor to show." ),
					false },
				  { "open",
					schema::object(
						{ { "editor",
							schema::choice( { "scene", "graphs", "resources", "systems", "runs", "agents" },
											"The editor the thing belongs to." ) },
						  { "kind", schema::string( "What it is, such as graph, node, table, record, module, "
													"job, live or place." ) },
						  { "key", schema::string( "Its path or name. A node or record adds # and its name "
												   "after the file's path." ) },
						  { "title", schema::string( "What to call it in the breadcrumb." ), false } },
						"One thing to select and show in the inspector." ),
					false },
				  { "hidden",
					schema::boolean( "Hide every panel so only the picture shows, or show them again." ),
					false },
				  { "navigator", schema::boolean( "Show or hide the list on the left of the editor." ), false },
				  { "inspector", schema::boolean( "Show or hide the inspector on the right." ), false },
				  { "command", schema::string( "Text to put in the search field, as if typed." ), false } } ),
			schema::any(), [this]( const Json& params, Call& ) {
				const bool attached = server_->wanted( layoutTopic_ );
				if ( attached )
					server_->publish( layoutTopic_, params );
				return remote::ok( Json::object().set( "delivered", attached ) );
			} } );

		methods.add( Method{
			"studio.picture",
			"Asks the Studio panels to save a picture of the whole game window, panels included, as a PNG "
			"beside the frame captures. Returns the path it will be written to; the file appears a moment "
			"later. frame.capture is the picture without the panels.",
			Access::Read, schema::nothing(), schema::any(), [this]( const Json&, Call& ) {
				if ( !server_->wanted( layoutTopic_ ) )
					return remote::fail( remote::code::unavailable,
										 "Studio is not attached to this game, so there are no panels to "
										 "picture. Launch with the Studio panels on, or call studio.open." );
				const std::string path = root_ + "/Saved/OrraMetal/Remote/Captures/window-" +
										 std::to_string( ++windowPictures_ ) + ".png";
				server_->publish( layoutTopic_, Json::object().set( "picture", path ) );
				return remote::ok( Json::object().set( "path", path ) );
			} } );

		// The read-outs and the entity inspector are additions to the methods above, each in a file of its
		// own. Registering a name twice or describing a component twice throws. That is a mistake in
		// one of those files, and it must not end the session on its first frame: the methods already
		// registered stay, and engine.status carries the reason as fault until the file is put right.
		try {
			bindViews( methods, g, c );
			bindEntities( methods, g );
			bindWorld( methods, g );
			bindPhysics( methods, g, sound_, &desk_ );
			bindCharacter( methods, g, c );
			bindTools( methods, g, c, &desk_ );
		} catch ( const std::exception& problem ) {
			fault_ = problem.what();
			std::fprintf( stderr, "Remote control: some methods were not registered. %s\n", fault_.c_str() );
		}

		if ( const char* studio = std::getenv( "ORRA_STUDIO" );
			 studio && *studio && std::string_view( studio ) != "0" ) {
			const Reply loaded = loadStudio();
			if ( !loaded )
				std::fprintf( stderr, "%s\n", loaded.error().message.c_str() );
		}
	}

	std::unique_ptr<remote::Server> server_;
	// After the server, so that what it holds is undone while there is still one to answer through.
	ToolDesk desk_;
	std::string socket_, root_, fault_;
	bool bound_ = false;

	RemotePause pause_;
	uint64_t stepRemaining_ = 0, stepTarget_ = 0, stepCount_ = 0, stepTicket_ = 0;
	double stepAsked_ = 0, lastRun_ = 0, lastFrame_ = 0, lastTick_ = 0, displayRate_ = 0;

	uint64_t captureTicket_ = 0;
	double captureAsked_ = 0;

	std::vector<Release> releases_;
	remote::TopicId tickTopic_ = remote::kNoTopic, stateTopic_ = remote::kNoTopic,
					layoutTopic_ = remote::kNoTopic;
	uint64_t windowPictures_ = 0;

	__weak NSView* view_ = nil;
	// The view's own, which lives as long as this does.
	::orra::Sound* sound_ = nullptr;
	id monitor_ = nil;
	dispatch_source_t heartbeat_ = nil;
	std::function<void()> quit_, detachStick_, attachStick_;
	std::function<void( double )> finish_;
	std::function<void( double, double )> orbit_;
	std::function<void( double )> dolly_;
	bool dragOnView_ = false, studio_ = false;
};

} // namespace game::orra::runtime
