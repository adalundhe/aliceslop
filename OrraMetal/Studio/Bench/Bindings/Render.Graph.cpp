// Render: a frame as a graph of passes, and what its compiler decides: which of them run, how long each target
// lives, and which targets share memory.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Render/Graph/RenderGraph.hpp"

using namespace engine::render::graph;
namespace fx = engine::fx;

namespace {

enum class Fault { None, Cycle, ReadBeforeWrite };

// The frame of the engine's own test: stages one after another, each made from the one before it, a target that
// one pass draws into and nobody samples, and a pass whose work nobody uses.
struct Frame {
	uint32_t widthPx = 1920, heightPx = 1080;
	TextureFormat format = TextureFormat::RGBA16Float;
	uint32_t stageCount = 5;
	// How many of the stages before it a stage reads. With more of them, more are alive at once.
	uint32_t readsBack = 1;
	// Each stage half as wide and as high as the one before it, as down a bloom chain.
	bool halvedEachStage = false;
	uint32_t deadPassCount = 1, singlePassTargets = 1;
	Fault fault = Fault::None;
};

// A target as the compiler placed it. One that no live pass touches keeps the engine's marks for "never".
struct Target {
	std::string name;
	bool live = false, memoryless = false, exported = false;
	uint32_t firstPass = 0, lastPass = 0;
	uint64_t heapOffsetBytes = 0, byteSize = 0;
};

// A pass that runs, in the order the passes run in.
struct Step {
	std::string pass;
	uint32_t waitFenceCount = 0;
	bool signalsFence = false;
};

struct Compiled {
	CompileReport report;
	std::vector<Target> targets;
	std::vector<Step> order;
};

const orra::bench::Bound renderGraph{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Render/Graph/RenderGraph.hpp", "Dead-pass culling, target lifetimes and heap aliasing" )
		.config<RenderGraphConfig>()
		.input<Frame>()
		.limit( "widthPx", 0, 7680 )
		.limit( "heightPx", 0, 4320 )
		.limit( "stageCount", 0, 24 )
		.limit( "readsBack", 0, 8 )
		.limit( "deadPassCount", 0, 8 )
		.limit( "singlePassTargets", 0, 8 )
		.answer( []( const RenderGraphConfig& config, const Frame& in ) {
			using Answer = fx::Result<Compiled, RenderGraphError>;
			RenderGraph graph( config );
			std::vector<std::string> textures, passes;
			const auto texture = [&]( std::string name, const TextureDesc& desc ) {
				textures.push_back( std::move( name ) );
				return graph.createTexture( textures.back(), desc );
			};
			const auto pass = [&]( std::string name, const auto& setup ) {
				passes.push_back( std::move( name ) );
				(void)graph.addPass( passes.back(), setup, [] {} );
			};
			const auto numbered = []( const char* name, uint32_t index ) { return name + std::to_string( index + 1 ); };
			static constexpr uint32_t sampled = kTexUsageShaderRead | kTexUsageShaderWrite;

			std::vector<TextureHandle> stages, scratch;
			for ( uint32_t i = 0; i < in.stageCount; ++i ) {
				// No smaller than one texel, as the engine's own frame keeps its halves and quarters.
				const uint32_t halvings = in.halvedEachStage ? std::min( i, 16u ) : 0u;
				const uint32_t wide = halvings ? std::max( 1u, in.widthPx >> halvings ) : in.widthPx;
				const uint32_t high = halvings ? std::max( 1u, in.heightPx >> halvings ) : in.heightPx;
				stages.push_back( texture( numbered( "Stage", i ), TextureDesc::tex2D( wide, high, in.format, sampled ) ) );
			}
			for ( uint32_t i = 0; i < in.singlePassTargets; ++i )
				scratch.push_back( texture( numbered( "Scratch", i ), TextureDesc::renderTargetMemoryless( in.widthPx, in.heightPx, in.format ) ) );
			const TextureHandle backbuffer = texture( "Backbuffer", TextureDesc::tex2D( in.widthPx, in.heightPx, TextureFormat::BGRA8Unorm, sampled ) );
			graph.exportTexture( backbuffer );

			for ( uint32_t i = 0; i < in.stageCount; ++i )
				pass( numbered( "Stage", i ), [&]( PassBuilder& builder ) {
					for ( uint32_t back = 1; back <= in.readsBack && back <= i; ++back )
						builder.read( stages[i - back] );
					builder.write( stages[i] );
					// The targets of one pass are shared out among the stages.
					for ( uint32_t each = 0; each < scratch.size(); ++each )
						if ( each % in.stageCount == i )
							builder.write( scratch[each] );
				} );
			for ( uint32_t i = 0; i < in.deadPassCount; ++i ) {
				const TextureHandle unused = texture( numbered( "Unused", i ), TextureDesc::tex2D( in.widthPx, in.heightPx, in.format, sampled ) );
				pass( numbered( "Unused", i ), [&]( PassBuilder& builder ) {
					// It looks at the first stage, which matters only when dead passes are not culled.
					if ( !stages.empty() )
						builder.read( stages.front() );
					builder.write( unused );
				} );
			}
			pass( "Present", [&]( PassBuilder& builder ) {
				if ( !stages.empty() )
					builder.read( stages.back() );
				builder.write( backbuffer );
			} );
			if ( in.fault == Fault::Cycle ) {
				// Two passes that each need what the other makes, as in the engine's own test.
				const TextureDesc desc = TextureDesc::tex2D( in.widthPx, in.heightPx, in.format, sampled );
				const TextureHandle a = texture( "CycleA", desc ), b = texture( "CycleB", desc );
				pass( "Cycle1", [&]( PassBuilder& builder ) { builder.read( b ).write( a ); } );
				pass( "Cycle2", [&]( PassBuilder& builder ) { builder.read( a ).write( b ); } );
				graph.exportTexture( a );
			} else if ( in.fault == Fault::ReadBeforeWrite ) {
				const TextureDesc desc = TextureDesc::tex2D( in.widthPx, in.heightPx, in.format, sampled );
				const TextureHandle unwritten = texture( "Unwritten", desc ), made = texture( "Made", desc );
				pass( "BadReader", [&]( PassBuilder& builder ) { builder.read( unwritten ).write( made ); } );
				graph.exportTexture( made );
			}

			const auto compiled = graph.compile();
			if ( !compiled )
				return Answer::failure( compiled.error() );
			Compiled out{ compiled.value(), {}, {} };
			for ( const TransientAllocationInfo& info : graph.allocations() )
				out.targets.push_back( { textures[info.textureId], info.isLive, info.isMemoryless, info.isExported, info.firstPass, info.lastPass,
										 info.heapOffset, info.byteSize } );
			for ( const PassSyncInfo& sync : graph.syncPlans() )
				out.order.push_back( { passes[sync.passId], sync.waitFenceCount, sync.signalFenceIndex != UINT32_MAX } );
			return Answer::success( std::move( out ) );
		} )
		.sweep( "stageCount", 1, 16 );
} };

} // namespace
