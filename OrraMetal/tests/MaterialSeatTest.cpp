#include "Game/Combat/MaterialSeat.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>
using namespace orra;
using namespace orra::combat;
int main() {
	using Face = MaterialSeat::Face;
	auto expect = []( bool value ) {
		if ( !value )
			throw std::logic_error( "Projected material contact" );
	};
	const V3 n{ 0, 0, 1 };
	const Face b{ { { 0, 0, 0 }, { 2, 0, 0 }, { 0, 2, 0 } } };
	auto a = b;
	expect( MaterialSeat::project( a, b, n ).depth == 0.f );
	for ( auto& v : a.point )
		v += V3{ .5f, .25f, -2.f };
	const auto open = MaterialSeat::project( a, b, n );
	expect( open.depth == -2.f && open.restraint() == 0 );
	a[0].z = 1.25f;
	expect( MaterialSeat::project( a, b, n ).restraint() == 1.25f );
	expect( MaterialSeat::project( b, a, -n ).restraint() == 1.25f );
	for ( auto& v : a.point )
		v.x += 3.f;
	expect( !MaterialSeat::project( a, b, n ).overlapping() );
	const Face first{ { { -4, -1, 2 }, { 4, -1, 2 }, { 0, 4, 2 } } };
	const Face second{ { { -4, 1, 0 }, { 4, 1, 0 }, { 0, -4, 0 } } };
	for ( int i = 0; i < 1200; ++i ) {
		const auto q = simd_quaternion( i * .06f, simd_normalize( V3{ 1.f, -.5f, 1.f } ) );
		const auto ax = simd_act( q, n );
		Face source{}, target{};
		for ( int k = 0; k < 3; ++k ) {
			source[k] = simd_act( q, first[( k + i ) % 3] );
			target[k] = simd_act( q, second[( i + 3 - k ) % 3] );
		}
		const float depth = MaterialSeat::project( source, target, ax ).restraint();
		expect( std::abs( depth - 2.f ) < .00001f );
		for ( auto& p : source.point )
			p -= ax * depth;
		expect( std::abs( MaterialSeat::project( source, target, ax ).depth ) < .00001f );
	}
	puts( "Material support verified, retreat, slip and 1200 rotating rim pairs" );
}
