#pragma once
#include "PlayerIntent.hpp"
#include <algorithm>
#include <array>
#include <bitset>
#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>

namespace orra {
// AppKit callbacks and the view's tick loop share one thread. All timestamps
// are uptime seconds, including events received before the first drawable.
class Controls {
public:
	static constexpr size_t capacity = 1024;
	static constexpr uint64_t ticksPerDraw = 30;
	struct Command {
		float forward, side;
		bool sprint, jump, dash;
		unsigned recordingEdges;
		bool parry = false, focus = false;
		PlayerIntent intent{};
	};
	enum class Kind : uint8_t { Key, Shift, Drag, Scroll, Blur, Review, Stick };
	struct Event {
		double seconds;
		Kind kind;
		uint16_t code = 0;
		bool down = false;
		float x = 0, y = 0;
		uint64_t eligibleTick = 0; // assigned once, unaffected by later export pauses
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
		double pausedSeconds = 0;
	};

	// Hardware key codes in ActionKey order, independent of text entry.
	static constexpr std::array<uint16_t, PlayerIntent::count> bindings{ 7,	 9,	 17, 6,	 11, 38,
																		 40, 37, 32, 34, 4,	 31 };
	static_assert( []() {
		for ( unsigned i = 0; i < bindings.size(); ++i ) {
			if ( bindings[i] >= 128 )
				return false;
			for ( unsigned j = 0; j < i; ++j )
				if ( bindings[i] == bindings[j] )
					return false;
		}
		return true;
	}() );

	void stick( double seconds, float rightward, float forward ) {
		if ( !( std::abs( rightward ) <= 1.f && std::abs( forward ) <= 1.f ) ) {
			++counts.invalid;
			return;
		}
		push( { seconds, Kind::Stick, 0, false, rightward, forward } );
	}
	void key( double seconds, uint16_t code, bool down ) {
		if ( std::find( bindings.begin(), bindings.end(), code ) != bindings.end() ) {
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
	void blur( double seconds ) { push( { seconds, Kind::Blur } ); }

	// Rebase after a blocking export. Keep the events, including releases
	// and focus changes, and account for all unsimulated wall time here.
	void start( double now, uint64_t tick ) {
		checkClock( now, tick );
		if ( started )
			counts.pausedSeconds += now - boundary( tick );
		started = true;
		origin = lastDraw = now;
		pauseHead = pauseCount = 0;
		baseTick = nextTick = limit = tick;
		cutoff = std::numeric_limits<double>::infinity();
		counts.outstandingTicks = 0;
		for ( size_t i = 0; i < pending; ++i ) {
			auto& event = queue[( head + i ) % capacity];
			event.eligibleTick = eligibleTick( event.seconds );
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

	// Shutdown only. Keep the original cutoff across capped batches,
	// even when processing a record edge excludes an export in between.
	uint64_t finalDue( double now, uint64_t tick ) {
		auto target = through( now, tick );
		if ( std::isfinite( cutoff ) )
			return admit( tick, finalTarget );
		if ( boundary( target ) < now ) {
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

private:
	uint64_t through( double now, uint64_t tick ) {
		checkEvents();
		checkClock( now, tick );
		if ( !started )
			throw std::logic_error( "Input clock has not started" );
		lastDraw = now;
		const double elapsed = ( now - origin ) * hz;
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
		std::bitset<128> pressed;
		bool changed = false;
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
				case Kind::Shift:
					lastChange[event.code] = event.seconds;
					changed = true;
					if ( event.down && !held[event.code] )
						pressed[event.code] = true;
					held[event.code] = event.down;
					if ( event.down ) {
						if ( event.code == record )
							++edges;
						if ( event.code == answer )
							game.answer();
						if ( event.code == portrait || event.code == f6 )
							game.setPortrait( !game.portrait );
					}
					break;
				case Kind::Review:
					// A start edge closes access immediately. Stopping releases
					// the location lock after the tick has reached the tape.
					if ( !edges )
						game.reviewMark( event.code );
					break;
				case Kind::Drag:
					game.yaw += event.x * .006f;
					game.pitch = std::clamp( game.pitch + event.y * .005f, -.72f, .98f );
					break;
				case Kind::Scroll:
					game.zoom = std::clamp( game.zoom - event.y * .013f, -.65f, 1.75f );
					game.portrait = game.zoom < .5f;
					break;
				case Kind::Stick: {
					// One radial dead zone keeps diagonal speed continuous.
					const float radius = std::hypot( event.x, event.y );
					constexpr float dead = .14f;
					const float scale =
						radius > dead ? ( std::min( radius, 1.f ) - dead ) / ( ( 1.f - dead ) * radius ) : 0.f;
					changed = true;
					stickChange = event.seconds;
					stickSide = event.x * scale;
					stickForward = event.y * scale;
					break;
				}
				case Kind::Blur:
					changed = true;
					if ( stickChange <= event.seconds )
						stickForward = stickSide = 0;
					lastBlur = event.seconds;
					for ( size_t i = 0; i < lastChange.size(); ++i )
						if ( lastChange[i] <= lastBlur ) {
							held.reset( i );
							pressed.reset( i );
						}
					break;
			}
		}
		// A held command is a value between edges. Build it on changes only.
		// A tap consumed on this boundary is distinct from the state carried
		// into the next one, including a full press and release in one interval.
		auto sample = [&]( const std::bitset<128>& state ) {
			Command command{};
			for ( unsigned i = 0; i < bindings.size(); ++i )
				if ( state[bindings[i]] )
					command.intent.held |= PlayerIntent::bit( ActionKey( i ) );
			const bool keys = state[w] || state[up] || state[s] || state[downArrow] || state[d] || state[a];
			command.forward =
				!keys ? stickForward : float( state[w] || state[up] ) - float( state[s] || state[downArrow] );
			command.side = !keys ? stickSide : float( state[d] ) - float( state[a] );
			command.sprint = state[shiftKey];
			command.focus = state[q];
			return command;
		};
		if ( changed )
			sustained = sample( held );
		Command out = sustained;
		if ( pressed.any() ) {
			// A short direction tap must still move for one integration interval.
			auto impulse = sample( held | pressed );
			impulse.intent.held = sustained.intent.held;
			for ( unsigned i = 0; i < bindings.size(); ++i )
				if ( pressed[bindings[i]] )
					impulse.intent.pressed |= PlayerIntent::bit( ActionKey( i ) );
			impulse.jump = pressed[space];
			impulse.dash = pressed[g];
			impulse.parry = pressed[f];
			out = impulse;
		}
		out.recordingEdges = edges;
		game.yaw +=
			( float( held[right] || pressed[right] ) - float( held[left] || pressed[left] ) ) * ( 1.65f / hz );
		if ( game.portrait &&
			 ( out.forward != 0 || out.side != 0 || out.jump || out.dash || out.parry || out.intent.any() ) )
			game.setPortrait( false );
		++nextTick;
		--counts.outstandingTicks;
		return out;
	}
	const Stats& stats() const { return counts; }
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
		checkEvents();
	}

private:
	static constexpr unsigned hz = 120;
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
		up = 126
	};
	struct Pause {
		double begin, end, origin;
	};
	std::array<Pause, capacity> pauses{};
	size_t pauseHead = 0, pauseCount = 0;
	bool started = false;
	double origin = 0, lastDraw = 0;
	double cutoff = std::numeric_limits<double>::infinity();
	uint64_t baseTick = 0, nextTick = 0, limit = 0, finalTarget = 0;
	std::bitset<128> held;
	Command sustained{};
	double lastBlur = 0, stickChange = 0;
	float stickSide = 0, stickForward = 0;
	std::array<double, 128> lastChange{};
	Stats counts;
	std::array<Event, capacity> queue{};
	std::array<Receipt, capacity> history{};
	size_t head = 0, pending = 0;

	const Pause& pauseAt( size_t i ) const { return pauses[( pauseHead + i ) % capacity]; }
	double boundary( uint64_t tick, double epoch ) const { return epoch + double( tick - baseTick ) / hz; }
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
	// Use the original clock at the event timestamp. Subtracting a pause
	// from a rebased clock can change the rounding at an exact boundary.
	uint64_t eligibleTick( double seconds ) const {
		double when = seconds, epoch = origin;
		for ( size_t i = pauseCount; i; --i ) {
			const auto& pause = pauseAt( i - 1 );
			if ( when > pause.end )
				break;
			when = std::min( when, pause.begin );
			epoch = pause.origin;
		}
		if ( !started || when <= epoch )
			return baseTick;
		const double elapsed = ( when - epoch ) * hz;
		if ( elapsed >= double( UINT64_MAX - baseTick ) )
			return UINT64_MAX;
		uint64_t t = baseTick + uint64_t( elapsed );
		if ( t > baseTick && when <= boundary( t, epoch ) )
			--t;
		else if ( when > boundary( t + 1, epoch ) )
			++t;
		return t;
	}
	void push( Event event ) {
		if ( !std::isfinite( event.seconds ) || event.seconds < 0 ) {
			++counts.invalid;
			return;
		}
		// Callbacks received during export have no interval of play.
		event.eligibleTick = eligibleTick( event.seconds );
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
