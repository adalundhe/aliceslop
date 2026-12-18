#include "Game/Combat/SeparatingAxis.hpp"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>

using orra::V3;
using namespace orra::combat;

namespace {
FaceMotion fixed( V3 a, V3 b, V3 c ) {
	return { { a, b, c }, { a, b, c } };
}
FaceMotion point( V3 from, V3 to ) {
	return { { from, from, from }, { to, to, to } };
}
FaceMotion move( FaceMotion body, V3 from, V3 to ) {
	for ( int i = 0; i < 3; ++i ) {
		body.from[i] += from;
		body.to[i] += to;
	}
	return body;
}
FaceHit compare( const FaceMotion& a, const FaceMotion& b, float through = 1.f ) {
	const FaceHit full = closingFaceEntry( a, b, through );
	const FaceHit filtered = canMeet( a, b, through ) ? closingFaceEntry( a, b, through ) : FaceHit{};
	assert( filtered.fraction == full.fraction );
	assert( simd_all( filtered.source == full.source ) && simd_all( filtered.target == full.target ) );
	assert( simd_all( filtered.normal == full.normal ) );
	return full;
}
void reject( const FaceMotion& a, const FaceMotion& b, float through = 1.f ) {
	assert( !canMeet( a, b, through ) && !canMeet( b, a, through ) );
	assert( compare( a, b, through ).fraction == 2.f );
	assert( compare( b, a, through ).fraction == 2.f );
}

void timeAndSpace() {
	const V3 zero{};
	const auto plane = fixed( zero, V3{ 2, 0, 0 }, V3{ 0, 2, 0 } );
	const auto pass = point( V3{ .5f, .5f, 1 }, V3{ .5f, .5f, -1 } );
	// Both moving boxes cover the origin. X only agrees at 1/4 and Y at 3/4.
	reject( point( zero, zero ), point( V3{ -1, -3, 0 }, V3{ 3, 1, 0 } ) );
	// Coordinate windows overlap, but the path stays on x + y = 3.
	reject( plane, point( V3{ -1, 4, 0 }, V3{ 4, -1, 0 } ) );
	const float out = std::nextafter( 1.f, 2.f );
	reject( plane, point( V3{ 1, out, 1 }, V3{ 1, out, -1 } ) );
	reject( plane, pass, std::nextafter( .5f, 0.f ) );
	reject( plane, pass, 0.f );
	reject( plane, pass, std::numeric_limits<float>::quiet_NaN() );
	assert( compare( plane, pass, .5f ).fraction == .5f );
	assert( compare( pass, plane ).fraction == .5f );
	const auto early = point( V3{ .5f, .5f, 0x1p-60f }, V3{ .5f, .5f, -1.f } );
	assert( compare( early, plane ).fraction == 0x1p-60f );
	// Narrowing to an already rounded winner must preserve its tie bucket.
	const auto late = point( V3{ .5f, .5f, 5 }, V3{ .5f, .5f, -1 } );
	const float t = 5.f / 6.f;
	reject( late, plane, t );
	assert( compare( late, plane, face_sweep::tiedThrough( t, 1.f ) ).fraction == t );
}

void rotatingAndThin() {
	auto rotating = fixed( V3{}, V3{ 1, 0, 0 }, V3{ 0, 1, 0 } );
	rotating.to[1].y = rotating.to[2].z = 1.f;
	// A tangent precedes a closing event. Keep both in the geometric window.
	const auto p = point( V3{ .125f, .25f, -.005859375f }, V3{ .25f, .53125f, .298828125f } );
	assert( canMeet( p, rotating, .25f ) );
	assert( compare( p, rotating, .75f ).fraction == .75f );
	assert( compare( rotating, p ).fraction == .75f );
	rotating.to[2].z = 0.f;
	const auto reenter = point( V3{ .5f, .046875f, 0 }, V3{ .25f, .296875f, 0 } );
	assert( compare( reenter, rotating ).fraction == .75f );
	const auto a = move( fixed( V3{ -2, 0, 1 }, V3{ 2, 0, 1 }, V3{ 0, -2, 2 } ), V3{}, V3{ 0, 0, -2 } );
	constexpr float tilt = 0x1p-19f;
	const auto b = fixed( V3{ -1, -tilt, 0 }, V3{ 1, tilt, 0 }, V3{ 0, 1, -2 } );
	assert( compare( a, b ).fraction == .5f );
	const auto c = fixed( V3{ 0, -2, 0 }, V3{ 0, 2, 0 }, V3{ 1, 0, -2 } );
	const V3 old{ 4096, -8192, 1024 }, now{ 512, 32, -256 };
	assert( compare( move( a, old, now ), move( c, old, now ) ).fraction == .5f );
	const auto line = fixed( V3{}, V3{ 2, 0, 0 }, V3{ 1, 0, 0 } );
	assert( compare( line, point( V3{ -2, 0, 0 }, V3{ 2, 0, 0 } ) ).fraction == .5f );
	assert( canMeet( line, line ) && compare( line, line ).fraction == 2.f );
}

void changingShapes() {
	// Different endpoint motions per corner. The complete solver remains
	// the runtime parity control. Analytic fixtures above check geometry.
	uint32_t seed = 0x573e09u;
	auto sample = [&]() {
		seed = seed * 1664525u + 1013904223u;
		return float( int( seed >> 24 ) - 128 ) / 32.f;
	};
	auto body = [&]() {
		FaceMotion f{};
		for ( int i = 0; i < 3; ++i ) {
			f.from[i] = V3{ sample(), sample(), sample() };
			f.to[i] = V3{ sample(), sample(), sample() };
		}
		return f;
	};
	unsigned hits = 0, rejected = 0;
	for ( int k = 0; k < 512; ++k ) {
		const auto a = body(), b = body();
		const float deadline = float( 1 + k % 8 ) / 8.f;
		hits += compare( a, b, deadline ).fraction <= 1.f;
		rejected += !canMeet( a, b, deadline );
		compare( b, a, deadline );
	}
	assert( hits > 0 && rejected > 0 );
}
} // namespace

int main() {
	timeAndSpace();
	rotatingAndThin();
	changingShapes();
}
