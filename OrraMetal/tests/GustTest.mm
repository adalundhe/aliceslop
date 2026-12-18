#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Physics/LensFlux.hpp"
#include "Game/Physics/FieldView.hpp"
#include <fstream>
#include <cstdio>
#include <set>
#include <vector>
using namespace orra;
using namespace orra::physics;
namespace {
namespace breeze = air_motion;
void check( bool ok, const char* s ) {
	if ( !ok )
		throw std::runtime_error( s );
}
void deviceCheck( const char* root, const breeze::Domain& d ) {
	std::ifstream in( std::string( root ) + "/Game/Physics/Gust.h" );
	check( in.good(), "Missing gust source" );
	std::string src = "#include <metal_stdlib>\nusing namespace metal;\n", line;
	while ( std::getline( in, line ) )
		if ( line != "#pragma once" )
			src += line + "\n";
	src += R"shader(
    kernel void windTest(constant air_motion::Domain& d[[buffer(0)]],
                const device float4* p[[buffer(1)]],device float4* q[[buffer(2)]],
                uint i[[thread_position_in_grid]]){
        float3 v=float3(-8.234f,5.76f,-6.7f);
        float3 a=air_motion::advected(d,p[i].xyz,p[i].w);
        q[i*3]=float4(a,0);
        q[i*3+1]=float4(air_motion::incidentMps(d,a,v,p[i].w),0);
        q[i*3+2]=float4(air_motion::displaced(d,p[i].xyz,100.f*v,-.98f,p[i].w),0);
    })shader";
	auto gpu = MTLCreateSystemDefaultDevice();
	auto opt = [MTLCompileOptions new];
	opt.mathMode = MTLMathModeSafe;
	NSError* err = nil;
	auto lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()] options:opt error:&err];
	if ( !lib )
		throw std::runtime_error( err.localizedDescription.UTF8String );
	auto ps = [gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"windTest"] error:&err];
	check( ps != nil, "Missing wind PSO" );
	constexpr unsigned count = 32768;
	std::vector<V4> input( count );
	for ( unsigned i = 0; i < count; ++i ) {
		const auto dice = [&]( unsigned n ) { return field_sample::unitSample( 4 * i + n ); };
		input[i] = { 14000.f * ( dice( 0 ) - .5f ), 14000.f * ( dice( 1 ) - .5f ), 5000.f * ( dice( 2 ) - .5f ),
					 .031f + .35f * dice( 3 ) };
	}
	auto samples = [gpu newBufferWithBytes:input.data()
									length:input.size() * sizeof( V4 )
								   options:MTLResourceStorageModeShared];
	auto output = [gpu newBufferWithLength:3 * input.size() * sizeof( V4 )
								   options:MTLResourceStorageModeShared];
	auto queue = [gpu newCommandQueue];
	auto cmd = [queue commandBuffer];
	auto e = [cmd computeCommandEncoder];
	[e setComputePipelineState:ps];
	[e setBytes:&d length:sizeof d atIndex:0];
	[e setBuffer:samples offset:0 atIndex:1];
	[e setBuffer:output offset:0 atIndex:2];
	[e dispatchThreads:MTLSizeMake( count, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
	[e endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	check( cmd.status == MTLCommandBufferStatusCompleted, "Weather dispatch failed" );
	const V4* got = static_cast<const V4*>( output.contents );
	float errCm = 0, errMps = 0;
	const V3 v = { -8.234f, 5.76f, -6.7f };
	for ( unsigned i = 0; i < count; ++i ) {
		const auto p = input[i];
		const auto a = breeze::advected( d, p.xyz, p.w );
		const auto b = breeze::incidentMps( d, a, v, p.w );
		const auto c = breeze::displaced( d, p.xyz, 100.f * v, -.98f, p.w );
		errCm =
			std::max( { errCm, simd_distance( a, got[i * 3].xyz ), simd_distance( c, got[i * 3 + 2].xyz ) } );
		errMps = std::max( errMps, simd_distance( b, got[i * 3 + 1].xyz ) );
		check( std::isfinite( simd_length_squared( got[i * 3 + 1] ) ), "Invalid GPU wind" );
	}
	std::printf( "Wind CPU vs Metal %u phased rows max %.7f cm and %.7f m/s\n", count, errCm, errMps );
	check( errCm < .004f && errMps < .00015f, "Render wind diverged" );
}
void test( const char* root ) {
	const V3 v{ -11.f, 4.f, -6.1f };
	const V3 origin{ 915000, -720000, 0 }, shift{ -2500, 5000, 0 };
	breeze::Flow flow;
	flow.condition( v, 0, true );
	const auto calm = flow.relative( origin );
	check( simd_all( breeze::incidentMps( calm, V3{ 10, 0, 0 }, v, .14f ) == v ), "Still-air regression" );
	flow.condition( v, 1, false );
	auto one = flow;
	one.advance( 1. );
	for ( unsigned k = 0; k < 120; ++k )
		flow.advance( 1. / 120. );
	check( std::abs( flow.amplitude - one.amplitude ) < 1.e-11 &&
			   simd_length( flow.advectCm - one.advectCm ) < 1.e-8,
		   "Interval subdivision" );
	const auto d = flow.relative( origin ), moved = flow.relative( origin + shift );
	float worstDet = 0, worstInverse = 0, worstV = 0, worstWorld = 0, maxVariation = 0;
	double r2 = 0;
	std::set<unsigned> identities;
	for ( int j = 0; j < 64; ++j )
		for ( int i = 0; i < 64; ++i ) {
			const auto key = field_sample::cellKey( 837, unsigned( i - 34 ), unsigned( j - 32 ), 12 );
			for ( unsigned k = 0; k < 64; ++k )
				check( identities.insert( field_sample::mixBits( key + 0x9e3779b9u * k ) ).second,
					   "Duplicated trajectory across adjacent cells" );
			const V3 p{ float( 9 * i - 280 ), float( 11 * j - 350 ), float( 23 * j - 10 * i ) };
			const float r = .034f + .25f * field_sample::unitSample( key );
			const auto sample = [&]( V3 x ) { return breeze::advected( d, x, r ); };
			const auto a = sample( p );
			const auto rx = breeze::reference( d, a, r );
			worstInverse = std::max( worstInverse, simd_distance( p, rx ) );
			worstWorld =
				std::max( worstWorld, simd_distance( a, shift + breeze::advected( moved, p - shift, r ) ) );
			const V3 ex{ .5f, 0, 0 }, ey{ 0, .5f, 0 };
			const auto x = sample( p + ex ) - sample( p - ex ), y = sample( p + ey ) - sample( p - ey );
			worstDet = std::max( worstDet, std::abs( x.x * y.y - x.y * y.x - 1.f ) );
			const auto motion = breeze::incidentMps( d, a, v, r );
			check( motion.z == v.z && a.z == p.z, "Vertical flux changed" );
			constexpr float h = .0005f;
			auto left = flow, right = flow;
			left.advance( -h );
			right.advance( h );
			const auto finite = ( breeze::advected( right.relative( origin ), p + ( 100 * h ) * v, r ) -
								  breeze::advected( left.relative( origin ), p - ( 100 * h ) * v, r ) ) /
								( 200 * h );
			worstV = std::max( worstV, simd_distance( motion, finite ) );
			const float delta = simd_distance( motion, v );
			r2 += delta * delta;
			maxVariation = std::max( maxVariation, delta );
		}
	std::printf( "Wind samples 4096. det err %.7f inverse %.7f cm, rebase %.6f cm, derivative %.6f m/s; RMS "
				 "%.5f peak %.5f m/s\n",
				 worstDet, worstInverse, worstWorld, worstV, std::sqrt( r2 / 4096. ), maxVariation );
	check( worstDet < .0003f && worstInverse < .001f && worstWorld < .002f && worstV < .003f,
		   "Flow geometry changed" );
	check( r2 / 4096. > .1 && maxVariation < 5.f, "No bounded storm response" );
	field::Column c;
	c.condition( { V3{ 12.f, 0, 0 }, V3{ 0, 0, -9.81f }, 1.f, 0, 0, 9, .92f, 1.f } );
	c.integrate( .1 );
	auto open = []( V3, V3 ) { return false; };
	const auto from = field::incident( c, origin, {}, V3{ 0, 0, 1 }, open );
	double flux = 0;
	for ( unsigned i = 0; i < from.size(); ++i ) {
		flux += from[i].kgM2S;
		check( from[i].relativeMps.z == c.bands[i].velocityMps.z, "Lens and world disagree" );
	}
	check( std::abs( flux - .007 ) < 1.e-7, "Horizontal supply changed" );
	auto closed = []( V3, V3 ) { return true; };
	for ( const auto& a : field::incident( c, origin, {}, V3{ 0, 0, 1 }, closed ) )
		check( a.dropsM2S == 0, "Blocked weather reached receiver" );
	std::vector<FieldBatch> rows( field::weatherLimit );
	field::WeatherHistory h;
	field::Observer view{ origin, { 0, 0, 130 }, matrix_identity_float4x4, false };
	view.clip.columns[2] = V4{ 0, 0, 0, 1 };
	view.clip.columns[3] = V4{ 0, 0, 2, 0 };
	for ( int i = 0; i < 50; ++i ) {
		c.integrate( .033 );
		view.eyeCm.x += 13.8f;
		check( h.write( c, view, rows ) > 0, "Missing gust blocks" );
	}
	deviceCheck( root, d );
}
} // namespace
int main( int argc, char** argv ) {
	@autoreleasepool {
		test( argc > 1 ? argv[1] : "OrraMetal" );
	}
}
