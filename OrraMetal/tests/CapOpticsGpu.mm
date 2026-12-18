// Exercise the production water-cap integral against the same exit
// directions on CPU. A second test integrates the sphere independently.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Lighting/CapOptics.h"
#include "Lighting/FrontGlass.hpp"
#include <cstring>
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
	return read( base + "/Game/Runtime/Shared.h" ) + read( base + "/Game/Lighting/Transport.h" ) +
		   read( files + "/Pupil.h" ) + read( base + "/Game/Lighting/CapOptics.h" ) + shader.substr( 0, end ) +
		   R"METAL(
struct In {float4 uv,scale,cap;};
kernel void probe(const device In* rays [[buffer(0)]],const device wet_lens::Index* idx [[buffer(1)]],
    device float4* dst [[buffer(2)]],constant uint& baseline [[buffer(3)]],texture2d<float> field [[texture(0)]],texture2d<float> dome [[texture(1)]],uint i [[thread_position_in_grid]]){
    In r=rays[i];
    device const float4* bead=&rays[i].cap;
    dst[i]=wet_lens::gatherPupil(r.uv.xy,idx[i==0u?0:(i==4u?2:(i>=baseline?3:1))],bead,r.scale,r.uv.zw,field,dome);
}

kernel void section(const device wet_lens::Index& idx [[buffer(0)]],
                    const device float4* caps [[buffer(1)]],
                    device float4* dst [[buffer(2)]],
                    constant float4& scale [[buffer(3)]],
                    texture2d<float> field [[texture(0)]],
                    texture2d<float> dome [[texture(1)]],
                    uint2 p [[thread_position_in_grid]]) {
    const float2 pos=(float2(p)+.5f-128.f)*.04f;
    const float2 uv=.5f+pos/scale.xy;
    dst[p.y*256+p.x]=wet_lens::gatherPupil(uv,idx,caps,scale,float2(1.f,16.f/9.f),field,dome);
}

// No stretch, advancing ridge or rim irregularity. This reduces
// the real sheet to a sphere with an analytic exit on the host.
kernel void surface(const device float4* input [[buffer(0)]],
                    device float4* output [[buffer(1)]],
                    uint i [[thread_position_in_grid]]) {
    using namespace wet_lens;
    const float4 beam=input[i];
    const float4 bead=float4(0.f,0.f,1.f,beam.w);
    const float2 axis=float2(1.f,0.f);
    const Runner form=runner(wetFoot(0.f,0.f,beam.w),0u);
    const Skin base=interfaceAt(beam.xy,form,1.f,bead,0u,axis,0.f,0.f,0.f);
    const Skin top=followRay(base,beam.xy,float2(beam.z,0.f),form,1.f,bead,0u,axis,0.f,0.f,0.f);
    output[i]=float4(normalize(float3(top.slope,1.f)).xy,top.height,top.curvature);
}

)METAL";
}
V4 expected( Input x, unsigned packed ) {
	const V2 uv = x.uv.xy, projection = x.uv.zw;
	const V2 delta = ( uv - .5f ) * x.scale.xy - x.cap.xy;
	const float distance = simd_length( delta );
	if ( x.scale.w == 1.f )
		return {};
	const float cover = w::overlap( x.scale.z, x.cap.z, distance ).fraction;
	const V2 axis = distance > 1.e-7f ? delta / distance : V2{ 1, 0 };
	const V2 perp = { -axis.y, axis.x };
	const auto eye = simd_normalize( simd_make_float3( ( uv - .5f ) / projection, 1.f ) );
	const V2 slope{ simd_dot( eye.xy, axis ), simd_dot( eye.xy, perp ) };
	const V2 g = { .016f, .138f };
	const V2 localG = { simd_dot( axis, g ), simd_dot( perp, g ) };
	const auto pencil = w::pencil( x.scale.z, x.cap.z, distance, x.cap.w, x.scale.w, slope,
								   w::boundedLoad( localG, x.cap.z, x.cap.w ) );
	V3 light{};
	auto collect = [&]( const w::Exit& q, V2 axis ) {
		const V2 perp = { -axis.y, axis.x };
		if ( q.fraction <= 0.f || q.ray.z <= 0.f )
			return;
		V2 p = .5f + ( axis * q.ray.x + perp * q.ray.y ) * projection / std::max( 1.e-4f, q.ray.z );
		V2 t = V2{ .5f / 64, .5f / 32 };
		V2 planar = axis * q.ray.x + perp * q.ray.y;
		V2 on = simd_clamp( p, V2{ 0, 0 }, V2{ 1, 1 } );
		V2 outside = ( p - on ) * V2{ 64, 32 };
		float r = std::min( 1.f, .25f * simd_dot( outside, outside ) );
		float edge = r * r * ( 3.f - 2.f * r );
		V2 other = .5f + .5f * planar / std::sqrt( 1.f + q.ray.z );
		other = simd_clamp( other, t, 1.f - t );
		p = simd_clamp( p, t, 1.f - t );
		light +=
			q.fraction * ( ( 1.f - edge ) * V3{ p.x, p.y, 1.f } + edge * V3{ 1.f - other.y, other.x, 1.f } );
	};
	if ( packed ) {
		const auto f = w::unpackFoot( packed, x.cap.w );
		const V2 forward{ f.x, f.y }, lateral{ -f.y, f.x };
		auto local = [&]( V2 v ) -> V2 { return { simd_dot( v, forward ), simd_dot( v, lateral ) }; };
		V2 tilt = local( g );
		tilt.x *= f.stretch;
		tilt.y /= f.stretch;
		const auto b = w::stream( f, local( delta ), local( eye.xy ), w::boundedLoad( tilt, x.cap.z, x.cap.w ),
								  x.scale.z, x.cap.z, x.cap.w, x.scale.w );
		float area = 0;
		for ( unsigned i = 0; i < 8u; ++i ) {
			auto span = w::acrossFlow( b, i );
			area += 2.f * span.area;
			if ( span.area > 0.f )
				for ( unsigned j = 0; j < 6u; ++j )
					collect( w::throughFlow( b, span, j ), forward );
		}
		const float frac = area / ( 3.14159265359f * b.p * b.p );
		const float covered = w::projectedFilm( b, area );
		return simd_make_float4( light * ( covered / std::max( 1.e-9f, frac ) ), covered );
	}
	if ( cover > 0.f ) {
		for ( unsigned i = 0; i < 8; i++ ) {
			auto stripe = w::stripe( pencil, i );
			if ( stripe.area <= 0.f )
				continue;
			for ( unsigned j = 0; j < 6; j++ ) {
				auto q = w::refractAt( pencil, stripe, j );

				collect( q, axis );
			}
		}
	}
	V4 base = simd_make_float4( light * std::min( 1.f, cover / std::max( 1.e-9f, light.z ) ), cover );
	const float s = simd_length( eye.xy );
	if ( cover >= 1.f || s <= x.cap.w )
		return base;
	const auto a = s > 1.e-7f ? eye.xy / s : V2{ 1.f, 0.f };
	const V2 geometry{ simd_dot( a, delta ), simd_dot( V2{ -a.y, a.x }, delta ) };
	const auto c = w::crown( x.scale.z, x.cap.z, geometry, x.cap.w, x.scale.w, s, eye.z );
	if ( !( c.hi > c.lo ) )
		return base;
	light = V3{};
	float total = 0;
	for ( unsigned panel = 0; panel < 3; ++panel )
		for ( unsigned i = 0; i < 8; ++i )
			for ( unsigned side = 0; side < 2; ++side ) {
				auto span = w::crescent( c, panel, i, side == 1 );
				if ( span.area <= 0.f )
					continue;
				for ( auto ny : w::crossCrown ) {
					const auto path = w::acrossCrown( c, span, ny );
					total += path.covered;
					collect( path.through, a );
					collect( path.reflected, a );
				}
			}
	if ( total == 0.f )
		return base;
	const float assigned = w::intercepted( c, cover, total );
	return base + simd_make_float4( light * ( assigned / total ), assigned );
}

// Read the actual packed pupil response over 10.24 mm of glass.
// A constant incident blue field bounds energy. The red/green ramp
// reveals a moved ray. The alpha integral is invariant under a change
// in stretch, entry point, rotation, petal phase or pupil width.
void spread( id<MTLDevice> gpu, id<MTLLibrary> lib, id<MTLCommandQueue> queue, id<MTLTexture> field,
			 id<MTLTexture> dome ) {
	NSError* error = nil;
	auto pipeline = [gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"section"] error:&error];
	require( pipeline != nil, "No section kernel", error );
	const auto bytes = MTLResourceStorageModeShared;
	auto index = [gpu newBufferWithLength:sizeof( w::Index ) options:bytes];
	auto caps = [gpu newBufferWithLength:sizeof( V4 ) * w::capacity options:bytes];
	auto out = [gpu newBufferWithLength:sizeof( V4 ) * 256 * 256 options:bytes];
	require( index && caps && out, "No section buffers" );
	unsigned regions = 0;
	auto run = [&]( const w::Packet& p ) {
		std::memcpy( index.contents, &p.tiles, sizeof( p.tiles ) );
		std::memcpy( caps.contents, p.caps.data(), p.caps.size() * sizeof( V4 ) );
		auto cmd = [queue commandBuffer];
		auto e = [cmd computeCommandEncoder];
		[e setComputePipelineState:pipeline];
		[e setBuffer:index offset:0 atIndex:0];
		[e setBuffer:caps offset:0 atIndex:1];
		[e setBuffer:out offset:0 atIndex:2];
		[e setBytes:&p.scale length:sizeof( V4 ) atIndex:3];
		[e setTexture:field atIndex:0];
		[e setTexture:dome atIndex:1];
		[e dispatchThreads:MTLSizeMake( 256, 256, 1 ) threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
		[e endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "Cover section", cmd.error );
		auto src = static_cast<const V4*>( out.contents );
		std::vector<V4> image( src, src + 65536 );
		++regions;
		for ( unsigned j = 0; j < image.size(); ++j ) {
			auto c = image[j];
			require( std::isfinite( simd_reduce_add( c ) ) && simd_reduce_min( c ) >= 0.f && c.w <= 1.00001f &&
						 simd_reduce_max( c.xyz ) <= c.w + .00002f,
					 "Unbounded cover flux" );
			if ( !( j % 256 ) || j % 256 == 255 || j < 256 || j >= 255 * 256 )
				require( c.w == 0.f, "Section clipped" );
		}
		return image;
	};
	w::Filter glass{ { &resources::CoverGlass::ClearFilter, {}, { 364, 0, 42 } } };
	auto& f = glass.glass.state;
	auto pack = [&] {
		w::Packet p{};
		p.project( glass, V2{ 3840, 2160 }, 3840.f, 61.44f, 457.f, 1.333f );
		return p;
	};
	auto area = []( const std::vector<V4>& x ) {
		double a = 0;
		for ( auto c : x )
			a += c.w;
		return .0016 * a;
	};
	auto blank = run( pack() );
	require( area( blank ) == 0, "Wet dry cover" );
	double worst = 0, ridge = 0, curl = 0;
	f.count = 1;
	auto& b = f.beads[0];
	b.mm3 = .8f;
	b.age = .5f;
	b.cosine = .725f;
	b.radiusMm = 1.f;
	b.position = V2{ .013f, -.076f };
	for ( unsigned code : { 0x1131u, 0x4214u, 0x03f8u } ) {
		b.signature = code;
		for ( float stretch : { 0.f, .64f, 1.86f } ) {
			b.stretch = stretch * V2{ .6f, .8f };
			for ( unsigned wet : { 0u, 255u } ) {
				// Form the contact before building the spatial index. Growth
				// changes its extent as well as the normal seen by a ray.
				b.age = wet ? .1f : .5f;
				b.impact.toPeak = wet ? .1f : 0.f;
				b.cosine = wet ? .994f : .725f;
				auto p = pack();
				require( p.samples == 1 && p.visible == 1 && p.tiles.material[0] == ( code | ( wet << 16 ) ),
						 "Missing impact signature" );
				auto image = run( p );
				double exact = 0, moved = 0;
				for ( int j = 0; j < 2048; ++j ) {
					double d = ( j + .5 ) / 2048;
					const double u = std::clamp( ( d - .43 ) / .54, 0., 1. );
					const double edge = u * u * ( 3. - 2. * u );
					const double strength = double( code & 255u ) / 255.;
					const double centre = wet ? .13 + .32 * strength : .56 + .40 * strength;
					exact += 2 * d * ( centre * ( 1. - edge ) + ( .76 + .21 * strength ) * edge ) / 2048;
				}
				exact *= w::pi;
				double err = std::abs( area( image ) / exact - 1. );
				if ( err > .0015 )
					std::printf( "Area %04x pull %.2f crest %u measured %.5f expected %.5f error %.7g\n", code,
								 stretch, wet, area( image ), exact, err );
				worst = std::max( worst, err );
				for ( unsigned j = 0; j < image.size(); ++j ) {
					auto c = image[j];
					V2 uv = .5f + .04f * ( V2{ float( j % 256 ), float( j / 256 ) } - 127.5f ) / p.scale.xy;
					moved += simd_length( c.xy - c.z * uv ) * .0016;
				}
				if ( wet )
					ridge = std::max( ridge, moved );
				else
					curl = std::max( curl, moved );
				if ( code == 0x1131u && !stretch && !wet ) {
					auto part = p;
					part.tiles.absent[0] = 43690u;
					auto one = run( part );
					for ( unsigned k = 0; k < image.size(); ++k )
						require( simd_reduce_max( simd_abs( image[k] - one[k] * 3.f ) ) < .00002f,
								 "Exposure lost" );
					part.tiles = {};
					require( area( run( part ) ) == 0., "Stale tile" );
				}
			}
		}
	}
	b = {};
	b.age = .4f;
	b.signature = 0x69abu;
	b.radiusMm = .7f;
	b.mm3 = .3f;
	b.stretch = { 0.f, 1.4f };
	b.cosine = .83f;
	auto straight = run( pack() );
	unsigned recovered = 0;
	for ( float sign : { 1.f, -1.f } ) {
		b.pinningMm = { sign * 1.6f, 2.f };
		w::ContactLine line( b );
		auto bent = run( pack() );
		unsigned seen = 0, cleared = 0;
		for ( unsigned j = 0; j < bent.size(); ++j ) {
			const V2 p = .04f * ( V2{ float( j % 256 ), float( j / 256 ) } - 127.5f );
			if ( p.y >= -.7f )
				continue;
			if ( bent[j].w > .42f && straight[j].w < .01f && line.contains( p ) ) {
				++seen;
				require( sign * p.x < 0.f, "Wet turn followed wrong side" );
			}
			if ( bent[j].w < .01f && straight[j].w > .42f && !line.contains( p ) )
				++cleared;
		}
		require( seen && cleared, "Turn did not bend the optical path" );
		recovered += seen;
	}
	std::printf( "Wet trail recovered across %u previously dry Metal samples on two turns\n", recovered );
	f = {};
	auto& micro = f.trail;
	micro.used = 1;
	double minimum = 1.;
	for ( int i = 0; i < 9; i++ ) {
		const float x = .005f * float( i );
		micro.marks[0] = { { x, -1.f }, { x, 1.f }, .003f, .001f, .000008f, 0.f };
		const auto field = run( pack() );
		minimum = std::min( minimum, area( field ) );
	}
	require( minimum > 0., "Subpixel thread disappeared" );
	std::printf( "Thinnest resolved thread minimum %.7g sq mm\n", minimum );
	f = {};
	auto& g = f.trail;
	g.used = 1;
	g.marks[0] = { V2{ -1.2f, -1.6f }, V2{ 1.2f, 1.6f }, .28f, .041f, .06f, .01f };
	auto full = run( pack() );

	// A line running under a cap has no second water-air surface.
	// Keep the visible arms outside it, also through a partial shutter.
	f.count = 1;
	auto& cap = f.beads[0];
	cap.age = .5f;
	cap.mm3 = 1.f;
	cap.radiusMm = 1.f;
	cap.cosine = .78f;
	cap.signature = 0x2309u;
	const auto both = pack();
	require( both.samples == 2 && both.tiles.material[0] == cap.signature &&
				 ( both.tiles.material[1] >> 31 ) == 1u,
			 "Cap before film" );
	auto united = run( both );
	auto half = both;
	half.tiles.absent[0] = 32768u;
	auto exposed = run( half );
	g.used = 0;
	auto skin = run( pack() );
	unsigned under = 0, outside = 0;
	double doubled = 0., occupied = 0., partial = 0., open = 0.;
	for ( size_t i = 0; i < full.size(); ++i ) {
		if ( full[i].w < .07f )
			continue;
		const float distance = .04f * std::hypot( float( i % 256 ) - 127.5f, float( i / 256 ) - 127.5f );
		auto error = []( V4 x ) { return double( simd_reduce_max( simd_abs( x ) ) ); };
		if ( distance < .57f ) {
			const auto once = skin[i];
			const auto twice = once + full[i];
			doubled = std::max( doubled, error( once - twice / std::max( 1.f, twice.w ) ) );
			occupied = std::max( occupied, error( united[i] - once ) );
			partial =
				std::max( partial, error( exposed[i] - ( 32767.f * once + 32768.f * full[i] ) / 65535.f ) );
			++under;
		}
		if ( distance > 1.5f ) {
			open = std::max( open, error( united[i] - full[i] ) );
			++outside;
		}
	}
	std::printf( "Film crossing %u covered %u open. Old added %.7g, new %.7g, shutter %.7g outside %.7g.\n",
				 under, outside, doubled, occupied, partial, open );
	require( under && outside && doubled > .1 && occupied < .00001 && partial < .00001 && open < .00001,
			 "Trace under a bead" );
	f.count = 0;
	g.used = 2;
	g.marks[1] = g.marks[0];
	g.marks[0].last = {};
	g.marks[1].first = {};
	auto parts = run( pack() );
	float seam = 0;
	for ( unsigned i = 0; i < full.size(); ++i )
		seam = std::max( seam, simd_reduce_max( simd_abs( full[i] - parts[i] ) ) );
	const auto& water = resources::CoverGlass::ClearFilter.data;
	const auto coat = w::Coating::from( water );
	w::drain( f, 3.f, water, coat );
	const auto thin = area( run( pack() ) );
	w::drain( f, 2.f, water, coat );
	const auto gone = area( run( pack() ) );
	std::printf( "%u sections, %u samples. Area error %.6g, wet shift %.5g steady %.5g. Trail weight %.6g -> "
				 "%.6g -> %.6g seam %.6g\n",
				 regions, 65536 * regions, worst, ridge, curl, area( full ), thin, gone, seam );
	std::fflush( stdout );
	require( worst < .004 && ridge > .02 && curl > .02, "Impact silhouette or refraction" );
	require( gone == 0. && thin > 0. && thin < area( full ) && seam < .00005f, "Rivulet discontinuity" );
}

// Compare metal against the positive root of the sphere equation
// using contact radii as the unit of length. Leaving the ray at its
// entry point is a separate negative control.
void surface( id<MTLDevice> gpu, id<MTLLibrary> lib, id<MTLCommandQueue> queue ) {
	std::vector<V4> inputs;
	for ( float cosine : { .52f, .62f, .70f, .80f, .86f, .97f, .995f } )
		for ( float slope : { .07f, .18f, .26f, .36f, .45f } )
			for ( int i = 0; i < 128; ++i )
				for ( int j = 0; j < 12; ++j ) {
					const float t = w::pi * float( j ) / 6.f;
					const float r = ( float( i ) + .5f ) / 128.f;
					inputs.push_back( V4{ r * std::cos( t ), r * std::sin( t ), slope, cosine } );
				}
	NSError* err = nil;
	auto pipe = [gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"surface"] error:&err];
	require( pipe != nil, "No surface probe", err );
	auto input = [gpu newBufferWithBytes:inputs.data()
								  length:inputs.size() * sizeof( V4 )
								 options:MTLResourceStorageModeShared];
	auto output = [gpu newBufferWithLength:input.length options:MTLResourceStorageModeShared];
	require( input && output, "Surface probe buffers" );
	auto cmd = [queue commandBuffer];
	auto encoder = [cmd computeCommandEncoder];
	[encoder setComputePipelineState:pipe];
	[encoder setBuffer:input offset:0 atIndex:0];
	[encoder setBuffer:output offset:0 atIndex:1];
	[encoder dispatchThreads:MTLSizeMake( inputs.size(), 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
	[encoder endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	require( cmd.status == MTLCommandBufferStatusCompleted, "Surface intercept", cmd.error );
	auto values = static_cast<const V4*>( output.contents );
	double miss = 0, nominal = 0, normal = 0, curvature = 0;
	for ( size_t i = 0; i < inputs.size(); ++i ) {
		const auto b = inputs[i];
		const auto point = values[i];
		require( std::isfinite( simd_reduce_add( point ) ) && point.z > 0.f, "Missing wet exit" );
		const double x = b.x, y = b.y, k = b.z, c = b.w;
		const double inv = std::sqrt( 1. - c * c );
		const double s = 1. + k * k;
		const double d = x * k + c / inv;
		const double h = ( std::sqrt( d * d + s * ( 1. - x * x - y * y ) ) - d ) / s;
		// The unit normal on a sphere is the radial position divided by radius.
		const double nx = ( x + k * h ) * inv;
		miss = std::max( miss, std::abs( point.x / inv - x - k * h ) );
		nominal = std::max( nominal, std::abs( k * h ) );
		normal = std::max( normal, std::hypot( point.x - nx, point.y - y * inv ) );
		curvature = std::max( curvature, std::abs( point.w - inv * inv ) );
	}
	std::printf(
		"Surface exits %zu. Radius error at plane %.8g, at surface %.8g. Normal %.8g curvature %.8g.\n",
		inputs.size(), nominal, miss, normal, curvature );
	require( nominal > .20 && miss < .001 && normal < .001 && curvature < .00001,
			 "Off-axis water exit or cone" );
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
	auto dome = [gpu newTextureWithDescriptor:td];
	require( dome != nil, "Camera needs an incident hemisphere" );
	for ( auto& q : ramp )
		q = V4{ 1.f - q.y, q.x, 1.f, 1.f };
	[dome replaceRegion:MTLRegionMake2D( 0, 0, 64, 32 )
			mipmapLevel:0
			  withBytes:ramp.data()
			bytesPerRow:64 * sizeof( V4 )];
	surface( gpu, lib, queue );
	spread( gpu, lib, queue, field, dome );
	std::array<w::Index, 4> idx{};
	for ( unsigned i = 0; i < w::rows * w::columns; i++ ) {
		idx[1].present[i] = 1u;
		idx[1].mask[i][0] = 1u;
	}
	idx[1].acceleration[0] = .016f;
	idx[1].acceleration[1] = .138f;
	idx[2] = idx[1];
	idx[2].absent[0] = 43690u;
	idx[3] = idx[1];
	idx[3].outline[0] = 97 * 256 + 201;

	Input centre{ { .5f, .5f, 1.f, 16.f / 9.f }, { 62, 34.875f, 1.4f, 1.333f }, { 0, 0, 1.4f, -.43837115f } };
	std::vector<Input> tests{ centre, centre, centre, centre, centre };
	tests[2].scale.w = 1.f;
	tests[3].cap.x = 4.f;
	for ( float pupil : { .18f, .75f, 1.4f, 2.25f, 5.f } )
		for ( float cosine : { -.43837115f, -.2f, .07f, .64f, .716f, .923f } )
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
	const size_t baseline = tests.size();
	require( tests.size() > 5, "Spherical cases" );
	for ( size_t i = 5; i < baseline; ++i )
		if ( tests[i].cap.w > .63f ) {
			auto test = tests[i];
			tests.push_back( test );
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
	const unsigned firstStream = unsigned( baseline );
	[e setBytes:&firstStream length:sizeof( firstStream ) atIndex:3];
	[e setTexture:field atIndex:0];
	[e setTexture:dome atIndex:1];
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
	size_t dark = 0, angular = 0, outside = 0;
	for ( size_t i = 1; i < tests.size(); ++i ) {
		auto value = actual[i];
		auto r = tests[i];
		float d = simd_length( ( r.uv.xy - .5f ) * r.scale.xy - r.cap.xy );
		if ( i < baseline && d >= r.scale.z + r.cap.z && value.w > 1.e-4f )
			outside++;
		require( std::isfinite( simd_reduce_add( value ) ) && simd_all( value >= 0.f ) &&
					 value.z <= value.w + 1.e-6f && value.w <= 1.f,
				 "Invalid transmission" );
		auto err = simd_abs( value - expected( tests[i], i >= baseline ? idx[3].outline[0] : 0u ) *
										 ( i == 4 ? 1.f / 3.f : 1.f ) );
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
	std::printf( "Exclusively air-side beams %zu\n", outside );
	require( outside > 50 && angular > 100 && dark > 100 && simd_reduce_max( peak ) < .0003f &&
				 total / tests.size() < .00002,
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
