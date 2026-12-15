// Exercise the production water-cap integral against the same exit
// directions on CPU. A second test integrates the sphere independently.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Lighting/CapOptics.h"
#include <array>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>
namespace {
using namespace orra;
namespace w = wet_lens;
using std::string;
using Grid = std::array<V4, 64 * 32>;
struct Input {
	V4 uv;
	V4 scale;
	V4 cap;
};
void require( bool ok, const char* what, NSError* error = nil ) {
	if ( !ok )
		throw std::runtime_error( string( what ) + ( error ? error.localizedDescription.UTF8String : "" ) );
}
string read( const string& file ) {
	std::ifstream f( file );
	require( bool( f ), file.c_str() );
	string s{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
	if ( s.starts_with( "#pragma once" ) )
		s.erase( 0, s.find( '\n' ) + 1 );
	return s + "\n";
}
string program( const string& base, const string& files ) {
	auto shader = read( files + "/FrontGlass.metal" );
	const auto end = shader.find( "fragment half4 coverRadiance" );
	require( end != string::npos, "No gatherPupil region" );
	return read( base + "/Shared.h" ) + read( base + "/Lighting/Transport.h" ) +
		   read( base + "/Lighting/Pupil.h" ) + read( files + "/CapOptics.h" ) + shader.substr( 0, end ) +
		   R"METAL(
struct In {float4 uv,scale,cap;};
kernel void probe(const device In* rays [[buffer(0)]],const device wet_lens::Index* idx [[buffer(1)]],
    device float4* dst [[buffer(2)]],texture2d<float> field [[texture(0)]],uint i [[thread_position_in_grid]]){
    In r=rays[i];
    device const float4* bead=&rays[i].cap;
    dst[i]=wet_lens::gatherPupil(r.uv.xy,idx[i==0u?0:(i==4u?2:1)],bead,r.scale,r.uv.zw,field);
}
)METAL";
}
V4 expected( Input x ) {
	const V2 uv = x.uv.xy, projection = x.uv.zw;
	const V2 delta = ( uv - .5f ) * x.scale.xy - x.cap.xy;
	const float distance = simd_length( delta );
	if ( distance >= x.cap.z + x.scale.z || x.scale.w == 1.f )
		return {};
	const float cover = w::overlap( x.scale.z, x.cap.z, distance ).fraction;
	const V2 axis = distance > 1.e-7f ? delta / distance : V2{ 1, 0 };
	const V2 perp = { -axis.y, axis.x };
	const auto eye = simd_normalize( simd_make_float3( ( uv - .5f ) / projection, 1.f ) );
	const V2 slope{ simd_dot( eye.xy, axis ), simd_dot( eye.xy, perp ) };
	const auto pencil = w::pencil( x.scale.z, x.cap.z, distance, x.cap.w, x.scale.w, slope );
	V3 light{};
	for ( unsigned i = 0; i < 8; i++ ) {
		auto stripe = w::stripe( pencil, i );
		if ( stripe.area <= 0.f )
			continue;
		for ( unsigned j = 0; j < 6; j++ ) {
			auto q = w::refractAt( pencil, stripe, j );
			if ( q.fraction <= 0.f || q.ray.z <= 0.f )
				continue;
			V2 p = .5f + ( axis * q.ray.x + perp * q.ray.y ) * projection / std::max( 1.e-4f, q.ray.z );
			V2 t = V2{ .5f / 64, .5f / 32 };
			p = simd_clamp( p, t, 1.f - t );
			light += q.fraction * V3{ p.x, p.y, 1.f };
		}
	}
	return simd_make_float4( light * std::min( 1.f, cover / std::max( 1.e-9f, light.z ) ), cover );
}
void run( const string& base, const string& files ) {
	auto gpu = MTLCreateSystemDefaultDevice();
	auto queue = [gpu newCommandQueue];
	require( gpu && queue, "Camera test needs Metal" );
	auto source = program( base, files );
	auto settings = [MTLCompileOptions new];
	settings.mathMode = MTLMathModeSafe;
	settings.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* error = nil;
	auto lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:source.c_str()]
								 options:settings
								   error:&error];
	require( lib != nil, "Camera probe ", error );
	auto fn = [lib newFunctionWithName:@"probe"];
	require( fn != nil, "No probe" );
	auto pso = [gpu newComputePipelineStateWithFunction:fn error:&error];
	require( pso != nil, "No pipeline ", error );
	Grid ramp;
	for ( int y = 0; y < 32; y++ )
		for ( int x = 0; x < 64; x++ )
			ramp[y * 64 + x] = V4{ ( x + .5f ) / 64, ( y + .5f ) / 32, 1.f, 1.f };
	// Keep a single level here to isolate the angular transport. Analytic
	// bilinear lookup above has no dependence on the GPU's mip builder.
	auto td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float
																 width:64
																height:32
															 mipmapped:NO];
	td.storageMode = MTLStorageModeShared;
	td.usage = MTLTextureUsageShaderRead;
	auto field = [gpu newTextureWithDescriptor:td];
	require( field != nil, "No angular field" );
	[field replaceRegion:MTLRegionMake2D( 0, 0, 64, 32 )
			 mipmapLevel:0
			   withBytes:ramp.data()
			 bytesPerRow:64 * sizeof( V4 )];
	std::array<w::Index, 3> idx{};
	for ( unsigned i = 0; i < w::rows * w::columns; i++ ) {
		idx[1].present[i] = 1u;
		idx[1].mask[i][0] = 1u;
	}
	idx[2] = idx[1];
	idx[2].absent[0] = 43690u;
	Input centre{ { .5f, .5f, 1.f, 16.f / 9.f }, { 62, 34.875f, 1.4f, 1.333f }, { 0, 0, 1.4f, -.43837115f } };
	std::vector<Input> tests{ centre, centre, centre, centre, centre };
	tests[2].scale.w = 1.f;
	tests[3].cap.x = 4.f;
	for ( float pupil : { .18f, .75f, 1.4f, 2.25f, 5.f } )
		for ( float cosine : { -.43837115f, -.2f, .07f } )
			for ( int y = -16; y <= 16; y++ )
				for ( int x = -32; x <= 32; x++ ) {
					Input t = centre;
					t.uv.xy = V2{ .5f + .014f * x, .5f + .029f * y };
					t.scale.z = pupil;
					t.cap.w = cosine;
					t.cap.xy = ( t.uv.xy - .5f ) * t.scale.xy -
							   ( pupil + t.cap.z ) * V2{ float( x ) / 32, float( y ) / 16 };
					tests.push_back( t );
				}
	auto input = [gpu newBufferWithBytes:tests.data()
								  length:tests.size() * sizeof( Input )
								 options:MTLResourceStorageModeShared];
	auto bins = [gpu newBufferWithBytes:idx.data() length:sizeof( idx ) options:MTLResourceStorageModeShared];
	auto out = [gpu newBufferWithLength:tests.size() * sizeof( V4 ) options:MTLResourceStorageModeShared];
	require( input && bins && out, "Camera buffers" );
	auto cmd = [queue commandBuffer];
	auto e = [cmd computeCommandEncoder];
	[e setComputePipelineState:pso];
	[e setBuffer:input offset:0 atIndex:0];
	[e setBuffer:bins offset:0 atIndex:1];
	[e setBuffer:out offset:0 atIndex:2];
	[e setTexture:field atIndex:0];
	[e dispatchThreads:MTLSizeMake( tests.size(), 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
	[e endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	require( cmd.status == MTLCommandBufferStatusCompleted, "Camera command ", cmd.error );
	auto actual = static_cast<const V4*>( out.contents );
	for ( int i : { 0, 2, 3 } )
		require( simd_all( actual[i] == 0.f ), "Dry or clear pupil displaced" );
	require( actual[1].z > .6f && actual[1].z < .7f && actual[1].w == 1.f, "Invalid contact centre" );
	require( simd_reduce_max( simd_abs( actual[4] * 3.f - actual[1] ) ) < .00001f, "Lost shutter duty" );
	V4 peak{};
	double total = 0;
	size_t dark = 0, angular = 0;
	for ( size_t i = 1; i < tests.size(); ++i ) {
		auto value = actual[i];
		require( std::isfinite( simd_reduce_add( value ) ) && simd_all( value >= 0.f ) &&
					 value.z <= value.w + 1.e-6f && value.w <= 1.f,
				 "Invalid transmission" );
		auto err = simd_abs( value - expected( tests[i] ) * ( i == 4 ? 1.f / 3.f : 1.f ) );
		peak = simd_max( peak, err );
		total += simd_reduce_max( err );
		if ( value.w > .01f && value.z == 0.f )
			dark++;
		if ( simd_length( value.xy - tests[i].uv.xy * value.z ) > .1f )
			angular++;
	}
	std::printf( "%s lens, %zu beams. Contact %.7g, redirected %zu, internally reflected %zu. Peak X Y energy "
				 "area %.7g %.7g %.7g %.7g, mean %.7g\n",
				 gpu.name.UTF8String, tests.size(), actual[1].z, angular, dark, peak.x, peak.y, peak.z, peak.w,
				 total / ( tests.size() - 1 ) );
	std::fflush( stdout );
	require( angular > 100 && dark > 100 && simd_reduce_max( peak ) < .0003f && total / tests.size() < .00002,
			 "Lens CPU / GPU mismatch" );
}
} // namespace
int main( int argc, char** argv ) {
	@autoreleasepool {
		try {
			string base = argc > 1 ? argv[1] : "OrraMetal";
			run( base, argc > 2 ? argv[2] : base + "/Lighting" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "Cap optics failed %s\n", e.what() );
			return 1;
		}
	}
}
