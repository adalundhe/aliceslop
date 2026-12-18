#include "Engine/Core/Config.hpp"
#include <cstdio>
#include <unistd.h>
#include <cstdlib>
#include <stdexcept>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
namespace {
using namespace engine::core;
namespace fs = std::filesystem;
void check( bool ok ) { if ( !ok ) throw std::runtime_error( "Wrong configuration source or precedence" ); }
struct Timing {
    unsigned fps;
    bool exposed;
    static ConfigResult<Timing> fromConfig( const ConfigObject& object, std::string_view path ) {
        ConfigReader reader( object, path );
        (void)reader.requireSchemaVersion( 1u );
        Timing result{ reader.requireUint( "preferred_fps", 24u, 240u ), reader.requireBool( "visible" ) };
        if ( auto status = reader.finishStrict(); !status ) return configErr<Timing>( std::move( status ).error() );
        return configOk<Timing>( result );
    }
};
std::string identity( std::string_view value ) { return std::string( value ); }
void write( const fs::path& path, std::string_view bytes ) {
    fs::create_directories( path.parent_path() );
    check( bool( std::ofstream( path ) << bytes ) );
}
void run( const fs::path& root ) {
    constexpr auto key = "Game/Runtime/Clock";
    constexpr auto base = R"({"schema_version":1,"preferred_fps":60,"visible":true})";
    constexpr auto patch = R"({"visible":false})";
    constexpr auto personal = R"({"preferred_fps":90})";
    const auto file = fs::path( "Game/Config/Runtime/clock_config.json" );
    write( root / file, base );
    write( root / "first/Runtime/clock_config.json", patch );
    write( root / "first/Game/Runtime/clock_config.json", R"({"preferred_fps":80})" );
    write( root / "last" / file, personal );
    write( root / "session" / file, R"({"preferred_fps":120})" );
    const auto env = (root / "first").string() + ":" + (root / "last").string();
    check( setenv( "ORRA_CONFIG_OVERRIDES", env.c_str(), 1 ) == 0 );
    ConfigRegistry store( root, identity );
    const auto loaded = store.loadGame<Timing>( "Runtime/Clock" );
    check( loaded && loaded.value()->fps == 90 && !loaded.value()->exposed );
    const auto first = store.sourceSnapshot();
    check( first.size() == 1 && first[0].module == file && first[0].inputs.size() == 4 );
    const auto& entries = first[0].inputs;
    check( entries[0].fingerprint == base && entries[1].fingerprint == patch &&
           entries[2].fingerprint == R"({"preferred_fps":80})" && entries[3].fingerprint == personal );
    store.addOverrideSearchRoot( root / "session" );
    check( bool( store.reloadIfModified( key ) ) && store.get<Timing>().fps == 120 );
    const auto old = store.generation();
    store.setGameOverrideJson( "Runtime/Clock", R"({"preferred_fps":0})" );
    check( !store.reloadIfModified( key ) && store.generation() == old && store.get<Timing>().fps == 120 );
    store.setGameOverrideJson( "Runtime/Clock", R"({"visible":true,"preferred_fps":144})" );
    check( bool( store.reloadIfModified( key ) ) && store.get<Timing>().fps == 144 && store.get<Timing>().exposed );
    const auto before = store.sourceSnapshot();
    check( before[0].inputs.size() == 6 && before[0].inputs[5].file.empty() );
    store.setGameOverrideJson( "Runtime/Clock", R"({"unseen":true})" );
    check( !store.reloadIfModified( key ) && store.sourceSnapshot()[0].inputs[5].fingerprint ==
           before[0].inputs[5].fingerprint && store.get<Timing>().fps == 144 );
    store.clearOverrides();
    fs::remove( root / "last" / file );
    check( bool( store.reloadIfModified( key ) ) && store.get<Timing>().fps == 80 );
    check( !store.get<Timing>().exposed && store.sourceSnapshot()[0].inputs.size() == 3 );
    check( unsetenv( "ORRA_CONFIG_OVERRIDES" ) == 0 );
    check( bool( store.reloadIfModified( key ) ) && store.get<Timing>().fps == 60 );
    check( store.get<Timing>().exposed && store.sourceSnapshot()[0].inputs.size() == 1 );
    check( loaded.value()->fps == 90 && !loaded.value()->exposed );
    const auto app = root / "Game/Overrides" / file;
    constexpr auto defaultPatch = R"({"preferred_fps":72})";
    write( app, defaultPatch );
    ConfigRegistry project( root, identity, "Game/Overrides" );
    const auto start = project.loadGame<Timing>( "Runtime/Clock" );
    check( start && start.value()->fps == 72 && start.value()->exposed );
    check( project.sourceSnapshot().at(0).inputs.at(1).fingerprint == defaultPatch );
    check( setenv( "ORRA_CONFIG_OVERRIDES", ( root / "first" ).c_str(), 1 ) == 0 );
    check( bool( project.reloadIfModified( key ) ) && project.get<Timing>().fps == 80 && !project.get<Timing>().exposed );
    check( project.sourceSnapshot().at(0).inputs.size() == 4 );
    check( unsetenv( "ORRA_CONFIG_OVERRIDES" ) == 0 );
    check( bool( project.reloadIfModified( key ) ) && project.get<Timing>().fps == 72 );
    fs::remove( app );
    check( bool( project.reloadIfModified( key ) ) && project.get<Timing>().fps == 60 );
    write( app, defaultPatch );
    check( bool( project.reloadIfModified( key ) ) && project.get<Timing>().fps == 72 );
    check( start.value()->fps == 72 && start.value()->exposed );
    ConfigRegistry second( root );
    check( bool( second.loadGame<Timing>( "Runtime/Clock" ) ) && second.get<Timing>().fps == 60 && second.sourceSnapshot().empty() );
    ConfigRegistry memory( root, identity );
    memory.setOverrideJson( "Clock", personal );
    auto read = memory.loadFromMemory<Timing>( "Clock", base );
    check( read && read.value()->fps == 90 && memory.sourceSnapshot()[0].inputs.size() == 2 );
}
}
int main() {
    auto name = ( fs::temp_directory_path() / "orra-profiles.XXXXXX" ).string();
    if ( !mkdtemp( name.data() ) ) return 1;
    try { run( name ); } catch (...) { fs::remove_all( name ); throw; }
    fs::remove_all( name );
    puts( "Configuration base, project settings and withdrawal, three ordered file patches, session root, inline patch, two rejected replacements, withdrawal, frozen and in-memory inputs passed." );
}
