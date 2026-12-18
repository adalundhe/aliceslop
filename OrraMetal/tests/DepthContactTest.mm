// Probe the actual fullscreen -> dermalReturn -> temporal fragment pair in the supplied game library.
// Uniform linear RGB removes all texture edges. Only reverse Z describes the bar.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/Runtime/Shared.h"
#include "Game/Lighting/SceneCamera.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace {
using namespace orra;
using Tex = id<MTLTexture>;
constexpr unsigned N = 256, steps = 16, frames = steps + 2;
constexpr unsigned border = 40, extent = 36, samples = ( N - 2 * border ) * extent;
constexpr float level = .5f, tolerance = 1.f / 4096.f; // One binary16 increment just below 0.5.
constexpr auto rgba = MTLPixelFormatRGBA16Float;

void need( bool ok, const char* what, NSError* error = nil ) {
	if ( !ok ) {
		if ( error )
			std::fprintf( stderr, "%s\n", error.localizedDescription.UTF8String );
		throw std::runtime_error( what );
	}
}

struct Chart {
	const char* name;
	unsigned axis, thickness;
	float distanceCm, gapCm;
	bool contact;
	bool changePhase = false;
};
struct Probe {
	id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
	id<MTLCommandQueue> queue = [gpu newCommandQueue];
	id<MTLRenderPipelineState> writeZ, transport, temporal;
	id<MTLDepthStencilState> always;
	TemporalGate gate{};
	View view{};
	double gpuMs = 0.;
	unsigned submissions = 0;

	Probe( const char* path ) {
		need( queue != nil, "Missing Metal queue" );
		auto project = game::orra::runtime::projectRegistry();
		game::orra::lighting::SceneCamera camera( *project );
		camera.locate( { { 0.f, 0.f, 93.f }, { 457.f, 0.f, 93.f }, 36.f, 1.f, 457.f },
					   0, 1.f / 120.f, true, 1.f );
		gate.planes = camera.planes();
		// Fixed synthetic probe. The live settings come from the session registry.
		gate.contactRadius = { 6.f, 20.f, 2.f, 36.f };
		gate.contactResponse = { 20.f, 58.f, .06f, .76f };
		gate.contactFade = { 2450.f, 3500.f, 1.f, 4.f };
		const auto shot = camera.expose( 1920, 1080, {} );
		// Native crop. Disable prior weight and phase jitter on every submission.
		view.now.eyes.w = shot.focalPx;
		view.viewport = { float( N ), float( N ), 0.f, .05f * shot.focalPx * shot.entrancePupilMm };
		view.focus = { shot.focusCm, shot.entrancePupilMm, 1.f, 0.f };
		view.strandLod = { 1.f, 0.f, 0.f, 0.f };
		need( gate.planes.z > 0.f && shot.focalPx > 0.f && shot.focusCm > 0.f, "Invalid projection" );
		std::printf( "Native %ux%u crop, focal %.3f px, entrance pupil %.3f mm, focus %.3f cm, "
					 "depth unit %.3f cm, linear RGB %.3f, no history or print\n",
					 N, N, shot.focalPx, shot.entrancePupilMm, shot.focusCm, gate.planes.z, level );
		NSError* error = nil;
		auto lib = [gpu newLibraryWithURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:path]] error:&error];
		need( lib != nil, "Game metallib", error );
		auto d = [MTLRenderPipelineDescriptor new];
		d.vertexFunction = [lib newFunctionWithName:@"fullscreen"];
		need( d.vertexFunction != nil, "Missing fullscreen" );
		d.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
		writeZ = [gpu newRenderPipelineStateWithDescriptor:d error:&error];
		need( writeZ != nil, "Depth pipeline", error );
		auto state = [MTLDepthStencilDescriptor new];
		state.depthCompareFunction = MTLCompareFunctionAlways;
		state.depthWriteEnabled = YES;
		always = [gpu newDepthStencilStateWithDescriptor:state];
		need( always != nil, "Depth write state" );
		d.depthAttachmentPixelFormat = MTLPixelFormatInvalid;
		d.colorAttachments[0].pixelFormat = rgba;
		d.fragmentFunction = [lib newFunctionWithName:@"dermalReturn"];
		need( d.fragmentFunction != nil, "Missing radiance return" );
		transport = [gpu newRenderPipelineStateWithDescriptor:d error:&error];
		need( transport != nil, "Radiance pipeline", error );
		d.fragmentFunction = [lib newFunctionWithName:@"temporal"];
		need( d.fragmentFunction != nil, "Missing temporal" );
		temporal = [gpu newRenderPipelineStateWithDescriptor:d error:&error];
		need( temporal != nil, "Temporal pipeline", error );
	}
	Tex texture( MTLPixelFormat format = rgba ) {
		auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:N height:N mipmapped:NO];
		d.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
		d.storageMode = format == MTLPixelFormatDepth32Float ? MTLStorageModePrivate : MTLStorageModeShared;
		auto t = [gpu newTextureWithDescriptor:d];
		need( t != nil, "Texture allocation" );
		return t;
	}
	double reverseZ( float cm ) const {
		const auto p = gate.planes;
		need( cm > p.x && cm < p.y, "Chart outside projection" );
		return ( double( p.x ) * p.y / cm - p.x ) / ( p.y - p.x );
	}
	bool measure( const Chart& chart ) {
		// Repeat the initial image. Then either translate the scene or hold it
		// fixed while exchanging two equivalent half-pixel sample grids.
		auto edge = [&]( unsigned f ) { return 112u + ( chart.changePhase || !f ? 0u : f - 1u ); };
		auto raster = [&]( unsigned f ) { return edge( f ) + unsigned( chart.changePhase && f >= 2 && !( f & 1 ) ); };
		const auto region = MTLRegionMake2D( 0, 0, N, N );
		Tex zero = texture(), color = texture(), depth = texture( MTLPixelFormatDepth32Float );
		Tex radiance = texture(), result[frames]{};
		Tex still = texture( MTLPixelFormatRG16Float ), flow = texture( MTLPixelFormatRG16Float );
		std::vector<__fp16> data( N * N * 4 ), velocity( N * N * 2 );
		[zero replaceRegion:region mipmapLevel:0 withBytes:data.data() bytesPerRow:N * 8];
		[still replaceRegion:region mipmapLevel:0 withBytes:velocity.data() bytesPerRow:N * 4];
		for ( unsigned p = 0; p < N * N; ++p ) {
			data[4 * p] = data[4 * p + 1] = data[4 * p + 2] = level;
			// In between Glass's contact (<.001) and diffuse transport (>.01) gates.
			data[4 * p + 3] = chart.contact ? 0.f : 1.f / 256.f;
			velocity[2 * p + chart.axis] = -1.f / N;
		}
		[color replaceRegion:region mipmapLevel:0 withBytes:data.data() bytesPerRow:N * 8];
		[flow replaceRegion:region mipmapLevel:0 withBytes:velocity.data() bytesPerRow:N * 4];
		auto cmd = [queue commandBuffer];
		need( cmd != nil, "Command buffer" );
		for ( unsigned f = 0; f < frames; ++f ) {
			auto pass = [MTLRenderPassDescriptor renderPassDescriptor];
			pass.depthAttachment.texture = depth;
			pass.depthAttachment.loadAction = MTLLoadActionClear;
			pass.depthAttachment.storeAction = MTLStoreActionStore;
			pass.depthAttachment.clearDepth = reverseZ( chart.distanceCm );
			auto e = [cmd renderCommandEncoderWithDescriptor:pass];
			[e setRenderPipelineState:writeZ];
			[e setDepthStencilState:always];
			// The game's fullscreen vertex emits clip Z = 0, mapped to znear by the viewport.
			const MTLViewport vp{ 0, 0, N, N, reverseZ( chart.distanceCm - chart.gapCm ), 1. };
			gate.sampleOffsetPx = {};
			if ( chart.changePhase )
				gate.sampleOffsetPx[chart.axis] = .5f - float( raster( f ) - edge( f ) );
			const unsigned first = raster( f ) - chart.thickness;
			const MTLScissorRect box = chart.axis ? MTLScissorRect{ 0, first, N, chart.thickness }
												  : MTLScissorRect{ first, 0, chart.thickness, N };
			[e setViewport:vp];
			[e setScissorRect:box];
			[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
			[e endEncoding];

			pass = [MTLRenderPassDescriptor renderPassDescriptor];
			pass.colorAttachments[0].texture = radiance;
			pass.colorAttachments[0].loadAction = MTLLoadActionDontCare;
			pass.colorAttachments[0].storeAction = MTLStoreActionStore;
			e = [cmd renderCommandEncoderWithDescriptor:pass];
			[e setRenderPipelineState:transport];
			[e setFragmentBytes:&view length:sizeof view atIndex:1];
			[e setFragmentBytes:&gate length:sizeof gate atIndex:18];
			[e setFragmentTexture:color atIndex:0];
			[e setFragmentTexture:depth atIndex:1];
			[e setFragmentTexture:zero atIndex:2];
			[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
			[e endEncoding];

			result[f] = texture();
			pass = [MTLRenderPassDescriptor renderPassDescriptor];
			pass.colorAttachments[0].texture = result[f];
			pass.colorAttachments[0].loadAction = MTLLoadActionDontCare;
			pass.colorAttachments[0].storeAction = MTLStoreActionStore;
			e = [cmd renderCommandEncoderWithDescriptor:pass];
			[e setRenderPipelineState:temporal];
			[e setFragmentBytes:&view length:sizeof view atIndex:1];
			[e setFragmentBytes:&gate length:sizeof gate atIndex:18];
			Tex inputs[] = { color, zero, zero, f < 2 || chart.changePhase ? still : flow, depth, zero, radiance };
			for ( unsigned i = 0; i < 7; ++i )
				[e setFragmentTexture:inputs[i] atIndex:i];
			[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
			[e endEncoding];
		}
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Chart submission", cmd.error );
		need( cmd.GPUEndTime > cmd.GPUStartTime && cmd.GPUStartTime > 0., "Missing GPU timestamps" );
		const double ms = 1000. * ( cmd.GPUEndTime - cmd.GPUStartTime );
		++submissions;
		gpuMs += ms;

		std::vector<float> prior( samples ), low( samples, level ), high( samples );
		const bool shadow = chart.contact && chart.gapCm > 0.f && chart.gapCm < 58.f;
		double sum = 0., squares = 0.;
		float peak = 0.f, swing = 0.f, dark = 0.f;
		for ( unsigned f = 0; f < frames; ++f ) {
			[result[f] getBytes:data.data() bytesPerRow:N * 8 fromRegion:region mipmapLevel:0];
			for ( unsigned y = 0; y < N; ++y ) {
				for ( unsigned x = 0; x < N; ++x ) {
					const unsigned u = chart.axis ? y : x, v = chart.axis ? x : y;
					const bool bar = u < raster( f ) && u >= raster( f ) - chart.thickness;
					const unsigned i = 4 * ( y * N + x );
					const float a = data[i], z = data[i + 3] * gate.planes.z;
					const float target = chart.distanceCm - ( bar ? chart.gapCm : 0.f );
					need( std::abs( z - target ) <= 1.f, "Depth placement or stored depth sign" );
					need( a >= 0.f && a <= level && a == data[i + 1] && a == data[i + 2], "Invalid RGB" );
					const bool interior = bar && ( !chart.changePhase ||
						( u + 1 < raster( f ) && u > raster( f ) - chart.thickness ) );
					if ( !shadow || interior || u >= edge( f ) + border || u + border < edge( f ) - chart.thickness )
						need( a == level, "Preserved region changed" );
					// Compare the same display positions on the receiver, without resampling.
					if ( u < edge( f ) || u >= edge( f ) + extent || v < border || v >= N - border )
						continue;
					const unsigned j = ( v - border ) * extent + ( u - edge( f ) );
					if ( f == 1 )
						need( a == prior[j], "Stationary repeat changed" );
					if ( f >= 2 ) {
						const float delta = std::abs( a - prior[j] );
						squares += double( delta ) * delta;
						peak = std::max( peak, delta );
					}
					prior[j] = a;
					low[j] = std::min( low[j], a );
					high[j] = std::max( high[j], a );
					swing = std::max( swing, high[j] - low[j] );
					dark = std::max( dark, level - a );
					sum += level - a;
				}
			}
		}
		std::printf( "%s  motion %c  bar %u px  depth %.1f cm  gap %.1f cm  contact %u  "
					 "meanDark %.8f  peakDark %.8f  stepRMS %.8f  stepMax %.8f  swing %.8f  GPU %.4f ms\n",
					 chart.name, chart.axis ? 'y' : 'x', chart.thickness, chart.distanceCm, chart.gapCm,
					 unsigned( chart.contact ), sum / ( samples * frames ), dark, std::sqrt( squares / ( samples * steps ) ),
					 peak, swing, ms );
		need( !shadow || dark > tolerance, "Missing contact shading on a near depth break" );
		// A straight step spanning both rings occupies one azimuth of each
		// pair. Integrate the projected solid angle up to the known rise.
		// The tolerance covers finite texel support and half storage.
		if ( shadow && !chart.changePhase && chart.thickness > extent ) {
			const auto projected = [&]( double radius ) {
				const double h = chart.gapCm / std::hypot( radius, chart.gapCm );
				const double rise = std::max( 0., h - gate.contactResponse.z );
				return rise * rise;
			};
			const double expected = level * gate.contactResponse.w * .25 *
									( projected( gate.contactRadius.x ) + projected( gate.contactRadius.y ) );
			std::printf( "Single wall peak loss %.7f, projected %.7f\n", dark, expected );
			need( std::abs( dark - expected ) < .002, "Incorrect single-wall projected solid angle" );
		}
		return swing <= tolerance;
	}
};
} // namespace

int main( int argc, char** argv ) {
	@autoreleasepool {
		try {
			need( argc <= 2, "Expected optional compiled Metal library path" );
			Probe probe( argc == 2 ? argv[1] : "Saved/OrraMetal/Glass.metallib" );
			const Chart cases[] = {
				{ "flat", 0, 4, 1500, 0, true },
				{ "withdrawn", 0, 4, 1500, 9, false },
				{ "outside", 0, 4, 1500, 80, true },
				{ "upright", 0, 4, 1500, 9, true },
				{ "crossbar", 1, 40, 1100, 12, true },
				{ "phaseX", 0, 4, 1500, 9, true, true },
				{ "phaseY", 1, 40, 1100, 12, true, true },
			};
			bool stable = true;
			for ( const auto& chart : cases )
				@autoreleasepool {
					if ( !probe.measure( chart ) )
						stable = false;
				}
			std::printf( "%u submissions, %u depth, %u radiance and %u temporal draws, GPU total %.4f ms, "
						 "%u paired receiver samples per chart. Max allowed swing %.8f. %s\n",
						 probe.submissions, probe.submissions * frames, probe.submissions * frames,
						 probe.submissions * frames, probe.gpuMs,
						 samples * steps, tolerance, stable ? "Stable" : "Translation-dependent shading" );
			return stable ? 0 : 1;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "Contact probe failed to establish chart or controls. %s\n", e.what() );
			return 2;
		}
	}
}
