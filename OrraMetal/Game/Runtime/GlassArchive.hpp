#pragma once
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"
#include <cstdio>
#include <filesystem>
#include <string>

namespace game::orra::runtime {
// The launcher serializes writers. Only verified Glass bytes can name a
// shared archive. All pipelines still have to become resident before use.
class GlassArchive {
    using Stream = ::engine::streaming::ShaderPipelineStreamer;
    std::filesystem::path file;

public:
	// Metal cannot always append new sample counts to a file-backed
	// archive. Key the whole Glass descriptor set before the first request.
	GlassArchive( id<MTLDevice> device, const std::string& digest, unsigned samples, unsigned rayMode,
				  bool inspection, const std::filesystem::path& root = "Saved/OrraMetal/Cache/Glass" ) {
		if ( digest.empty() )
            return;
        const auto os = NSProcessInfo.processInfo.operatingSystemVersion;
		file = root / ( digest + '-' + std::to_string( device.registryID ) + '-' +
						std::to_string( os.majorVersion ) + '.' + std::to_string( os.minorVersion ) + '.' +
						std::to_string( os.patchVersion ) + "-" + std::to_string( samples ) + "x-" +
						std::to_string( rayMode ) + ( inspection ? "-inspect" : "-play" ) + ".metallib" );
	}
	bool open( Stream& stream ) const {
        if ( file.empty() )
            return false;
        std::error_code error;
        if ( !std::filesystem::is_regular_file( std::filesystem::symlink_status( file, error ) ) )
            return false;
        const auto result = stream.openBinaryArchive( file.string() );
        if ( !result )
            std::fprintf( stderr, "Glass archive rejected by Metal (%s). Compiling the verified library.\n",
                          ::engine::streaming::streamErrorName( result.error() ) );
        return bool( result );
    }
    bool publish( Stream& stream ) const {
        if ( file.empty() || !stream.isArchiveDirty() )
            return false;
        std::error_code error;
        std::filesystem::create_directories( file.parent_path(), error );
        if ( error ) {
            std::fprintf( stderr, "Glass archive directory unavailable (%s)\n", error.message().c_str() );
            return false;
        }
        const auto result = stream.saveBinaryArchive( file.string() );
        if ( !result )
            std::fprintf( stderr, "Glass archive write failed (%s)\n",
                          ::engine::streaming::streamErrorName( result.error() ) );
        return bool( result );
    }
};
} // namespace game::orra::runtime
