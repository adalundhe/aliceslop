#include "Game/Runtime/Framing.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace orra;
using namespace orra::player;
int main() {
	Registry w;
	auto camera = w.create();
	assert( w.attach( camera, Viewfinder{} ) );
	auto compose = [&]( float yaw, float z = 1.f ) {
		return Viewfinder::read( w, camera ).compose( yaw, .048f, 36.f, 457.f, z );
	};
	ObservePair pair{ { 370, 27, 206 }, { 1, 0 }, .88f, .91f, .8f, .38f, .72f, false };
	auto attempt = [&]( ObservePair in ) { return camera.send( in ).run( { w, {} } ); };
	auto bad = pair;
	bad.facing = {};
	assert( !attempt( bad ) );
	bad = pair;
	bad.confidence = std::numeric_limits<float>::quiet_NaN();
	assert( !attempt( bad ) );
	bad = pair;
	bad.breadth = -1.f;
	assert( !attempt( bad ) );
	assert( attempt( pair ) );
	assert( Viewfinder::read( w, camera ).digest() == 0 );
	const auto initial = compose( 0 );
	auto previous = initial;
	float peakYaw = 0, peakPan = 0;
	for ( int i = 0; i < 280; i++ ) {
		Viewfinder::observe( w, camera, &pair );
		const auto v = compose( 0 );
		peakYaw = std::max( peakYaw, std::abs( v.yaw - previous.yaw ) );
		peakPan = std::max( peakPan, simd_distance( v.panCm, previous.panCm ) );
		assert( v.yaw >= previous.yaw - .00002f );
		previous = v;
	}
	assert( peakYaw < .020f && peakPan < 2.1f && previous.yaw > .4f && previous.pitch > .13f );
	assert( previous.panCm.y < -25 && previous.panCm.z > 10 );
	auto portrait = compose( 0, .42f );
	assert( portrait.yaw == initial.yaw && simd_equal( portrait.panCm, initial.panCm ) );
	auto side = compose( float( M_PI_2 ) ), reverse = compose( float( M_PI ) );
	assert( side.yaw == float( M_PI_2 ) && reverse.pitch == initial.pitch );
	auto project = []( auto v, V3 site ) {
		V3 forward{ cosf( v.pitch ) * cosf( v.yaw ), cosf( v.pitch ) * sinf( v.yaw ), -sinf( v.pitch ) };
		V3 right{ -sinf( v.yaw ), cosf( v.yaw ), 0 };
		V3 toward = site - ( v.panCm + V3{ 0, 0, 93 } ) + forward * v.boomCm;
		auto scale = v.millimetres / ( 18.f * simd_dot( toward, forward ) );
		return V2{ simd_dot( toward, right ), 16.f / 9 * simd_dot( toward, simd_cross( forward, right ) ) } *
			   scale;
	};
	auto visible = [&]( auto v, V3 p ) {
		auto q = project( v, p );
		assert( std::abs( q.x ) < .99f && std::abs( q.y ) < .99f );
	};
	for ( auto landmark :
		  { V3{ -32, 13, 0 }, V3{ 37, -13, 0 }, V3{ 0, 0, 168 }, V3{ 49, 0, 128 }, V3{ 155, 12, 224 } } )
		visible( previous, landmark );
	auto separation = [&]( auto v ) {
		return std::abs( project( v, V3{ 0, 0, 143 } ).x - project( v, V3{ 62, 0, 143 } ).x ) * 1920;
	};
	assert( separation( previous ) > 95.f && separation( initial ) < 1.e-4f );
	const auto held = Viewfinder::read( w, camera ).digest();
	for ( int i = 0; i < 14; i++ )
		Viewfinder::observe( w, camera, nullptr );
	assert( held != Viewfinder::read( w, camera ).digest() &&
			std::abs( compose( 0 ).yaw - previous.yaw ) < .001f );
	Registry copy = w;
	for ( int i = 0; i < 370; ++i ) {
		Viewfinder::observe( w, camera, nullptr );
		Viewfinder::observe( copy, camera, nullptr );
		assert( Viewfinder::read( w, camera ).digest() == Viewfinder::read( copy, camera ).digest() );
	}
	assert( Viewfinder::read( w, camera ).digest() == 0 );
	assert( compose( 0 ).yaw == initial.yaw );
	Viewfinder::observe( w, camera, &pair );
	Viewfinder::reset( w, camera );
	assert( Viewfinder::read( w, camera ).digest() == 0 );
	std::printf( "Camera max pan %.3f cm and yaw %.5f rad/interval, projected separation %.1f -> %.1f px.\n",
				 peakPan, peakYaw, separation( initial ), separation( previous ) );
}
