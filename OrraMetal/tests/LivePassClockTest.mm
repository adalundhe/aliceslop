// The live pass clock on a real device: every frame keeps its own counters until Metal calls back, stages that
// ran are timed and stages that did not are never read as zero, and a frame that finds no flight goes untimed.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Telemetry/Frontier/LivePassClock.hpp"
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <thread>

namespace {
using namespace engine::telemetry;
using namespace engine::telemetry::frontier;
enum Stage : unsigned { Fill = 0, DrawVertex = 1, DrawFragment = 2, Idle = 3 };
using Clock = LivePassClock<4>;
constexpr std::array<PassStage, 4> stages{ { { "Fill.Compute", PassStageKind::Compute },
											 { "Draw.Vertex", PassStageKind::Vertex },
											 { "Draw.Fragment", PassStageKind::Fragment },
											 { "Idle.Compute", PassStageKind::Compute } } };

void need( bool ok, const char* what, NSError* error = nil ) {
	if ( !ok ) {
		if ( error )
			std::fprintf( stderr, "%s\n", error.localizedDescription.UTF8String );
		throw std::runtime_error( what );
	}
}

constexpr char source[] = R"(
#include <metal_stdlib>
using namespace metal;
kernel void fill( texture2d<float, access::write> out [[texture( 0 )]], uint2 at [[thread_position_in_grid]] ) {
	float v = 0;
	for ( uint i = 0; i < 64; ++i ) v += sin( float( at.x * 7 + at.y * 13 + i ) * .001f );
	out.write( float4( v, v, v, 1 ), at );
}
struct Corner { float4 position [[position]]; };
vertex Corner corner( uint id [[vertex_id]] ) {
	return { float4( float( ( id << 1 ) & 2 ) * 2 - 1, float( id & 2 ) * 2 - 1, 0, 1 ) };
}
fragment float4 shade( Corner in ) {
	float v = 0;
	for ( uint i = 0; i < 96; ++i ) v += cos( ( in.position.x + in.position.y ) * .01f + float( i ) );
	return float4( v * .01f, 0, 0, 1 );
}
)";

void rejectsBadStages( id<MTLDevice> device ) {
	Clock clock;
	need( !clock.available() && !clock.report().available && clock.report().unavailable[0] != 0,
		  "An unset clock claimed to work" );
	auto unpaired = stages;
	unpaired[2].kind = PassStageKind::Compute;
	need( !clock.setup( device, unpaired, 2, 8 ) && clock.report().unavailable[0] != 0,
		  "A vertex stage without its fragment stage was accepted" );
	auto repeated = stages;
	repeated[3].name = "Fill.Compute";
	need( !clock.setup( device, repeated, 2, 8 ), "Two stages with one name were accepted" );
	need( !clock.setup( device, stages, 0, 8 ) && !clock.setup( device, stages, 2, 0 ) &&
			  !clock.setup( nil, stages, 2, 8 ),
		  "An empty clock was accepted" );
	// Unset, it still answers every call and times nothing.
	need( clock.begin() == 0 && clock.compute( 0, Fill ) != nil, "An unset clock did not answer" );
}
} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> device = MTLCreateSystemDefaultDevice();
			need( device != nil, "No Metal device" );
			rejectsBadStages( device );

			NSError* error = nil;
			id<MTLLibrary> library = [device newLibraryWithSource:@( source ) options:nil error:&error];
			need( library != nil, "The test shaders did not compile", error );
			id<MTLComputePipelineState> fill =
				[device newComputePipelineStateWithFunction:[library newFunctionWithName:@"fill"] error:&error];
			need( fill != nil, "No compute pipeline", error );
			MTLRenderPipelineDescriptor* drawn = [MTLRenderPipelineDescriptor new];
			drawn.vertexFunction = [library newFunctionWithName:@"corner"];
			drawn.fragmentFunction = [library newFunctionWithName:@"shade"];
			drawn.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
			id<MTLRenderPipelineState> draw = [device newRenderPipelineStateWithDescriptor:drawn error:&error];
			need( draw != nil, "No render pipeline", error );
			MTLTextureDescriptor* picture =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
																   width:2048
																  height:2048
															   mipmapped:NO];
			picture.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderWrite;
			picture.storageMode = MTLStorageModePrivate;
			id<MTLTexture> target = [device newTextureWithDescriptor:picture];
			id<MTLCommandQueue> queue = [device newCommandQueue];
			need( target != nil && queue != nil, "No target or queue" );

			auto sink = std::make_shared<Profiler>( ProfilerConfig{} );
			Clock clock;
			constexpr unsigned flights = 3, frames = 48;
			need( clock.setup( device, stages, flights, 32, sink ), clock.report().unavailable );
			need( clock.available() && clock.report().available && clock.report().unavailable[0] == 0,
				  "A set clock said it could not time" );

			// Every flight out: the next frame is passed over, and counted.
			std::array<uint64_t, flights> held{};
			for ( uint64_t& flight : held )
				need( ( flight = clock.begin() ) != 0, "A free flight was refused" );
			need( clock.begin() == 0 && clock.report().passedOver == 1,
				  "A frame with no flight was not passed over" );
			for ( uint64_t flight : held )
				clock.commit( flight, nil );

			// A spent ticket names a taking that is over. It must not bind a stage, and committing it must not
			// give back the flight that now belongs to another frame. Nor may a ticket that was never given.
			{
				const uint64_t spent = clock.begin();
				need( spent != 0, "A free flight was refused" );
				clock.commit( spent, nil );
				for ( uint64_t& flight : held )
					need( ( flight = clock.begin() ) != 0, "A free flight was refused" );
				clock.commit( spent, nil );
				clock.commit( spent ^ ( uint64_t( 1 ) << 40 ), nil );
				clock.commit( 0xffffu, nil );
				clock.commit( ~uint64_t( 0 ), nil );
				const uint64_t before = clock.report().passedOver;
				need( clock.begin() == 0 && clock.report().passedOver == before + 1,
					  "A spent or invented ticket gave back a flight that was out" );
				MTLRenderPassDescriptor* late = [MTLRenderPassDescriptor renderPassDescriptor];
				clock.render( spent, DrawVertex, late );
				need( late.sampleBufferAttachments[0].sampleBuffer == nil &&
						  clock.compute( spent, Fill ).sampleBufferAttachments[0].sampleBuffer == nil,
					  "A spent ticket bound a stage" );
				clock.render( held[0], DrawVertex, late );
				need( late.sampleBufferAttachments[0].sampleBuffer != nil,
					  "A live ticket did not bind its stage" );
				for ( uint64_t flight : held )
					clock.commit( flight, nil );
				// What that frame bound went back with it: the next frame to take the flight starts clean.
				for ( uint64_t& flight : held )
					need( ( flight = clock.begin() ) != 0, "A flight did not come back" );
				for ( uint64_t flight : held ) {
					MTLRenderPassDescriptor* fresh = [MTLRenderPassDescriptor renderPassDescriptor];
					clock.render( flight, DrawVertex, fresh );
					need( fresh.sampleBufferAttachments[0].sampleBuffer != nil,
						  "A stage bound by an earlier frame was still marked" );
					clock.commit( flight, nil );
				}
			}

			// Many threads asking at once: a flight is never given to two of them.
			{
				std::array<std::atomic<int>, flights> holders{};
				std::atomic<bool> doubled{ false };
				std::atomic<uint64_t> taken{ 0 }, missed{ 0 };
				const uint64_t before = clock.report().passedOver;
				std::array<std::thread, 8> askers;
				for ( auto& asker : askers )
					asker = std::thread( [&] {
						for ( unsigned turn = 0; turn < 20000; ++turn ) {
							const uint64_t flight = clock.begin();
							if ( flight == 0 ) {
								missed.fetch_add( 1 );
								continue;
							}
							if ( holders[size_t( flight & 0xffffu ) - 1u].fetch_add( 1 ) != 0 )
								doubled.store( true );
							taken.fetch_add( 1 );
							holders[size_t( flight & 0xffffu ) - 1u].fetch_sub( 1 );
							clock.commit( flight, nil );
							// The ticket is spent. Committing it again, as often as one likes, must free
							// nobody's flight.
							clock.commit( flight, nil );
							clock.commit( flight, nil );
						}
					} );
				for ( auto& asker : askers )
					asker.join();
				need( !doubled.load() && taken.load() > 0, "A flight was given to two frames at once" );
				need( taken.load() + missed.load() == 8u * 20000u &&
						  clock.report().passedOver == before + missed.load(),
					  "Frames asked at once were miscounted" );
				for ( uint64_t& flight : held )
					need( ( flight = clock.begin() ) != 0, "A flight did not come back after contention" );
				for ( uint64_t flight : held )
					clock.commit( flight, nil );
			}
			const uint64_t passedBefore = clock.report().passedOver;

			unsigned flown = 0;
			id<MTLCommandBuffer> last = nil;
			for ( unsigned frame = 0; frame < frames; ++frame ) {
				const uint64_t flight = clock.begin();
				if ( flight != 0 )
					++flown;
				id<MTLCommandBuffer> commands = [queue commandBuffer];
				id<MTLComputeCommandEncoder> compute =
					[commands computeCommandEncoderWithDescriptor:clock.compute( flight, Fill )];
				[compute setComputePipelineState:fill];
				[compute setTexture:target atIndex:0];
				[compute dispatchThreadgroups:MTLSizeMake( 128, 128, 1 )
						threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
				[compute endEncoding];
				MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
				pass.colorAttachments[0].texture = target;
				pass.colorAttachments[0].loadAction = MTLLoadActionDontCare;
				pass.colorAttachments[0].storeAction = MTLStoreActionStore;
				clock.render( flight, DrawVertex, pass );
				// A stage is one pass in a frame, and a stage of the wrong kind is never bound.
				MTLRenderPassDescriptor* second = [MTLRenderPassDescriptor renderPassDescriptor];
				clock.render( flight, DrawVertex, second );
				clock.render( flight, Fill, second );
				need( second.sampleBufferAttachments[0].sampleBuffer == nil,
					  "A second or mismatched pass was given counters" );
				need( ( pass.sampleBufferAttachments[0].sampleBuffer != nil ) == ( flight != 0 ),
					  "A flown frame's pass had no counters" );
				id<MTLRenderCommandEncoder> render = [commands renderCommandEncoderWithDescriptor:pass];
				[render setRenderPipelineState:draw];
				[render drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
				[render endEncoding];
				clock.commit( flight, commands );
				[commands commit];
				last = commands;
				// Let most frames overlap on the GPU, as they do in play.
				if ( frame % 6 == 5 )
					[commands waitUntilCompleted];
			}
			[last waitUntilCompleted];
			LivePassReport<4> report;
			const auto patience = std::chrono::steady_clock::now() + std::chrono::seconds( 5 );
			do {
				std::this_thread::sleep_for( std::chrono::milliseconds( 5 ) );
				report = clock.report();
			} while ( report.timed + report.refused < flown && std::chrono::steady_clock::now() < patience );

			std::printf( "LivePassClock frames %u flown %u timed %llu refused %llu passed over %llu, "
						 "submission %.3f / %.3f ms\n",
						 frames, flown, (unsigned long long)report.timed, (unsigned long long)report.refused,
						 (unsigned long long)report.passedOver, report.submissionMedianMs,
						 report.submissionP95Ms );
			for ( const auto& stage : report.stages )
				std::printf( "  %-14s %2u frames  median %.4f ms  p95 %.4f ms  max %.4f ms\n", stage.name,
							 stage.frames, stage.medianMs, stage.p95Ms, stage.maxMs );

			need( report.timed + report.refused == flown, "A flight never came back" );
			need( report.passedOver == passedBefore + ( frames - flown ),
				  "Frames without a flight were miscounted" );
			need( report.refused == 0 && report.timed >= frames / 2, "Too few frames were timed" );
			for ( unsigned stage : { unsigned( Fill ), unsigned( DrawVertex ), unsigned( DrawFragment ) } ) {
				const auto& time = report.stages[stage];
				need( time.frames > 0 && time.frames <= 32,
					  "A stage that ran has no history, or more than it may keep" );
				need( time.medianMs > 0 && time.medianMs <= time.p95Ms && time.p95Ms <= time.maxMs &&
						  time.maxMs < 1000,
					  "A stage's times are out of order or absurd" );
			}
			// The fragment stage shades four million pixels; it cannot be quicker than a microsecond.
			need( report.stages[DrawFragment].medianMs > 0.001, "The fragment stage took no time" );
			// A stage no frame reached has no history and is not reported as zero cost.
			need( report.stages[Idle].frames == 0, "A stage that never ran was timed" );
			need( report.submissionMedianMs > 0 &&
					  report.stages[DrawFragment].medianMs <= report.submissionP95Ms * 1.5 + 1,
				  "A stage outlasted its own command buffer" );
			std::printf( "LivePassClockTest passed\n" );
			return 0;
		} catch ( const std::exception& failure ) {
			std::fprintf( stderr, "LivePassClockTest failed: %s\n", failure.what() );
			return 1;
		}
	}
}
