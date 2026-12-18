#import <Foundation/Foundation.h>
#include "Game/Runtime/MetalPipelines.hpp"
#include "Game/Runtime/GlassArchive.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include <cstdio>

namespace {
using game::orra::runtime::MetalPipelines;
using game::orra::runtime::projectRegistry;
using Config = engine::streaming::ShaderStreamerConfig;
using Constant = MetalPipelines::Constant;
constexpr auto module = "Streaming/ShaderPipelineStreamer";

void check( bool ok, const char* message ) {
	if ( !ok )
		throw std::runtime_error( message );
}

template <class Test> void rejects( Test test ) {
	try {
		test();
	} catch ( const std::runtime_error& ) {
		return;
	}
	throw std::runtime_error( "A missing shader input was accepted" );
}

void exercise( id<MTLDevice> gpu, id<MTLLibrary> glass, const Config& config ) {
	MetalPipelines pipelines( gpu, glass, config );
	const auto depth = pipelines.render( @"staticDepth", nil, {}, true );
	check( depth && depth.device == gpu, "Depth-only pipeline" );
	check( pipelines.render( @"staticDepth", nil, {}, true ) == depth, "Depth cache miss" );
	check( pipelines.render( @"shadeDepth", nil, {}, true, MetalPipelines::FibrePass::None, 1,
							 { Constant::makeInt( 2, -1 ) } ) != nil, "Specialised depth" );
	constexpr auto f = MTLPixelFormatRGBA16Float;
	check( pipelines.render( @"fullscreen", @"orderVolumes", { f, f, f, f, f, f }, true,
							 MetalPipelines::FibrePass::Order ) != nil, "Volume attachments" );
	const auto compute = pipelines.compute( @"shortArea" );
	check( compute && compute.device == gpu, "Short-area pipeline" );
	check( pipelines.compute( @"shortArea" ) == compute, "Compute cache miss" );
	rejects( [&] { pipelines.compute( @"absentKernel" ); } );
	rejects( [&] { pipelines.render( @"fullscreen", @"absentFragment", { f }, false ); } );
	const auto stats = pipelines.stream.telemetry();
	check( pipelines.stream.totalPipelineCount() == 4 && stats.dedupHitCount == 2 &&
			   stats.fallbackServeCount == 0, "Expected four resident PSOs and two reused requests" );
	check( !pipelines.stream.isArchiveDirty() || config.autoPopulateArchive, "Archive override ignored" );
	check( !config.autoPopulateArchive || !stats.archiveMissCount || pipelines.stream.isArchiveDirty(),
		   "Cold pipeline never reached the writable archive" );
	// The optics modules borrow the same required-program cache.
	::engine::streaming::ResidentPrograms& shared = pipelines;
	std::string error;
	check( shared.device() == gpu && shared.request( @"shortArea", &error ) == compute && error.empty(),
		   "Borrowed programs must resolve the same resident state on the same device" );
	check( shared.request( @"absentCameraPass", &error ) == nil &&
			   error.find( "absentCameraPass" ) != std::string::npos,
		   "A missing optics stage must identify its program and must not return a fallback" );
	const auto after = pipelines.stream.telemetry();
	check( pipelines.stream.totalPipelineCount() == 4 && after.dedupHitCount == 3 &&
			   after.fallbackServeCount == 0,
		   "Borrowing or rejecting a program changed residency" );
	check( pipelines.render( @"browFibre", @"silk", { f, f, f, f, f, f }, true,
							 MetalPipelines::FibrePass::Accumulate ) != nil,
		   "Fibre accumulation" );
	check( pipelines.render( @"fullscreen", @"illuminate", { f, f, f, f, f, f }, true,
							 MetalPipelines::FibrePass::Shade ) != nil,
		   "Fibre shading" );
	check( pipelines.stream.totalPipelineCount() == 6 && pipelines.stream.telemetry().fallbackServeCount == 0,
		   "Fibre render programs were not resident in the borrowed cache" );
	pipelines.report();
}
void persistence( id<MTLDevice> gpu, id<MTLLibrary> glass, Config config ) {
	using game::orra::runtime::GlassArchive;
	auto path = std::filesystem::temp_directory_path() / NSUUID.UUID.UUIDString.UTF8String;
	const GlassArchive archive( gpu, std::string( 64, 'a' ), 4, 0, false, path );
	config.autoPopulateArchive = true;
	MetalPipelines cold( gpu, glass, config );
	check( !archive.open( cold.stream ), "Unexpected prior archive" );
	const auto request = []( MetalPipelines& set ) {
		check( set.render( @"staticDepth", nil, {}, true ) && set.compute( @"shortArea" ), "Resident pair" );
	};
	request( cold );
	check( archive.publish( cold.stream ) && !cold.stream.isArchiveDirty(), "Publish cold archive" );
	MetalPipelines warm( gpu, glass, config );
	check( !GlassArchive( gpu, std::string( 64, 'b' ), 4, 0, false, path ).open( warm.stream ),
		   "Wrong Glass revision" );
	check( archive.open( warm.stream ), "Could not open archive" );
	request( warm );
	check( warm.stream.telemetry().archiveHitCount == 2 && !archive.publish( warm.stream ), "Warm PSOs" );
	// A 4x sky followed by the 1x version in one loaded archive
	// previously failed at serializeToURL on the second launch.
	for ( unsigned i = 0; i < 4; ++i ) {
		const unsigned count = i % 2 ? 1 : 4;
		const GlassArchive variant( gpu, std::string( 64, 'c' ), count, 0, false, path );
		MetalPipelines launch( gpu, glass, config );
		const bool opened = variant.open( launch.stream );
		check( opened == ( i >= 2 ), "Wrong archive selected for sample count" );
		constexpr auto f = MTLPixelFormatRGBA16Float;
		check( launch.render( @"fullscreen", @"nightSky", { f, MTLPixelFormatRG16Float, f }, true,
							  MetalPipelines::FibrePass::None, count ) != nil,
			   "Sample variant" );
		check( opened ? launch.stream.telemetry().archiveHitCount == 1 : variant.publish( launch.stream ),
			   "Sample variant was neither saved nor reused" );
	}
	config.autoPopulateArchive = false;
	MetalPipelines readOnly( gpu, glass, config );
	check( archive.open( readOnly.stream ), "Read-only cache" );
	request( readOnly );
	check( readOnly.render( @"shadeDepth", nil, {}, true, MetalPipelines::FibrePass::None, 1,
							{ Constant::makeInt( 2, -1 ) } ) &&
			   !archive.publish( readOnly.stream ) && readOnly.stream.telemetry().archiveMissCount == 1,
		   "Extra descriptor in read-only mode" );
	warm.report();
	readOnly.report();
	std::filesystem::remove_all( path );
}
} // namespace

int main() {
	@autoreleasepool {
		try {
			auto gpu = MTLCreateSystemDefaultDevice();
			check( gpu != nil, "Metal device required" );
			NSError* issue = nil;
			auto glass =
				[gpu newLibraryWithURL:[NSURL fileURLWithPath:@"Saved/OrraMetal/Glass.metallib"] error:&issue];
			check( glass != nil, issue ? issue.localizedDescription.UTF8String : "Glass required" );
			auto registry = projectRegistry();
			const auto initial = *engine::core::requireConfigOrThrow( Config::loadDefaultConfig( *registry ) );
			rejects( [&] { MetalPipelines missing( gpu, nil, initial ); } );
			exercise( gpu, glass, initial );
			auto changed = projectRegistry();
			changed->setEngineOverrideJson( module, initial.autoPopulateArchive
													   ? R"({"auto_populate_archive":false})"
													   : R"({"auto_populate_archive":true})" );
			const auto other = *engine::core::requireConfigOrThrow( Config::loadDefaultConfig( *changed ) );
			check( other.autoPopulateArchive != initial.autoPopulateArchive &&
					   other.maxSubmitsPerTick == initial.maxSubmitsPerTick, "Sparse shader configuration" );
			exercise( gpu, glass, other );
			persistence( gpu, glass, initial );
			auto bad = projectRegistry();
			bad->setEngineOverrideJson( module, R"({"max_submits_per_tick":0})" );
			check( !Config::loadDefaultConfig( *bad ), "Invalid work budget accepted" );
			std::puts( "MetalPipelinesTest: ALL PASSED" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "MetalPipelinesTest: %s\n", e.what() );
			return 1;
		}
	}
}
