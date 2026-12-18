#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <fstream>
#include <vector>
#include <bit>
#include <algorithm>
#include "Game/Physics/BenchSkin.h"
#include <array>
#include <span>
#include <cmath>
#include <cstdio>
#include <stdexcept>
using namespace orra;
using namespace orra::physics;
namespace {
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}
int priorOwner( V2 p ) {
	using namespace bench_skin;
	using std::floor;
	if ( !( p.x >= 0.f && p.x < parcelCm() && p.y >= 0.f && p.y < parcelCm() ) )
		return -1;
	const float x = p.x - crossX(), y = p.y - crossY(), u = abs( x ), v = abs( y );
	if ( u <= innerCm() || v <= innerCm() || ( u > outerCm() && v > outerCm() ) )
		return -1;
	const int ix = min( lanes() - 1, int( floor( ( u - innerCm() ) / laneCm() ) ) );
	const int iy = min( lanes() - 1, int( floor( ( v - innerCm() ) / laneCm() ) ) );
	const int sx = x > 0 ? 1 : -1, sy = y > 0 ? 1 : -1;
	if ( u <= outerCm() && v <= outerCm() )
		return cornerCell( sx, sy, ix, iy );
	const int run = u > outerCm() ? ( x < 0 ? 0 : 1 ) : ( y < 0 ? 2 : 3 );
	const float t = alongX( run ) ? p.x : p.y;
	const int n = stations( run );
	const int i = min( n - 1, int( floor( ( t - startCm( run ) ) * n / ( endCm( run ) - startCm( run ) ) ) ) );
	return runCell( run, i, alongX( run ) ? sy : sx, alongX( run ) ? iy : ix );
}

// A separate oracle enumerates every surveyed rectangle. Interior station
// ends point downstream in the increasing coordinate. Each lane owns
// its inner edge except against the core. Only the last lane owns both
// of its lateral edges. The central square owns all four outer edges.
struct Interval {
	float a, b;
	bool closedA, closedB;
	bool contains( float p ) const {
		return ( ( a < b ? p > a : p < a ) || ( p == a && closedA ) ) &&
			   ( ( a < b ? p < b : p > b ) || ( p == b && closedB ) );
	}
};
struct Region {
	Interval x, y;
	int address;
};
void boundaries( std::vector<V4>& rays ) {
	namespace s = bench_skin;
	const auto lane = []( float mid, int sign, int j ) {
		auto edge = [&]( int k ) { return float( double( mid ) + sign * ( 61. + 179. * k / 3. ) ); };
		return Interval{ edge( j ), edge( j + 1 ), j > 0, j == 2 };
	};
	std::vector<Region> regions;
	for ( int r = 0; r < 4; ++r ) {
		const auto& a = environment::Bench::runs[r];
		const int n = int( std::ceil( ( double( a.endCm ) - a.startCm ) / 60. ) );
		const auto cut = [&]( int i ) {
			const float d = float( ( double( a.endCm ) - a.startCm ) * i / n );
			const float t = float( double( a.startCm ) + d );
			check( t == s::stationCm( r, i ), "Station moved in representation" );
			return t;
		};
		for ( int i = 0; i < n; ++i ) {
			const Interval along{ cut( i ), cut( i + 1 ), i > 0 || a.startCm == 0, false };
			for ( int sign : { -1, 1 } )
				for ( int j = 0; j < 3; ++j ) {
					const auto bank = lane( a.midCm, sign, j );
					regions.push_back(
						{ a.alongX ? along : bank, a.alongX ? bank : along, s::runCell( r, i, sign, j ) } );
				}
		}
	}
	for ( int sx : { -1, 1 } )
		for ( int sy : { -1, 1 } )
			for ( int ix = 0; ix < 3; ++ix )
				for ( int iy = 0; iy < 3; ++iy )
					regions.push_back( { lane( s::crossX(), sx, ix ), lane( s::crossY(), sy, iy ),
										 s::cornerCell( sx, sy, ix, iy ) } );
	check( regions.size() == s::wordsPerPage(), "Incomplete station run" );
	std::array<int, s::wordsPerPage()> hits{};
	size_t outside = 0, wrong = 0, exact = 0, neighbour = 0, legacyExact = 0, legacyNeighbour = 0, zero = 0;
	auto probe = [&]( float x, float y, bool centre ) {
		int expected = -1;
		for ( const auto& rect : regions )
			if ( rect.x.contains( x ) && rect.y.contains( y ) ) {
				check( expected < 0, "Multiple owners of a physical point" );
				expected = rect.address;
			}
		if ( expected < 0 )
			++outside;
		else
			++hits[expected];
		const V2 p{ x, y };
		const bool wasWrong = priorOwner( p ) != expected;
		if ( centre ) {
			++exact;
			legacyExact += wasWrong;
		} else {
			++neighbour;
			legacyNeighbour += wasWrong;
		}
		const int got = s::owner( p );
		if ( got != expected && ++wrong < 6 )
			std::fprintf( stderr, "Incorrect CPU owner at (%a,%a) expected %d got %d\n", double( x ),
						  double( y ), expected, got );
		rays.push_back( simd_make_float4( p, float( expected ), 1.f ) );
	};
	auto bracket = []( float t ) {
		return std::array<float, 3>{ std::nextafter( t, -INFINITY ), t, std::nextafter( t, INFINITY ) };
	};
	for ( const auto& r : regions ) {
		const float xmid = .5f * ( r.x.a + r.x.b ), ymid = .5f * ( r.y.a + r.y.b );
		check( s::owner( V2{ xmid, ymid } ) == r.address, "Interior changed" );
		for ( float a : { r.x.a, r.x.b } ) {
			if ( a == 0 ) {
				probe( -0.f, ymid, true );
				++zero;
			}
			for ( float x : bracket( a ) )
				probe( x, ymid, x == a );
			for ( float b : { r.y.a, r.y.b } )
				for ( float x : bracket( a ) )
					for ( float y : bracket( b ) )
						probe( x, y, x == a && y == b );
		}
		for ( float b : { r.y.a, r.y.b } ) {
			if ( b == 0 ) {
				probe( xmid, -0.f, true );
				++zero;
			}
			for ( float y : bracket( b ) )
				probe( xmid, y, y == b );
		}
	}
	std::printf(
		"Survey probe exact %zu neighbours %zu dry %zu signed-zero %zu old wrong %zu/%zu new wrong %zu\n",
		exact, neighbour, outside, zero, legacyExact, legacyNeighbour, wrong );
	check( std::all_of( hits.begin(), hits.end(), []( int n ) { return n > 0; } ), "Skipped address" );
	check( legacyExact > 0 && legacyNeighbour > 0 && outside > 0 && zero > 0 && !wrong, "Half-open partition" );
}
void metal( std::span<const V4> data, const std::vector<V4>& rays, const char* root, int mode ) {
	std::ifstream in( std::string( root ) + "/Game/Physics/BenchSkin.h" );
	check( in.good(), "Missing shared weather code" );
	std::string source = "#include <metal_stdlib>\nusing namespace metal;\n", line;
	while ( std::getline( in, line ) )
		if ( line != "#pragma once" )
			source += line + "\n";
	source += R"metal(
        kernel void applyPath(const device float4* page [[buffer(0)]],
                    const device float4* ray [[buffer(1)]],device float4* out [[buffer(2)]],
                    uint row [[thread_position_in_grid]]){
            const float2 p=ray[row].xy;
            int id=bench_skin::owner(p);
            if(id<0){out[row]=float4(-1,0,0,0);return;}
            out[row]=float4(float(id),bench_skin::gradient(page,id),bench_skin::levelCm(page,id,p));
        }
    )metal";
	const auto gpu = MTLCreateSystemDefaultDevice();
	check( gpu != nil, "Missing Metal device" );
	auto* options = [MTLCompileOptions new];
	options.mathMode = mode == 2 ? MTLMathModeFast : MTLMathModeSafe;
	options.mathFloatingPointFunctions =
		mode ? MTLMathFloatingPointFunctionsFast : MTLMathFloatingPointFunctionsPrecise;
	NSError* error = nil;
	auto lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:source.c_str()]
								 options:options
								   error:&error];
	if ( !lib )
		throw std::runtime_error( error.localizedDescription.UTF8String );
	auto pipeline = [gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"applyPath"]
													   error:&error];
	if ( !pipeline )
		throw std::runtime_error( error.localizedDescription.UTF8String );

	auto page = [gpu newBufferWithBytes:data.data()
								 length:data.size_bytes()
								options:MTLResourceStorageModeShared];
	auto stream = [gpu newBufferWithBytes:rays.data()
								   length:rays.size() * sizeof( V4 )
								  options:MTLResourceStorageModeShared];
	auto count = rays.size();
	auto result = [gpu newBufferWithLength:count * sizeof( V4 ) options:MTLResourceStorageModeShared];
	auto queue = [gpu newCommandQueue];
	auto command = [queue commandBuffer];
	auto e = [command computeCommandEncoder];
	[e setComputePipelineState:pipeline];
	[e setBuffer:page offset:0 atIndex:0];
	[e setBuffer:stream offset:0 atIndex:1];
	[e setBuffer:result offset:0 atIndex:2];
	[e dispatchThreads:MTLSizeMake( count, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
	[e endEncoding];
	[command commit];
	[command waitUntilCompleted];
	check( command.status == MTLCommandBufferStatusCompleted, "Flood profile dispatch failed" );

	const auto* actual = static_cast<const V4*>( result.contents );
	float worst = 0;
	size_t dry = 0;
	for ( size_t i = 0; i < count; ++i ) {
		V2 p = rays[i].xy;
		int id = bench_skin::owner( p );
		auto f = actual[i];
		if ( rays[i].w == 1.f )
			check( rays[i].z == float( id ), "Oracle mismatch after upload" );
		if ( id != f.x )
			std::fprintf( stderr, "Inconsistent authority x,y %.8f %.8f signed %d got %g\n", p.x, p.y, id,
						  f.x );
		check( id == f.x, "GPU picked wrong side of shelf" );
		if ( id < 0 ) {
			++dry;
			continue;
		}
		V2 slope = bench_skin::gradient( data.data(), id );
		const auto error = std::abs( f.w - bench_skin::levelCm( data.data(), id, p ) );
		check( std::isfinite( f.w ) && simd_length( slope - f.yz ) < 1.e-5f,
			   "Nonfinite or crossed physical limit" );
		worst = std::max( worst, error );
	}
	std::printf( "Submerged walk (%s) %zu readings outside %zu worst CPU vs Metal %.9g cm\n",
				 mode == 2	 ? "fast"
				 : mode == 1 ? "safe-fast"
							 : "safe-precise",
				 count, dry, worst );
	check( worst < .0001f && dry > 0 && dry < count, "Parity of profile and wall" );
}
} // namespace
int main( int argc, char** argv ) {
	const char* root = argc > 1 ? argv[1] : "OrraMetal";
	@autoreleasepool {
		namespace s = bench_skin;
		static_assert( s::wordsPerPage() == 948 );
		std::array<V4, s::wordsPerPage()> data{};
		std::vector<V4> query;
		boundaries( query );
		float minArea = 1.e7f, maxSlope = 0.f, worstAvg = 0.f;
		double sqm = 0.;
		int sloping = 0;
		for ( int i = 0; i < s::wordsPerPage(); ++i ) {
			auto box = s::patch( i );
			const auto p = box.centreCm;
			check( s::owner( p ) == i, "Bench centre not covered" );
			const double cell = double( box.extentCm.x ) * box.extentCm.y;
			sqm += cell * .0001;
			minArea = std::min( minArea, float( cell ) );
			for ( float x : { -.49f, -.25f, 0.f, .25f, .49f } )
				for ( float y : { -.49f, -.25f, 0.f, .25f, .49f } ) {
					const V2 point = p + V2{ x, y } * box.extentCm;
					check( s::owner( point ) == i, "Interior split across two reaches" );
					query.push_back( simd_make_float4( point, 0.f, 0.f ) );
				}
			data[i] = { 4.f + .0004f * p.x + .002f * p.y, .03f, -.01f, 1 };
		}
		check( std::abs( sqm - 336.4484 ) < .0002 && minArea > 3000.f, "Double-counted floor" );
		for ( int i = 0; i < 5000; i += 7 ) {
			for ( float k : { -240.f, -61.f, 61.f, 240.f } ) {
				for ( float sign : { -.01f, 0.f, .01f } ) {
					query.push_back( simd_make_float4( s::crossX() + k + sign, float( i ), 0.f, 0.f ) );
					query.push_back( simd_make_float4( float( i ), s::crossY() + k + sign, 0.f, 0.f ) );
				}
			}
		}
		for ( V2 p : std::array<V2, 6>{ { { -1.f, 2300 },
										  { 3, 2600 },
										  { 4800, 2500 },
										  { 5000, 2700 },
										  { 3660, 2500 },
										  { 3530, 2000 } } } )
			query.push_back( simd_make_float4( p, 0.f, 0.f ) );
		for ( int i = 0; i < s::wordsPerPage(); i++ ) {
			auto b = s::patch( i );
			auto slope = s::gradient( data.data(), i );
			float avg = 0.f;
			for ( float dx : { -.5f, .5f } )
				for ( float dy : { -.5f, .5f } ) {
					const float z = s::levelCm( data.data(), i, b.centreCm + V2{ dx, dy } * b.extentCm );
					check( z >= b.highCm && std::isfinite( z ), "Dry corner under paid stage" );
					avg += z * .25f;
				}
			if ( b.west >= 0 && b.east >= 0 && b.north >= 0 && b.south >= 0 ) {
				check( simd_length( slope - V2{ .0004f, .002f } ) < 1.e-6f, "Gradient points through wall" );
				++sloping;
			}
			maxSlope = std::max( maxSlope, simd_length( slope ) );
			worstAvg = std::max( worstAvg, std::abs( avg - data[i].x ) );
		}
		check( sloping > 100 && worstAvg < .00001f, "Reconstruction changed volume" );
		std::printf( "Full bench %.9f m2, cells %zu, planar interiors %d, slope %.8f, mean err %.9gcm\n", sqm,
					 data.size(), sloping, maxSlope, worstAvg );
		for ( int mode : { 0, 1, 2 } )
			metal( data, query, root, mode );
		for ( int i = 0; i < s::wordsPerPage(); ++i ) {
			if ( i % 5 == 0 )
				data[i] = V4{};
			if ( i % 13 == 1 )
				data[i] = { 1.1f, 0, 0, .65f };
		}
		for ( int i = 0; i < s::wordsPerPage(); ++i ) {
			const auto b = s::patch( i );
			const auto slope = s::gradient( data.data(), i );
			if ( data[i].w < 1 )
				check( !simd_any( slope != V2{} ), "invented partial-cell inclination" );
			if ( ( b.west >= 0 && data[b.west].w == 0 ) || ( b.east >= 0 && data[b.east].w == 0 ) )
				check( slope.x == 0, "height leaks into a dry neighbour" );
		}
		for ( int mode : { 0, 1, 2 } )
			metal( data, query, root, mode );
	}
}
