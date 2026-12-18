#include "EngineDXInProcess.hpp"
#include "ScriptWorker.hpp"
#include "Server.hpp"
#include "Wire.hpp"
#include "Workspace.hpp"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mach-o/dyld.h>
#include <string>
#include <vector>

namespace {

std::string resolveExecutablePath( const char* argv0 ) {
	uint32_t size = 0;
	(void)_NSGetExecutablePath( nullptr, &size );
	if ( size > 0 ) {
		std::vector<char> buf( size + 1, '\0' );
		if ( _NSGetExecutablePath( buf.data(), &size ) == 0 ) {
			std::error_code ec;
			auto canon = std::filesystem::weakly_canonical( buf.data(), ec );
			return ec ? std::string( buf.data() ) : canon.string();
		}
	}
	return argv0 ? std::string( argv0 ) : std::string( "orra-mcp" );
}

} // namespace

int main( int argc, char** argv ) {
	for ( int i = 1; i < argc; ++i ) {
		if ( std::strcmp( argv[i], "--script-worker" ) == 0 ) {
			orra::mcp::ScriptWorker::runMain();
		}
		if ( std::strcmp( argv[i], "--version" ) == 0 ) {
			std::printf( "orra-mcp %s\n", orra::mcp::Wire::kServerVersion );
			return 0;
		}
	}

	std::string executable = resolveExecutablePath( argc > 0 ? argv[0] : "orra-mcp" );
	orra::mcp::Workspace workspace = orra::mcp::Workspace::discover( executable );
	orra::mcp::registerInProcessEngineDXHooks( workspace );
	orra::mcp::Server server( std::move( workspace ), executable );
	server.run();
	return 0;
}
