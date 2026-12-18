#include "Game/Combat/ArrivalPalm.hpp"
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>

using namespace orra;
namespace {
using Palm = applause::ContactSkin::Palm;
using physics::Arrival;
constexpr V3 x{ 1, 0, 0 }, y{ 0, 1, 0 }, z{ 0, 0, 1 };
void require( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}
bool near( V3 a, V3 b ) {
	return simd_distance( a, b ) < .001f;
}
Palm neutral() {
	Palm p{ matrix_identity_float4x4, {}, {} };
	for ( auto& link : p.pose.link )
		link.rotation = physics::identity;
	return p;
}
struct Field {
	int side;
	combat::StrikingSkin skin;
	applause::PalmBounds bounds;
	explicit Field( int n ) : side( n ) {}
	void triangle( uint32_t first, V3 links, V3 offset = {}, float edge = 3.f ) {
		const uint32_t start = uint32_t( skin.size() );
		const V3 base = applause::palm( side ) + offset;
		const V3 corners[]{ base, base + edge * y, base + edge * z };
		for ( int j = 0; j < 3; ++j ) {
			Vertex v{};
			v.p = simd_make_float4( corners[j], 39.f );
			v.n = simd_make_float4( x, 0.f );
			v.uv = V4{ links[j], float( 200 + 5 * side ), 0, float( side + 1 ) };
			skin.points.push_back( v );
		}
		skin.faces.push_back( { { start, start + 1, start + 2 }, first } );
	}
	void index() {
		skin.index.fit( skin.faces, skin );
		for ( const auto& group : skin.index.clusters ) {
			const auto& node = skin.index.nodes[group.top];
			bounds.append( skin, node.first, node.count );
		}
	}
	Arrival fit( const Arrival& a, const Palm& lo, const Palm& hi, V3 root = {}, float yaw = 0 ) const {
		return combat::fitArrivalPalm( a, side, lo, hi, skin, bounds, root, yaw );
	}
};
Arrival input( int n, V3 point, bool digit = false ) {
	Arrival a;
	a.serial = ( uint64_t( 6 ) << 60 ) | 1;
	a.source = 7;
	a.site = ( uint64_t( 3 ) << 60 ) | 65536u | ( unsigned( n ) << 8 ) | ( digit ? 5u : 1u );
	a.instance = 42;
	a.part = uint8_t( n * 7 + digit );
	a.sourceShape = { physics::Geometry::Sphere, { 3, 3, 3 } };
	a.worldCm = a.receiverCentreCm = a.sourceCentreCm = point;
	a.receiverRadiusCm = 4.f;
	a.normal = a.impulseNs = -x;
	a.relativeMps = x;
	a.recipientJ = .5;
	a.dissipatedJ = 1.;
	a.material = physics::Material::Wood;
	a.fraction = .5f;
	return a;
}
void moving( int n ) {
	Field f( n );
	f.triangle( 3, {} );
	f.index();
	auto lo = neutral(), hi = neutral();
	lo.frame.columns[3].x = -5;
	hi.frame.columns[3].x = 15;
	const V3 root{ 630, -250, 21 }, bind = applause::palm( n ) + y + z;
	const V3 point = root + V3{ -bind.y, bind.x, bind.z };
	const float yaw = std::numbers::pi_v<float> / 2;
	auto a = input( n, point );
	a.normal = a.impulseNs = -y;
	a.relativeMps = y;
	a.fraction = .25f;
	a.worldCm += .25f * z;
	const auto r = f.fit( a, lo, hi, root, yaw );
	require( r.chart && near( r.worldCm, point ) && near( r.bindCm, bind ) && near( r.bindNormal, x ) &&
				 std::abs( r.patchAreaCm2 - 4.5f ) < .001f,
			 "Lost moving material, locked yaw or chart" );
	require( r.serial == a.serial && r.part == a.part && r.site == a.site && r.instance == a.instance &&
				 r.recipientJ == a.recipientJ && r.fraction == a.fraction && simd_all( r.normal == a.normal ) &&
				 simd_all( r.impulseNs == a.impulseNs ) && !a.chart,
			 "Geometry changed solver state" );
	for ( float t : { 0.f, 1.f } ) {
		auto stale = r;
		stale.fraction = t;
		const auto miss = f.fit( stale, lo, hi, root, yaw );
		require( !miss.chart && !miss.patchAreaCm2 && simd_all( miss.bindNormal == V3{} ) &&
					 simd_all( miss.bindCm == V3{} ),
				 "Kept stale chart on a separated endpoint" );
	}
	require( !combat::fitArrivalPalm( a, -1, lo, hi, f.skin, f.bounds, root, yaw ).chart &&
				 !combat::fitArrivalPalm( a, 1 - n, lo, hi, f.skin, f.bounds, root, yaw ).chart &&
				 !f.fit( a, lo, hi, root, std::numeric_limits<float>::quiet_NaN() ).chart,
			 "Accepted unrelated hand or invalid axes" );
}
void activity( int n ) {
	Field f( n );
	f.triangle( 0, { 0, 0, 2 } );
	f.index();
	auto lo = neutral(), hi = neutral();
	const V3 point = applause::palm( n ) + .25f * y + 2.f * z;
	auto a = input( n, point );
	a.sourceShape.halfCm = V3{ .125f, .125f, .125f };
	const unsigned palmBit = 1u << ( 7 * n ), digitBit = palmBit << 1;
	hi.pose.disabled = lo.pose.disabled = palmBit | digitBit;
	const auto r = f.fit( a, lo, hi );
	require( r.chart && near( r.bindCm, point ) &&
				 std::abs( r.patchAreaCm2 - std::numbers::pi_v<float> / 64.f ) < .00001f,
			 "Disabled retained surface or first-corner tag lost" );
	require( !f.fit( input( n, point, true ), lo, hi ).chart, "Dominant vertex changed material" );
	hi.pose.detached = digitBit;
	require( !f.fit( a, lo, hi ).chart, "Assumed topology between unequal endpoints" );
	a.fraction = 0;
	require( f.fit( a, lo, hi ).chart, "Future removal erased earlier surface" );
	a.fraction = 1;
	require( !f.fit( a, lo, hi ).chart && f.fit( a, hi, lo ).chart, "Wrong final topology" );
	hi.pose.detached = palmBit;
	require( !f.fit( a, lo, hi ).chart, "Detached recipient accepted contact" );
}
void articulated( int n ) {
	Field f( n );
	f.triangle( 0, { 1, 1, 2 } );
	f.index();
	auto lo = neutral(), hi = neutral();
	hi.pose.link[15 * n + 1].shift.z = 6;
	const auto bind = applause::palm( n ) + y + z;
	auto a = input( n, bind + z, true );
	a.sourceShape = { physics::Geometry::Box, { 5, 5, 5 } };
	a.normal = -simd_normalize( x + z );
	const auto r = f.fit( a, lo, hi );
	// At half time only the final edge doubled. The inverse transpose
	// of the world-to-bind map therefore doubles the normal's Z component.
	// https://www.pbr-book.org/4ed/Geometry_and_Transformations/Applying_Transformations
	require( r.chart && near( r.worldCm, bind + z ) && near( r.bindCm, bind ) &&
				 near( r.bindNormal, simd_normalize( x + 2.f * z ) ) &&
				 std::abs( r.patchAreaCm2 - 9.f ) < .001f,
			 "Bind point or normal ignored differing posed edges" );
}
void farOrigin() {
	Field f( 0 );
	f.triangle( 0, {}, {}, .125f );
	f.index();
	const auto p = neutral();
	// A world float cannot represent this edge near the upper end of the
	// test range. The bind chart and area remain in local centimetres.
	const V3 root{ 0, 5000000, 5000000 };
	const auto anchor = applause::palm( 0 );
	const auto r = f.fit( input( 0, root + anchor ), p, p, root );
	require( r.chart && near( r.bindCm, anchor + ( y + z ) / 24.f ) &&
				 std::abs( r.patchAreaCm2 - .0078125f ) < 1.e-7f,
			 "Large translation collapsed a local surface" );
}
void tie() {
	const auto bind = applause::palm( 0 ) + y + z;
	const auto a = input( 0, bind, true );
	for ( bool reverse : { false, true } ) {
		Field f( 0 );
		f.triangle( 12, { 1, 1, 1 } );
		f.triangle( 3, { 2, 2, 2 }, 6.f * x );
		if ( reverse )
			std::swap( f.skin.faces[0], f.skin.faces[1] );
		f.index();
		auto p = neutral();
		p.pose.link[1].shift.x = -6;
		const auto equal = f.fit( a, p, p );
		require( equal.chart && near( equal.bindCm, bind + 6.f * x ), "Lost original corner tie" );
		p.pose.link[1].shift.x = -5.5f;
		const auto closer = f.fit( a, p, p );
		require( closer.chart && near( closer.bindCm, bind ), "Corner outranked nearer contact" );
	}
}
} // namespace
int main() {
	for ( int n : { 0, 1 } ) {
		moving( n );
		activity( n );
		articulated( n );
	}
	farOrigin();
	tie();
}
