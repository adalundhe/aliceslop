#pragma once
#include "Engine/Streaming/ResidentPrograms.hpp"
#include <cstdio>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>

namespace game::orra::runtime {
class MetalPipelines : public ::engine::streaming::ResidentPrograms {
public:
	enum class FibrePass { None, Accumulate, Shade, Order };
	MetalPipelines( id<MTLDevice> gpu, id<MTLLibrary> shaders,
					const ::engine::streaming::ShaderStreamerConfig& config, std::string name = "Glass" )
		: ResidentPrograms( gpu, shaders, config, std::move( name ) ) {}

	id<MTLRenderPipelineState> render( NSString* vs, NSString* ps, std::initializer_list<MTLPixelFormat> formats,
									   bool depth, FibrePass fibre = FibrePass::None, unsigned samples = 1,
									   const Constants& vertices = {}, const Constants& fragments = {} ) {
		::engine::streaming::RenderPsoDesc desc;
		desc.libraryName = library;
		desc.vertexFunction = vs.UTF8String;
		if ( ps )
			desc.fragmentFunction = ps.UTF8String;
		desc.vertexConstants = vertices;
		desc.fragmentConstants = fragments;
		desc.rasterSampleCount = samples;
		if ( depth )
			desc.depthPixelFormat = MTLPixelFormatDepth32Float;
		for ( auto format : formats ) {
			auto& attachment = desc.colorAttachments.emplace_back();
			attachment.pixelFormat = format;
			const size_t i = desc.colorAttachments.size();
			// The two additional angular moments use the volume targets only
			// before volume submission. Illumination clears both on every ray.
			if ( ( fibre == FibrePass::Shade && i != 1 && i != 4 && i != 5 ) ||
				 ( fibre == FibrePass::Accumulate && i > 5 ) || ( fibre == FibrePass::Order && i > 2 ) || !ps )
				attachment.writeMask = MTLColorWriteMaskNone;
			if ( fibre == FibrePass::Accumulate && i <= 5 ) {
				attachment.blendingEnabled = true;
				attachment.srcRgb = attachment.dstRgb = MTLBlendFactorOne;
				attachment.srcAlpha = attachment.dstAlpha = MTLBlendFactorOne;
			}
		}
		auto handle = stream.compileTier0Render( desc );
		const std::string label = desc.vertexFunction + " " + desc.fragmentFunction;
		require( handle, label );
		const auto result = stream.resolveRender( handle.value() );
		if ( result.state != State::Resident || !result.pipeline )
			throw std::runtime_error( "Nonresident render pipeline " + label );
		return result.pipeline;
	}

	void report() const {
		const auto stats = stream.telemetry();
		const auto counts = stream.memoryFootprint();
		std::fprintf( stderr,
					  "ShaderPipelineStreamer %u render %u compute, %llu reused, %llu archive hits, "
					  "%llu misses, dirty %d, %llu fallbacks, p99 cold compile %.1f us\n",
					  counts.renderPsoCount, counts.computePsoCount, (unsigned long long)stats.dedupHitCount,
					  (unsigned long long)stats.archiveHitCount, (unsigned long long)stats.archiveMissCount,
					  int( stream.isArchiveDirty() ), (unsigned long long)stats.fallbackServeCount,
					  stats.p99ColdMissUs );
	}
};
} // namespace game::orra::runtime
