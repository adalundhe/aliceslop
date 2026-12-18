#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <type_traits>

namespace orra {
// One owner publishes at a simulation boundary. Observers borrow the sealed,
// immutable batch for that boundary. Cursors are per consumer and copied with
// a recording. No retained pointers, fan-out lists or callback re-entry.
template <typename Event, size_t capacity> class Changes {
	static_assert( capacity && std::is_trivially_copyable_v<Event> );

public:
	using Batch = std::span<const Event>;
	struct Cursor {
		uint64_t seen = 0;
		Batch take( const Changes& source ) {
			if ( seen == source.serial )
				return {};
			auto batch = source.read();
			if ( seen != source.serial - batch.size() )
				throw std::logic_error( "Missed or rewound change batch" );
			seen = source.serial;
			return batch;
		}
	};
	Cursor subscribe() const { return { serial }; }
	Batch read() const { return { items.data(), used }; }
	uint64_t revision() const { return serial; }
	void begin() { used = 0; }
	void emit( Event item ) {
		if ( used == capacity || serial == std::numeric_limits<uint64_t>::max() )
			throw std::length_error( "Change batch exhausted" );
		items[used++] = item;
		++serial;
	}

private:
	std::array<Event, capacity> items{};
	size_t used = 0;
	uint64_t serial = 0;
};
} // namespace orra