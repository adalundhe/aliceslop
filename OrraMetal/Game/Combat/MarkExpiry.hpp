#pragma once
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

namespace orra::impact {
// Handle-indexed min-heap of per-recipient mark deadlines. Zero raw Alarm*
// pointers live in the heap: moving an Alarm (for example during pool vector
// reallocation) transfers its dense handle safely without UAF or dangling
// references. Swap the owner container and heap together.
class MarkExpiry {
public:
	struct Alarm {
		// A copied map keeps the keys for rebuilding its own queue. Only
		// arm and cancel may change an attached alarm's key or membership.
		uint32_t id{};
		double due{};
		Alarm() = default;
		Alarm( const Alarm& other ) noexcept : id( other.id ), due( other.due ) {}
		Alarm( Alarm&& other ) noexcept
			: id( other.id ), due( other.due ), handle( std::exchange( other.handle, detached ) ),
			  armedEpoch( std::exchange( other.armedEpoch, 0u ) ), epochPtr( std::move( other.epochPtr ) ) {}
		Alarm& operator=( const Alarm& other ) noexcept {
			assert( !armed() );
			if ( !armed() ) {
				id = other.id;
				due = other.due;
				handle = detached;
				armedEpoch = 0u;
				epochPtr.reset();
			}
			return *this;
		}
		Alarm& operator=( Alarm&& other ) noexcept {
			if ( this != &other ) {
				assert( !armed() );
				if ( !armed() ) {
					id = other.id;
					due = other.due;
					handle = std::exchange( other.handle, detached );
					armedEpoch = std::exchange( other.armedEpoch, 0u );
					epochPtr = std::move( other.epochPtr );
				}
			}
			return *this;
		}
		bool armed() const noexcept {
			return handle != detached && epochPtr != nullptr && *epochPtr == armedEpoch;
		}

	private:
		friend class MarkExpiry;
		static constexpr uint32_t detached = std::numeric_limits<uint32_t>::max();
		uint32_t handle = detached;
		uint64_t armedEpoch = 0u;
		std::shared_ptr<const uint64_t> epochPtr{};
		void reset() noexcept {
			handle = detached;
			armedEpoch = 0u;
			epochPtr.reset();
			id = 0;
			due = 0;
		}
	};

	MarkExpiry() = default;
	~MarkExpiry() noexcept {
		if ( epoch )
			++( *epoch );
	}
	MarkExpiry( const MarkExpiry& ) = delete;
	MarkExpiry& operator=( const MarkExpiry& ) = delete;
	void swap( MarkExpiry& other ) noexcept {
		heap.swap( other.heap );
		slotToHeap.swap( other.slotToHeap );
		freeHandles.swap( other.freeHandles );
		epoch.swap( other.epoch );
	}
	void reserve( std::size_t n ) {
		if ( !epoch )
			epoch = std::make_shared<uint64_t>( 1u );
		heap.reserve( n );
		const std::size_t cap = heap.capacity();
		slotToHeap.reserve( cap );
		freeHandles.reserve( cap );
	}
	std::size_t capacity() const noexcept { return heap.capacity(); }
	bool empty() const noexcept { return heap.empty(); }
	void clear() noexcept {
		heap.clear();
		slotToHeap.clear();
		freeHandles.clear();
		if ( epoch )
			++( *epoch );
	}
	uint32_t due( double now ) const noexcept {
		return !empty() && heap.front().due <= now ? heap.front().id : 0;
	}
	// A failed insert or update leaves the original deadline intact.
	bool arm( Alarm& alarm, uint32_t id, double when ) noexcept {
		if ( !id || !std::isfinite( when ) )
			return false;
		if ( !alarm.armed() ) {
			if ( !epoch || heap.size() == capacity() || heap.size() >= Alarm::detached )
				return false;
			uint32_t h = Alarm::detached;
			if ( !freeHandles.empty() ) {
				h = freeHandles.back();
				freeHandles.pop_back();
			} else {
				h = uint32_t( slotToHeap.size() );
				slotToHeap.push_back( Alarm::detached );
			}
			const uint32_t heapPos = uint32_t( heap.size() );
			heap.push_back( Node{ when, id, h } );
			slotToHeap[h] = heapPos;
			alarm.handle = h;
			alarm.armedEpoch = *epoch;
			alarm.epochPtr = epoch;
			alarm.id = id;
			alarm.due = when;
			repair( heapPos );
			return true;
		}
		if ( !owns( alarm ) )
			return false;
		const uint32_t heapPos = slotToHeap[alarm.handle];
		heap[heapPos].id = id;
		heap[heapPos].due = when;
		alarm.id = id;
		alarm.due = when;
		repair( heapPos );
		return true;
	}
	bool cancel( Alarm& alarm ) noexcept {
		if ( !owns( alarm ) )
			return false;
		const uint32_t h = alarm.handle;
		const uint32_t i = slotToHeap[h];
		const Node last = heap.back();
		heap.pop_back();
		slotToHeap[h] = Alarm::detached;
		freeHandles.push_back( h );
		alarm.reset();
		if ( i < heap.size() ) {
			heap[i] = last;
			slotToHeap[last.handle] = i;
			repair( i );
		}
		return true;
	}

private:
	struct Node {
		double due{};
		uint32_t id{};
		uint32_t handle{};
	};
	std::vector<Node> heap;
	std::vector<uint32_t> slotToHeap;
	std::vector<uint32_t> freeHandles;
	std::shared_ptr<uint64_t> epoch;

	bool owns( const Alarm& a ) const noexcept {
		if ( !epoch || !a.armed() || a.epochPtr.get() != epoch.get() || a.handle >= slotToHeap.size() )
			return false;
		const uint32_t pos = slotToHeap[a.handle];
		return pos < heap.size() && heap[pos].handle == a.handle;
	}
	static bool earlier( const Node& a, const Node& b ) noexcept {
		return a.due == b.due ? a.id < b.id : a.due < b.due;
	}
	void exchange( std::size_t i, std::size_t j ) noexcept {
		std::swap( heap[i], heap[j] );
		slotToHeap[heap[i].handle] = uint32_t( i );
		slotToHeap[heap[j].handle] = uint32_t( j );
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
