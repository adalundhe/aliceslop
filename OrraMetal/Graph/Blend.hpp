#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace orra::graph {
// An event retargets a layer. Several layers may be live together, and the
// native pose expression chooses whether to interpolate or add their outputs.
// No idle clock or per-frame traversal of nodes.
template <size_t N> class Blend {
	static_assert( N > 0 && N <= 64 );

public:
	struct Timing {
		float enter, exit;
		bool initial;
	};

private:
	struct Layer {
		float from = 0, target = 0, value = 0, elapsed = 0, duration = 0;
		float enter = 0, exit = 0;
	};
	std::array<Layer, N> layers{};
	uint64_t pending = 0;
	static constexpr uint64_t bit( size_t i ) { return uint64_t{ 1 } << i; }

public:
	constexpr explicit Blend( const std::array<Timing, N>& profile ) {
		for ( size_t i = 0; i < N; ++i ) {
			const auto& t = profile[i];
			auto& l = layers[i];
			l.enter = t.enter;
			l.exit = t.exit;
			l.from = l.value = l.target = t.initial ? 1.f : 0.f;
		}
	}
	constexpr float weight( size_t i ) const { return layers.at( i ).value; }
	constexpr bool moving() const { return pending != 0; }
	template <class Visitor> void visit( Visitor&& f ) const {
		for ( const auto& layer : layers ) {
			f( layer.from );
			f( layer.target );
			f( layer.value );
			f( layer.elapsed );
			f( layer.duration );
		}
	}
	constexpr uint64_t transitions() const { return pending; }
	bool set( size_t i, float target ) {
		if ( !std::isfinite( target ) || target < 0 || target > 1 )
			throw std::invalid_argument( "invalid blend target" );
		auto& l = layers.at( i );
		if ( l.target == target )
			return false;
		l.from = l.value;
		l.target = target;
		l.elapsed = 0;
		l.duration = target > l.from ? l.enter : l.exit;
		if ( l.duration == 0 || l.from == target ) {
			l.value = target;
			pending &= ~bit( i );
		} else
			pending |= bit( i );
		return true;
	}
	bool advance( float seconds ) {
		if ( !std::isfinite( seconds ) || seconds < 0 )
			throw std::invalid_argument( "invalid blend interval" );
		if ( seconds == 0 || !pending )
			return false;
		for ( uint64_t open = pending; open; open &= open - 1 ) {
			const auto i = std::countr_zero( open );
			auto& l = layers[i];
			l.elapsed += seconds;
			if ( l.elapsed >= l.duration ) {
				l.value = l.target;
				l.elapsed = l.duration;
				pending &= ~bit( i );
			} else {
				const float t = l.elapsed / l.duration;
				l.value = l.from + ( l.target - l.from ) * ( t * t * ( 3 - 2 * t ) );
			}
		}
		return true;
	}
};
} // namespace orra::graph
