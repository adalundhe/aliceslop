// Render: the frame as it is run. The ring that keeps the processor some frames ahead of the GPU, the plan of the
// engine's standard frame, and that frame drawn small by the engine's own stage kernels.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Render/EngineFrameRenderer.hpp"
#include "Engine/Render/FrameSyncRing.hpp"

using namespace engine::render;
namespace fx = engine::fx;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

// --- The ring of frames in flight ------------------------------------------------------------------------

// What one frame asks of the ring: so many uploads of one size, as draws do with their constants, and a readback.
struct Load {
	uint32_t uploadCount = 12, uploadBytes = 262144, readbackBytes = 4096;
};

// One frame, from when it was begun to when the GPU was done with it.
struct Framed {
	uint64_t frameTicket = 0, completedTicket = 0;
	uint32_t slotIndex = 0;
	// The newest readback that the GPU has finished.
	uint64_t readbackFrameTicket = 0, readbackUsedBytes = 0;
};

// The ring's own account, without the times it measured: those are the machine's and differ from run to run.
struct Account {
	uint64_t totalFramesBegun = 0, completedFrameTicket = 0;
	uint64_t totalUploadAllocations = 0, totalUploadBytes = 0, peakFrameUploadBytes = 0;
	uint64_t overflowCount = 0, overflowRetiredCount = 0, overflowRejectedCount = 0;
	uint32_t activeOverflowBuffers = 0, inFlightCount = 0;
	uint64_t totalReadbackBytes = 0, readbackHits = 0, readbackPendingMisses = 0;
};

// --- The plan of the standard frame ----------------------------------------------------------------------

// Both sides of the picture multiplied by this, as a dynamic resolution does.
struct Scale {
	float renderScale = 1.f;
};

// A target of the standard frame as the compiler placed it, by the name the engine's own record of them gives it.
// One that no live stage touches keeps the engine's marks for "never".
struct Target {
	std::string name;
	bool live = false, memoryless = false;
	uint32_t firstPass = 0, lastPass = 0;
	uint64_t heapOffsetBytes = 0, byteSize = 0;
};

// A stage that runs, in the order the stages run in.
struct Stage {
	EngineRenderStage stage{};
	uint32_t waitFenceCount = 0;
	bool signalsFence = false;
};

struct Planned {
	graph::CompileReport report;
	double aliasedSavingsRatio = 0.;
	std::vector<Target> targets;
	std::vector<Stage> order;
};

// --- The standard frame, drawn ---------------------------------------------------------------------------

struct Shot {
	float exposure = 1.f, uiAlpha = .25f;
	uint32_t frameSeed = 1;
};

// The renderer and the picture it draws into. It is made where it stays: a renderer is neither copied nor moved.
struct Running {
	EngineFrameRenderer renderer;
	id<MTLTexture> output = nil;
};

struct Drawn {
	uint64_t frameTicket = 0;
	uint32_t slotIndex = 0, livePassCount = 0, culledPassCount = 0, fenceCount = 0;
	uint64_t unaliasedTransientBytes = 0, transientHeapBytes = 0, backingHeapCapacityBytes = 0;
	uint64_t uploadBytesUsed = 0, readbackBytesUsed = 0;
	double elapsedSec = 0.;
	// What the GPU wrote back of the frame it drew: the middle of the picture, and its sum of the words of the prepass
	// beside the engine's own sum of them in plain C++, which is 0 for a frame that had no prepass.
	simd_float3 centerRgb{};
	uint32_t asyncChecksum = 0, expectedAsyncChecksum = 0;
};

const orra::bench::Bound frame{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Render/FrameSyncRing.hpp", "Frame slots, upload arenas and overflow under a burst" )
		.config<FrameSyncRingConfig>()
		.input<Load>()
		.limit( "uploadCount", 0, 64 )
		.limit( "uploadBytes", 0, 1048576 )
		.limit( "readbackBytes", 0, 1048576 )
		.make( []( Gpu& gpu, const FrameSyncRingConfig& config ) {
			auto made = std::make_unique<FrameSyncRing>();
			if ( const auto ready = made->init( gpu.device(), config ); !ready )
				throw std::runtime_error( std::string( frameSyncErrorName( ready.error() ) ) );
			return made;
		} )
		.step( []( FrameSyncRing& ring, const Load& in ) {
			using Answer = fx::Result<Framed, FrameSyncError>;
			@autoreleasepool {
				const auto begun = ring.beginFrame();
				if ( !begun )
					return Answer::failure( begun.error() );
				for ( uint32_t i = 0; i < in.uploadCount; ++i )
					(void)ring.allocateUpload( in.uploadBytes );
				(void)ring.allocateReadback( in.readbackBytes );
				id<MTLCommandBuffer> commands = ring.newGraphicsCommandBuffer();
				const auto ended = ring.endFrame( commands );
				if ( !ended ) {
					ring.abortFrame();
					return Answer::failure( ended.error() );
				}
				[commands commit];
				// Until the GPU has reached this frame, so that the same frames give the same account on any machine.
				const auto reached = ring.waitForTicket( ended.value() );
				if ( !reached )
					return Answer::failure( reached.error() );
				const CompletedReadback read = ring.tryReadLatestCompletedReadback();
				return Answer::success(
					Framed{ begun.value().frameTicket, begun.value().completedTicket, begun.value().slotIndex, read.frameTicket, read.usedBytes } );
			}
		} )
		.answer( []( const FrameSyncRing& ring ) {
			const FrameSyncStats stats = ring.stats();
			return Account{ stats.totalFramesBegun,		  stats.completedFrameTicket, stats.totalUploadAllocations, stats.totalUploadBytes,
							stats.peakFrameUploadBytes,	  stats.overflowCount,		  stats.overflowRetiredCount,	stats.overflowRejectedCount,
							stats.activeOverflowBuffers,  stats.inFlightCount,		  stats.totalReadbackBytes,		stats.readbackHits,
							stats.readbackPendingMisses };
		} )
		.over( "uploadCount", { { 0., 12. }, { .5, 26. }, { 1., 12. } } )
		.during( 1.5, 60. );

	const char* const renderer = "OrraMetal/Engine/Render/EngineFrameRenderer.hpp";

	bind.at( renderer, "Standard frame plan with stage culling and heap aliasing" )
		.also( "OrraMetal/Engine/Render/Graph/RenderGraph.hpp" )
		.config<EngineFrameRendererConfig>()
		.input<Scale>()
		.limit( "renderScale", .01, 8. )
		.answer( []( const EngineFrameRendererConfig& config, const Scale& in ) {
			using Answer = fx::Result<Planned, EngineFrameRendererError>;
			EngineFrameRendererConfig scaled = config;
			scaled.renderWidth = uint32_t( std::lround( double( config.renderWidth ) * in.renderScale ) );
			scaled.renderHeight = uint32_t( std::lround( double( config.renderHeight ) * in.renderScale ) );
			const auto plan = planEngineFrame( scaled );
			if ( !plan )
				return Answer::failure( plan.error() );
			Planned out{ plan.value().compileReport, plan.value().aliasedSavingsRatio, {}, {} };

			// The plan counts and does not list. Its graph is made once more by the calls it is made with, as the engine's
			// own test does for its probe, and these also say which stage each pass is.
			graph::RenderGraphConfig rules;
			rules.enableHeapAliasing = scaled.enableTransientHeapAliasing;
			graph::RenderGraph listed( rules );
			EngineFrameTargets targets = engine::render::detail::declareStandardTargets( listed, scaled );
			targets.hOutput = listed.createTexture(
				"OutputExport", graph::TextureDesc::tex2D( scaled.renderWidth, scaled.renderHeight, graph::TextureFormat::RGBA8Unorm,
														   graph::kTexUsageShaderWrite ) );
			listed.exportTexture( targets.hOutput );
			std::vector<EngineRenderStage> stages;
			engine::render::detail::registerStandardPasses( listed, scaled, targets, [&]( EngineRenderStage stage ) {
				stages.push_back( stage );
				return []( id<MTLCommandBuffer>, const graph::PassResources& ) {};
			} );
			const auto compiled = listed.compile();
			if ( !compiled || compiled.value().aliasedHeapBytes != out.report.aliasedHeapBytes ||
				 compiled.value().executedPassCount != out.report.executedPassCount || compiled.value().fenceCount != out.report.fenceCount )
				throw std::logic_error( "The plan is no longer made the way this binding lists it" );

			// The engine's record of the targets names them: each of its members is the handle of one.
			std::vector<std::string> names( listed.allocations().size() );
			for ( const orra::describe::Field& field : orra::describe::typeOf<EngineFrameTargets>()->fields ) {
				uint32_t id = UINT32_MAX;
				if ( field.size == sizeof( id ) )
					std::memcpy( &id, reinterpret_cast<const std::byte*>( &targets ) + field.offset, sizeof( id ) );
				if ( id < names.size() )
					names[id] = field.name.substr( 0, field.name.find( '.' ) );
			}
			for ( const graph::TransientAllocationInfo& info : listed.allocations() )
				out.targets.push_back( { names[info.textureId], info.isLive, info.isMemoryless, info.firstPass, info.lastPass, info.heapOffset,
										 info.byteSize } );
			for ( const graph::PassSyncInfo& sync : listed.syncPlans() )
				out.order.push_back( { stages.at( sync.passId ), sync.waitFenceCount, sync.signalFenceIndex != UINT32_MAX } );
			return Answer::success( std::move( out ) );
		} )
		.sweep( "renderScale", .25, 4. );

	bind.at( renderer, "Standard frame drawn by the built-in stage kernels", "Frame" )
		.config<EngineFrameRendererConfig>()
		.input<Shot>()
		.limit( "exposure", 0., 16. )
		.limit( "uiAlpha", 0., 1. )
		.make( []( Gpu& gpu, const EngineFrameRendererConfig& config ) {
			// A small picture of its own, of the shape the config has, with everything else as the config has it. No file of
			// shaders made beforehand is opened: the kernels are made from the engine's own source.
			EngineFrameRendererConfig small = config;
			small.renderWidth = orra::bench::largestPicture;
			small.renderHeight = std::clamp( uint32_t( std::lround( double( small.renderWidth ) * config.renderHeight / config.renderWidth ) ),
											 kEngineFrameMinDimension, orra::bench::largestPicture );
			small.aotMetallibPath.clear();
			small.binaryArchivePath.clear();
			// Frames a sixtieth of a second apart by the pacer's own count, each finished before the next is begun.
			FramePacerConfig pacer;
			pacer.mode = FramePacerMode::DeterministicCapture;
			pacer.captureFps = 60.;
			auto made = std::make_unique<Running>();
			orra::bench::busy( "compiling OrraMetal/Engine/Render/EngineFrameRenderer.metal" );
			if ( const auto ready = made->renderer.init( gpu.device(), small, FrameSyncRingConfig{}, pacer ); !ready )
				throw std::runtime_error( std::string( engineFrameRendererErrorName( ready.error() ) ) );
			MTLTextureDescriptor* plain = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
																							 width:small.renderWidth
																							height:small.renderHeight
																						 mipmapped:NO];
			plain.storageMode = MTLStorageModePrivate;
			plain.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			made->output = [gpu.device() newTextureWithDescriptor:plain];
			if ( made->output == nil )
				throw std::runtime_error( "There is no room on the GPU for the picture" );
			return made;
		} )
		.step( []( Running& running, const Shot& in ) {
			using Answer = fx::Result<Drawn, EngineFrameRendererError>;
			@autoreleasepool {
				EngineFrameInput input;
				input.camera.exposure = in.exposure;
				input.camera.uiAlpha = in.uiAlpha;
				input.frameSeed = in.frameSeed;
				const auto rendered = running.renderer.renderFrame( running.output, input );
				if ( !rendered )
					return Answer::failure( rendered.error() );
				const EngineFrameStats& stats = rendered.value();
				Drawn out{ stats.frameTicket,
						   stats.slotIndex,
						   stats.livePassCount,
						   stats.culledPassCount,
						   stats.fenceCount,
						   stats.unaliasedTransientBytes,
						   stats.transientHeapBytes,
						   stats.backingHeapCapacityBytes,
						   stats.uploadBytesUsed,
						   stats.readbackBytesUsed,
						   stats.elapsedSec,
						   {},
						   0u,
						   stats.asyncComputeTicket != 0u ? engineAsyncPrepassChecksum( in.frameSeed, kEngineFrameAsyncWordCount ) : 0u };
				const CompletedReadback read = running.renderer.syncRing().tryReadCompletedReadbackForTicket( stats.frameTicket );
				if ( read.valid() ) {
					EngineFrameGpuSummary summary;
					std::memcpy( &summary, static_cast<const uint8_t*>( read.cpuPtr ) + stats.summaryReadbackOffset, sizeof( summary ) );
					out.centerRgb = simd_make_float3( summary.centerR, summary.centerG, summary.centerB );
					out.asyncChecksum = summary.asyncChecksum;
				}
				return Answer::success( out );
			}
		} )
		.answer( "output", []( Gpu& gpu, const Running& running ) {
			// Its grading stage has made it ready for a screen.
			Picture shown = gpu.picture( running.output );
			shown.ready = true;
			return shown;
		} )
		.over( "exposure", { { 0., .25 }, { .2, 4. } } )
		.during( .2, 60. );
} };

} // namespace
