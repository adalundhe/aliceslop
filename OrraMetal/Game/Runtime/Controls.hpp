#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Engine/Core/SimulationTime.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Input/Frontier/AdaptiveHapticsAndSubframeInput.hpp"
#include "Engine/Input/InputActionSystem.hpp"
#include "Engine/Input/PlatformInputHub.hpp"
#include "Game/Characters/Nell/PlayerIntent.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/Runtime/RecordingTime.hpp"
#include <algorithm>
#include <array>
#include <bitset>
#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <vector>

namespace game::orra::runtime {

struct ControlsConfig {
	// Stable commands use physical keys. These and the two view commands
	// must never be shadowed by a user action.
	enum Key : uint16_t {
		a = 0,
		s = 1,
		d = 2,
		g = 5,
		f = 3,
		q = 12,
		w = 13,
		answer = 14,
		record = 15,
		portrait = 35,
		space = 49,
		shiftKey = 56,
		f6 = 97,
		left = 123,
		right = 124,
		downArrow = 125,
		up = 126,
		capture = 8,
		escape = 53
	};
	template <class Game> void orbit( Game& camera, float dx, float dy ) const {
		camera.yaw += dx * dragYawScale;
		camera.pitch = std::clamp( camera.pitch + dy * dragPitchScale, pitchMinRad, pitchMaxRad );
	}
	template <class Game> void dolly( Game& camera, float dy ) const {
		camera.zoom = std::clamp( camera.zoom - dy * scrollZoomScale, zoomMin, zoomMax );
		camera.portrait = camera.zoom < portraitZoomThreshold;
	}
	uint32_t queueCapacity = 1024u;
	uint32_t ticksPerDraw = 30u;
	uint32_t simulationHz = ::engine::core::SimulationHz;
	float dragYawScale = 0.006f;
	float dragPitchScale = 0.005f;
	float pitchMinRad = -0.72f;
	float pitchMaxRad = 0.98f;
	float scrollZoomScale = 0.013f;
	float zoomMin = -0.65f;
	float zoomMax = 1.75f;
	float portraitZoomThreshold = 0.5f;
	float keyTurnRateRadPerSec = 1.65f;
	std::array<uint16_t, ::orra::PlayerIntent::count> actionBindings{ 7,  9,  17, 6,  11, 38,
																	  40, 37, 32, 34, 4,  31 };

	[[nodiscard]] static ::engine::core::ConfigResult<ControlsConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		ControlsConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.queueCapacity = r.requireUint( "queue_capacity", 64u, 65536u );
		cfg.ticksPerDraw = r.requireUint( "ticks_per_draw", 1u, 240u );
		cfg.simulationHz =
			r.requireUint( "simulation_hz", ::engine::core::SimulationHz, ::engine::core::SimulationHz );
		cfg.dragYawScale = r.requireFloat( "drag_yaw_scale", 0.0001f, 0.25f );
		cfg.dragPitchScale = r.requireFloat( "drag_pitch_scale", 0.0001f, 0.25f );
		cfg.pitchMinRad = r.requireFloat( "pitch_min_rad", -1.57f, 0.f );
		cfg.pitchMaxRad = r.requireFloat( "pitch_max_rad", 0.f, 1.57f );
		cfg.scrollZoomScale = r.requireFloat( "scroll_zoom_scale", 0.0001f, 0.5f );
		cfg.zoomMin = r.requireFloat( "zoom_min", -2.f, 0.5f );
		cfg.zoomMax = r.requireFloat( "zoom_max", 0.5f, 5.f );
		cfg.portraitZoomThreshold = r.requireFloat( "portrait_zoom_threshold", -1.f, 2.f );
		cfg.keyTurnRateRadPerSec = r.requireFloat( "key_turn_rate_rad_per_sec", 0.1f, 12.f );
		const auto keys = r.requireIntVector( "action_bindings", ::orra::PlayerIntent::count,
											  ::orra::PlayerIntent::count, 0, 127 );
		if ( keys.size() == cfg.actionBindings.size() ) {
			for ( size_t i = 0; i < cfg.actionBindings.size(); ++i )
				cfg.actionBindings[i] = static_cast<uint16_t>( keys[i] );
		}
		using enum ::engine::core::ConfigErrorCode;
		if ( cfg.pitchMinRad >= cfg.pitchMaxRad )
			r.fail( RangeViolation, "pitch_max_rad", "empty pitch interval" );
		if ( cfg.zoomMin >= cfg.zoomMax || cfg.portraitZoomThreshold < cfg.zoomMin ||
			 cfg.portraitZoomThreshold > cfg.zoomMax )
			r.fail( RangeViolation, "portrait_zoom_threshold",
					"requires a nonempty zoom interval containing the portrait threshold" );
		std::bitset<128> used;
		for ( auto k : { a, s, d, g, f, q, w, answer, record, portrait, space, shiftKey, f6, left, right,
						 downArrow, up, capture, escape } )
			used.set( k );
		for ( auto k : cfg.actionBindings ) {
			if ( k >= used.size() || used.test( k ) ) {
				r.fail( RangeViolation, "action_bindings", "duplicate or reserved physical key" );
				break;
			}
			used.set( k );
		}
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<ControlsConfig>( std::move( status ).error() );
		return ::engine::core::configOk<ControlsConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const ControlsConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<ControlsConfig>( "Runtime/Controls" );
	}
};

} // namespace game::orra::runtime

namespace orra {
// AppKit callbacks and the view's tick loop share one thread. All timestamps
// are uptime seconds, including events received before the first drawable.
class Controls {
public:
	// Capture all three inputs from one registry before the first tick. The
	// controls, recorder and paused Studio retain the same session settings.
	struct Profile : ::game::orra::runtime::ControlsConfig {
		::engine::input::StickConfig stick;
		::engine::input::frontier::AdaptiveHapticsAndSubframeInputConfig subframe;
		::engine::input::PlatformInputHubConfig platformHub;

		explicit Profile( ::engine::core::ConfigRegistry& registry )
			: ControlsConfig(
				  *::engine::core::requireConfigOrThrow( ControlsConfig::loadDefaultConfig( registry ) ) ),
			  stick( ::engine::core::requireConfigOrThrow(
						 ::engine::input::InputActionSystemConfig::loadDefaultConfig( registry ) )
						 ->defaultStick ),
			  subframe( *::engine::core::requireConfigOrThrow(
				  ::engine::input::frontier::AdaptiveHapticsAndSubframeInputConfig::loadDefaultConfig(
					  registry ) ) ),
			  platformHub( *::engine::core::requireConfigOrThrow(
				  ::engine::input::PlatformInputHubConfig::loadDefaultConfig( registry ) ) ) {}
	};
	const Profile profile;
	const size_t capacity;
	const uint64_t ticksPerDraw;

	// Standalone tools have no Engine. Live and recorded sessions always
	// supply their own immutable profile.
	static const Profile& standalone() {
		static const Profile data( *::game::orra::runtime::projectRegistry() );
		return data;
	}
	explicit Controls( const Profile& input = standalone() )
		: profile( input ), capacity( profile.queueCapacity ), ticksPerDraw( profile.ticksPerDraw ),
		  pauses( capacity ), buttons( profile.subframe ), queue( capacity ), history( capacity ) {}
	struct Command {
		float forward, side;
		bool sprint, jump, dash;
		unsigned recordingEdges;
		bool parry = false, focus = false;
		PlayerIntent intent{};
		::engine::character::CharacterIntent engineIntent{};
		::engine::input::ExtendedPlayerControlSignals extendedSignals{};
		::engine::character::ControllerFamily activeDevice =
			::engine::character::ControllerFamily::KeyboardMouse;
	};
	enum class Kind : uint8_t { Key, Shift, Drag, Scroll, Blur, Review, Stick };
	struct Event {
		double seconds;
		Kind kind;
		uint16_t code = 0;
		bool down = false;
		float x = 0, y = 0;
		uint64_t eligibleTick = 0; // assigned once, unaffected by later export pauses
		uint32_t offsetNs = 0;	   // measured from the start of eligibleTick
	};
	struct Receipt {
		Event event;
		uint64_t tick;
		bool superseded;
	};
	struct Stats {
		uint64_t consumed = 0, late = 0, superseded = 0, invalid = 0, overflow = 0;
		uint64_t cappedDraws = 0, outstandingTicks = 0, peakDeferredTicks = 0;
		size_t peakPending = 0;
		uint64_t subframeEvents = 0;
		double pausedSeconds = 0;
	};

	void stick( double seconds, float rightward, float forward ) {
		if ( !( std::abs( rightward ) <= 1.f && std::abs( forward ) <= 1.f ) ) {
			++counts.invalid;
			return;
		}
		push( { seconds, Kind::Stick, 0, false, rightward, forward } );
	}
	void key( double seconds, uint16_t code, bool down ) {
		if ( std::find( profile.actionBindings.begin(), profile.actionBindings.end(), code ) !=
			 profile.actionBindings.end() ) {
			push( { seconds, Kind::Key, code, down } );
			return;
		}
		switch ( code ) {
			case a:
			case s:
			case d:
			case g:
			case f:
			case q:
			case w:
			case left:
			case right:
			case up:
			case downArrow:
			case record:
			case answer:
			case portrait:
			case f6:
			case space:
				push( { seconds, Kind::Key, code, down } );
		}
	}
	void shift( double seconds, bool down ) { push( { seconds, Kind::Shift, shiftKey, down } ); }
	void drag( double seconds, double dx, double dy ) { pointer( seconds, Kind::Drag, dx, dy ); }
	void scroll( double seconds, double dy ) { pointer( seconds, Kind::Scroll, 0, dy ); }
	void review( double seconds, uint16_t code ) { push( { seconds, Kind::Review, code } ); }
	void blur( double seconds ) {
		platform = {};
		push( { seconds, Kind::Blur } );
	}

	// Live multi-device Engine input integration (`PlatformInputHub` + `PlatformInputHost`).
	// Supports Mouse+KB, Apple Trackpad+KB, Steam Controller/Deck, Xbox One/Series/Elite,
	// PlayStation DualSense/Edge/DS4, Nintendo Switch Pro, and generic MFi/HID controllers
	// while keeping deterministic keyboard/mouse replay and `.ortp` tape recording intact.
	void applyPlatformFrame( const ::engine::character::CharacterIntent& intent,
							 const ::engine::input::ExtendedPlayerControlSignals& ext,
							 ::engine::character::ControllerFamily family,
							 ::engine::core::V2 localMoveStick, bool gamepadConnected ) noexcept {
		ORRA_MARK_MODULE_RAN( "Input/PlatformInputHub" );
		ORRA_MARK_MODULE_RAN( "Input/InputActionSystem" );
		ORRA_MARK_MODULE_RAN( "Input/Frontier/AdaptiveHapticsAndSubframeInput" );

		platform.active = true;
		platform.gamepadConnected = gamepadConnected;
		platform.family = family;
		platform.intent = intent;
		platform.extended = ext;
		platform.localStick = localMoveStick;

		// Latch transient gamepad & trackpad edges across draw/sim tick boundaries so
		// zero controller presses or look/zoom gestures are ever missed between 120 Hz ticks.
		const bool isGamepadFamily =
			family != ::engine::character::ControllerFamily::KeyboardMouse &&
			family != ::engine::character::ControllerFamily::TrackpadKeyboard;
		if ( isGamepadFamily ) {
			platform.pendingLookRad.x += intent.lookDeltaRad.x;
			platform.pendingLookRad.y += intent.lookDeltaRad.y;
			platform.pendingZoom += intent.zoomDelta;
			platform.gpSprintHeld = intent.sprintHeld;
			platform.gpFocusHeld = intent.lockOnTogglePressed ? !platform.gpFocusHeld : platform.gpFocusHeld;
			platform.gpJump |= intent.jumpPressed;
			platform.gpDash |= intent.dashPressed;
			platform.gpParry |= ( intent.combatRequest == ::engine::character::CombatRequestKind::Parry );
			platform.gpAnswer |= intent.interactPressed;

			if ( intent.crouchHeld )
				platform.gpHeld |= PlayerIntent::bit( ActionKey::Crouch );
			else
				platform.gpHeld &= uint16_t( ~PlayerIntent::bit( ActionKey::Crouch ) );
			if ( intent.crouchTogglePressed )
				platform.gpPressed |= PlayerIntent::bit( ActionKey::Crouch );
			if ( intent.traversalPressed )
				platform.gpPressed |= PlayerIntent::bit( ActionKey::Traverse );
			if ( intent.dodgePressed ) {
				const bool isStep =
					intent.explicitDodgeKind == ::engine::character::DodgeKind::SidestepLeft ||
					intent.explicitDodgeKind == ::engine::character::DodgeKind::SidestepRight ||
					intent.explicitDodgeKind == ::engine::character::DodgeKind::Backstep;
				platform.gpPressed |= PlayerIntent::bit( isStep ? ActionKey::Step : ActionKey::Roll );
			}
			switch ( intent.combatRequest ) {
				case ::engine::character::CombatRequestKind::PrimaryCut:
					platform.gpPressed |= PlayerIntent::bit( ActionKey::Cut );
					break;
				case ::engine::character::CombatRequestKind::HeavyCut:
					platform.gpPressed |= PlayerIntent::bit( ActionKey::BackCut );
					break;
				case ::engine::character::CombatRequestKind::Sweep:
					platform.gpPressed |= PlayerIntent::bit( ActionKey::Sweep );
					break;
				case ::engine::character::CombatRequestKind::Lunge:
					platform.gpPressed |= PlayerIntent::bit( ActionKey::Lunge );
					break;
				case ::engine::character::CombatRequestKind::PrecisionStab:
					platform.gpPressed |= PlayerIntent::bit( ActionKey::Point );
					break;
				default:
					break;
			}
			const bool guardL = intent.blockHeld || ext.braceLeft01 > 0.35f;
			const bool guardR = ext.braceRight01 > 0.35f;
			if ( guardL )
				platform.gpHeld |= PlayerIntent::bit( ActionKey::GuardLeft );
			else
				platform.gpHeld &= uint16_t( ~PlayerIntent::bit( ActionKey::GuardLeft ) );
			if ( guardR )
				platform.gpHeld |= PlayerIntent::bit( ActionKey::GuardRight );
			else
				platform.gpHeld &= uint16_t( ~PlayerIntent::bit( ActionKey::GuardRight ) );
		} else {
			platform.gpSprintHeld = false;
			platform.gpHeld = 0;
			// Trackpad pinch-zoom and two-finger orbit deltas still apply smoothly on macOS.
			if ( family == ::engine::character::ControllerFamily::TrackpadKeyboard ) {
				platform.pendingLookRad.x += intent.lookDeltaRad.x;
				platform.pendingLookRad.y += intent.lookDeltaRad.y;
				platform.pendingZoom += intent.zoomDelta;
			}
		}
	}

	// Rebase after a blocking export. Keep the events, including releases
	// and focus changes, and account for all unsimulated wall time here.
	void start( double now, uint64_t tick ) {
		checkClock( now, tick );
		if ( started )
			counts.pausedSeconds += now - boundary( tick );
		started = true;
		origin = lastDraw = now;
		drawInterval = 0.;
		pauseHead = pauseCount = 0;
		baseTick = nextTick = limit = tick;
		cutoff = std::numeric_limits<double>::infinity();
		counts.outstandingTicks = 0;
		for ( size_t i = 0; i < pending; ++i ) {
			auto& event = queue[( head + i ) % capacity];
			schedule( event );
		}
	}

	// The synchronous exporter blocks event delivery. Only exclude its
	// measured duration. Preserve tick debt, the fractional tick and the
	// relative ordering of all events already waiting inside the queue.
	void excludeExport( double begin, double end ) {
		if ( !started || !std::isfinite( begin ) || begin < lastDraw || !std::isfinite( end ) || end < begin ||
			 ( pauseCount && begin < pauseAt( pauseCount - 1 ).end ) )
			throw std::logic_error( "Invalid export clock interval" );
		if ( begin == end )
			return;
		// AppKit can still deliver pre-export events while catching up.
		// Retire a clock only after all ticks through its pause have run.
		while ( pauseCount && pauseAt( 0 ).begin <= boundary( nextTick, pauseAt( 0 ).origin ) ) {
			pauseHead = ( pauseHead + 1 ) % capacity;
			--pauseCount;
		}
		if ( pauseCount == capacity )
			throw std::overflow_error( "Input export pause history overflow" );
		pauses[( pauseHead + pauseCount ) % capacity] = { begin, end, origin };
		++pauseCount;
		const double duration = end - begin;
		counts.pausedSeconds += duration;
		origin += duration;
		lastDraw += duration;
	}

	// An absolute target keeps the backlog when one draw cannot catch up.
	uint64_t due( double now, uint64_t tick ) {
		const auto target = through( now, tick );
		cutoff = std::numeric_limits<double>::infinity();
		return admit( tick, target );
	}

	[[nodiscard]] float presentationSeconds() const noexcept { return float( drawInterval ); }

	// Draw between the last two admitted poses, using the same clock
	// and export exclusions as due(). Never interpolate across a backlog.
	[[nodiscard]] float presentationFraction() const noexcept {
		if ( !started || nextTick == baseTick || counts.outstandingTicks )
			return 1.f;
		return float( std::clamp( ( lastDraw - boundary( nextTick ) ) * profile.simulationHz, 0., 1. ) );
	}

	// Offline capture can issue several bounded batches at one presentation
	// time. Keep the live admission limit and consume every outstanding tick.
	void drainThrough( double time, auto&& batch ) {
		do {
			const auto end = due( time, nextTick );
			batch( end );
			if ( nextTick != end )
				throw std::logic_error( "Incomplete input batch" );
		} while ( counts.outstandingTicks );
	}
	void recordFrames( int count, auto&& batch ) {
		for ( int frame = 1; frame <= count; ++frame )
			drainThrough( double( frame ) / recording::fps, batch );
	}

	// Shutdown only. Keep the original cutoff across capped batches,
	// even when processing a record edge excludes an export in between.
	uint64_t finalDue( double now, uint64_t tick ) {
		auto target = through( now, tick );
		if ( std::isfinite( cutoff ) )
			return admit( tick, finalTarget );
		// A delayed callback may arrive exactly at the last completed
		// boundary. A new clock origin has no elapsed play to drain.
		if ( boundary( target ) < now || ( target == tick && tick > baseTick ) ) {
			for ( size_t i = 0; i < pending; ++i ) {
				const auto& event = queue[( head + i ) % capacity];
				if ( event.eligibleTick > target )
					break;
				// Older events will already be consumed by a full tick
				// unless the callback arrived after the last full tick.
				if ( event.seconds <= now && ( event.eligibleTick == target || tick == target ) ) {
					if ( target == UINT64_MAX )
						throw std::overflow_error( "Input tick range exceeded" );
					++target;
					break;
				}
			}
		}
		cutoff = now;
		finalTarget = target;
		return admit( tick, target );
	}

	// Freeze the last eligible command once. A synchronous export may
	// rebase the clock while consuming a batch, but cannot extend this run.
	void drainFinal( double now, uint64_t tick, auto&& batch ) {
		auto end = finalDue( now, tick );
		const auto target = finalTarget;
		while ( nextTick < target ) {
			if ( end <= nextTick )
				throw std::logic_error( "Stalled final input batch" );
			batch( end );
			if ( nextTick != end || counts.outstandingTicks != target - end )
				throw std::logic_error( "Incomplete final input batch" );
			if ( nextTick < target )
				end = admit( nextTick, target );
		}
	}

private:
	uint64_t through( double now, uint64_t tick ) {
		checkEvents();
		checkClock( now, tick );
		if ( !started )
			throw std::logic_error( "Input clock has not started" );
		drawInterval = now - lastDraw;
		lastDraw = now;
		const double elapsed = ( now - origin ) * profile.simulationHz;
		if ( elapsed >= double( UINT64_MAX - baseTick ) )
			throw std::overflow_error( "Input tick range exceeded" );
		uint64_t target = baseTick + uint64_t( elapsed );
		// An uptime subtraction can round just below an exact tick. Use
		// the very same endpoint for draw admission and event consumption.
		if ( boundary( target + 1 ) <= now )
			++target;
		else if ( boundary( target ) > now )
			--target;
		// Rounding after an export can move an exact endpoint one
		// fraction behind an already consumed tick. Never rewind.
		return std::max( target, tick );
	}
	uint64_t admit( uint64_t tick, uint64_t target ) {
		counts.outstandingTicks = target - tick;
		if ( counts.outstandingTicks > ticksPerDraw ) {
			++counts.cappedDraws;
			counts.peakDeferredTicks =
				std::max( counts.peakDeferredTicks, counts.outstandingTicks - ticksPerDraw );
		}
		limit = tick + std::min( counts.outstandingTicks, ticksPerDraw );
		return limit;
	}

public:
	// Tick i samples through (i+1)/120 s. A complete tap inside that
	// interval contributes one command. Blur cancels even a short tap.
	template <class Game> Command consume( uint64_t tick, Game& game ) {
		checkEvents();
		if ( tick != nextTick || tick >= limit )
			throw std::logic_error( "Unexpected input tick" );
		// Keep precise AppKit admission and export-pause ordering in this
		// queue. Frontier owns the persistent button state and all tap edges.
		using ::engine::input::frontier::SubframeEventKind;
		const auto beginNs = rate.timeForTick( tick ), endNs = rate.timeForTick( tick + 1 );
		if ( endNs <= beginNs )
			throw std::overflow_error( "Subframe input clock range exceeded" );
		const auto resolve = [&] { counts.subframeEvents += buttons.resolveFrame( beginNs, endNs ); };
		unsigned edges = 0;
		while ( pending && queue[head].eligibleTick <= tick && queue[head].seconds <= cutoff ) {
			const auto event = queue[head];
			head = ( head + 1 ) % capacity;
			--pending;
			if ( event.eligibleTick < tick )
				++counts.late;
			// A delayed press must not resurrect a key after its release or
			// after the window has lost focus.
			const bool keyEvent = event.kind == Kind::Key || event.kind == Kind::Shift;
			const bool superseded = event.seconds < lastBlur ||
									( event.kind == Kind::Stick && event.seconds < stickChange ) ||
									( keyEvent && event.seconds < lastChange[event.code] );
			history[counts.consumed++ % capacity] = { event, tick, superseded };
			if ( superseded ) {
				++counts.superseded;
				continue;
			}
			switch ( event.kind ) {
				case Kind::Key:
				case Kind::Shift: {
					lastChange[event.code] = event.seconds;
					const auto stamp = event.eligibleTick == tick ? beginNs + event.offsetNs : beginNs;
					const auto kind =
						event.down ? SubframeEventKind::ButtonPress : SubframeEventKind::ButtonRelease;
					if ( !buttons.pushEvent( { stamp, 0, event.code, uint8_t( kind ) } ) ) {
						++counts.overflow;
						throw std::overflow_error( "Frontier input queue overflow" );
					}
					if ( event.down ) {
						if ( event.code == record )
							++edges;
						if ( event.code == answer )
							game.answer();
						if ( event.code == portrait || event.code == f6 )
							game.setPortrait( !game.portrait );
					}
					break;
				}
				case Kind::Review:
					// A start edge closes access immediately. Stopping releases
					// the location lock after the tick has reached the tape.
					if ( !edges )
						game.reviewMark( event.code );
					break;
				case Kind::Drag:
					profile.orbit( game, event.x, event.y );
					break;
				case Kind::Scroll:
					profile.dolly( game, event.y );
					break;
				case Kind::Stick: {
					stickChange = event.seconds;
					// The controller supplies a unit direction and a pace.
					// Sensitivity can saturate pace, never exceed full travel.
					auto axis = ::engine::input::processStick2D( { event.x, event.y }, profile.stick );
					if ( simd_length_squared( axis ) > 1.f )
						axis = simd_normalize( axis );
					stickSide = axis.x;
					stickForward = axis.y;
					break;
				}
				case Kind::Blur:
					// Apply queued edges before the focus cut. An old focus
					// callback cannot release a more recent physical press.
					resolve();
					if ( stickChange <= event.seconds )
						stickForward = stickSide = 0;
					lastBlur = event.seconds;
					for ( uint16_t i = 0; i < lastChange.size(); ++i )
						if ( lastChange[i] <= lastBlur )
							buttons.cancelButton( i );
					break;
			}
		}
		resolve();
		const auto active = [&]( uint16_t key ) {
			return buttons.buttonDown( key ) || buttons.buttonPressed( key );
		};
		Command out{};
		// A complete direction tap requests one interval of travel. Action
		// taps and holds retain separate wire bits even inside one interval.
		for ( unsigned i = 0; i < profile.actionBindings.size(); ++i ) {
			const auto code = profile.actionBindings[i];
			if ( buttons.buttonDown( code ) )
				out.intent.held |= PlayerIntent::bit( ActionKey( i ) );
			if ( buttons.buttonPressed( code ) )
				out.intent.pressed |= PlayerIntent::bit( ActionKey( i ) );
		}
		const bool forward = active( w ) || active( up );
		const bool reverse = active( s ) || active( downArrow );
		const bool keys = forward || reverse || active( d ) || active( a );
		const bool usePlatformStick = platform.active && platform.gamepadConnected &&
									  ( simd_length_squared( platform.localStick ) > 1e-6f ||
										( platform.family != ::engine::character::ControllerFamily::KeyboardMouse &&
										  platform.family !=
											  ::engine::character::ControllerFamily::TrackpadKeyboard ) );
		out.forward = keys ? float( forward ) - float( reverse )
						   : ( usePlatformStick ? platform.localStick.y : stickForward );
		out.side = keys ? float( active( d ) ) - float( active( a ) )
						: ( usePlatformStick ? platform.localStick.x : stickSide );
		out.sprint = active( shiftKey ) || platform.gpSprintHeld;
		out.focus = active( q ) || platform.gpFocusHeld;
		out.jump = buttons.buttonPressed( space ) || platform.gpJump;
		out.dash = buttons.buttonPressed( g ) || platform.gpDash;
		out.parry = buttons.buttonPressed( f ) || platform.gpParry;
		out.intent.pressed |= platform.gpPressed;
		out.intent.held |= platform.gpHeld;
		out.recordingEdges = edges;
		if ( platform.active ) {
			out.engineIntent = platform.intent;
			out.extendedSignals = platform.extended;
			out.activeDevice = platform.family;
			if ( platform.gpAnswer )
				game.answer();
			if ( std::abs( platform.pendingLookRad.x ) > 1e-6f || std::abs( platform.pendingLookRad.y ) > 1e-6f ) {
				game.yaw += platform.pendingLookRad.x;
				game.pitch = std::clamp( game.pitch + platform.pendingLookRad.y, profile.pitchMinRad,
										 profile.pitchMaxRad );
			}
			if ( std::abs( platform.pendingZoom ) > 1e-6f ) {
				game.zoom = std::clamp( game.zoom - platform.pendingZoom, profile.zoomMin, profile.zoomMax );
				game.portrait = game.zoom < profile.portraitZoomThreshold;
			}
			platform.pendingLookRad = {};
			platform.pendingZoom = 0.f;
			platform.gpJump = platform.gpDash = platform.gpParry = platform.gpAnswer = false;
			platform.gpPressed = 0;
		}
		game.yaw += ( float( active( right ) ) - float( active( left ) ) ) *
					( profile.keyTurnRateRadPerSec / profile.simulationHz );
		if ( game.portrait &&
			 ( out.forward != 0 || out.side != 0 || out.jump || out.dash || out.parry || out.intent.any() ) )
			game.setPortrait( false );
		++nextTick;
		--counts.outstandingTicks;
		return out;
	}
	const Stats& stats() const { return counts; }
	// Absolute simulation timestamps and in-tick fractions, valid until the next consume.
	const auto* buttonTiming( uint16_t key ) const { return buttons.buttonTiming( key ); }
	// Most recent first. The lifetime count identifies overwritten receipts.
	const Receipt& recent( size_t offset = 0 ) const {
		if ( offset >= capacity || offset >= counts.consumed )
			throw std::out_of_range( "Input receipt expired or missing" );
		return history[( counts.consumed - 1 - offset ) % capacity];
	}
	void report() const {
		std::fprintf( stderr,
					  "Controls %" PRIu64 " consumed, %" PRIu64 " late, %" PRIu64
					  " superseded, %zu pending (peak %zu), %" PRIu64 " invalid, %" PRIu64 " overflow. "
					  "%" PRIu64 " capped draws, %" PRIu64 " ticks outstanding, peak %" PRIu64
					  " deferred, %.6f s excluded on rebase\n",
					  counts.consumed, counts.late, counts.superseded, pending, counts.peakPending,
					  counts.invalid, counts.overflow, counts.cappedDraws, counts.outstandingTicks,
					  counts.peakDeferredTicks, counts.pausedSeconds );
		std::fprintf( stderr,
					  "Frontier input %" PRIu64 " button events, %zu slots, %zu bytes, %" PRIu64 " dropped\n",
					  counts.subframeEvents, buttons.queueCapacity(), buttons.memoryBytes(),
					  buttons.droppedEventCount() );
		checkEvents();
	}

private:
	using enum Profile::Key;
	struct Pause {
		double begin, end, origin;
	};
	std::vector<Pause> pauses;
	size_t pauseHead = 0, pauseCount = 0;
	bool started = false;
	double origin = 0, lastDraw = 0, drawInterval = 0;
	double cutoff = std::numeric_limits<double>::infinity();
	uint64_t baseTick = 0, nextTick = 0, limit = 0, finalTarget = 0;
	::engine::input::frontier::SubframeInputStream buttons;
	double lastBlur = 0, stickChange = 0;
	float stickSide = 0, stickForward = 0;
	std::array<double, 128> lastChange{};
	struct PlatformLatch {
		bool active = false;
		bool gamepadConnected = false;
		::engine::character::ControllerFamily family =
			::engine::character::ControllerFamily::KeyboardMouse;
		::engine::character::CharacterIntent intent{};
		::engine::input::ExtendedPlayerControlSignals extended{};
		::engine::core::V2 localStick{};
		::engine::core::V2 pendingLookRad{};
		float pendingZoom = 0.f;
		bool gpSprintHeld = false;
		bool gpFocusHeld = false;
		bool gpJump = false;
		bool gpDash = false;
		bool gpParry = false;
		bool gpAnswer = false;
		uint16_t gpPressed = 0;
		uint16_t gpHeld = 0;
	} platform{};
	Stats counts;
	std::vector<Event> queue;
	std::vector<Receipt> history;
	size_t head = 0, pending = 0;

	const Pause& pauseAt( size_t i ) const { return pauses[( pauseHead + i ) % capacity]; }
	double boundary( uint64_t tick, double epoch ) const {
		return epoch + double( tick - baseTick ) / profile.simulationHz;
	}
	double boundary( uint64_t tick ) const { return boundary( tick, origin ); }
	void checkClock( double now, uint64_t tick ) const {
		if ( !std::isfinite( now ) || now < lastDraw )
			throw std::invalid_argument( "Invalid or decreasing input clock" );
		if ( started && tick != nextTick )
			throw std::logic_error( "Input and simulation ticks differ" );
	}
	void pointer( double seconds, Kind kind, double x, double y ) {
		constexpr double largest = std::numeric_limits<float>::max();
		if ( !( std::abs( x ) <= largest && std::abs( y ) <= largest ) ) {
			++counts.invalid;
			return;
		}
		push( { seconds, kind, 0, false, float( x ), float( y ) } );
	}
	// Use exact engine boundaries. At 120 Hz a second contains both
	// 8,333,333 and 8,333,334 ns intervals.
	static constexpr auto rate = ::engine::tick::TickRate::hz( ::engine::core::SimulationHz );
	// Use the original clock at the event timestamp. Subtracting a pause
	// from a rebased clock can change the rounding at an exact boundary.
	void schedule( Event& event ) const {
		double when = event.seconds, epoch = origin;
		for ( size_t i = pauseCount; i; --i ) {
			const auto& pause = pauseAt( i - 1 );
			if ( when > pause.end )
				break;
			when = std::min( when, pause.begin );
			epoch = pause.origin;
		}
		event.offsetNs = 0;
		event.eligibleTick = baseTick;
		if ( !started || when <= epoch )
			return;
		const double elapsed = ( when - epoch ) * profile.simulationHz;
		if ( elapsed >= double( UINT64_MAX - baseTick ) ) {
			event.eligibleTick = UINT64_MAX;
			return;
		}
		uint64_t t = baseTick + uint64_t( elapsed );
		if ( t > baseTick && when <= boundary( t, epoch ) )
			--t;
		else if ( when > boundary( t + 1, epoch ) )
			++t;
		event.eligibleTick = t;
		// Round only within the interval. Adjacent representable timestamps
		// across a tick edge can round to the same hardware nanosecond.
		const auto duration = rate.timeForTick( t + 1 ) - rate.timeForTick( t );
		const double begin = boundary( t, epoch ), end = boundary( t + 1, epoch );
		const double fraction = end > begin ? ( when - begin ) / ( end - begin ) : 0.;
		event.offsetNs = uint32_t( std::clamp( fraction, 0., 1. ) * duration + .5 );
	}
	void push( Event event ) {
		if ( !std::isfinite( event.seconds ) || event.seconds < 0 ) {
			++counts.invalid;
			return;
		}
		// Callbacks received during export have no interval of play.
		schedule( event );
		if ( pending == capacity ) {
			++counts.overflow;
			return;
		}
		// Append in constant time for chronological delivery. Insert a
		// delayed callback ahead of later events, preserving ties.
		size_t slot = ( head + pending ) % capacity;
		while ( slot != head ) {
			const size_t prior = ( slot + capacity - 1 ) % capacity;
			// A delayed callback received after an export cannot block a
			// release that was already eligible before that pause.
			if ( queue[prior].eligibleTick < event.eligibleTick ||
				 ( queue[prior].eligibleTick == event.eligibleTick && queue[prior].seconds <= event.seconds ) )
				break;
			queue[slot] = queue[prior];
			slot = prior;
		}
		queue[slot] = event;
		counts.peakPending = std::max( counts.peakPending, ++pending );
	}
	// Never let a C++ exception escape a Cocoa event callback.
	void checkEvents() const {
		if ( counts.overflow )
			throw std::overflow_error( "Control event queue overflow" );
		if ( counts.invalid )
			throw std::invalid_argument( "Invalid control event time or delta" );
	}
};
} // namespace orra
