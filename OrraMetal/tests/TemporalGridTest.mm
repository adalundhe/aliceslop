// Only the game's fullscreen -> temporal pass. The scene is an achromatic
// window chart, already resolved, with one opaque plane and no actor layers.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/Runtime/Shared.h"
#include "Game/Lighting/SceneCamera.hpp"
#include "Engine/Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace {
using namespace orra;
using Profile = engine::render::frontier::MetalFxUpscalingOpticalFlowAndUnifiedTlasConfig;
using engine::render::frontier::frontier_math::jitterPxToNdc;
using game::orra::runtime::projectRegistry;
constexpr char module[] = "Render/Frontier/MetalFxUpscalingOpticalFlowAndUnifiedTlas";
using Tex = id<MTLTexture>;
constexpr unsigned W = 256, H = 32, frames = 32, crop = 16;
constexpr auto rgba = MTLPixelFormatRGBA16Float;
constexpr float focus = 457.f;
constexpr float priorWeight = .81f; // Matches continuous viewport.z in Runtime.mm.

void need( bool ok, const char* what, NSError* error = nil ) {
	if ( !ok ) {
		if ( error )
			std::fprintf( stderr, "%s\n", error.localizedDescription.UTF8String );
		throw std::runtime_error( what );
	}
}
// Three harmonics of an eight-pixel period, all below Nyquist. The chart
// has thin dark mullions in both axes. It translates analytically, so no
// extra spatial filter is introduced by preparing the moving fixture.
double pane( double x ) {
	const double t = .5 + .5 * std::cos( std::numbers::pi * x / 4. );
	return 1. - .9 * t * t * t;
}
// The 16x16 readback contains two complete windows per axis. Compensate
// horizontal chart motion exactly in the Fourier domain. These measurements
// are read-only and never go back into the next picture.
using Complex = std::complex<double>;
using Image = std::array<double, crop * crop>;
constexpr double turn = 2. * std::numbers::pi;
constexpr unsigned period = 8;
struct Spectrum {
	std::array<Complex, 4> x{}, y{};
	Image image{};
	double detail() const {
		// Horizontal and vertical amplitudes at 1/4 and 3/8 cycles per pixel.
		return std::sqrt( std::norm( x[2] ) + std::norm( y[2] ) + std::norm( x[3] ) + std::norm( y[3] ) );
	}
};
Spectrum alignChart( const Image& luma, double travel ) {
	using Row = std::array<Complex, crop>;
	static const auto basis = [] {
		std::array<Row, crop> result{};
		for ( unsigned k = 0; k < crop; ++k )
			for ( unsigned x = 0; x < crop; ++x )
				result[k][x] = std::polar( 1., -turn * k * x / crop );
		return result;
	}();
	Row shift{};
	for ( unsigned k = 0; k < crop; ++k ) {
		const int frequency = k < crop / 2 ? int( k ) : int( k ) - int( crop );
		shift[k] = std::polar( 1., turn * travel * frequency / crop );
	}
	Spectrum registered;
	for ( unsigned y = 0; y < crop; ++y ) {
		Row row{};
		for ( unsigned k = 0; k < crop; ++k ) {
			for ( unsigned x = 0; x < crop; ++x )
				row[k] += luma[y * crop + x] * basis[k][x];
			row[k] *= shift[k];
			for ( unsigned x = 0; x < crop; ++x )
				registered.image[y * crop + x] += ( row[k] * std::conj( basis[k][x] ) ).real() / crop;
		}
		for ( unsigned i = 1; i <= 3; ++i ) {
			const unsigned k = i * crop / period;
			registered.x[i] += row[k];
			registered.y[i] += row[0] * basis[k][y];
		}
	}
	return registered;
}
struct Metrics {
	double x = 0., y = 0., step = 0., light = 0., swing = 0., detail = 0.;
};
Metrics measure( Tex __strong* pictures, float depth, float unit, float speed, bool zeroPhase ) {
	const auto centre = MTLRegionMake2D( ( W - crop ) / 2, ( H - crop ) / 2, crop, crop );
	Image golden{}, previous{}, low{}, high{};
	for ( unsigned y = 0; y < crop; ++y )
		for ( unsigned x = 0; x < crop; ++x )
			golden[y * crop + x] = _Float16( .0625 + .75 * pane( y + .5 ) * pane( x + .5 ) );
	const auto reference = alignChart( golden, 0. );
	Metrics m{};
	double priorX = 0., priorY = 0.;
	constexpr unsigned start = frames / 2, count = frames - start;
	for ( unsigned f = 0; f < frames; ++f ) {
		std::array<__fp16, crop * crop * 4> data{};
		[pictures[f] getBytes:data.data() bytesPerRow:crop * 8 fromRegion:centre mipmapLevel:0];
		Image y{};
		const float expected = ( f && speed > 1.25f ? -depth : depth ) / unit;
		for ( unsigned p = 0; p < y.size(); ++p ) {
			const auto* rgb = &data[4 * p];
			need( rgb[3] == expected, "Wrong signed temporal distance" );
			if ( zeroPhase && ( speed == 0.f || speed == 1.f ) ) {
				const unsigned col = ( p % crop + crop - unsigned( speed * f ) % crop ) % crop;
				const double source = golden[p / crop * crop + col];
				need( rgb[0] == source && rgb[1] == source && rgb[2] == source,
					  "Stationary or one-pixel zero-phase control changed" );
			}
			y[p] = .2126 * rgb[0] + .7152 * rgb[1] + .0722 * rgb[2];
			need( std::isfinite( y[p] ), "Invalid temporal radiance" );
		}
		// Exclude startup. Retain two project cycles or one full engine cycle.
		if ( f < start )
			continue;
		const auto a = alignChart( y, speed * f );
		const double dx = -std::arg( a.x[1] / reference.x[1] ) * period / turn;
		const double dy = -std::arg( a.y[1] / reference.y[1] ) * period / turn;
		m.x += dx * dx;
		m.y += dy * dy;
		m.detail += a.detail() / reference.detail();
		if ( f == start ) {
			low = high = a.image;
		} else {
			m.step += ( dx - priorX ) * ( dx - priorX ) + ( dy - priorY ) * ( dy - priorY );
			for ( unsigned p = 0; p < y.size(); ++p ) {
				const double delta = a.image[p] - previous[p];
				m.light += delta * delta;
				low[p] = std::min( low[p], a.image[p] );
				high[p] = std::max( high[p], a.image[p] );
				m.swing = std::max( m.swing, high[p] - low[p] );
			}
		}
		previous = a.image;
		priorX = dx;
		priorY = dy;
	}
	return { std::sqrt( m.x / count ), std::sqrt( m.y / count ), std::sqrt( m.step / ( count - 1 ) ),
			 std::sqrt( m.light / ( ( count - 1 ) * crop * crop ) ), m.swing, m.detail / count };
}
struct History {
	const V4 planes;
	id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
	id<MTLCommandQueue> queue = [gpu newCommandQueue];
	id<MTLRenderPipelineState> pipeline;
	double gpuMs = 0.;
	unsigned submits = 0;

	History( const char* path, V4 projectionPlanes ) : planes( projectionPlanes ) {
		need( queue != nil, "No Metal command queue" );
		NSError* error = nil;
		auto lib = [gpu newLibraryWithURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:path]]
								   error:&error];
		need( lib != nil, "Missing compiled game library", error );
		auto d = [MTLRenderPipelineDescriptor new];
		d.vertexFunction = [lib newFunctionWithName:@"fullscreen"];
		d.fragmentFunction = [lib newFunctionWithName:@"temporal"];
		need( d.vertexFunction && d.fragmentFunction, "Missing game fullscreen or temporal shader" );
		d.colorAttachments[0].pixelFormat = rgba;
		pipeline = [gpu newRenderPipelineStateWithDescriptor:d error:&error];
		need( pipeline != nil, "Temporal pipeline", error );
	}
	Tex texture( MTLPixelFormat format = rgba ) {
		auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format
																   width:W height:H mipmapped:NO];
		d.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
		d.storageMode = format == MTLPixelFormatDepth32Float ? MTLStorageModePrivate : MTLStorageModeShared;
		Tex t = [gpu newTextureWithDescriptor:d];
		need( t != nil, "Temporal texture allocation" );
		return t;
	}
	Metrics sequence( float distance, const Profile& profile, float speed, bool withdraw = false ) {
		const auto region = MTLRegionMake2D( 0, 0, W, H );
		auto cmd = [queue commandBuffer];
		auto depth = texture( MTLPixelFormatDepth32Float );
		auto pass = [MTLRenderPassDescriptor renderPassDescriptor];
		pass.depthAttachment.texture = depth;
		pass.depthAttachment.loadAction = MTLLoadActionClear;
		pass.depthAttachment.clearDepth =
			( double( planes.x ) * planes.y / distance - planes.x ) / ( planes.y - planes.x );
		pass.depthAttachment.storeAction = MTLStoreActionStore;
		[[cmd renderCommandEncoderWithDescriptor:pass] endEncoding];
		std::vector<__fp16> data( W * H * 4 ), velocity( W * H * 2 );
		Tex zero = texture(), result[frames]{};
		[zero replaceRegion:region mipmapLevel:0 withBytes:data.data() bytesPerRow:W * 8];
		auto flow = texture( MTLPixelFormatRG16Float );
		auto still = texture( MTLPixelFormatRG16Float );
		[still replaceRegion:region mipmapLevel:0 withBytes:velocity.data() bytesPerRow:W * 4];
		// Glass::velocity cancels phase motion before storing RG16F.
		// A chart sliding right reads history to the left.
		for ( unsigned i = 0; i < W * H; ++i )
			velocity[i * 2] = -speed / W;
		[flow replaceRegion:region mipmapLevel:0 withBytes:velocity.data() bytesPerRow:W * 4];
		V2 previous{};
		for ( unsigned f = 0; f < frames; ++f ) {
			const V2 halton = profile.jitterPxForFrame( f );
			const V2 sample = profile.enabled ? V2{ -halton.x, halton.y } : V2{};
			// Projection moves geometry in the opposite direction to the sample.
			const V2 ndc = jitterPxToNdc( sample, W, H );
			const V2 j = ndc * V2{ .5f * W, -.5f * H };
			need( simd_equal( j, -sample ), "Incorrect phase projection" );
			const V2 delta = f ? previous - sample : V2{};
			previous = sample;
			View v{};
			v.now.eyes.w = 1600.f; // pixels, as a native crop, not a resized frame
			v.viewport = { float( W ), float( H ), f ? priorWeight : 0.f, .05f * v.now.eyes.w * 20.f };
			v.focus = { focus, 20.f, 1.f, 0.f };
			v.strandLod = { 1.f, 0.f, delta.x / W, delta.y / H };
			// The withdrawal leaves the actual projections, velocities and
			// phase deltas intact. Only the current sample location is absent.
			const TemporalGate gate{ planes, withdraw ? V4{} : V4{ sample.x, sample.y, 0, 0 }, {}, {}, {} };
			auto color = texture();
			for ( unsigned y = 0; y < H; ++y ) {
				const double vertical = pane( y + .5 - j.y );
				for ( unsigned x = 0; x < W; ++x ) {
					const unsigned i = ( y * W + x ) * 4;
					data[i] = data[i + 1] = data[i + 2] =
						.0625 + .75 * vertical * pane( x + .5 - f * speed - j.x );
				}
			}
			[color replaceRegion:region mipmapLevel:0 withBytes:data.data() bytesPerRow:W * 8];
			result[f] = texture();
			pass = [MTLRenderPassDescriptor renderPassDescriptor];
			pass.colorAttachments[0].texture = result[f];
			pass.colorAttachments[0].loadAction = MTLLoadActionDontCare;
			pass.colorAttachments[0].storeAction = MTLStoreActionStore;
			auto e = [cmd renderCommandEncoderWithDescriptor:pass];
			[e setRenderPipelineState:pipeline];
			[e setFragmentBytes:&v length:sizeof v atIndex:1];
			[e setFragmentBytes:&gate length:sizeof gate atIndex:18];
			Tex inputs[] = { color, zero, zero, f ? flow : still, depth, f ? result[f - 1] : zero, color };
			for ( unsigned k = 0; k < 7; ++k )
				[e setFragmentTexture:inputs[k] atIndex:k];
			[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
			[e endEncoding];
		}
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Temporal command buffer", cmd.error );
		need( cmd.GPUEndTime >= cmd.GPUStartTime && cmd.GPUStartTime > 0., "Missing GPU timestamps" );
		gpuMs += ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.;
		++submits;
		const auto m = measure( result, distance, planes.z, speed, !profile.enabled );
		std::printf( "%.0f %u %s %.3f %.7f %.7f %.7f %.7f %.7f %.7f\n", distance,
					 profile.haltonJitterSequenceLength, !profile.enabled ? "zero" : withdraw ? "absent" : "current",
					 speed, m.x, m.y, m.step, m.light, m.swing, m.detail );
		return m;
	}
	~History() {
		std::printf( "%u submissions, %u temporal draws, total GPU %.6f ms incl depth clears\n",
					 submits, submits * frames, gpuMs );
	}
};
void run( const char* path ) {
	using namespace engine::core;
	ConfigRegistry defaults;
	const Profile engineProfile = *requireConfigOrThrow( Profile::loadDefaultConfig( defaults ) );
	auto project = projectRegistry();
	const Profile gameProfile = *requireConfigOrThrow( Profile::loadDefaultConfig( *project ) );
	need( engineProfile.enabled && engineProfile.haltonJitterSequenceLength == 16 &&
			  gameProfile.enabled && gameProfile.haltonJitterSequenceLength == 8,
		  "Expected Frontier engine 16 and project 8 phases" );
	need( simd_equal( gameProfile.jitterPxForFrame( 0 ), gameProfile.jitterPxForFrame( 8 ) ) &&
			  !simd_equal( gameProfile.jitterPxForFrame( 8 ), engineProfile.jitterPxForFrame( 8 ) ),
		  "Frontier did not use the configured phase count" );
	auto invalid = projectRegistry();
	invalid->setEngineOverrideJson( module, R"({"halton_jitter_sequence_length":0})" );
	const auto rejected = Profile::loadDefaultConfig( *invalid );
	need( !rejected && rejected.error().code == ConfigErrorCode::RangeViolation,
		  "Expected a rejected zero-length phase sequence" );
	auto disabled = projectRegistry();
	disabled->setEngineOverrideJson( module, R"({"enabled":false})" );
	const Profile zero = *requireConfigOrThrow( Profile::loadDefaultConfig( *disabled ) );
	need( !zero.enabled && zero.haltonJitterSequenceLength == 8, "Session override did not preserve project length" );
	game::orra::lighting::SceneCamera camera( *project );
	camera.locate( { { 0.f, 0.f, 93.f }, { focus, 0.f, 93.f }, 35.f, 0.f, focus },
				   0, 1.f / 120.f, true, 1.f );
	const auto planes = camera.planes();
	std::printf( "Engine 16, project 8, disabled session, zero-length rejected. Signed depth unit %.4f cm.\n", planes.z );
	need( planes.x < focus && planes.y > 6000.f && planes.z > 0.f, "Camera cannot resolve both chart depths" );
	History history( path, planes );
	std::puts( "cm phases sample px/frame x_rms_px y_rms_px step_rms_px deltaY_rms peak_Y_swing fine_retained" );
	bool ok = true;
	for ( float depth : { focus, 6000.f } )
		for ( float speed : { 0.f, .375f, 1.f, 2.625f } ) {
			@autoreleasepool { history.sequence( depth, zero, speed ); }
			for ( const Profile* profile : { &gameProfile, &engineProfile } ) {
				@autoreleasepool {
					const auto current = history.sequence( depth, *profile, speed );
					const auto absent = history.sequence( depth, *profile, speed, true );
					// Require the paired correction on each plane at each speed.
					// Flattening the moving chart cannot pass the detail control.
					ok &= current.step < .5 * absent.step && current.light < absent.light &&
						  current.detail >= .75 * absent.detail && current.detail > 0.;
				}
			}
		}
	need( ok, "Projection phase remained in history or fine detail was lost" );
}
} // namespace

int main( int argc, char** argv ) {
	@autoreleasepool {
		try {
			need( argc <= 2, "Expected zero or one game library path" );
			run( argc == 2 ? argv[1] : "Saved/OrraMetal/Glass.metallib" );
			return 0;
		} catch ( const std::exception& error ) {
			std::fprintf( stderr, "%s\n", error.what() );
			return 1;
		}
	}
}
