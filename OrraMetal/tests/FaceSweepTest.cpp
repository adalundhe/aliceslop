#include "Game/Combat/FaceSweep.hpp"
#include <cassert>
#include <cmath>
#include <limits>

using orra::V3;
using namespace orra::combat;

namespace {
FaceMotion fixed( V3 a, V3 b, V3 c ) {
	return { { a, b, c }, { a, b, c } };
}
FaceMotion point( V3 a, V3 b ) {
	return { { a, a, a }, { b, b, b } };
}
FaceMotion shift( FaceMotion f, V3 from, V3 to ) {
	for ( int i = 0; i < 3; ++i ) {
		f.from[i] += from;
		f.to[i] += to;
	}
	return f;
}
V3 at( const FaceMotion& m, V3 weights, float t ) {
	assert( simd_all( weights >= 0.f ) && simd_all( weights <= 1.f ) );
	assert( std::abs( weights.x + weights.y + weights.z - 1.f ) < 2.e-7f );
	V3 sum{};
	for ( int i = 0; i < 3; ++i )
		sum += weights[i] * ( ( 1.f - t ) * m.from[i] + t * m.to[i] );
	return sum;
}
void miss( const FaceMotion& a, const FaceMotion& b, float through = 1.f ) {
	const auto h = faceEntry( a, b, through );
	assert( h.fraction == 2.f && simd_all( h.normal == 0.f ) && simd_all( h.source == 0.f ) &&
			simd_all( h.target == 0.f ) );
}
FaceHit check( const FaceMotion& a, const FaceMotion& b, float time, float through = 1.f ) {
	const auto h = faceEntry( a, b, through );
	assert( h.fraction > 0.f && h.fraction <= through && std::abs( h.fraction - time ) < 2.e-7f );
	assert( std::abs( simd_length( h.normal ) - 1.f ) < 2.e-7f );
	auto relative = [&]( float t ) { return at( a, h.source, t ) - at( b, h.target, t ); };
	assert( simd_length( relative( h.fraction ) ) < 1.e-6f );
	assert( simd_dot( relative( 1.f ) - relative( 0.f ), h.normal ) > 0.f );
	return h;
}

void vertexFace() {
	const auto a =
		FaceMotion{ { { 0, 0, 1 }, { 4, 1, 5 }, { -4, -1, 5 } }, { { 0, 0, -3 }, { 4, 1, 5 }, { -4, -1, 5 } } };
	auto b = fixed( V3{ -3, -3, 0 }, V3{ 3, -3, 0 }, V3{ 0, 3, 0 } );
	const auto ab = check( a, b, .25f, .25f ), ba = check( b, a, .25f );
	const V3 vertex{ 1, 0, 0 }, face{ .25f, .25f, .5f };
	assert( simd_all( ab.source == vertex ) && simd_all( ab.target == face ) );
	assert( simd_all( ba.source == face ) && simd_all( ba.target == vertex ) );
	assert( simd_all( ab.normal == -ba.normal ) && ab.normal.z == -1.f );
	miss( a, b, std::nextafter( .25f, 0.f ) );
	miss( a, b, 0.f );
	miss( a, b, -1.f );
	miss( a, b, std::numeric_limits<float>::quiet_NaN() );
	std::swap( b.from[0], b.from[2] );
	std::swap( b.to[0], b.to[2] );
	assert( check( a, b, .25f ).target.x == .5f );
	// Change both the world origin and the common velocity.
	const V3 start{ 16384, -8192, 512 }, finish{ 16640, -8256, 672 };
	check( shift( a, start, finish ), shift( b, start, finish ), .25f );
	b.to[1].x = std::numeric_limits<float>::infinity();
	miss( a, b );
}

void edgeEdge() {
	const auto a = shift( fixed( V3{ -2, 0, 1 }, V3{ 2, 0, 1 }, V3{ 0, -2, 2 } ), V3{}, V3{ 0, 0, -2 } );
	const auto b = fixed( V3{ 0, -2, 0 }, V3{ 0, 2, 0 }, V3{ 1, 0, -2 } );
	const auto ab = check( a, b, .5f );
	const V3 mid{ .5f, .5f, 0 };
	assert( simd_all( ab.source == mid ) && simd_all( ab.target == mid ) );
	check( b, a, .5f );
	constexpr float tilt = 0x1p-19f;
	const auto near = fixed( V3{ -1, -tilt, 0 }, V3{ 1, tilt, 0 }, V3{ 0, 1, -2 } );
	check( a, near, .5f );
	miss( a, near, std::nextafter( .5f, 0.f ) );
}

void coplanar() {
	const auto a = fixed( V3{ -2, 0, 0 }, V3{ -3, -.5f, 0 }, V3{ -3, .5f, 0 } );
	const auto b = fixed( V3{ 0, -1, 0 }, V3{ 0, 1, 0 }, V3{ 1, 0, 0 } );
	check( shift( a, V3{}, V3{ 4, 0, 0 } ), b, .5f );
	check( b, shift( a, V3{}, V3{ 4, 0, 0 } ), .5f );
	check( shift( a, V3{}, V3{ 2, 0, 0 } ), b, 1.f );
	miss( shift( a, V3{ 2, 0, 0 }, V3{} ), b );
	miss( shift( a, V3{ 2, 0, 0 }, V3{ 3, 0, 0 } ), b );
	miss( shift( b, V3{ 0, -.5f, 0 }, V3{ 0, .5f, 0 } ), b );
	miss( b, b );
	// Signed edge coordinate (t - 1/4)(t - 3/4)/4. Begin inside,
	// exit at 1/4, then enter again. No credit for the exit.
	auto rotating = fixed( V3{}, V3{ 1, 0, 0 }, V3{ 0, 1, 0 } );
	rotating.to[1].y = 1.f;
	const auto p = point( V3{ .5f, .046875f, 0 }, V3{ .25f, .296875f, 0 } );
	miss( p, rotating, .5f );
	check( p, rotating, .75f );
}

void lowerDimension() {
	const auto edge = fixed( V3{}, V3{ 2, 0, 0 }, V3{ 1, 0, 0 } );
	check( point( V3{ 1, -1, 0 }, V3{ 1, 1, 0 } ), edge, .5f );
	check( point( V3{ -2, 0, 0 }, V3{ 2, 0, 0 } ), edge, .5f );
	check( point( V3{ -1, 0, 0 }, V3{ 1, 0, 0 } ), point( V3{}, V3{} ), .5f );
	miss( point( V3{}, V3{} ), edge );
	miss( point( V3{ -1, -1, 0 }, V3{ 1, 1, 0 } ), point( V3{ 0, .125f, 0 }, V3{ 0, .125f, 0 } ) );
	const auto b = fixed( V3{}, V3{ 2, 0, 0 }, V3{ 0, 2, 0 } );
	auto atEdge = []( float y ) { return point( V3{ 1, y, -1 }, V3{ 1, y, 1 } ); };
	check( atEdge( std::nextafter( 1.f, 0.f ) ), b, .5f );
	miss( atEdge( std::nextafter( 1.f, 2.f ) ), b );
	// A small positive initial gap must survive a much larger excursion.
	constexpr float start = 0x1p-60f;
	const auto early = point( V3{ .5f, .5f, start }, V3{ .5f, .5f, -1.f } );
	assert( check( early, b, start ).fraction == start );
}

void movingPlane() {
	auto f = fixed( V3{}, V3{ 1, 0, 0 }, V3{ 0, 1, 0 } );
	f.to[1].y = f.to[2].z = 1.f;
	// The face normal is (t^2, -t, 1). The signed volume is
	// (t - 1/4)(t - 1/2)(t - 3/4)/8. Both endpoints are disjoint.
	const auto p = point( V3{ .125f, .25f, -.01171875f }, V3{ .25f, .5625f, .32421875f } );
	check( p, f, .25f );
	check( f, p, .25f );
	miss( p, f, std::nextafter( .25f, 0.f ) );
	// A quadratic displaced by one representable float above tangency.
	const V3 above{ .25f, .25f, std::nextafter( .0625f, 1.f ) };
	miss( point( above, above ), f );
}

void closingOnly() {
	auto f = fixed( V3{}, V3{ 1, 0, 0 }, V3{ 0, 1, 0 } );
	f.to[1].y = f.to[2].z = 1.f;
	// Signed volume (t - 1/4)^2 (t - 3/4) / 8. The tangent is a
	// geometric witness. Only the second event has closing speed.
	const auto p = point( V3{ .125f, .25f, -.005859375f }, V3{ .25f, .53125f, .298828125f } );
	assert( faceEntry( p, f ).fraction == .25f );
	assert( closingFaceEntry( p, f, .25f ).fraction == 2.f );
	assert( closingFaceEntry( p, f, std::nextafter( .75f, 0.f ) ).fraction == 2.f );
	const auto a = closingFaceEntry( p, f, .75f ), b = closingFaceEntry( f, p );
	assert( a.fraction == .75f && b.fraction == .75f );
	assert( simd_all( a.normal == -b.normal ) );
	assert( simd_length( at( p, a.source, .75f ) - at( f, a.target, .75f ) ) < 1.e-6f );
	const auto x = weighted( p, a.source ), y = weighted( f, a.target );
	assert( simd_dot( a.normal, ( x.to - x.from ) - ( y.to - y.from ) ) > 0.f );
}

void roundedTie() {
	const auto f = fixed( V3{}, V3{ 1, 0, 0 }, V3{ 0, 1, 0 } );
	constexpr float t = 5.f / 6.f;
	static_assert( double( t ) < 5. / 6. );
	const auto exact = point( V3{ .25f, .25f, t }, V3{ .25f, .25f, t - 1.f } );
	const auto rounded = point( V3{ .25f, .25f, 5 }, V3{ .25f, .25f, -1 } );
	const float first = closingFaceEntry( exact, f ).fraction;
	assert( first == t && closingFaceEntry( rounded, f, first ).fraction == 2.f );
	const float stop = face_sweep::tiedThrough( first, 1.f );
	assert( stop == std::nextafter( first, 1.f ) );
	assert( closingFaceEntry( rounded, f, stop ).fraction == first );
	assert( face_sweep::tiedThrough( first, t ) == t );
	assert( face_sweep::tiedThrough( 1.f, 1.f ) == 1.f );
}
} // namespace

int main() {
	vertexFace();
	edgeEdge();
	coplanar();
	lowerDimension();
	movingPlane();
	closingOnly();
	roundedTie();
}
