// The stage host: one small program that performs a stage with the engine's own systems and serves the
// result over the engine's remote protocol, on a socket beside the game's and the bench's.
//
//   orra-stage [socket path]        Saved/OrraMetal/Remote/stage.sock when left out
//
// It keeps nothing of a stage between calls, so the same document gives the same answer. What it does keep is the
// engine's settings and the kinds described by them, until a settings file changes. It ends by itself ten minutes
// after the last client has gone.

#include "Engine/Remote/Server.hpp"
#include "Perform.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <exception>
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
	using namespace orra::stage;
	using Clock = std::chrono::steady_clock;
	using remote::Access;
	using remote::Call;
	using remote::Method;
	namespace schema = remote::schema;
	std::error_code ignored;
	const std::filesystem::path root = std::filesystem::current_path( ignored );
	const std::filesystem::path socket = count > 1 ? std::filesystem::path( arguments[1] )
												   : root / "Saved" / "OrraMetal" / "Remote" / "stage.sock";
	std::signal( SIGINT, stop );
	std::signal( SIGTERM, stop );
	std::signal( SIGPIPE, SIG_IGN );

	// A document and a performance are larger than what the game is asked and answers.
	remote::ServerConfig limits{};
	limits.maxRequestBytes = 16u << 20;
	limits.maxOutboxBytes = 128u << 20;
	auto opened = remote::Server::open( socket, limits,
										Json::object()
											.set( "engine", "OrraMetal" )
											.set( "game", "Stage" )
											.set( "stage", true )
											.set( "pid", int64_t( ::getpid() ) )
											.set( "root", root.string() )
											.set( "socket", socket.string() ) );
	if ( !opened ) {
		std::fprintf( stderr, "The stage did not open: %s\n", opened.error().message.c_str() );
		return 1;
	}
	const std::unique_ptr<remote::Server> server = std::move( opened ).value();
	// Every call is served on this thread, between two looks at what has come in.
	const auto known = std::make_shared<Known>( root );
	const auto served = std::make_shared<Clock::time_point>();
	remote::Registry& methods = server->registry();

	methods.add( Method{ "stage.kinds",
						 "Lists what a stage can hold. Each kind is one of the engine's structs: its fields with "
						 "their usual values and choices, read from the engine as built, with notes on which "
						 "field is a place, which names another item and which matter only for some choice. "
						 "Also what can be driven, with the engine's limits, what a rehearsal can feed in, and "
						 "which numbers of the field bus can be asked for as a layer, with the unit of each.",
						 Access::Read, schema::nothing(), schema::any(), [known, served]( const Json&, Call& ) {
							 *served = Clock::now();
							 try {
								 return remote::ok( known->catalog().json() );
							 } catch ( const std::exception& problem ) {
								 return remote::fail( remote::code::unavailable, problem.what() );
							 }
						 } } );
	methods.add( Method{
		"stage.perform",
		"Performs a stage: builds the engine's systems from the document, runs the whole shot and answers with "
		"what they did. Every driven value as one number or one per frame, where each moving thing was, the "
		"lines of each thing that has a shape, what fired in which frame and which system made it happen, and "
		"what the engine would not take. Nothing is kept: the same document gives the same answer, unless timed "
		"is asked for.",
		Access::Read,
		schema::object( { { "document",
							schema::any( "seconds, rate and items; an item is id, kind, name and values as "
										 "stage.kinds describes the kind." ),
							true },
						  { "timed",
							schema::boolean( "Also say how long each system's steps took on this machine, in all "
											 "and at worst. It is the one part of an answer that differs from one "
											 "asking to the next." ),
							false },
						  { "layers",
							schema::any( "Numbers of the field bus to answer with as grids over the ground through the "
										 "shot. Each is port and member as stage.kinds lists them under fields, and "
										 "may give fromCm and toCm (two corners of the ground, otherwise everything "
										 "that has a place), heightCm above the ground, columns, rows and every (so "
										 "many frames). The answer's layers say what was cut down." ),
							false } } ),
		schema::any(), [known, served]( const Json& params, Call& ) {
			*served = Clock::now();
			try {
				return remote::ok( perform( params.at( "document" ), *known, params.at( "timed" ).boolean(),
											params.at( "layers" ) ) );
			} catch ( const std::exception& problem ) {
				return remote::fail( remote::code::unavailable, problem.what() );
			}
		} } );
	methods.add( Method{ "stage.quit", "Ends the stage host.", Access::Destructive, schema::nothing(), schema::any(),
						 []( const Json&, Call& ) {
							 stop( 0 );
							 return remote::ok( Json::object().set( "quitting", true ) );
						 } } );
	std::fprintf( stderr, "Stage listening on %s\n", socket.c_str() );

	auto alone = Clock::now();
	while ( !stopping.load() ) {
		const auto now = Clock::now();
		server->pump();
		if ( server->clients() )
			alone = now;
		else if ( now - alone > std::chrono::minutes( 10 ) )
			break;
		// A drag asks again as soon as it is answered, so for a moment after a call the next is looked for often.
		std::this_thread::sleep_for( now - *served < std::chrono::seconds( 2 ) ? std::chrono::microseconds( 250 )
																			   : std::chrono::microseconds( 8000 ) );
	}
	std::this_thread::sleep_for( std::chrono::milliseconds( 60 ) );
	return 0;
}
