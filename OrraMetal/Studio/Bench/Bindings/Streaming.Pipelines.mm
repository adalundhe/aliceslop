// Streaming: the pipelines a game asks for, told apart by what they are made of.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <vector>

using namespace engine::streaming;
using orra::bench::Gpu;
namespace fx = engine::fx;

namespace {

[[nodiscard]] Uuid uuid( uint32_t domain, uint32_t id ) {
	Uuid out{};
	std::memcpy( out.bytes.data(), &domain, 4 );
	std::memcpy( out.bytes.data() + 4, &id, 4 );
	const uint64_t tag = 0x4F5252415354524DULL ^ ( uint64_t( domain ) << 32 ) ^ uint64_t( id );
	std::memcpy( out.bytes.data() + 8, &tag, 8 );
	return out;
}

// Requests for the engine's own texture decode kernel, each specialised by a mode mask, as zones of a world make
// them: many times over for the same few variants. They are deferred, as a zone's are until it is prefetched, so
// that nothing is compiled: what is shown is what the streamer keeps of them.
struct Requests {
	uint32_t requestCount = 64, distinctModeMasks = 16, zoneCount = 4;
	// A library that was never registered, and a Tier-0 pipeline required of a binary archive that is empty.
	bool unknownLibrary = false, tier0FromEmptyArchive = false;
};

struct Kernels {
	id<MTLLibrary> library = nil;
};

struct Request {
	uint32_t modeMask = 0, pipelineIndex = 0;
	PsoState state{};
	std::array<uint8_t, 16> key{};
};

// The streamer's telemetry without its timings, and its ShaderMemoryFootprint.
struct Kept {
	uint64_t dedupHitCount = 0, asyncQueuedCount = 0, archiveHitCount = 0, archiveMissCount = 0;
	uint32_t totalPipelineCount = 0, computePsoCount = 0;
	size_t hotSlotBytes = 0, coldMetaBytes = 0, constantPoolBytes = 0, internedStringBytes = 0, totalMetaBytes = 0;
	double bytesPerComputePso = 0.;
	bool firstZoneReady = false;
	std::vector<Request> requests;
};

const orra::bench::Bound pipelines{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Streaming/ShaderPipelineStreamer.hpp", "Pipeline key deduplication, zone manifests and metadata footprint" )
		.input<Requests>()
		.limit( "requestCount", 1, 4096 )
		.limit( "distinctModeMasks", 1, 4096 )
		.limit( "zoneCount", 1, 64 )
		.make( []( Gpu& gpu ) { return Kernels{ gpu.library( "OrraMetal/Engine/Streaming/StreamingDecompress.metal" ) }; } )
		.answer( []( Gpu& gpu, const Kernels& kernels, const Requests& in ) -> fx::Result<Kept, StreamError> {
			using Answer = fx::Result<Kept, StreamError>;
			// Nothing is compiled here, so the device is not asked to compile on every core.
			ShaderStreamerConfig quiet;
			quiet.maximizeConcurrentCompilation = false;
			ShaderPipelineStreamer streamer;
			if ( const auto ready = streamer.initialize( gpu.device(), quiet ); !ready )
				return Answer::failure( ready.error() );
			if ( const auto registered = streamer.registerLibrary( "Decompress", kernels.library ); !registered )
				return Answer::failure( registered.error() );
			const auto variant = [&]( uint32_t modeMask ) {
				ComputePsoDesc desc;
				desc.libraryName = in.unknownLibrary ? "Missing" : "Decompress";
				desc.functionName = "orgtDecodeToLinearBuffer";
				desc.constants = { FunctionConstantSpec::makeUInt( 0, modeMask ) };
				return desc;
			};
			Kept out;
			std::vector<std::vector<PsoHandle>> zones( in.zoneCount );
			for ( uint32_t i = 0; i < in.requestCount; ++i ) {
				const ComputePsoDesc desc = variant( i % std::max( in.distinctModeMasks, 1u ) + 1 );
				const auto handle = streamer.requestAsyncCompute( desc, {}, 1.f, true );
				if ( !handle )
					return Answer::failure( handle.error() );
				zones[i % in.zoneCount].push_back( handle.value() );
				Request& row = out.requests.emplace_back();
				row.modeMask = i % std::max( in.distinctModeMasks, 1u ) + 1;
				row.pipelineIndex = handle.value().index;
				row.state = streamer.stateOf( handle.value() );
				const PsoKey key = ShaderPipelineStreamer::computeKey( desc );
				std::memcpy( row.key.data(), &key, sizeof( key ) );
			}
			for ( uint32_t zone = 0; zone < in.zoneCount; ++zone )
				if ( const auto listed = streamer.registerZoneManifest( uuid( 50, zone + 1 ), zones[zone] ); !listed )
					return Answer::failure( listed.error() );
			if ( in.tier0FromEmptyArchive )
				if ( const auto resident = streamer.compileTier0Compute( variant( 1 ), true ); !resident )
					return Answer::failure( resident.error() );
			const ShaderTelemetry told = streamer.telemetry();
			const ShaderMemoryFootprint size = streamer.memoryFootprint();
			out.dedupHitCount = told.dedupHitCount;
			out.asyncQueuedCount = told.asyncQueuedCount;
			out.archiveHitCount = told.archiveHitCount;
			out.archiveMissCount = told.archiveMissCount;
			out.totalPipelineCount = streamer.totalPipelineCount();
			out.computePsoCount = size.computePsoCount;
			out.hotSlotBytes = size.hotSlotBytes;
			out.coldMetaBytes = size.coldMetaBytes;
			out.constantPoolBytes = size.constantPoolBytes;
			out.internedStringBytes = size.internedStringBytes;
			out.totalMetaBytes = size.totalMetaBytes;
			out.bytesPerComputePso = size.bytesPerComputePso;
			out.firstZoneReady = streamer.isZoneReady( uuid( 50, 1 ) );
			return Answer::success( std::move( out ) );
		} )
		.sweep( "distinctModeMasks", 1, 64 );
} };

} // namespace
