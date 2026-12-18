// Use the shipped site solver and projection on isolated triangles. The diagnostic fragment only reads
// positions. Its previous projection is identity so both values are in cm.
#import <Metal/Metal.h>
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Characters/Nell/LidContact.h"
#include "Game/Enemies/ApplauseSkin.h"
#include "Game/Enemies/GallerySkin.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <stdexcept>

namespace {
using namespace orra;

void require( bool ok, const char* message, NSError* error = nil ) {
	if ( !ok )
		throw std::runtime_error( error ? error.localizedDescription.UTF8String : message );
}

struct Site {
	Vertex vertex{};
	Delta take[192]{};
};

std::array<Site, 6> sites( const Nell& nell ) {
	std::array<Site, 6> result{};
	// Keep both sleeve heads, one joining the arm, and all body regions.
	constexpr float heights[] = { 112, 123, 131, 119, 137, 138 };
	constexpr int parts[] = { 3, 3, 3, 1, 1, 2 };
	for ( size_t i = 0; i < result.size(); ++i ) {
		auto& site = result[i];
		float best = 1.75f;
		for ( const auto& v : nell.mesh.vertices ) {
			const float distance = std::abs( v.p.z - heights[i] );
			if ( v.uv.w == parts[i] && distance < best ) {
				best = distance;
				site.vertex = v;
			}
		}
		const float row = site.vertex.uv.z;
		require( site.vertex.uv.w == parts[i] && row >= 0 && row < nell.stride,
				 "Missing ORR2 body or NY01 sample" );
		if ( row >= 0 ) {
			for ( size_t k = 0; k < std::size( site.take ); ++k )
				site.take[k] = nell.samples.at( k * nell.stride + size_t( row ) );
			site.vertex.uv.z = 0; // compacted to a single row per frame for GPU upload
		}
	}
	return result;
}

struct Frame {
	float floor, level, influence;
	int key;
};
struct Case {
	Frame now, prev;
	int actor = 1;
	bool omit = false;
};

// The synthetic rig translates every link equally. NY01 is sampled at
// exact keys, independently of the shader's interpolation between them.
float expected( const Site& site, Frame f, bool omit ) {
	const float z = site.vertex.p.z;
	const float t = site.vertex.uv.w == 3 ? 1.f : std::clamp( ( z - 115.f ) / 8.f, 0.f, 1.f );
	const float weight = f.influence * t * t * ( 3.f - 2.f * t );
	const float u = std::clamp( ( f.key - 186 ) / 6.f, 0.f, 1.f );
	const float delta =
		std::lerp( float( site.take[f.key].z ), float( site.take[0].z ), u * u * ( 3.f - 2.f * u ) );
	return z + f.level + weight * ( .001f * delta + ( omit ? f.floor - f.level : 0.f ) );
}

void stage( Pose& pose, NeckPose& neck, Frame f, bool omit ) {
	pose.model = pose.clip = matrix_identity_float4x4;
	pose.model.columns[3].z = f.floor;
	pose.frame = { float( f.key ), 1, 0, 0 };
	for ( auto& bone : pose.bones ) {
		bone = matrix_identity_float4x4;
		bone.columns[3].z = f.level - f.floor;
	}
	neck = Nell::Cervical( float( f.key ), f.influence );
	neck.carried = pose.bones[8];
	for ( auto& m : neck.transport ) {
		m = matrix_identity_float4x4;
		if ( !omit )
			m.columns[3].z = f.level - f.floor;
	}
}

#include "tests/FaceProbe.inl"

void check() {
	Nell nell;
	nell.load();
	const auto points = sites( nell );
	const auto face = triangles( nell );
	constexpr Frame low{ 64, 64.25f, .0625f, 44 }, up{ 80, 64.625f, .0625f, 45 };
	constexpr Frame high{ 80, 79.875f, .72f, 111 }, down{ 64, 79.5f, 1, 112 };
	constexpr Case cases[] = { { up, low },
							   { down, high },
							   { up, up },
							   { high, down },
							   { { 80, 80, 1, 191 }, { 80, 80, 1, 0 } },
							   { { 80, 66, 0, 0 }, { 64, 65, 0, 191 } },
							   { up, low, 0 },
							   { up, low, 2 },
							   { down, high, 1, true },
							   { { 64, 61.65f, .5f, 189 }, { 64, 62.4f, .32f, 188 } } };
	constexpr size_t faceWidth = std::tuple_size_v<FaceSet> * 2;
	constexpr size_t clothWidth = std::size( cases ) * std::tuple_size_v<decltype( points )>;
	constexpr size_t width = clothWidth + faceWidth;
	V4 expectedFace[faceWidth]{};
	auto gpu = MTLCreateSystemDefaultDevice();
	require( gpu != nil, "Metal unavailable" );
	NSError* error = nil;
	auto url = [NSURL fileURLWithPath:@"Saved/OrraMetal/Glass.metallib"];
	auto library = [gpu newLibraryWithURL:url error:&error];
	require( library != nil, "Cannot load Glass.metallib", error );
	NSString* source = [NSString stringWithUTF8String:R"msl(
		#include <metal_stdlib>
		using namespace metal;
		struct Out {
			float4 clip [[position]];
			float4 prev;
			float3 world, bindCm;
			float4 n, c;
			float2 uv;
			float mat [[flat]];
			float actor [[flat]];
		};
		fragment float4 readYoke(Out a [[stage_in]]) {
			return float4(a.world.z, a.prev.z, a.prev.w, 1.f);
		}
	   fragment float4 readFace(Out a [[stage_in]]) {
            return float4(a.world.z,a.prev.z,a.n.x,a.n.z);
        }
    )msl"];
	auto probe = [gpu newLibraryWithSource:source options:nil error:&error];
	require( probe != nil, "Cannot compile readback", error );
	auto pipeline = [MTLRenderPipelineDescriptor new];
	pipeline.vertexFunction = [library newFunctionWithName:@"probeSite"];
	pipeline.fragmentFunction = [probe newFunctionWithName:@"readYoke"];
	pipeline.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA32Float;
	require( pipeline.vertexFunction && pipeline.fragmentFunction, "Missing Metal stage" );
	auto state = [gpu newRenderPipelineStateWithDescriptor:pipeline error:&error];
	require( state != nil, "Cannot link readback", error );
	pipeline.fragmentFunction = [probe newFunctionWithName:@"readFace"];
	auto faceState = [gpu newRenderPipelineStateWithDescriptor:pipeline error:&error];
	require( faceState != nil, "Cannot link face readback", error );
	auto descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float
																		 width:width
																		height:1
																	 mipmapped:NO];
	descriptor.storageMode = MTLStorageModeShared;
	descriptor.usage = MTLTextureUsageRenderTarget;
	auto texture = [gpu newTextureWithDescriptor:descriptor];
	require( texture != nil, "Cannot allocate readback" );
	auto pass = [MTLRenderPassDescriptor renderPassDescriptor];
	pass.colorAttachments[0].texture = texture;
	pass.colorAttachments[0].loadAction = MTLLoadActionClear;
	pass.colorAttachments[0].storeAction = MTLStoreActionStore;
	auto queue = [gpu newCommandQueue];
	auto command = [queue commandBuffer];
	auto encoder = [command renderCommandEncoderWithDescriptor:pass];
	require( encoder != nil, "Cannot encode readback" );
	[encoder setRenderPipelineState:state];
	const LidHistory isolated{};
	[encoder setVertexBytes:&isolated length:sizeof isolated atIndex:10];
	const NeckSite unused{};
	[encoder setVertexBytes:&unused length:sizeof unused atIndex:5];
	const FingerHistory inactive{};
	[encoder setVertexBytes:&inactive length:sizeof inactive atIndex:6];
	static constexpr GalleryHistory locks{};
	[encoder setVertexBytes:&locks length:sizeof locks atIndex:9];
	const uint32_t links[3]{};
	const FaceDelta fields{};
	[encoder setVertexBytes:links length:sizeof links atIndex:7];
	[encoder setVertexBytes:&fields length:sizeof fields atIndex:8];
	size_t column = 0;
	for ( const auto& site : points ) {
		// Expand XY only to cover one pixel with constant Z and NY01 row.
		// Even the largest signed 16-bit offset stays inside the triangle.
		Vertex tri[] = { site.vertex, site.vertex, site.vertex };
		tri[0].p.xy += V2{ -64, -64 };
		tri[1].p.xy += V2{ 192, -64 };
		tri[2].p.xy += V2{ -64, 192 };
		[encoder setVertexBytes:tri length:sizeof tri atIndex:0];
		[encoder setVertexBytes:site.take length:sizeof site.take atIndex:3];
		for ( const auto& test : cases ) {
			View view{};
			NeckFrames frames{};
			stage( view.now, frames.now, test.now, test.omit );
			stage( view.prev, frames.prev, test.prev, test.omit );
			auto& clip = view.now.clip.columns;
			clip[0].x = clip[1].y = 1.f / 64.f;
			clip[2].z = 0;
			clip[3] = { -site.vertex.p.x / 64.f, -site.vertex.p.y / 64.f, .5f, 1 };
			Object object{
				matrix_identity_float4x4, matrix_identity_float4x4, { float( test.actor ), 0, 1, 0 }, {} };
			object.model.columns[3].z = 11;
			object.prior.columns[3].z = 8;
			[encoder setVertexBytes:&view length:sizeof view atIndex:1];
			[encoder setVertexBytes:&object length:sizeof object atIndex:2];
			[encoder setVertexBytes:&frames length:sizeof frames atIndex:4];
			const MTLViewport pixel{ double( column++ ), 0, 1, 1, 0, 1 };
			[encoder setViewport:pixel];
			[encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
		}
	}
	[encoder setRenderPipelineState:faceState];
	size_t k = 0;
	for ( const auto& tri : face )
		for ( bool omission : { false, true } )
			expectedFace[k++] = drawTriangle( encoder, tri, column++, omission );
	[encoder endEncoding];
	[command commit];
	[command waitUntilCompleted];
	require( command.status == MTLCommandBufferStatusCompleted, "GPU command failed", command.error );
	V4 pixels[width]{};
	[texture getBytes:pixels
		  bytesPerRow:sizeof pixels
		   fromRegion:MTLRegionMake2D( 0, 0, width, 1 )
		  mipmapLevel:0];
	float peak = 0, omission = 0;
	column = 0;
	for ( const auto& site : points ) {
		for ( const auto& test : cases ) {
			const auto value = pixels[column++];
			const float z = site.vertex.p.z;
			const float now = test.actor == 1 ? expected( site, test.now, test.omit ) : z + 11;
			const float prev =
				test.actor == 1 ? expected( site, test.prev, test.omit ) : z + ( test.actor ? 8 : 11 );
			const float err = std::max( std::abs( value.x - now ), std::abs( value.y - prev ) );
			if ( !std::isfinite( simd_reduce_add( value ) ) || value.z != 1 || value.w != 1 || err > .001f ) {
				std::fprintf( stderr, "Yoke sample %zu got %.6f/%.6f expected %.6f/%.6f cm\n", column - 1,
							  value.x, value.y, now, prev );
				throw std::runtime_error( "Metal yoke projection diverged" );
			}
			peak = std::max( peak, err );
			if ( test.omit )
				omission = std::max( omission, std::abs( value.x - expected( site, test.now, false ) ) );
		}
	}
	require( omission > .9f, "Missing level channel went undetected" );
	float mm = 0, nrm = 0, omitted = 100.f;
	for ( size_t j = 0; j < faceWidth; ++j ) {
		V4 got = pixels[column++], want = expectedFace[j];
		float errorCm = simd_reduce_max( simd_abs( got.xy - want.xy ) );
		float errorNormal = simd_reduce_max( simd_abs( got.zw - want.zw ) );
		if ( !std::isfinite( simd_length( got ) ) || errorCm > .0015f || errorNormal > .004f ) {
			std::fprintf( stderr,
						  "Face probe %zu layer %d actual %.6f %.6f %.6f %.6f expected %.6f %.6f %.6f %.6f\n",
						  j, face[j / 2].layer, got.x, got.y, got.z, got.w, want.x, want.y, want.z, want.w );
			throw std::runtime_error( "Metal facial response diverged" );
		}
		if ( j & 1 ) {
			float missing = std::abs( pixels[column - 2].x - got.x ) * 10.f;
			require( missing > .008f, "Missing sparse field went undetected" );
			omitted = std::min( omitted, missing );
		}
		mm = std::max( mm, errorCm * 10.f );
		nrm = std::max( nrm, errorNormal );
	}
	std::printf(
		"Metal facial links %zu live/omitted samples, peak %.6f mm normal %.6f smallest omission %.4f mm\n",
		faceWidth, mm, nrm, omitted );
	std::printf( "Metal NY01/OF01 %zu frame pairs, peak error %.6f cm, omitted level %.5f cm\n", clothWidth,
				 peak, omission );
}
} // namespace

int main() {
	@autoreleasepool {
		try {
			check();
		} catch ( const std::exception& error ) {
			std::fprintf( stderr, "%s\n", error.what() );
			return 1;
		}
	}
	return 0;
}
