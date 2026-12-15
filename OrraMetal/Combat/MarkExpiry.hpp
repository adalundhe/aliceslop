#pragma once
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace orra::impact {
// One stable map-owned Alarm per recipient. Cancel before extracting,
// erasing or relocating its node. Swap the map and heap together. Clear
// before dropping the heap if the nodes will survive it. Destruction
// alone never dereferences the owner's nodes.
class MarkExpiry {
public:
	struct Alarm {
		// A copied map keeps the keys for rebuilding its own queue. Only
		// arm and cancel may change an attached alarm's key or membership.
		uint32_t id{};
		double due{};
		Alarm() = default;
		Alarm( const Alarm& other ) noexcept : id( other.id ), due( other.due ) {}
		Alarm& operator=( const Alarm& other ) noexcept {
			assert( !armed() );
			if ( !armed() ) {
				id = other.id;
				due = other.due;
			}
			return *this;
		}
		bool armed() const noexcept { return slot != detached; }

	private:
		friend class MarkExpiry;
		static constexpr std::size_t detached = std::size_t( -1 );
		std::size_t slot = detached;
		void reset() noexcept {
			slot = detached;
			id = 0;
			due = 0;
		}
	};

	MarkExpiry() = default;
	MarkExpiry( const MarkExpiry& ) = delete;
	MarkExpiry& operator=( const MarkExpiry& ) = delete;
	void swap( MarkExpiry& other ) noexcept { heap.swap( other.heap ); }
	void reserve( std::size_t n ) { heap.reserve( n ); }
	std::size_t capacity() const noexcept { return heap.capacity(); }
	bool empty() const noexcept { return heap.empty(); }
	void clear() noexcept {
		for ( Alarm* alarm : heap )
			alarm->reset();
		heap.clear();
	}
	uint32_t due( double now ) const noexcept {
		return !empty() && heap.front()->due <= now ? heap.front()->id : 0;
	}
	// A failed insert or update leaves the original deadline intact.
	bool arm( Alarm& alarm, uint32_t id, double when ) noexcept {
		if ( !id || !std::isfinite( when ) )
			return false;
		if ( !alarm.armed() ) {
			if ( heap.size() == capacity() )
				return false;
			alarm.slot = heap.size();
			heap.push_back( &alarm );
		} else if ( !owns( alarm ) )
			return false;
		alarm.id = id;
		alarm.due = when;
		repair( alarm.slot );
		return true;
	}
	bool cancel( Alarm& alarm ) noexcept {
		if ( !owns( alarm ) )
			return false;
		const auto i = alarm.slot;
		Alarm* last = heap.back();
		heap.pop_back();
		alarm.reset();
		if ( i < heap.size() ) {
			heap[i] = last;
			last->slot = i;
			repair( i );
		}
		return true;
	}

private:
	std::vector<Alarm*> heap;
	bool owns( const Alarm& a ) const noexcept { return a.slot < heap.size() && heap[a.slot] == &a; }
	static bool earlier( const Alarm* a, const Alarm* b ) noexcept {
		return a->due == b->due ? a->id < b->id : a->due < b->due;
	}
	void exchange( std::size_t i, std::size_t j ) noexcept {
		std::swap( heap[i], heap[j] );
		heap[i]->slot = i;
		heap[j]->slot = j;
	}
	void repair( std::size_t i ) noexcept {
		while ( i && earlier( heap[i], heap[( i - 1 ) / 2] ) ) {
			exchange( i, ( i - 1 ) / 2 );
			i = ( i - 1 ) / 2;
		}
		while ( i < heap.size() / 2 ) {
			auto child = 2 * i + 1;
			if ( child + 1 < heap.size() && earlier( heap[child + 1], heap[child] ) )
				++child;
			if ( !earlier( heap[child], heap[i] ) )
				break;
			exchange( i, child );
			i = child;
		}
	}
};
} // namespace orra::impact
