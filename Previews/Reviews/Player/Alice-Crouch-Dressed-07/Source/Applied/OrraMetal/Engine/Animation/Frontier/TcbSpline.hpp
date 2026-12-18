#pragma once
#include "Engine/Core/Scene.hpp"
#include <algorithm>
#include <array>
namespace engine::animation::frontier {
using ::engine::core::V3;
// Exact Kochanek-Bartels (TCB) Cubic Hermite spline evaluation & derivative for positions.
inline void evalTcbHermiteV3( V3 p0, V3 p1, V3 p2, V3 p3, float dtPrev, float dtCurr, float dtNext, float u,
							  float t1, float c1, float b1, float t2, float c2, float b2, V3& outPos,
							  V3& outDerivPerSec ) noexcept {
	const float safePrev = std::max( dtPrev, 1e-5f );
	const float safeCurr = std::max( dtCurr, 1e-5f );
	const float safeNext = std::max( dtNext, 1e-5f );

	const float sOut = ( 2.0f * safeCurr ) / ( safePrev + safeCurr );
	const float sIn = ( 2.0f * safeCurr ) / ( safeCurr + safeNext );

	const V3 d01 = p1 - p0;
	const V3 d12 = p2 - p1;
	const V3 d23 = p3 - p2;

	const V3 m1Out = sOut * ( ( 0.5f * ( 1.0f - t1 ) * ( 1.0f + c1 ) * ( 1.0f + b1 ) ) * d01 +
							  ( 0.5f * ( 1.0f - t1 ) * ( 1.0f - c1 ) * ( 1.0f - b1 ) ) * d12 );
	const V3 m2In = sIn * ( ( 0.5f * ( 1.0f - t2 ) * ( 1.0f - c2 ) * ( 1.0f + b2 ) ) * d12 +
							( 0.5f * ( 1.0f - t2 ) * ( 1.0f + c2 ) * ( 1.0f - b2 ) ) * d23 );

	const float u2 = u * u;
	const float u3 = u2 * u;
	const float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
	const float h10 = u3 - 2.0f * u2 + u;
	const float h01 = -2.0f * u3 + 3.0f * u2;
	const float h11 = u3 - u2;

	outPos = h00 * p1 + h10 * m1Out + h01 * p2 + h11 * m2In;

	const float dh00 = 6.0f * u2 - 6.0f * u;
	const float dh10 = 3.0f * u2 - 4.0f * u + 1.0f;
	const float dh01 = -6.0f * u2 + 6.0f * u;
	const float dh11 = 3.0f * u2 - 2.0f * u;
	outDerivPerSec = ( dh00 * p1 + dh10 * m1Out + dh01 * p2 + dh11 * m2In ) / safeCurr;
}

// A fixed-span selection can be shared by all channels of one pose.
// Model data must contain strictly increasing knot times. Endpoint
// velocities are zero, and interior derivatives use the true knot spacing.
template <size_t N> struct TcbSpan {
	static_assert( N >= 2 );
	size_t a, b, c, d;
	float before, duration, after, u, enter, exit;
	TcbSpan( const std::array<float, N>& t, float time, float tension ) {
		const auto hi = std::upper_bound( t.begin() + 1, t.end() - 1, time );
		c = size_t( hi - t.begin() );
		b = c - 1;
		a = b ? b - 1 : b;
		d = std::min( c + 1, N - 1 );
		duration = t[c] - t[b];
		before = b ? t[b] - t[a] : duration;
		after = c == d ? duration : t[d] - t[c];
		u = std::clamp( ( time - t[b] ) / duration, 0.f, 1.f );
		enter = a == b ? 1.f : tension;
		exit = d == c ? 1.f : tension;
	}
	V3 sample( const std::array<float, 3 * N>& values ) const noexcept {
		auto read = [&]( size_t i ) { return V3{ values[3*i], values[3*i+1], values[3*i+2] }; };
		V3 position{}, velocity{};
		evalTcbHermiteV3( read(a), read(b), read(c), read(d), before, duration, after, u,
			enter, 0, 0, exit, 0, 0, position, velocity );
		return position;
	}
};

} // namespace engine::animation::frontier
