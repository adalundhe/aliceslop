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
	// A corner reaching the face of a tilted plate and two crossing
	// rims are different features. Depth follows the actuator. Test the
	// surface normal with both windings, swaps and rigid rotations.
	const Face pad{ { { .4f, .4f, 1.25f }, { .6f, .4f, 1.25f }, { .4f, .6f, 1.1f } } };
	const Face plate{ { { 0, 0, 0 }, { 2, 0, 1 }, { 0, 2, 0 } } };
	const Face rimA{ { { -3, 0, 2 }, { 3, 0, 2 }, { -3, -.25f, 1 } } };
	const Face rimB{ { { 0, -3, 0 }, { 0, 3, 1 }, { .25f, 3, 2 } } };
	for ( int j = 0; j < 1200; ++j ) {
		const auto r = simd_quaternion( .013f * j, simd_normalize( V3{ .71f, -.4f, 1 } ) );
		const auto turn = [&]( V3 v ) { return simd_act( r, v ); };
		const auto u = turn( n );
		const auto compare = [&]( Face x, Face y, V3 wanted, float depth ) {
			if ( j % 2 )
				std::swap( x[1], x[2] );
			if ( j % 4 >= 2 )
				std::swap( y[0], y[1] );
			for ( int i = 0; i < 3; ++i ) {
				x[i] = turn( x[i] );
				y[i] = turn( y[i] );
			}
			const auto hit = MaterialSeat::project( x, y, u );
			const auto reverse = MaterialSeat::project( y, x, -u );
			const auto w = turn( simd_normalize( wanted ) );
			expect( std::abs( hit.depth - depth ) < .00001f );
			expect( std::abs( reverse.depth - depth ) < .00001f );
			expect( simd_distance( hit.loadAxis( x, y, u ), w ) < .00001f );
			expect( simd_distance( reverse.loadAxis( y, x, -u ), -w ) < .00001f );
			for ( auto& v : x.point )
				v -= u * ( depth + .1f );
			const auto cleared = MaterialSeat::project( x, y, u );
			expect( cleared.depth < 0.f && cleared.restraint() == 0.f );
		};
		compare( pad, plate, V3{ -1, 0, 2 }, 1.05f );
		compare( rimA, rimB, V3{ 0, -1, 6 }, 1.5f );
	}
	puts( "Rotating surface normals verified on slopes, crossing edges and withdrawals" );
	puts( "Material support verified, retreat, slip and 1200 rotating rim pairs" );
}
