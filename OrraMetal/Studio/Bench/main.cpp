// The bench: one small program that runs parts of the engine no game uses yet and serves them over the
// engine's remote protocol, on a socket beside the game's. Studio and the MCP server find it there.
//
//   orra-bench [socket path]        Saved/OrraMetal/Remote/bench.sock when left out
//
// It keeps to one thread of its own, so it can stay open beside the game, and it ends by itself ten minutes
// after the last client has gone.

#include "Arena.hpp"
#include "Ballistics.hpp"
#include "Bench.hpp"
#include "Cinema.hpp"
#include "Cooker.hpp"
#include "Decay.hpp"
#include "Engine/Remote/Server.hpp"
#include "Film.hpp"
#include "Foley.hpp"
#include "Foliage.hpp"
#include "Groom.hpp"
#include "Joints.hpp"
#include "Lens.hpp"
#include "Multiplayer.hpp"
#include "OpenWorld.hpp"
#include "Render.hpp"
#include "Rigid.hpp"
#include "Rooms.hpp"
#include "Routes.hpp"
#include "Weather.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <thread>
#include <unistd.h>

namespace {

std::atomic<bool> stopping{ false };

void stop( int ) {
	stopping.store( true );
}

} // namespace

int main( int count, char** arguments ) {
	using namespace orra::bench;
	using Clock = std::chrono::steady_clock;
	std::error_code ignored;
	const std::filesystem::path root = std::filesystem::current_path( ignored );
	const std::filesystem::path socket = count > 1 ? std::filesystem::path( arguments[1] )
												   : root / "Saved" / "OrraMetal" / "Remote" / "bench.sock";
	std::signal( SIGINT, stop );
	std::signal( SIGTERM, stop );
	std::signal( SIGPIPE, SIG_IGN );

	auto opened = remote::Server::open( socket, remote::ServerConfig{},
										Json::object()
											.set( "engine", "OrraMetal" )
											.set( "game", "Bench" )
											.set( "bench", true )
											.set( "pid", int64_t( ::getpid() ) )
											.set( "root", root.string() )
											.set( "socket", socket.string() ) );
	if ( !opened ) {
		std::fprintf( stderr, "The bench did not open: %s\n", opened.error().message.c_str() );
		return 1;
	}
	const std::unique_ptr<remote::Server> server = std::move( opened ).value();
	Registry& methods = server->registry();

	std::vector<std::unique_ptr<Lab>> labs;
	labs.push_back( std::make_unique<RigidLab>() );
	labs.push_back( std::make_unique<JointsLab>() );
	labs.push_back( std::make_unique<RoutesLab>() );
	labs.push_back( std::make_unique<LensLab>() );
	labs.push_back( std::make_unique<FilmLab>() );
	labs.push_back( std::make_unique<RoomsLab>() );
	labs.push_back( std::make_unique<FoleyLab>() );
	labs.push_back( std::make_unique<ArenaLab>() );
	labs.push_back( std::make_unique<WeatherLab>() );
	labs.push_back( std::make_unique<OpenWorldLab>() );
	labs.push_back( std::make_unique<DecayLab>() );
	labs.push_back( std::make_unique<BallisticsLab>() );
	labs.push_back( std::make_unique<GroomLab>() );
	labs.push_back( std::make_unique<FoliageLab>() );
	labs.push_back( std::make_unique<CinemaLab>() );
	labs.push_back( std::make_unique<RenderLab>() );
	labs.push_back( std::make_unique<CookerLab>() );
	labs.push_back( std::make_unique<MultiplayerLab>() );
	Json cards = Json::array();
	for ( const auto& lab : labs ) {
		const Lab::Card card = lab->card();
		try {
			lab->publish( methods );
		} catch ( const std::exception& problem ) {
			// One lab that cannot start leaves the others on the bench, and says so.
			std::fprintf( stderr, "%s is not on the bench: %s\n", card.title.c_str(), problem.what() );
			continue;
		}
		cards.push( Json::object()
						.set( "owner", card.owner )
						.set( "title", card.title )
						.set( "summary", card.summary )
						.set( "module", card.module ) );
	}
	methods.add( Method{ "bench.labs",
						 "Lists the subsystems on the bench: the methods each owns, what it is and the engine "
						 "module it runs.",
						 Access::Read, schema::nothing(), schema::any(), [cards]( const Json&, Call& ) {
							 return remote::ok( Json::object().set( "labs", cards ) );
						 } } );
	methods.add( Method{ "bench.quit", "Ends the bench.", Access::Destructive, schema::nothing(), schema::any(),
						 []( const Json&, Call& ) {
							 stop( 0 );
							 return remote::ok( Json::object().set( "quitting", true ) );
						 } } );
	std::fprintf( stderr, "Bench listening on %s with %zu labs\n", socket.c_str(), labs.size() );

	auto last = Clock::now(), alone = last;
	while ( !stopping.load() ) {
		const auto now = Clock::now();
		server->pump();
		if ( server->clients() )
			alone = now;
		else if ( now - alone > std::chrono::minutes( 10 ) )
			break;
		bool moving = false;
		const double passed = std::chrono::duration<double>( now - last ).count();
		last = now;
		// Nothing moves while nobody watches.
		if ( server->clients() )
			for ( const auto& lab : labs )
				moving = lab->advance( passed ) || moving;
		std::this_thread::sleep_for( std::chrono::milliseconds( moving ? 4 : 15 ) );
	}
	// An answer already on its way out, such as the one to bench.quit, is given a moment to leave.
	std::this_thread::sleep_for( std::chrono::milliseconds( 60 ) );
	return 0;
}
