#include "Game/Environment/HungIron.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

// Independently evaluate each vertex against the surveyed +X axle and
// cross-check the transforms actually offered to the draw callbacks.
namespace {
using namespace orra;
using S = environment::StormRelief;
using FlapPose = physics::drainage::GatePose;
using Visible = environment::Sluices<const Mesh*>;
struct Record {
	V3 base;
	float angle;
	M4 model;
};
float positionError{}, normalError{};
size_t points = 0, angles = 0, visible = 0;
V3 local( V3 p, float angle ) {
	return V3{ p.x, p.y * cosf( angle ) - p.z * sinf( angle ), p.y * sinf( angle ) + p.z * cosf( angle ) };
}
void evaluate( const Mesh& m, const Record& record ) {
	const auto model = record.model;
	float low = 100;
	for ( const auto& v : m.vertices ) {
		const V3 transformed = simd_mul( model, simd_make_float4( v.p.xyz, 1 ) ).xyz;
		const V3 normal = simd_mul( model, simd_make_float4( v.n.xyz, 0 ) ).xyz;
		const V3 expected = record.base + S::shaft + local( v.p.xyz, record.angle );
		positionError = std::max( positionError, simd_distance( transformed, expected ) );
		normalError = std::max( normalError, simd_distance( normal, local( v.n.xyz, record.angle ) ) );
		if ( v.p.z < -67 )
			low = std::min( low, transformed.y - record.base.y - S::shaft.y );
		++points;
	}
	if ( record.angle < -.5f )
		assert( low < -29 );
	if ( !record.angle )
		assert( low > -15 && low <= 0 );
}
void site( int x, int y, int lod ) {
	const V3 low{ City::block * x, City::block * y, 0 };
	City city;
	city.stream( low + V3{ 2500, 2500 + lod * City::block, 0 } );
	Visible leaves;
	size_t uploads = 0;
	auto sync = [&] {
		leaves.stream(
			city, []( const auto& p ) { return unsigned( p.slot * 10 ); },
			[&]( const Mesh& m ) {
				++uploads;
				return &m;
			} );
	};
	sync();
	size_t prior = uploads;
	assert( prior == leaves.count() && prior );
	sync();
	assert( uploads == prior );
	const auto& pages = city.parcels();
	auto it = std::find_if( pages.begin(), pages.end(),
							[=]( const City::Parcel& p ) { return p.x == x && p.y == y; } );
	assert( it != pages.end() && it->lod == lod && city.stormPort( *it ) );
	const auto port = *city.stormPort( *it );
	const auto& moving = city.stormLeaf( *it );
	const auto bound = city.boundaries( *it );
	const unsigned ordinal =
		1 + std::count_if( bound.begin(), bound.begin() + port.waterBoundary,
						   []( const auto& b ) { return b.matter == City::Matter::Water; } );
	// A strict one-centimetre clip cube for off-camera and missed cases.
	const Visibility off( matrix_identity_float4x4 );
	Record last{};
	bool seen = false, received = false;
	for ( int i = 0; i <= 70; ++i ) {
		const auto newOrigin = i < 23 ? low : low + V3{ 2500, -2500, 0 };
		const bool cut = i == 51;
		const bool rendered = i != 34;
		FlapPose physical{};
		physical.valid = i != 70;
		physical.angleRad = i < 69 ? S::openRad * ( i < 34 ? i : 68 - i ) / 34.f : -.153f;
		leaves.prepare( [&]( uint32_t id ) { return id == port.portId ? physical : FlapPose{}; }, newOrigin,
						cut );
		const float angle = physical.valid ? physical.angleRad : 0;
		bool submitted = false;
		auto shadow = [&]( uint32_t id, const Object& obj, const Mesh* batch ) {
			if ( id != port.portId )
				return;
			assert( batch == &moving && obj.state.w == float( it->slot * 10 + ordinal ) );
			assert( obj.state.z == ( seen && !cut ? 1.f : -1.f ) );
			const Record now{ low - newOrigin, angle, obj.model };
			Record old = seen && !cut ? last : now;
			old.model = obj.prior;
			evaluate( *batch, now );
			evaluate( *batch, old );
			++angles;
			submitted = true;
		};
		leaves.submit( off, true, false, shadow );
		assert( submitted );
		received = false;
		leaves.submit( off, rendered, true, [&]( uint32_t id, const Object& obj, const Mesh* batch ) {
			if ( id != port.portId )
				return;
			assert( rendered && batch == &moving );
			last = { low - newOrigin, angle, obj.model };
			++visible;
			received = true;
		} );
		assert( received == rendered );
		seen = received;
	}
	// A replacement lot must not inherit the former pressure owner.
	city.stream( V3{ -445100, -402300, 0 } );
	sync();
	leaves.prepare(
		[&]( uint32_t id ) {
			assert( id != port.portId );
			return FlapPose{};
		},
		low, true );
	leaves.submit( off, true, true, [&]( uint32_t id, const Object& obj, const Mesh* ) {
		assert( id != port.portId && obj.state.z < 0 );
	} );
}
} // namespace
int main() {
	for ( auto p : { V2{ 2, 0 }, V2{ 7, -2 }, V2{ 3, 2 } } )
		for ( int lod : { 0, 1 } )
			site( int( p.x ), int( p.y ), lod );
	for ( float bad : { .1f, -2.f, NAN } ) {
		FlapPose pose{};
		pose.valid = true;
		pose.angleRad = bad;
		bool rejected = false;
		try {
			environment::travelAngle( pose );
		} catch ( const std::invalid_argument& ) {
			rejected = true;
		}
		assert( rejected );
	}
	printf( "Outfall %zu test poses %zu colour %zu transformed points peak %.7f cm normals %.9f\n", angles,
			visible, points, positionError, normalError );
	assert( angles == 426 && visible == 420 && points > 100000 && positionError < .001 && normalError < 2.e-6 );
}
