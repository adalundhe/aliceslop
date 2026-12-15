#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <exception>
#include <memory>
#include <utility>
#include <dispatch/dispatch.h>

namespace orra::jobs {
// A stop source owns one scope. The token borrows it for the duration of a
// synchronous join and may be shared with nested calls in that scope.
class StopToken {
	const std::atomic<bool>* flag = nullptr;
	friend class StopSource;
	explicit StopToken( const std::atomic<bool>& f ) : flag( &f ) {}

public:
	StopToken() = default;
	bool stopped() const noexcept { return flag && flag->load( std::memory_order_acquire ); }
};
class StopSource {
	std::atomic<bool> flag{ false };

public:
	StopToken token() const& noexcept { return StopToken( flag ); }
	StopToken token() const&& = delete;
	void requestStop() noexcept { flag.store( true, std::memory_order_release ); }
};

namespace detail {
inline thread_local unsigned depth = 0;
struct Scope {
	Scope() { ++depth; }
	~Scope() { --depth; }
};
template <class Fn> struct Batch {
	const Fn& run;
	size_t count;
	size_t grain;
	StopToken token;
	std::atomic<bool> failed{ false };
	std::exception_ptr defect{};
	static void visit( void* ctx, size_t slice ) noexcept {
		auto& b = *static_cast<Batch*>( ctx );
		if ( b.failed.load( std::memory_order_relaxed ) || b.token.stopped() )
			return;
		Scope scope;
		const size_t first = slice * b.grain;
		const size_t last = first + std::min( b.grain, b.count - first );
		// No exception may unwind through a dispatch callback. Domain
		// errors stay in typed result slots, reserved by the caller.
		try {
			for ( size_t i = first; i != last && !b.token.stopped(); ++i )
				b.run( i );
		} catch ( ... ) {
			if ( !b.failed.exchange( true, std::memory_order_relaxed ) )
				b.defect = std::current_exception();
		}
	}
};
} // namespace detail

// Each job writes only its numbered slot. Return only after all workers have
// left scope. Discard incomplete output on cancellation. Only the owner may
// commit, in input order, after checking the result of this join.
template <class Fn> bool parallelFor( size_t count, size_t grain, const Fn& fn, StopToken token = {} ) {
	if ( !count || token.stopped() )
		return !token.stopped();
	if ( !grain )
		grain = 1;
	if ( count <= grain || detail::depth ) {
		detail::Scope scope;
		for ( size_t i = 0; i != count; ++i ) {
			if ( token.stopped() )
				return false;
			fn( i );
		}
	} else {
		detail::Batch<Fn> b{ fn, count, grain, token };
		dispatch_apply_f( 1 + ( count - 1 ) / grain, DISPATCH_APPLY_AUTO, &b, &detail::Batch<Fn>::visit );
		if ( b.defect )
			std::rethrow_exception( b.defect );
	}
	return !token.stopped();
}
} // namespace orra::jobs
