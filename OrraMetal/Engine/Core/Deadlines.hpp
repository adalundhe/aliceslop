#pragma once
#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace engine::core {
// Each owner has its own clock. Keys identify idempotent work, never
// payloads (which go into Changes). The heap holds at most one deadline
// per key. Wake is earliest-wins, cancel removes the entry immediately.
// Enum order resolves ties, so insertion order cannot change replay.
template <class Key> class Deadlines {
	static_assert( std::is_enum_v<Key> );
	static constexpr unsigned count = unsigned( Key::Count );
	static_assert( count > 0 );
	struct Entry {
		uint64_t at;
		Key key;
	};
	std::array<Entry, count> heap{};
	std::array<unsigned, count> slot{}; // 1-based; zero means asleep
	unsigned live = 0;
	uint64_t now = 0;
	bool dispatching = false;
	Key dispatch{};

	static unsigned index( Key key ) {
		if ( unsigned( key ) >= count )
			throw std::out_of_range( "Bad local deadline" );
		return unsigned( key );
	}
	static bool earlier( Entry a, Entry b ) { return a.at < b.at || ( a.at == b.at && a.key < b.key ); }
	void set( unsigned i, Entry e ) {
		slot[unsigned( e.key )] = i + 1;
		heap[i] = e;
	}
	void balance( unsigned i, Entry e ) {
		while ( i && earlier( e, heap[( i - 1 ) / 2] ) ) {
			unsigned parent = ( i - 1 ) / 2;
			set( i, heap[parent] );
			i = parent;
		}
		for ( unsigned child = 2 * i + 1; child < live; child = i * 2 + 1 ) {
			if ( child + 1 < live && earlier( heap[child + 1], heap[child] ) )
				++child;
			if ( !earlier( heap[child], e ) )
				break;
			set( i, heap[child] );
			i = child;
		}
		set( i, e );
	}

public:
	static constexpr uint64_t never = std::numeric_limits<uint64_t>::max();
	uint64_t first() const { return live ? heap[0].at : never; }
	bool pending( Key key ) const { return slot[index( key )] != 0; }
	uint64_t when( Key key ) const {
		const auto s = slot[index( key )];
		return s ? heap[s - 1].at : never;
	}
	void cancel( Key key ) {
		auto& s = slot[index( key )];
		if ( !s )
			return;
		const unsigned i = s - 1;
		s = 0;
		if ( i != --live )
			balance( i, heap[live] );
	}
	void wake( Key key, uint64_t at ) {
		if ( at < now || at == never || ( dispatching && at == now && key <= dispatch ) )
			throw std::logic_error( "Rewound or recursive local deadline" );
		const auto s = slot[index( key )];
		if ( s && heap[s - 1].at <= at )
			return;
		balance( s ? s - 1 : live++, { at, key } );
	}
	template <class Fn> void through( uint64_t end, Fn&& run ) {
		if ( end == never || end < now || dispatching )
			throw std::logic_error( "Invalid local clock advance" );
		while ( live && heap[0].at <= end ) {
			const auto next = heap[0];
			cancel( next.key );
			now = next.at;
			dispatch = next.key;
			struct Guard {
				bool& flag;
				~Guard() { flag = false; }
			} guard{ dispatching };
			dispatching = true;
			run( next.key, next.at );
		}
		now = end;
	}
};
} // namespace engine::core