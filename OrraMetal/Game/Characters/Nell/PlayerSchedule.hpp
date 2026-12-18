#pragma once
#include "Game/Characters/Nell/PlayerComponents.hpp"
#include "Engine/Core/Deadlines.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Characters/Locomotion/MotionEvents.hpp"

namespace orra::player {
// One playback owns one local clock. These are wakeups, never untyped
// payloads. Only the corresponding entity effect can deliver or change a
// player/camera value.
class Schedule {
	enum class Task : uint8_t { Follow, Probe, Iris, Count };
	Deadlines<Task> due;
	Signals::Journal::Cursor cursor{};
	uint64_t time = 0, probeAllowed = 0;
	bool initialized = false, transient = false, boundary = false;
	Entity owner{};
	uint32_t layout = 0;
	Command previous{}, held{};
	Support last{};
	V3 eye{}, axis{};
	static constexpr auto& profile = resources::Follow::Dancer.data;
	static constexpr uint64_t spacing = uint64_t( profile.sampleSeconds * SimulationHz + .5f );

	static constexpr uint64_t transientSpacing = 2;
	static_assert( ( Iris::capacity - 1 ) * transientSpacing >
				   resources::Adaptation::Hazel.data.delaySeconds * SimulationHz );

	template <class T> static const T& requireComponent( const Registry& w, Entity e ) {
		const auto* p = w.get<T>( e );
		if ( !p )
			throw std::logic_error( "Missing active player component" );
		return *p;
	}
	template <class T> static void commit( Registry& w, Entity e, T value ) {
		if ( !w.replace( e, std::move( value ) ) )
			throw std::logic_error( "Stale player effect" );
	}
	template <class M> static auto deliver( const Registry& w, Entity e, M request ) {
		const auto r = e.send( request ).run( { w, {} } );
		if ( !r )
			throw std::logic_error( "Invalid or unhandled player effect" );
		return r.value();
	}

public:
	struct Work {
		bool relocate = false;
		bool checkpoint = false;
	};
	struct Head {
		V3 position{}, direction{};
	};
	struct Statistics {
		uint64_t inputs = 0, lookups = 0, cameraSteps = 0, pupilSteps = 0;
	} counters;
	uint64_t next() const { return due.first(); }
	uint64_t localTime() const { return time; }

	void reset( Registry& w, Entity player, Entity camera, const Signals::Journal& changes, float level,
				Head head, Incident light, float& pupil ) {
		*this = {};
		cursor = changes.subscribe();
		last = { level, level, level, false };
		eye = head.position;
		axis = head.direction;
		auto mount = requireComponent<CameraMount>( w, camera );
		mount.level.state = level;
		commit( w, camera, mount );
		auto sight = requireComponent<Eye>( w, player );
		pupil = deliver( w, player, Illuminate{ light } );
		sight.iris.state.prime( pupil );
		commit( w, player, sight );
		probeAllowed = spacing;
	}

	// Include delayed responses in the replay witness. Addresses, pooled
	// slots and instrumentation never participate in determinism.
	uint64_t digest( const Registry& w, Entity player ) const {
		uint64_t h = 14695981039346656037ull;
		auto mix = [&]( uint64_t v ) { h = ( h ^ v ) * 1099511628211ull; };
		auto scalar = [&]( float x ) { mix( std::bit_cast<uint32_t>( x ) ); };
		mix( time );
		mix( probeAllowed );
		mix( transient );
		mix( boundary );
		for ( unsigned t = 0; t < unsigned( Task::Count ); ++t )
			mix( due.when( Task( t ) ) );
		for ( int j = 0; j < 3; ++j ) {
			scalar( eye[j] );
			scalar( axis[j] );
		}
		scalar( last.feet );
		scalar( last.surface );
		scalar( last.body );
		mix( last.aloft );
		const auto& s = requireComponent<Eye>( w, player ).iris.state;
		scalar( s.value );
		scalar( s.target );
		scalar( s.previous );
		mix( s.count );
		for ( unsigned i = 0; i < s.count; ++i ) {
			auto a = s.arrivals[( s.first + i ) % Iris::capacity];
			mix( a.due );
			scalar( a.value );
		}
		return h;
	}

	// Edge commands are never deduplicated. Held controls are computed on a
	// change and remain available to the local support integrator.
	Command accept( const Registry& w, Entity player, Command input ) {
		const auto active = w.composition( player );
		if ( initialized && owner == player && layout == active && !input.impulse() && input.same( previous ) )
			return held;
		const auto current = deliver( w, player, Control{ input } );
		++counters.inputs;
		owner = player;
		layout = active;
		previous = input;
		held = current;
		initialized = !input.impulse();
		return current;
	}

	Work publish( const Signals::Journal& journal, Support support, Head head, bool lightChanged,
				  bool pulse = false ) {
		++time;
		Work next{};
		for ( const auto& change : cursor.take( journal ) ) {
			if ( change.kind == Change::Moved )
				next.relocate = true;
			if ( change.kind == Change::Moved || change.kind == Change::Turned ||
				 change.kind == Change::SupportFound || change.kind == Change::Touchdown )
				next.checkpoint = true;
			if ( change.kind == Change::Cancel )
				lightChanged = true;
		}
		if ( last != support ) {
			last = support;
			due.wake( Task::Follow, time );
		}
		// The rig has already solved the pose. Publish a changed receiver
		// when its head has travelled 5 mm or rotated by about one degree.
		// Immediate onset and release, even for a still head. Resolve short
		// pulses at 60 Hz only while the source is varying.
		if ( pulse != transient ) {
			boundary = true;
			transient = pulse;
			due.wake( Task::Probe, time );
		} else if ( pulse || lightChanged || simd_distance_squared( eye, head.position ) > .25f ||
					simd_dot( axis, head.direction ) < .99985f )
			due.wake( Task::Probe, std::max( time, probeAllowed ) );
		return next;
	}

	template <class Sense>
	void service( Registry& world, Entity player, Entity camera, Head head, Sense&& sample, float& level,
				  float& pupil ) {
		if ( due.first() > time )
			return;
		due.through( time, [&]( Task task, uint64_t at ) {
			switch ( task ) {
				case Task::Follow: {
					auto mount = requireComponent<CameraMount>( world, camera );
					const auto response = deliver( world, camera, Follow{ last, SimulationTick } );
					level = mount.level.state = response.heightCm;
					commit( world, camera, mount );
					++counters.cameraSteps;
					if ( !response.asleep )
						due.wake( task, at + 1 );
					break;
				}
				case Task::Probe: {
					eye = head.position;
					axis = head.direction;
					const float target = deliver( world, player, Illuminate{ sample( head ) } );
					auto sight = requireComponent<Eye>( world, player );
					auto& iris = sight.iris;
					if ( iris.state.expose( at, target, iris.base->data, boundary ) ) {
						due.wake( Task::Iris, iris.state.next( at ) );
						commit( world, player, sight );
					}
					boundary = false;
					++counters.lookups;
					probeAllowed = at + ( transient ? transientSpacing : spacing );
					break;
				}
				case Task::Iris: {
					auto sight = requireComponent<Eye>( world, player );
					auto& iris = sight.iris;
					iris.state.advance( at, iris.base->data );
					pupil = iris.state.value;
					const auto next = iris.state.next( at );
					if ( next != UINT64_MAX )
						due.wake( task, next );
					commit( world, player, sight );
					++counters.pupilSteps;
					break;
				}
				case Task::Count:
					throw std::logic_error( "Invalid player wake" );
			}
		} );
	}
};
} // namespace orra::player
