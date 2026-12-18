#include "Game/Combat/ContactPatch.hpp"
#include <algorithm>
#include <cstdio>
#include <stdexcept>

using namespace orra;
namespace {
using Face = std::array<V3, 3>;
using combat::contactPatch;
using physics::Arrival;
using physics::Geometry;
constexpr double pi = std::numbers::pi;
constexpr Face broad{ V3{ -8, -8, 0 }, V3{ 8, -8, 0 }, V3{ 0, 8, 0 } };
constexpr Face right{ V3{ 0, -8, 0 }, V3{ 8, 0, 0 }, V3{ 0, 8, 0 } };
Face cap( float y ) {
	return { V3{ -4, y, 0 }, V3{ 4, y, 0 }, V3{ 0, 5, 0 } };
}
Arrival shape( Geometry kind, V3 extent ) {
	Arrival a;
	a.source = 1;
	a.sourceShape = { kind, extent };
	return a;
}
void check( bool ok, const char* what ) {
	if ( !ok )
		throw std::logic_error( what );
}
void miss( const Arrival& a, const Face& t ) {
	const auto p = contactPatch( a, t );
	check( p.areaCm2 == 0 && simd_all( p.pointCm == V3{} ) && simd_all( p.barycentric == V3{} ),
		   "Expected an empty patch" );
}
void hit( const Arrival& a, Face t, double area, V3 point ) {
	// Independent geometry and reconstruction checks in both windings.
	for ( int i = 0; i < 2; ++i ) {
		const auto p = contactPatch( a, t );
		const auto w = p.barycentric;
		check( std::abs( p.areaCm2 - area ) <= area * 2.e-6, "Incorrect clipped area" );
		check( simd_distance( p.pointCm, point ) < 2.e-6f, "Incorrect centroid" );
		check( simd_reduce_min( w ) >= 0 && std::abs( w.x + w.y + w.z - 1.f ) < 3.e-7f, "Invalid weights" );
		check( simd_distance( t[0] * w.x + t[1] * w.y + t[2] * w.z, p.pointCm ) < 3.e-6f, "Incorrect weights" );
		std::swap( t[1], t[2] );
	}
}
void translated( Arrival a, Face t ) {
	const auto local = contactPatch( a, t );
	const V3 shift{ 65536, -131072, 8192 };
	a.sourceCentreCm += shift;
	for ( auto& v : t )
		v += shift;
	const auto moved = contactPatch( a, t );
	check( local.areaCm2 > 0 && moved.areaCm2 == local.areaCm2 &&
			   simd_all( moved.barycentric == local.barycentric ) &&
			   simd_all( moved.pointCm == local.pointCm + shift ),
		   "Lost translated geometry" );
}
void disks() {
	auto a = shape( Geometry::Sphere, V3{ 1, 1, 1 } );
	hit( a, broad, pi, {} );
	hit( a, { V3{}, V3{ .5, 0, 0 }, V3{ 0, .5, 0 } }, .125, V3{ 1.f / 6, 1.f / 6, 0 } );
	constexpr float quarter = float( 4 / ( 3 * pi ) );
	hit( a, { V3{}, V3{ 4, 0, 0 }, V3{ 0, 4, 0 } }, pi / 4, V3{ quarter, quarter, 0 } );
	hit( a, cap( 0 ), pi / 2, V3{ 0, quarter, 0 } );
	for ( float h : { -.5f, .5f, std::nextafter( 1.f, 0.f ) } ) {
		const double s = std::sqrt( 1. - double( h ) * h );
		const double area = std::acos( double( h ) ) - h * s;
		hit( a, cap( h ), area, V3{ 0, float( ( 2. / 3 ) * s * s * s / area ), 0 } );
	}
	// Three disconnected straight boundary intervals and three circular arcs.
	// x >= -3/4, y >= -3/4, x+y <= 5/4 cut three disjoint caps.
	const auto loss = []( double x ) { return std::acos( x ) - x * std::sqrt( 1 - x * x ); };
	const double h = 1.25 / std::sqrt( 2. );
	const double area = pi - 2 * loss( .75 ) - loss( h );
	const float c = float(
		( 2. / 3 ) * ( std::pow( 1 - .75 * .75, 1.5 ) - std::pow( 1 - h * h, 1.5 ) / std::sqrt( 2. ) ) / area );
	hit( a, { V3{ -.75, -.75, 0 }, V3{ 2, -.75, 0 }, V3{ -.75, 2, 0 } }, area, V3{ c, c, 0 } );
	translated( a, cap( 0 ) );
	miss( a, cap( 1 ) );
	miss( a, cap( 2 ) );
	miss( a, { V3{ 1, 0, 0 }, V3{ 2, 1, 0 }, V3{ 2, -1, 0 } } );
	a.sourceCentreCm.z = 1;
	miss( a, broad );
	a.sourceCentreCm.z = 4;
	a.sourceShape.halfCm = { 5, 5, 5 };
	hit( a, broad, 9 * pi, {} );
	a.sourceCentreCm = { 4, 0, 0 };
	hit( a, { V3{ 0, -4, 0 }, V3{ 0, 4, 0 }, V3{ 0, 0, 8 } }, 4.5 * pi, V3{ 0, 0, float( 4 / pi ) } );
}
void boxes() {
	auto a = shape( Geometry::Box, V3{ 1, 2, 1 } );
	hit( a, broad, 8, {} );
	hit( a, right, 4, V3{ .5, 0, 0 } );
	const float q = std::sqrt( .5f );
	a.sourceRotation = { 0, 0, q, q };
	hit( a, right, 4, V3{ 1, 0, 0 } );
	translated( a, right );
	a.sourceRotation = -a.sourceRotation;
	hit( a, right, 4, V3{ 1, 0, 0 } );
	// Rotation with cosine 3/5 and sine 4/5. The retained box-local region
	// has -1 <= u <= 1 and -2 <= v <= 3u/4, with mean (1/8,-61/64).
	const float s = 1 / std::sqrt( 5.f );
	a.sourceRotation = { 0, 0, s, 2 * s };
	hit( a, right, 4, V3{ .8375f, -.471875f, 0 } );
	a = shape( Geometry::Box, V3{ 1, 1, 1 } );
	hit( a, { V3{ -8, -8, -8 }, V3{ 8, -8, 8 }, V3{ 0, 8, 0 } }, 4 * std::sqrt( 2. ), {} );
	hit( a, { V3{ -8, -8, 16 }, V3{ 8, -8, 0 }, V3{ 0, 8, -8 } }, 3 * std::sqrt( 3. ), {} );
	const float h = std::nextafter( 1.f, 0.f );
	hit( a, cap( h ), 2 * ( 1. - h ), V3{ 0, .5f * ( 1 + h ), 0 } );
	miss( a, cap( 1 ) );
	miss( a, { V3{ -2, 4, 0 }, V3{ 4, -2, 0 }, V3{ 4, 4, 0 } } );
	a.sourceCentreCm.z = 1;
	miss( a, broad );
	a.sourceCentreCm.z = 2;
	miss( a, broad );
}
void invalid() {
	constexpr float nan = std::numeric_limits<float>::quiet_NaN();
	miss( {}, broad );
	miss( shape( Geometry::Sphere, V3{ 1, 1, 2 } ), broad );
	miss( shape( Geometry::Box, V3{ 1, 0, 1 } ), broad );
	miss( shape( Geometry::Sphere, V3{ -1, -1, -1 } ), broad );
	miss( shape( Geometry::Box, V3{ 1, nan, 1 } ), broad );
	miss( shape( static_cast<Geometry>( 255 ), V3{ 1, 1, 1 } ), broad );
	auto a = shape( Geometry::Box, V3{ 1, 1, 1 } );
	miss( a, { V3{ -1, 0, 0 }, V3{}, V3{ 1, 0, 0 } } );
	miss( a, { V3{ nan, 1, 0 }, broad[1], broad[2] } );
	a.sourceRotation = {};
	miss( a, broad );
	a.sourceRotation = { 0, nan, 0, 1 };
	miss( a, broad );
	a.sourceRotation = physics::identity;
	a.sourceCentreCm.x = std::numeric_limits<float>::infinity();
	miss( a, broad );
}
} // namespace
int main() {
	disks();
	boxes();
	invalid();
	std::puts( "Contact patch analytic controls passed" );
}
